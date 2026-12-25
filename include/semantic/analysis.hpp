#pragma once

#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "lexer/token.hpp"

#include <map>
#include <optional>
#include <set>

namespace bminor {

using SymbolId = std::size_t;
using ScopeId = std::size_t;

enum class SymbolKind { Variable, Parameter, Function };
const char* to_string(SymbolKind kind);

struct Symbol {
  std::string name;
  SymbolKind kind;
  std::string type;  // Function result or declared value type.
  ScopeId scope;
  Location definition;
  std::vector<Location> references;
  std::vector<std::string> parameters;
  bool defined = false;
  bool initialized = false;
  bool used = false;

  std::string signature() const;
};

struct Scope {
  ScopeId parent;
  std::size_t begin;
  std::size_t end;
  std::map<std::string, SymbolId> names;
};

struct SymbolTable {
  std::vector<Scope> scopes;
  std::vector<Symbol> symbols;
  std::map<std::size_t, SymbolId> bindings;

  std::optional<SymbolId> lookup(ScopeId scope, const std::string& name,
                                 std::size_t offset) const;
  ScopeId scope_at(std::size_t offset) const;
  const Symbol* hover(std::size_t offset) const;
};

SymbolTable analyze(Program& program, Diagnostics& diagnostics);

struct Suggestion {
  std::string name;
  std::string kind;
  std::string type;
};

std::vector<Suggestion> complete(const SymbolTable& table, const std::vector<Token>& tokens,
                                 std::size_t offset);

}  // namespace bminor
