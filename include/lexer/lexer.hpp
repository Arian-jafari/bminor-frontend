#pragma once

#include "common/diagnostics.hpp"
#include "lexer/token.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace bminor {

// Simple DFA lexer (no regex).
class Lexer {
 public:
  Lexer(std::string file, std::string source, Diagnostics& diagnostics);

  std::vector<Token> tokenize();

 private:
  Token next_token();

  char peek(std::size_t ahead = 0) const;
  char advance();
  bool match(char expected);
  bool at_end() const;

  void skip_whitespace();
  Token make_token(TokenType type, std::size_t start_offset, int start_line, int start_column);
  Token scan_identifier_or_keyword(std::size_t start_offset, int start_line, int start_column);
  Token scan_number(std::size_t start_offset, int start_line, int start_column);
  Token scan_string(std::size_t start_offset, int start_line, int start_column);
  Token scan_char(std::size_t start_offset, int start_line, int start_column);
  Token scan_line_comment(std::size_t start_offset, int start_line, int start_column);
  Token scan_block_comment(std::size_t start_offset, int start_line, int start_column);
  Token scan_operator_or_invalid(std::size_t start_offset, int start_line, int start_column);
  bool consume_escape(std::string& out_message);

  std::string file_;
  std::string source_;
  Diagnostics& diagnostics_;
  std::size_t pos_ = 0;
  int line_ = 1;
  int column_ = 1;
};

}  // namespace bminor
