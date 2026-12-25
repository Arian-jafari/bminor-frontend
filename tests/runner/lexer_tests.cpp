#include "common/diagnostics.hpp"
#include "lexer/lexer.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using bminor::Diagnostics;
using bminor::Lexer;
using bminor::Token;
using bminor::TokenType;

namespace {

int g_failed = 0;

void check(bool cond, const std::string& msg) {
  if (!cond) {
    std::cerr << "FAIL: " << msg << '\n';
    ++g_failed;
  }
}

std::vector<Token> lex(const std::string& src, Diagnostics& diags) {
  Lexer lexer("test.bminor", src, diags);
  return lexer.tokenize();
}

void expect_types(const std::string& name, const std::string& src,
                  const std::vector<TokenType>& expected) {
  Diagnostics diags;
  auto tokens = lex(src, diags);
  check(tokens.size() == expected.size() + 1, name + ": token count");
  for (std::size_t i = 0; i < expected.size() && i < tokens.size(); ++i) {
    if (tokens[i].type != expected[i]) {
      std::ostringstream oss;
      oss << name << ": token[" << i << "] got " << bminor::to_string(tokens[i].type)
          << " expected " << bminor::to_string(expected[i]);
      check(false, oss.str());
    }
  }
  if (!tokens.empty()) {
    check(tokens.back().type == TokenType::EndOfFile, name + ": ends with EOF");
  }
}

void test_maximal_munch() {
  expect_types("max_le", "a<=b", {TokenType::Identifier, TokenType::LessEqual, TokenType::Identifier});
  expect_types("max_eq", "a==b", {TokenType::Identifier, TokenType::EqualEqual, TokenType::Identifier});
  expect_types("max_pp", "x++", {TokenType::Identifier, TokenType::PlusPlus});
  expect_types("max_mm", "x--", {TokenType::Identifier, TokenType::MinusMinus});
  expect_types("max_ne", "a!=b", {TokenType::Identifier, TokenType::BangEqual, TokenType::Identifier});
  expect_types("max_and", "a&&b", {TokenType::Identifier, TokenType::AmpAmp, TokenType::Identifier});
  expect_types("max_or", "a||b", {TokenType::Identifier, TokenType::PipePipe, TokenType::Identifier});
}

void test_keyword_priority() {
  expect_types("kw_return", "return", {TokenType::KwReturn});
  expect_types("id_returnx", "returnx", {TokenType::Identifier});
  expect_types("kw_if", "if", {TokenType::KwIf});
  expect_types("bool_true", "true", {TokenType::BoolLiteral});
  expect_types("bool_false", "false", {TokenType::BoolLiteral});
  expect_types("kw_while_reserved", "while", {TokenType::KwWhile});
}

void test_locations() {
  Diagnostics diags;
  auto tokens = lex("a\n  bc", diags);
  check(tokens.size() == 3, "loc: count");  // a, bc, EOF
  check(tokens[0].location.line == 1 && tokens[0].location.column == 1, "loc: a");
  check(tokens[1].location.line == 2 && tokens[1].location.column == 3, "loc: bc");
  check(tokens[0].lexeme == "a" && tokens[1].lexeme == "bc", "loc: lexemes");
}

void test_comments_and_whitespace() {
  expect_types("line_comment", "x// hi\ny",
               {TokenType::Identifier, TokenType::Comment, TokenType::Identifier});
  expect_types("block_comment", "a/*c*/b",
               {TokenType::Identifier, TokenType::Comment, TokenType::Identifier});
  Diagnostics diags;
  auto tokens = lex("  \t\n", diags);
  check(tokens.size() == 1 && tokens[0].type == TokenType::EndOfFile, "ws_only");
}

void test_literals() {
  expect_types("int", "42", {TokenType::Integer});
  expect_types("neg_split", "n-1",
               {TokenType::Identifier, TokenType::Minus, TokenType::Integer});
  expect_types("string", "\"hi\\n\"", {TokenType::String});
  expect_types("char", "'a'", {TokenType::Char});
  expect_types("char_esc", "'\\n'", {TokenType::Char});
}

void test_errors_continue() {
  Diagnostics diags;
  auto tokens = lex("@ \"unterminated", diags);
  check(diags.error_count() >= 2, "err: multiple diagnostics");
  check(!tokens.empty() && tokens.back().type == TokenType::EndOfFile, "err: reaches EOF");
  bool saw_invalid = false;
  for (const auto& t : tokens) {
    if (t.type == TokenType::Invalid) {
      saw_invalid = true;
    }
  }
  check(saw_invalid, "err: INVALID present");

  Diagnostics diags2;
  lex("/* open", diags2);
  check(diags2.has_errors(), "err: unterminated block comment");

  Diagnostics diags3;
  lex("''", diags3);
  check(diags3.has_errors(), "err: empty char");

  Diagnostics diags4;
  lex("'ab'", diags4);
  check(diags4.has_errors(), "err: multi char");
}

void test_empty_and_comment_only() {
  Diagnostics d1;
  auto t1 = lex("", d1);
  check(t1.size() == 1 && t1[0].type == TokenType::EndOfFile, "empty file");
  Diagnostics d2;
  auto t2 = lex("/* only */", d2);
  check(t2.size() == 2 && t2[0].type == TokenType::Comment, "comment only");
}

}  // namespace

int main() {
  test_maximal_munch();
  test_keyword_priority();
  test_locations();
  test_comments_and_whitespace();
  test_literals();
  test_errors_continue();
  test_empty_and_comment_only();

  if (g_failed != 0) {
    std::cerr << g_failed << " assertion(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "lexer_tests: OK\n";
  return EXIT_SUCCESS;
}
