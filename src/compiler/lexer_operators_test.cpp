#include "compiler/lexer.h"

#include <stdexcept>
#include <string>
#include <vector>

int main() {
    using T = TokenType;
    const std::string source =
        "a & b | c ^ d &^ e << f >> g && h || i\n"
        "a += b; a -= b; a *= b; a /= b; a %= b; a &= b; a |= b; "
        "a ^= b; a &^= b; a <<= b; a >>= b\n"
        "a++ b--";

    const std::vector<std::pair<T, std::string>> expected = {
        {T::Ident, "a"}, {T::BitAnd, "&"}, {T::Ident, "b"},
        {T::BitOr, "|"}, {T::Ident, "c"}, {T::Xor, "^"},
        {T::Ident, "d"}, {T::AndNot, "&^"}, {T::Ident, "e"},
        {T::Shl, "<<"}, {T::Ident, "f"}, {T::Shr, ">>"},
        {T::Ident, "g"}, {T::LAnd, "&&"}, {T::Ident, "h"},
        {T::LOr, "||"}, {T::Ident, "i"}, {T::Semicolon, "\n"},
        {T::Ident, "a"}, {T::AddAssign, "+="}, {T::Ident, "b"},
        {T::Semicolon, ";"}, {T::Ident, "a"}, {T::SubAssign, "-="},
        {T::Ident, "b"}, {T::Semicolon, ";"}, {T::Ident, "a"},
        {T::MulAssign, "*="}, {T::Ident, "b"}, {T::Semicolon, ";"},
        {T::Ident, "a"}, {T::QuoAssign, "/="}, {T::Ident, "b"},
        {T::Semicolon, ";"}, {T::Ident, "a"}, {T::RemAssign, "%="},
        {T::Ident, "b"}, {T::Semicolon, ";"}, {T::Ident, "a"},
        {T::AndAssign, "&="}, {T::Ident, "b"}, {T::Semicolon, ";"},
        {T::Ident, "a"}, {T::OrAssign, "|="}, {T::Ident, "b"},
        {T::Semicolon, ";"}, {T::Ident, "a"}, {T::XorAssign, "^="},
        {T::Ident, "b"}, {T::Semicolon, ";"}, {T::Ident, "a"},
        {T::AndNotAssign, "&^="}, {T::Ident, "b"}, {T::Semicolon, ";"},
        {T::Ident, "a"}, {T::ShlAssign, "<<="}, {T::Ident, "b"},
        {T::Semicolon, ";"}, {T::Ident, "a"}, {T::ShrAssign, ">>="},
        {T::Ident, "b"}, {T::Semicolon, "\n"}, {T::Ident, "a"},
        {T::Inc, "++"}, {T::Ident, "b"}, {T::Dec, "--"},
        {T::Semicolon, "\n"}, {T::Eof, ""},
    };

    const auto actual = Lexer(source).tokenize();
    if (actual.size() != expected.size()) {
        throw std::runtime_error("unexpected number of lexer tokens: expected " +
                                 std::to_string(expected.size()) + ", got " +
                                 std::to_string(actual.size()));
    }
    for (size_t i = 0; i < expected.size(); ++i) {
        if (actual[i].type != expected[i].first || actual[i].text != expected[i].second) {
            throw std::runtime_error("unexpected token at index " + std::to_string(i) +
                                     ": '" + actual[i].text + "'");
        }
    }
}
