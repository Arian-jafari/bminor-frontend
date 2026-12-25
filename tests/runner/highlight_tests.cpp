#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "highlight/highlight.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

#include <cstdlib>
#include <iostream>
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

void test_round_trip() {
  const std::string src =
      "main: function integer () = {\n"
      "  // comment\n"
      "  x: integer = 1;\n"
      "  print \"hi\", x;\n"
      "  return x;\n"
      "}\n";

  Diagnostics diags;
  Lexer lexer("t.bminor", src, diags);
  auto tokens = lexer.tokenize();
  auto tokens_hl = tokens;
  Parser parser(std::move(tokens), diags);
  auto program = parser.parse_program();
  auto spans = classify_tokens(tokens_hl, program.get());

  std::string ansi = render_ansi(src, spans);
  std::string html = render_html(src, spans);

  check(strip_ansi(ansi) == src, "ansi round-trip");
  check(strip_html_to_text(html) == src, "html round-trip");
  check(!diags.has_errors(), "round-trip source is valid");
}

void test_function_vs_variable() {
  const std::string src =
      "foo: function integer (n: integer) = {\n"
      "  return foo(n);\n"
      "}\n";

  Diagnostics diags;
  Lexer lexer("t.bminor", src, diags);
  auto tokens = lexer.tokenize();
  auto tokens_hl = tokens;
  Parser parser(std::move(tokens), diags);
  auto program = parser.parse_program();
  auto spans = classify_tokens(tokens_hl, program.get());

  int fn_count = 0;
  int var_n = 0;
  for (const auto& s : spans) {
    if (s.text == "foo" && s.kind == HighlightKind::Function) {
      ++fn_count;
    }
    if (s.text == "n" && s.kind == HighlightKind::Variable) {
      ++var_n;
    }
  }
  // declaration name + callee
  check(fn_count >= 2, "foo marked as function at least twice");
  check(var_n >= 1, "n marked as variable");
}

void test_works_with_errors() {
  const std::string src = "x: integer = ;\n@\n";

  Diagnostics diags;
  Lexer lexer("t.bminor", src, diags);
  auto tokens = lexer.tokenize();
  auto tokens_hl = tokens;
  Parser parser(std::move(tokens), diags);
  auto program = parser.parse_program();
  auto spans = classify_tokens(tokens_hl, program.get());

  std::string ansi = render_ansi(src, spans);
  check(strip_ansi(ansi) == src, "error source ansi round-trip");
  check(diags.has_errors(), "expected errors present");

  bool saw_err = false;
  for (const auto& s : spans) {
    if (s.kind == HighlightKind::Error) {
      saw_err = true;
    }
  }
  check(saw_err, "INVALID highlighted as error");
}

}  // namespace

int main() {
  test_round_trip();
  test_function_vs_variable();
  test_works_with_errors();

  if (g_failed != 0) {
    std::cerr << g_failed << " assertion(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "highlight_tests: OK\n";
  return EXIT_SUCCESS;
}
