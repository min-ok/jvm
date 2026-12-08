#include "compiler/lexer.h"
#include "compiler/parser.h"

#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
}

int main() {
    const std::string source = R"SRC(
package main
import "fmt"
import (
    "math"
    "os"
)
struct Point { x int; y int }
func inspect(n: int64, m int64) int64 {
    var oldStyle: int32 = 1
    var goStyle int64 = 2
    return oldStyle + goStyle
}
func main() {
    p := Point{1, 2}
    q := &Point{3, 4}
    ok := true
    no := false
    f := 1.5
    g := 2e10
    p.x++
    p.x += 3
    p.x = p.x << 1
    if p.x == 1 { p.x = 2 }
    break
    continue
    for { break }
    if ok && no || true { print(p.x) }
}
)SRC";
    ast::Module module = Parser(Lexer(source).tokenize()).parse();
    require(module.imports.size() == 3, "imports were not parsed");
    require(module.structs.size() == 1, "struct was not parsed");
    require(module.structs[0].fields.size() == 2, "struct fields were not parsed");
    require(module.funcs.size() == 2, "functions were not parsed");
    require(module.funcs[0]->params.size() == 2, "both parameter syntaxes should parse");
    require(module.funcs[0]->params[0].name == "n" && module.funcs[0]->params[1].name == "m",
            "parameter names were not retained");
    const auto& inspectBody = module.funcs[0]->body->body;
    require(inspectBody.size() == 3, "typed variable declarations should parse");
    require(dynamic_cast<ast::VarDecl*>(inspectBody[0].get())->type != nullptr,
            "colon-style typed var declaration was not parsed");
    require(dynamic_cast<ast::VarDecl*>(inspectBody[1].get())->type != nullptr,
            "Go-style typed var declaration was not parsed");
    const auto& body = module.funcs[1]->body->body;
    require(body.size() == 14, "unexpected function statement count");

    auto* valueDef = dynamic_cast<ast::Define*>(body[0].get());
    require(valueDef != nullptr, "first statement should be :=");
    auto* composite = dynamic_cast<ast::CompositeLit*>(valueDef->value.get());
    require(composite && !composite->addressOf && composite->elements.size() == 2,
            "typed composite literal was not parsed");

    auto* pointerDef = dynamic_cast<ast::Define*>(body[1].get());
    auto* pointerLiteral = pointerDef ? dynamic_cast<ast::CompositeLit*>(pointerDef->value.get()) : nullptr;
    require(pointerLiteral && pointerLiteral->addressOf, "address composite literal was not parsed");
    require(dynamic_cast<ast::BoolLit*>(dynamic_cast<ast::Define*>(body[2].get())->value.get()),
            "true literal was not parsed");
    require(dynamic_cast<ast::BoolLit*>(dynamic_cast<ast::Define*>(body[3].get())->value.get()),
            "false literal was not parsed");
    require(dynamic_cast<ast::FloatLit*>(dynamic_cast<ast::Define*>(body[4].get())->value.get()),
            "decimal float was not parsed");
    require(dynamic_cast<ast::FloatLit*>(dynamic_cast<ast::Define*>(body[5].get())->value.get()),
            "exponent float was not parsed");
    require(dynamic_cast<ast::Assign*>(body[6].get()), "postfix ++ should expand to Assign");
    auto* compound = dynamic_cast<ast::Assign*>(body[7].get());
    const bool compoundExpanded = compound != nullptr &&
                                  dynamic_cast<ast::Binary*>(compound->value.get()) != nullptr;
    require(compoundExpanded, "compound assignment did not expand to Assign-Binary");
    auto* bitAssign = dynamic_cast<ast::Assign*>(body[8].get());
    auto* bitExpr = bitAssign ? dynamic_cast<ast::Binary*>(bitAssign->value.get()) : nullptr;
    require(bitExpr && bitExpr->op == TokenType::Shl, "shift expression missing");
    auto* fieldTarget = bitAssign ? dynamic_cast<ast::Selector*>(bitAssign->target.get()) : nullptr;
    require(fieldTarget && fieldTarget->field == "x" &&
                dynamic_cast<ast::Ident*>(fieldTarget->object.get()),
            "assignment target p.x should be a Selector");
    auto* condition = dynamic_cast<ast::If*>(body[9].get());
    require(condition != nullptr, "selector condition if was not parsed");
    auto* equality = dynamic_cast<ast::Binary*>(condition->cond.get());
    require(equality && equality->op == TokenType::Eql, "if condition comparison was not parsed");
    auto* conditionSelector = dynamic_cast<ast::Selector*>(equality->left.get());
    require(conditionSelector && conditionSelector->field == "x" &&
                dynamic_cast<ast::Ident*>(conditionSelector->object.get()),
            "selector p.x should parse in an if condition");
    auto* conditionAssign = dynamic_cast<ast::Assign*>(condition->then->body[0].get());
    require(conditionAssign && dynamic_cast<ast::Selector*>(conditionAssign->target.get()),
            "field assignment p.x = value was not parsed");
    require(dynamic_cast<ast::Break*>(body[10].get()), "break was not parsed");
    require(dynamic_cast<ast::Continue*>(body[11].get()), "continue was not parsed");
    auto* forever = dynamic_cast<ast::For*>(body[12].get());
    require(forever && forever->cond == nullptr, "for {} should have null condition");
    require(dynamic_cast<ast::If*>(body[13].get()), "if statement was not parsed");

    const auto requireRejectedCompositeCondition = [](const std::string& code) {
        try {
            (void)Parser(Lexer(code).tokenize()).parse();
        } catch (const ParseError&) {
            return;
        }
        throw std::runtime_error("composite literal without parentheses was accepted in a condition");
    };
    requireRejectedCompositeCondition("func main() { if Point{1} == p {} }");
    requireRejectedCompositeCondition("func main() { for Point{1} == p {} }");
    // Вне условий селекторы допустимы; они уже проверены выше.
    ast::Module selectorLoop = Parser(Lexer("func main() { for p.x == 1 {} }").tokenize()).parse();
    auto* selectorFor = dynamic_cast<ast::For*>(selectorLoop.funcs[0]->body->body[0].get());
    auto* selectorComparison = selectorFor ? dynamic_cast<ast::Binary*>(selectorFor->cond.get()) : nullptr;
    require(selectorComparison && dynamic_cast<ast::Selector*>(selectorComparison->left.get()),
            "selector p.x should parse in a for condition");
}
