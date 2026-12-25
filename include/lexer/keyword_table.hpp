#pragma once

#include "lexer/token.hpp"

#include <string>

namespace bminor {

// After scanning a full identifier, check if it is a keyword.
TokenType lookup_keyword(const std::string& text);

}  // namespace bminor
