#pragma once

#include "common/location.hpp"

#include <string>

namespace bminor {

enum class TokenType {
  // Literals / names
  Identifier,
  Integer,
  String,
  Char,
  BoolLiteral,  // true / false

  // Keywords
  KwArray,
  KwBoolean,
  KwChar,
  KwElse,
  KwFor,
  KwFunction,
  KwIf,
  KwInteger,
  KwPrint,
  KwReturn,
  KwString,
  KwVoid,
  KwWhile,

  Plus,
  Minus,
  Star,
  Slash,
  Percent,
  Caret,
  PlusPlus,
  MinusMinus,
  Bang,
  AmpAmp,
  PipePipe,
  Less,
  LessEqual,
  Greater,
  GreaterEqual,
  EqualEqual,
  BangEqual,
  Assign,

  LBrace,
  RBrace,
  LParen,
  RParen,
  LBracket,
  RBracket,
  Semicolon,
  Comma,
  Colon,

  Comment,  // kept for highlight; parser skips
  Invalid,
  EndOfFile,
};

struct Token {
  TokenType type = TokenType::EndOfFile;
  std::string lexeme;
  Location location;

  bool is(TokenType t) const { return type == t; }
  bool is_keyword() const;
};

const char* to_string(TokenType type);

TokenType classify_identifier(const std::string& lexeme);

}  // namespace bminor
