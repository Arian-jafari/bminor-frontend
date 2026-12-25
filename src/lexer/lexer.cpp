#include "lexer/lexer.hpp"

#include <cctype>
#include <utility>

namespace bminor {
namespace {

bool is_ident_start(char c) {
  return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}

bool is_ident_continue(char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool is_digit(char c) {
  return c >= '0' && c <= '9';
}

bool is_space(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

}  // namespace

Lexer::Lexer(std::string file, std::string source, Diagnostics& diagnostics)
    : file_(std::move(file)), source_(std::move(source)), diagnostics_(diagnostics) {}

std::vector<Token> Lexer::tokenize() {
  std::vector<Token> tokens;
  for (;;) {
    Token tok = next_token();
    tokens.push_back(tok);
    if (tok.type == TokenType::EndOfFile) {
      break;
    }
  }
  return tokens;
}

bool Lexer::at_end() const { return pos_ >= source_.size(); }

char Lexer::peek(std::size_t ahead) const {
  const std::size_t i = pos_ + ahead;
  if (i >= source_.size()) {
    return '\0';
  }
  return source_[i];
}

char Lexer::advance() {
  if (at_end()) {
    return '\0';
  }
  const char c = source_[pos_++];
  if (c == '\n') {
    ++line_;
    column_ = 1;
  } else {
    ++column_;
  }
  return c;
}

bool Lexer::match(char expected) {
  if (at_end() || source_[pos_] != expected) {
    return false;
  }
  advance();
  return true;
}

void Lexer::skip_whitespace() {
  while (!at_end() && is_space(peek())) {
    advance();
  }
}

Token Lexer::make_token(TokenType type, std::size_t start_offset, int start_line, int start_column) {
  Token tok;
  tok.type = type;
  tok.lexeme = source_.substr(start_offset, pos_ - start_offset);
  tok.location.file = file_;
  tok.location.line = start_line;
  tok.location.column = start_column;
  tok.location.offset = start_offset;
  tok.location.length = pos_ - start_offset;
  return tok;
}

Token Lexer::next_token() {
  skip_whitespace();
  if (at_end()) {
    Token eof;
    eof.type = TokenType::EndOfFile;
    eof.location.file = file_;
    eof.location.line = line_;
    eof.location.column = column_;
    eof.location.offset = pos_;
    eof.location.length = 0;
    return eof;
  }

  const std::size_t start_offset = pos_;
  const int start_line = line_;
  const int start_column = column_;
  const char c = peek();

  if (is_ident_start(c)) {
    return scan_identifier_or_keyword(start_offset, start_line, start_column);
  }
  if (is_digit(c)) {
    return scan_number(start_offset, start_line, start_column);
  }
  if (c == '"') {
    return scan_string(start_offset, start_line, start_column);
  }
  if (c == '\'') {
    return scan_char(start_offset, start_line, start_column);
  }

  // Comments before single '/' (maximal munch / priority).
  if (c == '/' && peek(1) == '/') {
    return scan_line_comment(start_offset, start_line, start_column);
  }
  if (c == '/' && peek(1) == '*') {
    return scan_block_comment(start_offset, start_line, start_column);
  }

  return scan_operator_or_invalid(start_offset, start_line, start_column);
}

Token Lexer::scan_identifier_or_keyword(std::size_t start_offset, int start_line, int start_column) {
  advance();  // first char
  while (!at_end() && is_ident_continue(peek())) {
    advance();
  }
  Token tok = make_token(TokenType::Identifier, start_offset, start_line, start_column);
  tok.type = classify_identifier(tok.lexeme);

  // Spec: identifiers may be at most 256 characters.
  if (tok.lexeme.size() > 256) {
    diagnostics_.error(tok.location, "identifier longer than 256 characters");
    tok.type = TokenType::Invalid;
  }
  return tok;
}

Token Lexer::scan_number(std::size_t start_offset, int start_line, int start_column) {
  while (!at_end() && is_digit(peek())) {
    advance();
  }
  return make_token(TokenType::Integer, start_offset, start_line, start_column);
}

bool Lexer::consume_escape(std::string& out_message) {
  // Caller has already consumed the backslash.
  if (at_end()) {
    out_message = "unterminated escape sequence";
    return false;
  }
  const char esc = advance();
  // Rubric escapes + PDF rule: \n, \0 special; \t (tab); \\ \" ; any other \X → X.
  switch (esc) {
    case 'n':
    case '0':
    case 't':
    case '\\':
    case '"':
    case '\'':
      return true;
    default:
      // PDF: backslash + any other character denotes that character.
      if (static_cast<unsigned char>(esc) >= 32 && esc != 127) {
        return true;
      }
      out_message = "invalid escape sequence";
      return false;
  }
}

Token Lexer::scan_string(std::size_t start_offset, int start_line, int start_column) {
  advance();  // opening "
  bool ok = true;
  std::string err;
  while (!at_end() && peek() != '"' && peek() != '\n') {
    if (peek() == '\\') {
      advance();
      if (!consume_escape(err)) {
        ok = false;
      }
    } else {
      advance();
    }
  }

  if (at_end() || peek() == '\n') {
    diagnostics_.error(Location{file_, start_line, start_column, start_offset, pos_ - start_offset},
                       "unterminated string literal");
    return make_token(TokenType::Invalid, start_offset, start_line, start_column);
  }

  advance();  // closing "
  Token tok = make_token(TokenType::String, start_offset, start_line, start_column);
  if (!ok) {
    diagnostics_.error(tok.location, err.empty() ? "invalid escape sequence" : err);
    tok.type = TokenType::Invalid;
  } else if (tok.lexeme.size() > 256 + 2) {  // +2 for quotes; content ≤ 256
    diagnostics_.error(tok.location, "string literal longer than 256 characters");
    tok.type = TokenType::Invalid;
  }
  return tok;
}

Token Lexer::scan_char(std::size_t start_offset, int start_line, int start_column) {
  advance();  // opening '
  bool ok = true;
  std::string err;
  int content_units = 0;

  if (at_end() || peek() == '\n') {
    diagnostics_.error(Location{file_, start_line, start_column, start_offset, pos_ - start_offset},
                       "unterminated character literal");
    return make_token(TokenType::Invalid, start_offset, start_line, start_column);
  }

  if (peek() == '\'') {
    advance();  // empty ''
    diagnostics_.error(Location{file_, start_line, start_column, start_offset, pos_ - start_offset},
                       "empty character literal");
    // Prefer closing quote if present already consumed; if '' then done.
    return make_token(TokenType::Invalid, start_offset, start_line, start_column);
  }

  if (peek() == '\\') {
    advance();
    if (!consume_escape(err)) {
      ok = false;
    }
    content_units = 1;
  } else {
    advance();
    content_units = 1;
  }

  // Extra characters before closing quote → multi-char error; still recover.
  while (!at_end() && peek() != '\'' && peek() != '\n') {
    if (peek() == '\\') {
      advance();
      std::string ignored;
      consume_escape(ignored);
    } else {
      advance();
    }
    ++content_units;
  }

  if (at_end() || peek() == '\n') {
    diagnostics_.error(Location{file_, start_line, start_column, start_offset, pos_ - start_offset},
                       "unterminated character literal");
    return make_token(TokenType::Invalid, start_offset, start_line, start_column);
  }

  advance();  // closing '
  Token tok = make_token(TokenType::Char, start_offset, start_line, start_column);
  if (!ok) {
    diagnostics_.error(tok.location, err.empty() ? "invalid escape sequence" : err);
    tok.type = TokenType::Invalid;
  } else if (content_units != 1) {
    diagnostics_.error(tok.location, "character literal must contain exactly one character");
    tok.type = TokenType::Invalid;
  }
  return tok;
}

Token Lexer::scan_line_comment(std::size_t start_offset, int start_line, int start_column) {
  advance();  // /
  advance();  // /
  while (!at_end() && peek() != '\n') {
    advance();
  }
  return make_token(TokenType::Comment, start_offset, start_line, start_column);
}

Token Lexer::scan_block_comment(std::size_t start_offset, int start_line, int start_column) {
  advance();  // /
  advance();  // *
  while (!at_end()) {
    if (peek() == '*' && peek(1) == '/') {
      advance();
      advance();
      return make_token(TokenType::Comment, start_offset, start_line, start_column);
    }
    advance();
  }
  diagnostics_.error(Location{file_, start_line, start_column, start_offset, pos_ - start_offset},
                     "unterminated block comment");
  return make_token(TokenType::Invalid, start_offset, start_line, start_column);
}

Token Lexer::scan_operator_or_invalid(std::size_t start_offset, int start_line, int start_column) {
  const char c = advance();

  auto finish = [&](TokenType type) {
    return make_token(type, start_offset, start_line, start_column);
  };

  switch (c) {
    case '+':
      return match('+') ? finish(TokenType::PlusPlus) : finish(TokenType::Plus);
    case '-':
      return match('-') ? finish(TokenType::MinusMinus) : finish(TokenType::Minus);
    case '*':
      return finish(TokenType::Star);
    case '/':
      return finish(TokenType::Slash);
    case '%':
      return finish(TokenType::Percent);
    case '^':
      return finish(TokenType::Caret);
    case '!':
      return match('=') ? finish(TokenType::BangEqual) : finish(TokenType::Bang);
    case '&':
      if (match('&')) {
        return finish(TokenType::AmpAmp);
      }
      break;
    case '|':
      if (match('|')) {
        return finish(TokenType::PipePipe);
      }
      break;
    case '<':
      return match('=') ? finish(TokenType::LessEqual) : finish(TokenType::Less);
    case '>':
      return match('=') ? finish(TokenType::GreaterEqual) : finish(TokenType::Greater);
    case '=':
      return match('=') ? finish(TokenType::EqualEqual) : finish(TokenType::Assign);
    case '{':
      return finish(TokenType::LBrace);
    case '}':
      return finish(TokenType::RBrace);
    case '(':
      return finish(TokenType::LParen);
    case ')':
      return finish(TokenType::RParen);
    case '[':
      return finish(TokenType::LBracket);
    case ']':
      return finish(TokenType::RBracket);
    case ';':
      return finish(TokenType::Semicolon);
    case ',':
      return finish(TokenType::Comma);
    case ':':
      return finish(TokenType::Colon);
    default:
      break;
  }

  Token tok = make_token(TokenType::Invalid, start_offset, start_line, start_column);
  diagnostics_.error(tok.location, std::string("unexpected character '") + c + "'");
  return tok;
}

}  // namespace bminor
