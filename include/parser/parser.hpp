#pragma once

#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "lexer/token.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace bminor {

class Parser {
 public:
  Parser(std::vector<Token> tokens, Diagnostics& diagnostics);

  // Parse a whole program. Always returns a Program node (may contain ErrorNodes).
  std::unique_ptr<Program> parse_program();

 private:
  // Token helpers
  const Token& peek(std::size_t ahead = 0) const;
  const Token& previous() const;
  bool check(TokenType type) const;
  bool check_ahead(TokenType type, std::size_t ahead) const;
  bool match(TokenType type);
  bool at_end() const;
  const Token& advance();
  bool expect(TokenType type, const std::string& what);
  void skip_comments();

  // Recovery
  void error_at(const Token& tok, const std::string& message);
  void synchronize();
  AstPtr error_node(const std::string& message, const Token& tok);

  // Declarations
  AstPtr parse_decl();
  AstPtr parse_function_tail(std::string name, const Location& loc);
  AstPtr parse_var_or_array_tail(std::string name, const Location& loc);
  AstPtr parse_param();
  AstPtr parse_type();
  AstPtr parse_param_type();

  // Statements
  AstPtr parse_stmt();
  AstPtr parse_statement_body();
  AstPtr parse_block();
  AstPtr parse_if();
  AstPtr parse_for();
  AstPtr parse_return();
  AstPtr parse_print();

  // Expressions (precedence)
  AstPtr parse_expr();
  AstPtr parse_assignment();
  AstPtr parse_logic_or();
  AstPtr parse_logic_and();
  AstPtr parse_comparison();
  AstPtr parse_term();
  AstPtr parse_factor();
  AstPtr parse_unary();
  AstPtr parse_power();
  AstPtr parse_postfix();
  AstPtr parse_primary();

  bool is_decl_start() const;  // LL(2): IDENT ':'

  std::vector<Token> tokens_;
  Diagnostics& diagnostics_;
  std::size_t current_ = 0;
};

}  // namespace bminor
