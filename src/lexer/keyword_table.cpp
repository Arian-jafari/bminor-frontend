#include "lexer/keyword_table.hpp"

namespace bminor {
namespace {

struct KeywordEntry {
  const char* text;
  TokenType type;
};

// sorted for binary search
const KeywordEntry kKeywords[] = {
    {"array", TokenType::KwArray},
    {"boolean", TokenType::KwBoolean},
    {"char", TokenType::KwChar},
    {"else", TokenType::KwElse},
    {"false", TokenType::BoolLiteral},
    {"for", TokenType::KwFor},
    {"function", TokenType::KwFunction},
    {"if", TokenType::KwIf},
    {"integer", TokenType::KwInteger},
    {"print", TokenType::KwPrint},
    {"return", TokenType::KwReturn},
    {"string", TokenType::KwString},
    {"true", TokenType::BoolLiteral},
    {"void", TokenType::KwVoid},
    {"while", TokenType::KwWhile},
};

const int kKeywordCount = static_cast<int>(sizeof(kKeywords) / sizeof(kKeywords[0]));

}  // namespace

TokenType lookup_keyword(const std::string& text) {
  int lo = 0;
  int hi = kKeywordCount;
  while (lo < hi) {
    const int mid = lo + (hi - lo) / 2;
    const int cmp = text.compare(kKeywords[mid].text);
    if (cmp == 0) {
      return kKeywords[mid].type;
    }
    if (cmp < 0) {
      hi = mid;
    } else {
      lo = mid + 1;
    }
  }
  return TokenType::Identifier;
}

}  // namespace bminor
