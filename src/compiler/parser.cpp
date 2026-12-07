#include "parser.h"

#include <charconv>
#include <limits>

Parser::Parser(std::vector<Token> tokens)
    : tokens(std::move(tokens)) {
    if (this->tokens.empty()) {
        throw std::invalid_argument("tokens are empty");
    }
    if (this->tokens.back().type != TokenType::Eof) {
        throw std::invalid_argument("token stream must end with Eof");
    }
    for (size_t i = 0; i + 1 < this->tokens.size(); ++i) {
        if (this->tokens[i].type == TokenType::Eof) {
            throw std::invalid_argument("Eof may only appear as the final token");
        }
    }
}

const Token& Parser::peek() const {
    return tokens[pos];
}

const Token& Parser::advance() {
    if (tokens[pos].type != TokenType::Eof) {
        return tokens[pos++];
    }
    return tokens[pos];
}

bool Parser::match(TokenType t) {
    if (!check(t)) {
        return false;
    }
    advance();
    return true;
}

const Token& Parser::expect(TokenType t, const std::string& what) {
    if (check(t)) {
        return advance();
    }
    throw ParseError("expected " + what, peek().line);
}

ast::Module Parser::parse() {
    ast::Module module;
    while (match(TokenType::Semicolon)) {
    }
    while (!check(TokenType::Eof)) {
        module.funcs.push_back(parseFunc());
        while (match(TokenType::Semicolon)) {
        }
    }
    return module;
}

std::unique_ptr<ast::Func> Parser::parseFunc() {
    const Token& funcToken = expect(TokenType::Func, "'func'");
    const Token& name = expect(TokenType::Ident, "function name");
    auto func = std::make_unique<ast::Func>();
    func->name = name.text;
    func->line = funcToken.line;

    expect(TokenType::LParen, "'('");
    if (!check(TokenType::RParen)) {
        do {
            func->params.push_back(parseParam());
        } while (match(TokenType::Comma));
    }
    expect(TokenType::RParen, "')'");
    if (check(TokenType::Ident)) {
        func->result = parseType();
    }
    func->body = parseBlock();
    return func;
}

ast::Param Parser::parseParam() {
    const Token& name = expect(TokenType::Ident, "parameter name");
    ast::Param param;
    param.name = name.text;
    param.line = name.line;
    expect(TokenType::Colon, "':' after parameter name");
    param.type = parseType();
    return param;
}

ast::TypePtr Parser::parseType() {
    const Token& name = expect(TokenType::Ident, "type name");
    auto type = std::make_unique<ast::NamedType>();
    type->name = name.text;
    type->line = name.line;
    return type;
}

std::unique_ptr<ast::Block> Parser::parseBlock() {
    const Token& open = expect(TokenType::LBrace, "'{'");
    auto block = std::make_unique<ast::Block>();
    block->line = open.line;
    while (match(TokenType::Semicolon)) {
    }
    while (!check(TokenType::RBrace) && !check(TokenType::Eof)) {
        block->body.push_back(parseStatement());
        if (!check(TokenType::RBrace) && !check(TokenType::Eof) &&
            !match(TokenType::Semicolon)) {
            throw ParseError("expected ';' or line break between statements", peek().line);
        }
        while (match(TokenType::Semicolon)) {
        }
    }
    expect(TokenType::RBrace, "'}'");
    return block;
}

ast::StmtPtr Parser::parseStatement() {
    if (check(TokenType::Var)) {
        return parseVarDecl();
    }
    if (check(TokenType::Return)) {
        return parseReturn();
    }
    if (check(TokenType::If)) {
        return parseIf();
    }
    if (check(TokenType::For)) {
        return parseFor();
    }
    if (check(TokenType::LBrace)) {
        return parseBlock();
    }
    return parseSimple();
}

ast::StmtPtr Parser::parseIf() {
    const Token& keyword = expect(TokenType::If, "'if'");
    auto stmt = std::make_unique<ast::If>();
    stmt->line = keyword.line;
    stmt->cond = parseExpr();
    stmt->then = parseBlock();
    if (match(TokenType::Else)) {
        if (check(TokenType::If)) {
            stmt->elseBranch = parseIf();
        } else {
            stmt->elseBranch = parseBlock();
        }
    }
    return stmt;
}

ast::StmtPtr Parser::parseFor() {
    const Token& keyword = expect(TokenType::For, "'for'");
    auto stmt = std::make_unique<ast::For>();
    stmt->line = keyword.line;

    if (check(TokenType::LBrace)) {
        throw ParseError("expected loop condition or for clauses", peek().line);
    }

    // В форме for init; condition; step { ... } первая точка с запятой
    // однозначно отличает её от цикла только с условием.
    if (check(TokenType::Var) || check(TokenType::Ident)) {
        const size_t start = pos;
        ast::StmtPtr first;
        if (check(TokenType::Var)) {
            first = parseVarDecl();
        } else {
            first = parseSimple();
        }

        if (match(TokenType::Semicolon)) {
            stmt->init = std::move(first);
            stmt->cond = parseExpr();
            expect(TokenType::Semicolon, "';' after for condition");
            stmt->step = parseSimple();
            stmt->body = parseBlock();
            return stmt;
        }

        // Если разделителя нет, первое выражение было условием цикла.
        // Восстановление позиции позволяет разобрать его стандартным разбором Expr.
        pos = start;
    }

    stmt->cond = parseExpr();
    stmt->body = parseBlock();
    return stmt;
}

ast::StmtPtr Parser::parseVarDecl() {
    const Token& keyword = expect(TokenType::Var, "'var'");
    const Token& name = expect(TokenType::Ident, "variable name");
    auto decl = std::make_unique<ast::VarDecl>();
    decl->line = keyword.line;
    decl->name = name.text;
    if (match(TokenType::Colon)) {
        decl->type = parseType();
    }
    if (match(TokenType::Assign)) {
        decl->value = parseExpr();
    }
    if (!decl->type && !decl->value) {
        throw ParseError("variable declaration needs a type or an initializer", name.line);
    }
    return decl;
}

ast::StmtPtr Parser::parseReturn() {
    const Token& keyword = expect(TokenType::Return, "'return'");
    auto stmt = std::make_unique<ast::Return>();
    stmt->line = keyword.line;
    if (!check(TokenType::Semicolon) && !check(TokenType::RBrace) && !check(TokenType::Eof)) {
        stmt->value = parseExpr();
    }
    return stmt;
}

ast::StmtPtr Parser::parseSimple() {
    auto lhs = parseExpr();
    if (match(TokenType::Define)) {
        auto* ident = dynamic_cast<ast::Ident*>(lhs.get());
        if (!ident) {
            throw ParseError("left side of ':=' must be an identifier", lhs->line);
        }
        auto stmt = std::make_unique<ast::Define>();
        stmt->line = lhs->line;
        stmt->name = ident->name;
        stmt->value = parseExpr();
        return stmt;
    }
    if (match(TokenType::Assign)) {
        if (dynamic_cast<ast::Ident*>(lhs.get()) == nullptr) {
            throw ParseError("left side of '=' must be an identifier", lhs->line);
        }
        auto stmt = std::make_unique<ast::Assign>();
        stmt->line = lhs->line;
        stmt->target = std::move(lhs);
        stmt->value = parseExpr();
        return stmt;
    }
    auto stmt = std::make_unique<ast::ExprStmt>();
    stmt->line = lhs->line;
    stmt->expr = std::move(lhs);
    return stmt;
}

ast::ExprPtr Parser::parseExpr() {
    return parseOr();
}

ast::ExprPtr Parser::parseOr() {
    auto expr = parseAnd();
    while (match(TokenType::LOr)) {
        auto binary = std::make_unique<ast::Binary>();
        binary->op = TokenType::LOr;
        binary->line = expr->line;
        binary->left = std::move(expr);
        binary->right = parseAnd();
        expr = std::move(binary);
    }
    return expr;
}

ast::ExprPtr Parser::parseAnd() {
    auto expr = parseCmp();
    while (match(TokenType::LAnd)) {
        auto binary = std::make_unique<ast::Binary>();
        binary->op = TokenType::LAnd;
        binary->line = expr->line;
        binary->left = std::move(expr);
        binary->right = parseCmp();
        expr = std::move(binary);
    }
    return expr;
}

ast::ExprPtr Parser::parseCmp() {
    auto expr = parseAdd();
    while (check(TokenType::Eql) || check(TokenType::Neq) || check(TokenType::Lss) ||
           check(TokenType::Gtr) || check(TokenType::Leq) || check(TokenType::Geq)) {
        const TokenType op = advance().type;
        auto binary = std::make_unique<ast::Binary>();
        binary->op = op;
        binary->line = expr->line;
        binary->left = std::move(expr);
        binary->right = parseAdd();
        expr = std::move(binary);
    }
    return expr;
}

ast::ExprPtr Parser::parseAdd() {
    auto expr = parseMul();
    while (check(TokenType::Add) || check(TokenType::Sub)) {
        const TokenType op = advance().type;
        auto binary = std::make_unique<ast::Binary>();
        binary->op = op;
        binary->line = expr->line;
        binary->left = std::move(expr);
        binary->right = parseMul();
        expr = std::move(binary);
    }
    return expr;
}

ast::ExprPtr Parser::parseMul() {
    auto expr = parseUnary();
    while (check(TokenType::Mul) || check(TokenType::Quo) || check(TokenType::Rem)) {
        const TokenType op = advance().type;
        auto binary = std::make_unique<ast::Binary>();
        binary->op = op;
        binary->line = expr->line;
        binary->left = std::move(expr);
        binary->right = parseUnary();
        expr = std::move(binary);
    }
    return expr;
}

ast::ExprPtr Parser::parseUnary() {
    if (check(TokenType::Sub) || check(TokenType::Not)) {
        const Token& op = advance();
        auto unary = std::make_unique<ast::Unary>();
        unary->op = op.type;
        unary->line = op.line;
        unary->operand = parseUnary();
        return unary;
    }
    return parsePostfix();
}

ast::ExprPtr Parser::parsePostfix() {
    auto expr = parsePrimary();
    while (match(TokenType::LParen)) {
        auto call = std::make_unique<ast::Call>();
        call->line = expr->line;
        call->callee = std::move(expr);
        if (!check(TokenType::RParen)) {
            do {
                call->args.push_back(parseExpr());
            } while (match(TokenType::Comma));
        }
        expect(TokenType::RParen, "')' after call arguments");
        expr = std::move(call);
    }
    return expr;
}

ast::ExprPtr Parser::parsePrimary() {
    const Token& current = peek();
    switch (current.type) {
        case TokenType::Float:
        case TokenType::Char:
        case TokenType::String:
        case TokenType::True:
        case TokenType::False:
        case TokenType::Nil:
        case TokenType::LBrack:
        case TokenType::RBrack:
        case TokenType::Period:
        case TokenType::Inc:
        case TokenType::Dec:
        case TokenType::Break:
        case TokenType::Continue:
        case TokenType::Const:
            throw ParseError("not supported yet: '" + current.text + "'", current.line);
        case TokenType::Illegal:
            throw ParseError("illegal token: '" + current.text + "'", current.line);
        default:
            break;
    }

    if (check(TokenType::Int)) {
        const Token& token = advance();
        int64_t value = 0;
        const auto [end, error] = std::from_chars(token.text.data(),
                                                  token.text.data() + token.text.size(), value);
        if (error != std::errc{} || end != token.text.data() + token.text.size()) {
            throw ParseError("invalid integer literal", token.line);
        }
        auto literal = std::make_unique<ast::IntLit>();
        literal->line = token.line;
        literal->value = value;
        return literal;
    }
    if (check(TokenType::Ident)) {
        const Token& token = advance();
        auto ident = std::make_unique<ast::Ident>();
        ident->line = token.line;
        ident->name = token.text;
        return ident;
    }
    if (match(TokenType::LParen)) {
        auto expr = parseExpr();
        expect(TokenType::RParen, "')' after expression");
        return expr;
    }
    throw ParseError("expected expression", peek().line);
}
