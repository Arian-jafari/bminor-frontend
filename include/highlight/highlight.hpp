#pragma once

#include "ast/ast.hpp"
#include "lexer/token.hpp"

#include <string>
#include <vector>

namespace bminor {

enum class HighlightKind {
  Keyword,
  Type,
  Function,
  Variable,
  Literal,
  String,
  Operator,
  Comment,
  Error,
  Default,
};

struct HighlightSpan {
  HighlightKind kind = HighlightKind::Default;
  std::size_t offset = 0;
  std::size_t length = 0;
  std::string text;
};

std::vector<HighlightSpan> classify_tokens(const std::vector<Token>& tokens,
                                           const AstNode* ast);

std::string render_ansi(const std::string& source, const std::vector<HighlightSpan>& spans);
std::string render_html(const std::string& source, const std::vector<HighlightSpan>& spans);

std::string strip_ansi(const std::string& ansi_text);
std::string strip_html_to_text(const std::string& html);

}  // namespace bminor
