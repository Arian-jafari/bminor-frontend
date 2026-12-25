#include "semantic/analysis.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace bminor {

const char* to_string(SymbolKind kind) {
  switch (kind) {
    case SymbolKind::Variable: return "variable";
    case SymbolKind::Parameter: return "parameter";
    case SymbolKind::Function: return "function";
  }
  return "unknown";
}

std::string Symbol::signature() const {
  if (kind != SymbolKind::Function) return type;
  std::string result = "function " + type + " (";
  for (std::size_t i = 0; i < parameters.size(); ++i) {
    if (i) result += ", ";
    result += parameters[i];
  }
  return result + ")";
}

std::optional<SymbolId> SymbolTable::lookup(ScopeId scope, const std::string& name,
                                            std::size_t offset) const {
  while (true) {
    const auto& current = scopes[scope];
    auto found = current.names.find(name);
    if (found != current.names.end() && symbols[found->second].definition.offset <= offset) {
      return found->second;
    }
    if (scope == 0) return std::nullopt;
    scope = current.parent;
  }
}

ScopeId SymbolTable::scope_at(std::size_t offset) const {
  // Parents are created before their children.
  for (std::size_t i = scopes.size(); i-- > 0;) {
    if (scopes[i].begin <= offset && offset < scopes[i].end) return i;
  }
  return 0;
}

const Symbol* SymbolTable::hover(std::size_t offset) const {
  auto it = bindings.upper_bound(offset);
  if (it == bindings.begin()) return nullptr;
  --it;
  const auto& symbol = symbols[it->second];
  return offset - it->first < symbol.name.size() ? &symbol : nullptr;
}

namespace {

constexpr auto unknown = "?";

bool scalar(const std::string& type) {
  return type == "integer" || type == "boolean" || type == "char" || type == "string";
}

struct Initialization {
  std::set<SymbolId> whole;
  std::set<std::pair<SymbolId, std::string>> elements;

  void intersect(const Initialization& other) {
    for (auto it = elements.begin(); it != elements.end();) {
      if (other.whole.count(it->first) || other.elements.count(*it)) ++it;
      else it = elements.erase(it);
    }
    for (const auto& element : other.elements) {
      if (whole.count(element.first)) elements.insert(element);
    }
    for (auto it = whole.begin(); it != whole.end();) {
      if (other.whole.count(*it)) ++it;
      else it = whole.erase(it);
    }
  }
};

std::string literal_index(const AstNode& index) {
  if (index.kind != NodeKind::IntLiteral) return {};
  const auto& text = static_cast<const IntLiteral&>(index).value;
  auto first = text.find_first_not_of('0');
  return first == std::string::npos ? "0" : text.substr(first);
}

class Analyzer {
 public:
  explicit Analyzer(Diagnostics& diagnostics) : diagnostics_(diagnostics) {}

  SymbolTable run(Program& program) {
    table_.scopes.push_back({0, 0, std::numeric_limits<std::size_t>::max(), {}});
    for (auto& decl : program.decls) declare(*decl);
    for (auto& decl : program.decls) statement(*decl);
    for (const auto& symbol : table_.symbols) {
      if (symbol.kind == SymbolKind::Variable && !symbol.used) {
        diagnostics_.add({Severity::Info, symbol.definition, "unused variable '" + symbol.name + "'"});
      }
    }
    return std::move(table_);
  }

 private:
  Diagnostics& diagnostics_;
  SymbolTable table_;
  ScopeId scope_ = 0;
  std::string return_type_;
  Initialization initialized_;

  void enter(std::size_t begin, std::size_t end) {
    table_.scopes.push_back({scope_, begin, end, {}});
    scope_ = table_.scopes.size() - 1;
  }

  void leave() { scope_ = table_.scopes[scope_].parent; }

  std::string declared_type(AstNode& node, bool array = false, bool result = false) {
    auto& spec = static_cast<TypeSpec&>(node);
    array = array || spec.is_array;
    if (spec.name == "void" && (!result || array)) {
      diagnostics_.error(spec.location, "void is only valid as a function return type");
      return unknown;
    }
    return array && spec.name != unknown ? "array " + spec.name : spec.name;
  }

  void declare(AstNode& node) {
    Symbol symbol{};
    symbol.scope = scope_;
    symbol.definition = node.location;
    symbol.kind = SymbolKind::Variable;
    switch (node.kind) {
      case NodeKind::VarDecl: {
        auto& var = static_cast<VarDecl&>(node);
        symbol.name = var.name;
        symbol.type = declared_type(*var.type);
        break;
      }
      case NodeKind::ArrayDecl: {
        auto& array = static_cast<ArrayDecl&>(node);
        symbol.name = array.name;
        symbol.type = declared_type(*array.element_type, true);
        break;
      }
      case NodeKind::Param: {
        auto& param = static_cast<Param&>(node);
        symbol.name = param.name;
        symbol.kind = SymbolKind::Parameter;
        symbol.type = param.type_annotation;
        break;
      }
      case NodeKind::FuncDecl: {
        auto& fn = static_cast<FuncDecl&>(node);
        symbol.name = fn.name;
        symbol.kind = SymbolKind::Function;
        symbol.type = declared_type(*fn.return_type, false, true);
        symbol.defined = fn.body != nullptr;
        for (auto& param : fn.params) {
          if (param->kind != NodeKind::Param) continue;
          param->type_annotation = declared_type(*static_cast<Param&>(*param).type);
          symbol.parameters.push_back(param->type_annotation);
        }
        if (scope_ && fn.body) {
          diagnostics_.error(node.location, "nested function definitions are forbidden");
          return;
        }
        break;
      }
      default: return;
    }
    node.type_annotation = symbol.type;
    auto& current = table_.scopes[scope_];
    auto found = current.names.find(symbol.name);
    if (found != current.names.end()) {
      auto& prior = table_.symbols[found->second];
      if (symbol.kind == SymbolKind::Function && prior.kind == SymbolKind::Function &&
          (!prior.defined || !symbol.defined)) {
        if (prior.signature() != symbol.signature()) {
          diagnostics_.error(node.location, "incompatible declaration of '" + symbol.name +
                                                "', expected " + prior.signature());
        } else {
          prior.defined |= symbol.defined;
          table_.bindings[node.location.offset] = found->second;
        }
      } else {
        diagnostics_.error(node.location, "duplicate declaration of '" + symbol.name + "'");
      }
      return;
    }
    if (scope_ && table_.lookup(current.parent, symbol.name, node.location.offset)) {
      diagnostics_.warning(node.location, "'" + symbol.name + "' shadows an outer declaration");
    }
    SymbolId id = table_.symbols.size();
    current.names.emplace(symbol.name, id);
    table_.bindings[node.location.offset] = id;
    table_.symbols.push_back(std::move(symbol));
  }

  void initialize(SymbolId id) {
    initialized_.whole.insert(id);
    table_.symbols[id].initialized = true;
  }

  bool require(const Location& location, const std::string& actual,
               const std::string& expected, const std::string& context) {
    if (actual == unknown || expected == unknown) return false;
    if (actual == expected) return true;
    diagnostics_.error(location, context + ": expected " + expected + ", got " + actual);
    return false;
  }

  void function(FuncDecl& fn) {
    auto before = initialized_;
    auto outer_return = return_type_;
    return_type_ = fn.type_annotation;
    enter(fn.location.offset + fn.location.length, fn.end_offset);
    for (auto& param : fn.params) {
      declare(*param);
      auto binding = table_.bindings.find(param->location.offset);
      if (binding != table_.bindings.end()) initialize(binding->second);
      if (param->kind == NodeKind::Param) {
        auto& type = static_cast<TypeSpec&>(*static_cast<Param&>(*param).type);
        if (type.array_size) check_size(*type.array_size);
      }
    }
    if (fn.body) {
      for (auto& stmt : static_cast<Block&>(*fn.body).statements) statement(*stmt);
    }
    leave();
    initialized_ = std::move(before);
    return_type_ = std::move(outer_return);
  }

  void check_size(AstNode& size) {
    require(size.location, expression(size), "integer", "array size");
  }

  void variable(AstNode& node) {
    if (scope_) declare(node);
    auto binding = table_.bindings.find(node.location.offset);
    bool has_value = false;
    if (node.kind == NodeKind::VarDecl) {
      auto& var = static_cast<VarDecl&>(node);
      if (var.init) {
        has_value = require(var.init->location, expression(*var.init), node.type_annotation,
                            "initializer of '" + var.name + "'");
      }
    } else {
      auto& array = static_cast<ArrayDecl&>(node);
      if (array.size) check_size(*array.size);
      has_value = !array.init_values.empty();
      auto element = node.type_annotation == unknown ? unknown : node.type_annotation.substr(6);
      for (auto& value : array.init_values) {
        if (!require(value->location, expression(*value), element, "array initializer")) {
          has_value = false;
        }
      }
    }
    if (binding != table_.bindings.end() && has_value) initialize(binding->second);
  }

  bool branch(AstNode& node) {
    if (node.kind != NodeKind::Block) enter(node.location.offset, node.end_offset);
    bool returns = statement(node);
    if (node.kind != NodeKind::Block) leave();
    return returns;
  }

  // A returning path cannot reach the next statement.
  bool statement(AstNode& node) {
    switch (node.kind) {
      case NodeKind::FuncDecl:
        if (scope_) declare(node);
        if (!scope_ || !static_cast<FuncDecl&>(node).body) function(static_cast<FuncDecl&>(node));
        break;
      case NodeKind::ArrayDecl:
      case NodeKind::VarDecl: variable(node); break;
      case NodeKind::Block: {
        enter(node.location.offset, node.end_offset);
        bool returns = false;
        for (auto& stmt : static_cast<Block&>(node).statements) {
          if (statement(*stmt)) returns = true;
        }
        leave();
        return returns;
      }
      case NodeKind::IfStmt: {
        auto& stmt = static_cast<IfStmt&>(node);
        require(stmt.condition->location, expression(*stmt.condition), "boolean", "if condition");
        auto before = initialized_;
        bool then_returns = branch(*stmt.then_branch);
        auto then_state = std::move(initialized_);
        initialized_ = std::move(before);
        bool else_returns = stmt.else_branch && branch(*stmt.else_branch);
        if (else_returns) initialized_ = std::move(then_state);
        else if (!then_returns) initialized_.intersect(then_state);
        return then_returns && else_returns;
      }
      case NodeKind::ForStmt: {
        auto& loop = static_cast<ForStmt&>(node);
        enter(node.location.offset, node.end_offset);
        if (loop.init) statement(*loop.init);
        if (loop.condition) {
          require(loop.condition->location, expression(*loop.condition), "boolean", "for condition");
        }
        auto before = initialized_;
        branch(*loop.body);
        if (loop.update) expression(*loop.update);
        initialized_ = std::move(before);
        leave();
        break;
      }
      case NodeKind::ReturnStmt: {
        auto& value = static_cast<ReturnStmt&>(node).value;
        auto actual = value ? expression(*value) : "void";
        if (value && actual == "void" && return_type_ == "void") {
          diagnostics_.error(value->location, "void function cannot return a value");
        } else {
          require(value ? value->location : node.location, actual, return_type_, "return type");
        }
        return true;
      }
      case NodeKind::PrintStmt:
        for (auto& arg : static_cast<PrintStmt&>(node).args) {
          auto type = expression(*arg);
          if (type != unknown && !scalar(type)) diagnostics_.error(arg->location, "cannot print " + type);
        }
        break;
      case NodeKind::ExprStmt: expression(*static_cast<ExprStmt&>(node).expr); break;
      default: expression(node); break;
    }
    return false;
  }

  std::string identifier(Identifier& node, bool read) {
    auto id = table_.lookup(scope_, node.name, node.location.offset);
    if (!id) {
      diagnostics_.error(node.location, "undefined symbol '" + node.name + "'");
      return unknown;
    }
    table_.bindings[node.location.offset] = *id;
    auto& symbol = table_.symbols[*id];
    symbol.references.push_back(node.location);
    if (read) {
      symbol.used = true;
      if (symbol.kind != SymbolKind::Function && !initialized_.whole.count(*id)) {
        diagnostics_.warning(node.location, "use of '" + node.name + "' before initialization");
      }
    }
    return symbol.signature();
  }

  std::string binary(BinaryExpr& node) {
    auto left = expression(*node.left);
    bool logical = node.op == "&&" || node.op == "||";
    Initialization before;
    if (logical) before = initialized_;
    auto right = expression(*node.right);
    if (logical) initialized_ = std::move(before);
    if (left == unknown || right == unknown) return unknown;
    bool equality = node.op == "==" || node.op == "!=";
    bool ordering = node.op.front() == '<' || node.op.front() == '>';
    std::string expected = logical ? "boolean" : "integer";
    bool valid = equality ? scalar(left) && left == right : left == expected && right == expected;
    if (!valid) {
      diagnostics_.error(node.operator_location, "operator '" + node.op + "' cannot combine " +
                                                     left + " and " + right);
      return unknown;
    }
    return equality || ordering ? "boolean" : expected;
  }

  std::string call(CallExpr& node) {
    auto callee = expression(*node.callee);
    std::vector<std::string> arguments;
    for (auto& arg : node.args) arguments.push_back(expression(*arg));
    if (callee == unknown) return unknown;
    if (node.callee->kind != NodeKind::Identifier || callee.find("function ") != 0) {
      diagnostics_.error(node.callee->location, "expression is not callable");
      return unknown;
    }
    auto id = table_.bindings.at(node.callee->location.offset);
    const auto& fn = table_.symbols[id];
    bool valid = arguments.size() == fn.parameters.size();
    if (!valid) {
      diagnostics_.error(node.location, "'" + fn.name + "' expects " +
          std::to_string(fn.parameters.size()) + " arguments, got " + std::to_string(arguments.size()));
    }
    for (std::size_t i = 0; i < std::min(arguments.size(), fn.parameters.size()); ++i) {
      if (!require(node.args[i]->location, arguments[i], fn.parameters[i],
                   "argument " + std::to_string(i + 1) + " of '" + fn.name + "'")) valid = false;
    }
    return valid ? fn.type : unknown;
  }

  std::string target(AstNode& node, bool read) {
    auto type = expression(node, read);
    if (type == unknown) return unknown;
    if ((node.kind != NodeKind::Identifier && node.kind != NodeKind::IndexExpr) || !scalar(type)) {
      diagnostics_.error(node.location, "expected an assignable scalar variable or array element");
      return unknown;
    }
    return type;
  }

  std::string evaluate(AstNode& node, bool read) {
    switch (node.kind) {
      case NodeKind::IntLiteral: return "integer";
      case NodeKind::BoolLiteral: return "boolean";
      case NodeKind::StringLiteral: return "string";
      case NodeKind::CharLiteral: return "char";
      case NodeKind::Identifier: return identifier(static_cast<Identifier&>(node), read);
      case NodeKind::BinaryExpr: return binary(static_cast<BinaryExpr&>(node));
      case NodeKind::CallExpr: return call(static_cast<CallExpr&>(node));
      case NodeKind::UnaryExpr: {
        auto& unary = static_cast<UnaryExpr&>(node);
        auto type = expression(*unary.operand);
        auto expected = unary.op == "!" ? "boolean" : "integer";
        return require(node.location, type, expected, unary.op) ? expected : unknown;
      }
      case NodeKind::PostfixExpr: {
        auto& postfix = static_cast<PostfixExpr&>(node);
        auto type = target(*postfix.operand, true);
        return require(postfix.operator_location, type, "integer", postfix.op) ? "integer" : unknown;
      }
      case NodeKind::IndexExpr: {
        auto& index = static_cast<IndexExpr&>(node);
        auto array = expression(*index.array, index.array->kind != NodeKind::Identifier);
        auto type = expression(*index.index);
        bool valid = require(index.index->location, type, "integer", "array index");
        if (array == unknown) return unknown;
        if (array.find("array ") != 0) {
          diagnostics_.error(index.array->location, "cannot index " + array);
          return unknown;
        }
        if (read) {
          auto id = table_.bindings.at(index.array->location.offset);
          auto& symbol = table_.symbols[id];
          symbol.used = true;
          auto key = literal_index(*index.index);
          if (valid && !initialized_.whole.count(id) &&
              !initialized_.elements.count({id, key})) {
            diagnostics_.warning(index.array->location, "use of '" + symbol.name +
                                "' before initialization");
          }
        }
        return valid ? array.substr(6) : unknown;
      }
      case NodeKind::AssignExpr: {
        auto& assign = static_cast<AssignExpr&>(node);
        auto left = target(*assign.left, false);
        auto right = expression(*assign.right);
        if (!require(assign.operator_location, right, left, "assignment")) return unknown;
        auto id = table_.bindings.at(assign.left->location.offset);
        if (assign.left->kind == NodeKind::IndexExpr) {
          auto& index = static_cast<IndexExpr&>(*assign.left);
          auto key = literal_index(*index.index);
          if (!key.empty()) initialized_.elements.emplace(id, key);
        } else {
          initialize(id);
        }
        return left;
      }
      default: return unknown;
    }
  }

  std::string expression(AstNode& node, bool read = true) {
    node.type_annotation = evaluate(node, read);
    return node.type_annotation;
  }
};

}  // namespace

SymbolTable analyze(Program& program, Diagnostics& diagnostics) {
  return Analyzer(diagnostics).run(program);
}

}  // namespace bminor
