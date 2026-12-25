#include "lexer/token.hpp"
#include "lexer/keyword_table.hpp"

namespace bminor {

bool Token::is_keyword() const {
  switch (type) {
    case TokenType::KwArray:
    case TokenType::KwBoolean:
    case TokenType::KwChar:
    case TokenType::KwElse:
    case TokenType::KwFor:
    case TokenType::KwFunction:
    case TokenType::KwIf:
    case TokenType::KwInteger:
    case TokenType::KwPrint:
    case TokenType::KwReturn:
    case TokenType::KwString:
    case TokenType::KwVoid:
    case TokenType::KwWhile:
      return true;
    default:
      return false;
  }
}

TokenType classify_identifier(const std::string& lexeme) {
  return lookup_keyword(lexeme);
}

const char* to_string(TokenType type) {
  switch (type) {
    case TokenType::Identifier:
      return "IDENT";
    case TokenType::Integer:
      return "INT";
    case TokenType::String:
      return "STRING";
    case TokenType::Char:
      return "CHAR";
    case TokenType::BoolLiteral:
      return "BOOL";
    case TokenType::KwArray:
      return "KW_array";
    case TokenType::KwBoolean:
      return "KW_boolean";
    case TokenType::KwChar:
      return "KW_char";
    case TokenType::KwElse:
      return "KW_else";
    case TokenType::KwFor:
      return "KW_for";
    case TokenType::KwFunction:
      return "KW_function";
    case TokenType::KwIf:
      return "KW_if";
    case TokenType::KwInteger:
      return "KW_integer";
    case TokenType::KwPrint:
      return "KW_print";
    case TokenType::KwReturn:
      return "KW_return";
    case TokenType::KwString:
      return "KW_string";
    case TokenType::KwVoid:
      return "KW_void";
    case TokenType::KwWhile:
      return "KW_while";
    case TokenType::Plus:
      return "OP_+";
    case TokenType::Minus:
      return "OP_-";
    case TokenType::Star:
      return "OP_*";
    case TokenType::Slash:
      return "OP_/";
    case TokenType::Percent:
      return "OP_%";
    case TokenType::Caret:
      return "OP_^";
    case TokenType::PlusPlus:
      return "OP_++";
    case TokenType::MinusMinus:
      return "OP_--";
    case TokenType::Bang:
      return "OP_!";
    case TokenType::AmpAmp:
      return "OP_&&";
    case TokenType::PipePipe:
      return "OP_||";
    case TokenType::Less:
      return "OP_<";
    case TokenType::LessEqual:
      return "OP_<=";
    case TokenType::Greater:
      return "OP_>";
    case TokenType::GreaterEqual:
      return "OP_>=";
    case TokenType::EqualEqual:
      return "OP_==";
    case TokenType::BangEqual:
      return "OP_!=";
    case TokenType::Assign:
      return "ASSIGN";
    case TokenType::LBrace:
      return "LBRACE";
    case TokenType::RBrace:
      return "RBRACE";
    case TokenType::LParen:
      return "LPAREN";
    case TokenType::RParen:
      return "RPAREN";
    case TokenType::LBracket:
      return "LBRACKET";
    case TokenType::RBracket:
      return "RBRACKET";
    case TokenType::Semicolon:
      return "SEMI";
    case TokenType::Comma:
      return "COMMA";
    case TokenType::Colon:
      return "COLON";
    case TokenType::Comment:
      return "COMMENT";
    case TokenType::Invalid:
      return "INVALID";
    case TokenType::EndOfFile:
      return "EOF";
  }
  return "UNKNOWN";
}

}  // namespace bminor
