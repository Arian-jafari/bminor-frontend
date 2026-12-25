#include "semantic/analysis.hpp"

#include <set>

namespace bminor {
namespace {

struct Delimiter {
  TokenType opening;
  const Symbol* function = nullptr;
  std::size_t argument = 0;
  bool array_declaration = false;
};

std::vector<Suggestion> type_names(const std::string& prefix, bool result, bool element) {
  std::vector<Suggestion> suggestions;
  for (const std::string name : {"array", "boolean", "char", "function", "integer", "string", "void"}) {
    if (name == "void" && !result) continue;
    if ((name == "array" || name == "function") && (result || element)) continue;
    if (name.find(prefix) == 0) suggestions.push_back({name, "type", name});
  }
  return suggestions;
}

}  // namespace

std::vector<Suggestion> complete(const SymbolTable& table, const std::vector<Token>& tokens,
                                 std::size_t offset) {
  std::string prefix;
  std::vector<Delimiter> stack;
  const Token* previous = nullptr;
  bool array_element = false;
  for (const auto& token : tokens) {
    auto start = token.location.offset;
    auto end = start + token.location.length;
    if (start >= offset) break;
    if (token.type == TokenType::Invalid && offset <= end &&
        (token.lexeme.front() == '"' || token.lexeme.front() == '\'' || token.lexeme.find("/*") == 0)) {
      return {};
    }
    if (token.type == TokenType::Comment || token.type == TokenType::String ||
        token.type == TokenType::Char) {
      if (offset < end || (offset == end && token.type == TokenType::Comment &&
                          token.lexeme.find("//") == 0)) return {};
      if (token.type == TokenType::Comment) continue;
    }
    if ((token.type == TokenType::Identifier || token.is_keyword()) && offset <= end) {
      prefix = token.lexeme.substr(0, offset - start);
      break;
    }
    array_element = false;
    switch (token.type) {
      case TokenType::LParen:
      case TokenType::LBracket: {
        const Symbol* function = nullptr;
        if (token.type == TokenType::LParen && previous && previous->type == TokenType::Identifier) {
          auto symbol = table.hover(previous->location.offset);
          if (symbol && symbol->kind == SymbolKind::Function) function = symbol;
        }
        stack.push_back({token.type, function, 0,
                         previous && previous->type == TokenType::KwArray});
        break;
      }
      case TokenType::RParen:
      case TokenType::RBracket:
        if (!stack.empty()) {
          array_element = token.type == TokenType::RBracket && stack.back().array_declaration;
          stack.pop_back();
        }
        break;
      case TokenType::Comma:
        if (!stack.empty()) ++stack.back().argument;
        break;
      case TokenType::Semicolon:
      case TokenType::LBrace:
      case TokenType::RBrace: stack.clear(); break;
      default: break;
    }
    previous = &token;
  }

  if (previous && (previous->type == TokenType::Colon || previous->type == TokenType::KwFunction ||
                   array_element)) {
    return type_names(prefix, previous->type == TokenType::KwFunction, array_element);
  }

  std::string expected;
  for (auto it = stack.rbegin(); it != stack.rend(); ++it) {
    if (it->opening == TokenType::LBracket) {
      expected = "integer";
      break;
    }
    if (it->function) {
      if (it->argument >= it->function->parameters.size()) return {};
      expected = it->function->parameters[it->argument];
      break;
    }
  }

  std::vector<Suggestion> suggestions;
  std::set<std::string> seen;
  auto scope = table.scope_at(offset);
  while (true) {
    for (const auto& [name, id] : table.scopes[scope].names) {
      const auto& symbol = table.symbols[id];
      if (symbol.definition.offset >= offset || name.find(prefix) != 0 || !seen.insert(name).second) {
        continue;
      }
      if (!expected.empty() && symbol.type != expected) continue;
      suggestions.push_back({name, to_string(symbol.kind), symbol.signature()});
    }
    if (!scope) break;
    scope = table.scopes[scope].parent;
  }
  return suggestions;
}

}  // namespace bminor
