#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

using namespace bminor;

namespace {

int g_failed = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << '\n';
    ++g_failed;
  }
}

std::unique_ptr<Program> parse_source(const std::string& src, Diagnostics& diags) {
  Lexer lexer("test.bminor", src, diags);
  auto tokens = lexer.tokenize();
  Parser parser(std::move(tokens), diags);
  return parser.parse_program();
}

void test_factorial_ast() {
  const char* src =
      "factorial: function integer (n: integer) = {\n"
      "  if (n <= 1) {\n"
      "    return 1;\n"
      "  } else {\n"
      "    return n * factorial(n - 1);\n"
      "  }\n"
      "}\n"
      "main: function integer () = {\n"
      "  return factorial(5);\n"
      "}\n";

  Diagnostics diags;
  auto program = parse_source(src, diags);
  check(!diags.has_errors(), "factorial: no errors");
  check(program->decls.size() == 2, "factorial: two decls");

  std::string dump = dump_ast(*program);
  check(dump.find("FuncDecl name=factorial") != std::string::npos, "dump has factorial");
  check(dump.find("BinaryExpr op=*") != std::string::npos, "dump has multiply");
  check(dump.find("CallExpr") != std::string::npos, "dump has call");
  check(dump.find("BinaryExpr op=-") != std::string::npos, "dump has minus");
  // return n * factorial(n - 1) shape
  check(dump.find("ReturnStmt") != std::string::npos, "dump has return");
  check(dump.find("Identifier n") != std::string::npos, "dump has n");
}

void test_array_and_for() {
  const char* src =
      "a: array [3] integer = {1, 2, 3};\n"
      "main: function integer () = {\n"
      "  i: integer;\n"
      "  for (i = 0; i < 3; i++) {\n"
      "    print a[i], \"\\n\";\n"
      "  }\n"
      "  return 0;\n"
      "}\n";

  Diagnostics diags;
  auto program = parse_source(src, diags);
  check(!diags.has_errors(), "array/for: no errors");
  std::string dump = dump_ast(*program);
  check(dump.find("ArrayDecl name=a") != std::string::npos, "array decl");
  check(dump.find("ForStmt") != std::string::npos, "for stmt");
  check(dump.find("IndexExpr") != std::string::npos, "index");
  check(dump.find("PrintStmt") != std::string::npos, "print");
}

void test_precedence() {
  const char* src =
      "main: function integer () = {\n"
      "  x: integer = 1 + 2 * 3;\n"
      "  y: integer = 2 ^ 3 ^ 2;\n"
      "  return x;\n"
      "}\n";

  Diagnostics diags;
  auto program = parse_source(src, diags);
  check(!diags.has_errors(), "prec: no errors");
  std::string dump = dump_ast(*program);
  // 1+(2*3) => outer +, inner *
  check(dump.find("BinaryExpr op=+") != std::string::npos, "has +");
  check(dump.find("BinaryExpr op=*") != std::string::npos, "has *");
  check(dump.find("BinaryExpr op=^") != std::string::npos, "has ^");
}

void test_dangling_else() {
  const char* src =
      "main: function integer () = {\n"
      "  if (true) if (false) return 1; else return 2;\n"
      "  return 0;\n"
      "}\n";

  Diagnostics diags;
  auto program = parse_source(src, diags);
  check(!diags.has_errors(), "else: no errors");
  // Structure: outer if has then=inner if, and inner if has else.
  check(program->decls.size() == 1, "else: one func");
  auto* fn = dynamic_cast<FuncDecl*>(program->decls[0].get());
  check(fn != nullptr, "else: func");
  auto* block = dynamic_cast<Block*>(fn->body.get());
  check(block != nullptr && !block->statements.empty(), "else: block");
  auto* outer = dynamic_cast<IfStmt*>(block->statements[0].get());
  check(outer != nullptr, "else: outer if");
  check(outer->else_branch == nullptr, "else: outer has no else");
  auto* inner = dynamic_cast<IfStmt*>(outer->then_branch.get());
  check(inner != nullptr && inner->else_branch != nullptr, "else: inner has else");
}

void test_syntax_errors_recover() {
  const char* src =
      "x: integer = ;\n"
      "f: function integer (a: integer = {\n"
      "  return 1;\n"
      "}\n"
      "main: function integer () = {\n"
      "  return 0;\n"
      "}\n";

  Diagnostics diags;
  auto program = parse_source(src, diags);
  check(diags.has_errors(), "recovery: has errors");
  check(program != nullptr, "recovery: still returns AST");
  check(program->decls.size() >= 1, "recovery: kept some decls");
}

void test_missing_paren_insertion() {
  const char* src =
      "main: function integer ( = {\n"
      "  return 0;\n"
      "}\n";

  Diagnostics diags;
  auto program = parse_source(src, diags);
  check(diags.has_errors(), "missing paren: error reported");
  check(program->decls.size() == 1, "missing paren: still parsed func");
}

}  // namespace

int main() {
  test_factorial_ast();
  test_array_and_for();
  test_precedence();
  test_dangling_else();
  test_syntax_errors_recover();
  test_missing_paren_insertion();

  if (g_failed != 0) {
    std::cerr << g_failed << " assertion(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "parser_tests: OK\n";
  return EXIT_SUCCESS;
}
