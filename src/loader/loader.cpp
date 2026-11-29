#include "loader.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

const int64_t MAX_REGISTER = 255;

using Args = std::vector<std::string>;

using FieldParser = int64_t (*)(const std::string&, size_t);

struct Fields {
    FieldParser a = nullptr;
    FieldParser b = nullptr;
    FieldParser c = nullptr;
    FieldParser d = nullptr;

    size_t count() const {
        return (a ? 1 : 0) + (b ? 1 : 0) + (c ? 1 : 0) + (d ? 1 : 0);
    }
};

struct OpInfo {
    Opcode op;
    Fields fields;
};

Instruction build(Opcode op, const Args& args, const Fields& f, size_t line) {
    size_t i = 0;

    if (f.d) {
        const uint8_t a = f.a ? static_cast<uint8_t>(f.a(args[i++], line)) : 0;
        const int32_t d = static_cast<int32_t>(f.d(args[i], line));
        return Instruction::AD(op, a, d);
    }

    const uint8_t a = f.a ? static_cast<uint8_t>(f.a(args[i++], line)) : 0;
    const uint8_t b = f.b ? static_cast<uint8_t>(f.b(args[i++], line)) : 0;
    const uint8_t c = f.c ? static_cast<uint8_t>(f.c(args[i++], line)) : 0;
    return Instruction::ABC(op, a, b, c);
}

int64_t parse_int(const std::string& token, size_t line) {
    size_t end = 0;
    try {
        const long long value = std::stoll(token, &end);
        if (end == token.size()) return static_cast<int64_t>(value);
    }
    catch (const std::exception&) {}
    throw LoadError("invalid integer '" + token + "'", line);
}

double parse_double(const std::string& token, size_t line) {
    size_t end = 0;
    try {
        const double value = std::stod(token, &end);
        if (end == token.size() && std::isfinite(value)) return value;
    }
    catch (const std::exception&) {}
    throw LoadError("invalid float '" + token + "'", line);
}

Constant parse_constant(const Args& args, size_t line) {
    if (args.size() != 2)
        throw LoadError("'CONST' expects 2 arguments", line);
    if (args[0] == "i")
        return {Constant::Type::Int, Value::Int(parse_int(args[1], line))};
    if (args[0] == "f")
        return {Constant::Type::Float, Value::Float(parse_double(args[1], line))};
    throw LoadError("invalid constant type (expected 'i' or 'f')", line);
}

int64_t parse_range(const std::string& token, size_t line, int64_t low, int64_t high, const char* what) {
    const int64_t value = parse_int(token, line);
    if (value < low || value > high)
        throw LoadError(std::string(what) + " out of range: " + token, line);
    return value;
}

int64_t parse_register(const std::string& token, size_t line) {
    return parse_range(token, line, 0, MAX_REGISTER, "register");
}

int64_t parse_signed16(const std::string& token, size_t line) {
    return parse_range(token, line, -32768, 32767, "immediate");
}

int64_t parse_unsigned16(const std::string& token, size_t line) {
    return parse_range(token, line, 0, 65535, "immediate");
}

int64_t parse_offset(const std::string& token, size_t line) {
    return parse_range(token, line, 0, 255, "offset");
}

const std::unordered_map<std::string, OpInfo> ops = {
    {"STP",      {STP,     {nullptr,        nullptr,        nullptr,        nullptr}}},

    {"MV",       {MV,      {parse_register, parse_register, nullptr,        nullptr}}},
    {"LI",       {LI,      {parse_register, nullptr,        nullptr,        parse_signed16}}},
    {"LF",       {LF,      {parse_register, nullptr,        nullptr,        parse_signed16}}},
    {"LK",       {LK,      {parse_register, nullptr,        nullptr,        parse_unsigned16}}},

    {"JMP",      {JMP,     {nullptr,        nullptr,        nullptr,        parse_unsigned16}}},
    {"JZ",       {JZ,      {parse_register, nullptr,        nullptr,        parse_unsigned16}}},
    {"JNZ",      {JNZ,     {parse_register, nullptr,        nullptr,        parse_unsigned16}}},

    {"ADD",      {ADD,     {parse_register, parse_register, parse_register, nullptr}}},
    {"SUB",      {SUB,     {parse_register, parse_register, parse_register, nullptr}}},
    {"MUL",     {MUL,     {parse_register, parse_register, parse_register, nullptr}}},
    {"DIV",     {DIV,     {parse_register, parse_register, parse_register, nullptr}}},
    {"MOD",     {MOD,     {parse_register, parse_register, parse_register, nullptr}}},
    {"NEG",     {NEG,     {parse_register, parse_register, nullptr,        nullptr}}},

    {"FADD",    {FADD,    {parse_register, parse_register, parse_register, nullptr}}},
    {"FSUB",    {FSUB,    {parse_register, parse_register, parse_register, nullptr}}},
    {"FMUL",    {FMUL,    {parse_register, parse_register, parse_register, nullptr}}},
    {"FDIV",    {FDIV,    {parse_register, parse_register, parse_register, nullptr}}},
    {"FNEG",    {FNEG,    {parse_register, parse_register, nullptr,        nullptr}}},

    {"I2F",     {I2F,     {parse_register, parse_register, nullptr,        nullptr}}},
    {"F2I",     {F2I,     {parse_register, parse_register, nullptr,        nullptr}}},

    {"EQ",      {EQ,      {parse_register, parse_register, parse_register, nullptr}}},
    {"LT",      {LT,      {parse_register, parse_register, parse_register, nullptr}}},
    {"LE",      {LE,      {parse_register, parse_register, parse_register, nullptr}}},

    {"FEQ",     {FEQ,     {parse_register, parse_register, parse_register, nullptr}}},
    {"FLT",     {FLT,     {parse_register, parse_register, parse_register, nullptr}}},
    {"FLE",     {FLE,     {parse_register, parse_register, parse_register, nullptr}}},

    {"IN",      {IN,      {parse_register, nullptr,        nullptr,        nullptr}}},
    {"FIN",     {FIN,     {parse_register, nullptr,        nullptr,        nullptr}}},

    {"PR",      {PR,      {parse_register, nullptr,        nullptr,        nullptr}}},
    {"FPR",     {FPR,     {parse_register, nullptr,        nullptr,        nullptr}}},

    {"CALL",    {CALL,    {parse_register, nullptr,        nullptr,        parse_unsigned16}}},
    {"RET",     {RET,     {parse_register, nullptr,        nullptr,        nullptr}}},

    {"ALLOC",   {ALLOC,   {parse_register, parse_register, nullptr,        nullptr}}},
    {"FREE",    {FREE,    {parse_register, nullptr,        nullptr,        nullptr}}},
    {"LOAD8",   {LOAD8,   {parse_register, parse_register, parse_offset,   nullptr}}},
    {"STORE8",  {STORE8,  {parse_register, parse_register, parse_offset,   nullptr}}},
    {"LOAD64",  {LOAD64,  {parse_register, parse_register, parse_offset,   nullptr}}},
    {"STORE64", {STORE64, {parse_register, parse_register, parse_offset,   nullptr}}},
};

}  // namespace

Program load_program(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        throw LoadError("cannot open file '" + path + "'", 0);
    }

    Program program;
    std::string line;
    size_t count = 0;

    while (std::getline(file, line)) {
        count++;

        const auto comment = line.find_first_of("#");
        if (comment != std::string::npos)
            line.resize(comment);

        std::istringstream line_iss(line);
        std::string op_code;
        if (!(line_iss >> op_code))
            continue;

        Args args;
        for (std::string arg; line_iss >> arg;)
            args.push_back(std::move(arg));

        if (op_code == "CONST") {
            program.constants.push_back(parse_constant(args, count));
            continue;
        }

        const auto found = ops.find(op_code);
        if (found == ops.end())
            throw LoadError("unknown instruction '" + op_code + "'", count);

        const OpInfo& info = found->second;
        if (args.size() != info.fields.count())
            throw LoadError("the number of arguments did not match", count);
        program.code.push_back(build(info.op, args, info.fields, count));
    }
    return program;
}
