#include "lexer.h"

#include <algorithm>
#include <cctype>

namespace {

bool isDigit(char c) {
    return std::isdigit(static_cast<unsigned char>(c));
}

bool isIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

bool isIdentCont(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool endsStatement(TokenType type) {
    switch (type) {
        case TokenType::Ident:
        case TokenType::Int:
        case TokenType::Float:
        case TokenType::Char:
        case TokenType::String:
        case TokenType::Break:
        case TokenType::Continue:
        case TokenType::Return:
        case TokenType::True:
        case TokenType::False:
        case TokenType::Nil:
        case TokenType::Inc:
        case TokenType::Dec:
        case TokenType::RParen:
        case TokenType::RBrack:
        case TokenType::RBrace:
            return true;
        default:
            return false;
    }
}

}

Token Lexer::make(TokenType type, std::string text, int tokLine, bool semi) {
    insertSemi = semi;
    return Token{type, std::move(text), tokLine};
}

void Lexer::skipIgnorable() {
    for (;;) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || (c == '\n' && !insertSemi)) {
            advance();
            continue;
        }
        if (c == '/' && peekNext() == '/') {
            advance();
            advance();
            while (peek() != '\0' && peek() != '\n')
                advance();
            continue;
        }
        return;
    }
}

Token Lexer::scanIdentifier(int tokLine) {
    std::string text;
    text.push_back(advance());
    while (isIdentCont(peek()))
        text.push_back(advance());

    if (auto it = KEYWORDS.find(text); it != KEYWORDS.end())
        return make(it->second, std::move(text), tokLine, endsStatement(it->second));
    return make(TokenType::Ident, std::move(text), tokLine, true);
}

Token Lexer::scanNumber(int tokLine) {
    std::string text;
    bool floating = false;

    if (peek() == '.') {
        floating = true;
        text.push_back(advance());
    } else {
        while (isDigit(peek()))
            text.push_back(advance());
        if (peek() == '.' && peekNext() != '.') {
            floating = true;
            text.push_back(advance());
        }
    }
    while (isDigit(peek()))
        text.push_back(advance());

    if (peek() == 'e' || peek() == 'E') {
        size_t savedPos = pos;
        int savedLine = line;
        std::string exp(1, advance());
        if (peek() == '+' || peek() == '-')
            exp.push_back(advance());
        if (isDigit(peek())) {
            floating = true;
            while (isDigit(peek()))
                exp.push_back(advance());
            text += exp;
        } else {
            pos = savedPos;
            line = savedLine;
        }
    }

    return make(floating ? TokenType::Float : TokenType::Int, std::move(text), tokLine,
                true);
}

Token Lexer::scanQuoted(int tokLine) {
    const char quote = advance();
    std::string text;
    while (true) {
        char c = peek();
        if (c == '\0' || c == '\n')
            break;
        advance();
        if (c == quote)
            break;
        text.push_back(c);
        if (c == '\\' && peek() != '\0' && peek() != '\n')
            text.push_back(advance());
    }
    TokenType type = quote == '"' ? TokenType::String : TokenType::Char;
    return make(type, std::move(text), tokLine, true);
}

Token Lexer::scanOperator(int tokLine) {
    char c = advance();
    auto two = [&](char second, TokenType one, TokenType both, bool semiOne, bool semiBoth) {
        if (peek() == second) {
            advance();
            return make(both, std::string{c, second}, tokLine, semiBoth);
        }
        return make(one, std::string(1, c), tokLine, semiOne);
    };

    switch (c) {
        case '+':
            return two('+', TokenType::Add, TokenType::Inc, false, true);
        case '-':
            return two('-', TokenType::Sub, TokenType::Dec, false, true);
        case '*':
            return make(TokenType::Mul, "*", tokLine, false);
        case '/':
            return make(TokenType::Quo, "/", tokLine, false);
        case '%':
            return make(TokenType::Rem, "%", tokLine, false);
        case '&':
            if (peek() == '&') {
                advance();
                return make(TokenType::LAnd, "&&", tokLine, false);
            }
            return make(TokenType::Illegal, "&", tokLine, insertSemi);
        case '|':
            if (peek() == '|') {
                advance();
                return make(TokenType::LOr, "||", tokLine, false);
            }
            return make(TokenType::Illegal, "|", tokLine, insertSemi);
        case '!':
            return two('=', TokenType::Not, TokenType::Neq, false, false);
        case '=':
            return two('=', TokenType::Assign, TokenType::Eql, false, false);
        case '<':
            return two('=', TokenType::Lss, TokenType::Leq, false, false);
        case '>':
            return two('=', TokenType::Gtr, TokenType::Geq, false, false);
        case ':':
            return two('=', TokenType::Colon, TokenType::Define, false, false);
        case '(':
            return make(TokenType::LParen, "(", tokLine, false);
        case ')':
            return make(TokenType::RParen, ")", tokLine, true);
        case '[':
            return make(TokenType::LBrack, "[", tokLine, false);
        case ']':
            return make(TokenType::RBrack, "]", tokLine, true);
        case '{':
            return make(TokenType::LBrace, "{", tokLine, false);
        case '}':
            return make(TokenType::RBrace, "}", tokLine, true);
        case ',':
            return make(TokenType::Comma, ",", tokLine, false);
        case '.':
            return make(TokenType::Period, ".", tokLine, false);
        case ';':
            return make(TokenType::Semicolon, ";", tokLine, false);
        default:
            return make(TokenType::Illegal, std::string(1, c), tokLine, insertSemi);
    }
}

Token Lexer::next() {
    skipIgnorable();

    const int tokLine = line;
    const char c = peek();

    if (insertSemi && (c == '\n' || c == '\0')) {
        if (c == '\n')
            advance();
        return make(TokenType::Semicolon, "\n", tokLine, false);
    }
    if (c == '\0')
        return make(TokenType::Eof, "", line, false);

    if (isIdentStart(c))
        return scanIdentifier(tokLine);
    if (isDigit(c) || (c == '.' && isDigit(peekNext())))
        return scanNumber(tokLine);
    if (c == '"' || c == '\'')
        return scanQuoted(tokLine);
    return scanOperator(tokLine);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> res;
    do {
        res.push_back(next());
    } while (res.back().type != TokenType::Eof);
    return res;
}

// Проверка: лексер на программе ниже должен выдать ровно эти токены
bool testLexer() {
    std::string src = R"(// пример программы
const N = 10

func fact(n: int32) int32 {
    if n <= 1 {
        return 1
    }
    return n * fact(n - 1)
}

func main() {
    var arr: [N]float64
    s := 0
    for i := 0; i < N; i++ {
        if i % 2 == 0 && !(i > 7) || i != 3 {
            continue
        }
        arr[i] = 2.5 / 1.0 - 0.5
        s = s + i
        if s >= 20 {
            break
        } else {
            s--
        }
    }
    c := 'x'
    ok := true
    p := nil
    print("done", fact(5), s, c, ok, false, p)
    p.x = 1
}
)";

    using T = TokenType;
    std::vector<Token> expected = {
        {T::Const, "const", 2},
        {T::Ident, "N", 2},
        {T::Assign, "=", 2},
        {T::Int, "10", 2},
        {T::Semicolon, "\n", 2},
        {T::Func, "func", 4},
        {T::Ident, "fact", 4},
        {T::LParen, "(", 4},
        {T::Ident, "n", 4},
        {T::Colon, ":", 4},
        {T::Ident, "int32", 4},
        {T::RParen, ")", 4},
        {T::Ident, "int32", 4},
        {T::LBrace, "{", 4},
        {T::If, "if", 5},
        {T::Ident, "n", 5},
        {T::Leq, "<=", 5},
        {T::Int, "1", 5},
        {T::LBrace, "{", 5},
        {T::Return, "return", 6},
        {T::Int, "1", 6},
        {T::Semicolon, "\n", 6},
        {T::RBrace, "}", 7},
        {T::Semicolon, "\n", 7},
        {T::Return, "return", 8},
        {T::Ident, "n", 8},
        {T::Mul, "*", 8},
        {T::Ident, "fact", 8},
        {T::LParen, "(", 8},
        {T::Ident, "n", 8},
        {T::Sub, "-", 8},
        {T::Int, "1", 8},
        {T::RParen, ")", 8},
        {T::Semicolon, "\n", 8},
        {T::RBrace, "}", 9},
        {T::Semicolon, "\n", 9},
        {T::Func, "func", 11},
        {T::Ident, "main", 11},
        {T::LParen, "(", 11},
        {T::RParen, ")", 11},
        {T::LBrace, "{", 11},
        {T::Var, "var", 12},
        {T::Ident, "arr", 12},
        {T::Colon, ":", 12},
        {T::LBrack, "[", 12},
        {T::Ident, "N", 12},
        {T::RBrack, "]", 12},
        {T::Ident, "float64", 12},
        {T::Semicolon, "\n", 12},
        {T::Ident, "s", 13},
        {T::Define, ":=", 13},
        {T::Int, "0", 13},
        {T::Semicolon, "\n", 13},
        {T::For, "for", 14},
        {T::Ident, "i", 14},
        {T::Define, ":=", 14},
        {T::Int, "0", 14},
        {T::Semicolon, ";", 14},
        {T::Ident, "i", 14},
        {T::Lss, "<", 14},
        {T::Ident, "N", 14},
        {T::Semicolon, ";", 14},
        {T::Ident, "i", 14},
        {T::Inc, "++", 14},
        {T::LBrace, "{", 14},
        {T::If, "if", 15},
        {T::Ident, "i", 15},
        {T::Rem, "%", 15},
        {T::Int, "2", 15},
        {T::Eql, "==", 15},
        {T::Int, "0", 15},
        {T::LAnd, "&&", 15},
        {T::Not, "!", 15},
        {T::LParen, "(", 15},
        {T::Ident, "i", 15},
        {T::Gtr, ">", 15},
        {T::Int, "7", 15},
        {T::RParen, ")", 15},
        {T::LOr, "||", 15},
        {T::Ident, "i", 15},
        {T::Neq, "!=", 15},
        {T::Int, "3", 15},
        {T::LBrace, "{", 15},
        {T::Continue, "continue", 16},
        {T::Semicolon, "\n", 16},
        {T::RBrace, "}", 17},
        {T::Semicolon, "\n", 17},
        {T::Ident, "arr", 18},
        {T::LBrack, "[", 18},
        {T::Ident, "i", 18},
        {T::RBrack, "]", 18},
        {T::Assign, "=", 18},
        {T::Float, "2.5", 18},
        {T::Quo, "/", 18},
        {T::Float, "1.0", 18},
        {T::Sub, "-", 18},
        {T::Float, "0.5", 18},
        {T::Semicolon, "\n", 18},
        {T::Ident, "s", 19},
        {T::Assign, "=", 19},
        {T::Ident, "s", 19},
        {T::Add, "+", 19},
        {T::Ident, "i", 19},
        {T::Semicolon, "\n", 19},
        {T::If, "if", 20},
        {T::Ident, "s", 20},
        {T::Geq, ">=", 20},
        {T::Int, "20", 20},
        {T::LBrace, "{", 20},
        {T::Break, "break", 21},
        {T::Semicolon, "\n", 21},
        {T::RBrace, "}", 22},
        {T::Else, "else", 22},
        {T::LBrace, "{", 22},
        {T::Ident, "s", 23},
        {T::Dec, "--", 23},
        {T::Semicolon, "\n", 23},
        {T::RBrace, "}", 24},
        {T::Semicolon, "\n", 24},
        {T::RBrace, "}", 25},
        {T::Semicolon, "\n", 25},
        {T::Ident, "c", 26},
        {T::Define, ":=", 26},
        {T::Char, "x", 26},
        {T::Semicolon, "\n", 26},
        {T::Ident, "ok", 27},
        {T::Define, ":=", 27},
        {T::True, "true", 27},
        {T::Semicolon, "\n", 27},
        {T::Ident, "p", 28},
        {T::Define, ":=", 28},
        {T::Nil, "nil", 28},
        {T::Semicolon, "\n", 28},
        {T::Ident, "print", 29},
        {T::LParen, "(", 29},
        {T::String, "done", 29},
        {T::Comma, ",", 29},
        {T::Ident, "fact", 29},
        {T::LParen, "(", 29},
        {T::Int, "5", 29},
        {T::RParen, ")", 29},
        {T::Comma, ",", 29},
        {T::Ident, "s", 29},
        {T::Comma, ",", 29},
        {T::Ident, "c", 29},
        {T::Comma, ",", 29},
        {T::Ident, "ok", 29},
        {T::Comma, ",", 29},
        {T::False, "false", 29},
        {T::Comma, ",", 29},
        {T::Ident, "p", 29},
        {T::RParen, ")", 29},
        {T::Semicolon, "\n", 29},
        {T::Ident, "p", 30},
        {T::Period, ".", 30},
        {T::Ident, "x", 30},
        {T::Assign, "=", 30},
        {T::Int, "1", 30},
        {T::Semicolon, "\n", 30},
        {T::RBrace, "}", 31},
        {T::Semicolon, "\n", 31},
        {T::Eof, "", 32},
    };

    return std::ranges::equal(
        Lexer(src).tokenize(), expected, [](const Token& a, const Token& b) {
            return a.type == b.type && a.text == b.text && a.line == b.line;
        });
}
