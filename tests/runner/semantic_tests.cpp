#include "semantic/analysis.hpp"

#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace bminor;

namespace {

void expect(bool condition, const char* message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
  }
}

struct Sample {
  std::string source;
  Diagnostics diagnostics;
  std::vector<Token> tokens;
  std::unique_ptr<Program> program;
  SymbolTable table;

  explicit Sample(const std::string& code) : source(code) {
    tokens = Lexer("test.bminor", source, diagnostics).tokenize();
    program = Parser(tokens, diagnostics).parse_program();
    table = analyze(*program, diagnostics);
  }

  bool reports(Severity severity, const std::string& message) const {
    for (const auto& d : diagnostics.all()) {
      if (d.severity == severity && d.message.find(message) != std::string::npos) return true;
    }
    return false;
  }

  std::vector<std::string> names_at(const std::string& marker) const {
    auto offset = source.find(marker);
    expect(offset != std::string::npos, "completion marker exists");
    std::vector<std::string> names;
    for (const auto& item : complete(table, tokens, offset + marker.size())) {
      names.push_back(item.name);
    }
    return names;
  }
};

void test_scopes() {
  Sample sample(R"(x: integer = 4;
f: function integer (n: integer) = {
  print x;
  { x: boolean = true; print x; }
  for (i: integer = 0; i < n; i++) { print i; }
  return x;
})");
  expect(!sample.diagnostics.has_errors(), "valid nested scopes");
  expect(sample.reports(Severity::Warning, "shadows"), "shadowing warning");
  auto outer = sample.table.hover(sample.source.find("print x") + 6);
  auto inner = sample.table.hover(sample.source.rfind("print x") + 6);
  expect(outer && inner && outer != inner && inner->type == "boolean", "shadowed hover");
  expect(outer->references.size() == 2 && inner->references.size() == 1, "separate references");
  expect(sample.names_at("return ") == std::vector<std::string>({"n", "f", "x"}), "scope exit");
  expect(sample.names_at("print i") == std::vector<std::string>({"i"}), "loop scope");
  auto& fn = static_cast<FuncDecl&>(*sample.program->decls[1]);
  auto& block = static_cast<Block&>(*fn.body);
  auto& loop = static_cast<ForStmt&>(*block.statements[2]);
  expect(loop.condition->type_annotation == "boolean", "expression annotations");
}

void test_signatures() {
  Sample valid(R"(sum: function integer (a: array [] integer);
main: function integer () = {
  values: array [2] integer = {1, 2};
  return sum(values);
}
sum: function integer (items: array [] integer) = { return items[0]; })");
  expect(valid.diagnostics.all().empty(), "prototype and definition");
  auto fn = valid.table.hover(valid.source.find("sum(values)"));
  expect(fn && fn->defined && fn->signature() == "function integer (array integer)", "signature");
  Sample invalid(R"(f: function integer (x: char);
f: function integer (x: integer) = { return x; }
g: function integer () = { return missing(); }
missing: function integer () = { return 1; })");
  expect(invalid.reports(Severity::Error, "incompatible declaration"), "prototype mismatch");
  expect(invalid.reports(Severity::Error, "undefined symbol 'missing'"), "forward reference");
}

void test_types() {
  Sample sample(R"(f: function void (c: char);
main: function integer (n: integer) = {
  n: boolean;
  a: array [true] integer = {1, "wrong"};
  n = false;
  n = 1 + true;
  n = 1 && 2;
  n = 'a' < 'b';
  n = a == a;
  n = a[false];
  a[0] = "wrong";
  f(65);
  f('a', 1);
  if (1) print n;
  for (; "yes"; ) print n;
  return true;
})");
  for (const auto* error : {"duplicate declaration", "array size", "array initializer",
                            "assignment", "operator '+'", "operator '&&'", "operator '<'",
                            "operator '=='", "array index", "argument 1", "expects 1 arguments",
                            "if condition", "for condition", "return type"}) {
    expect(sample.reports(Severity::Error, error), error);
  }
  Sample recovery("a: integer = ; b: integer = @; c: integer = missing + true;");
  expect(recovery.diagnostics.error_count() == 3, "recover without cascading errors");
  expect(recovery.reports(Severity::Error, "undefined symbol"), "later declarations analyzed");
}

void test_initialization() {
  Sample sample(R"(f: function integer (flag: boolean) = {
  unused: integer = 42;
  x: integer;
  y: integer;
  if (flag) x = 1; else x = 2;
  if (flag) y = 1;
  print x, y;
  return x;
})");
  expect(sample.reports(Severity::Info, "unused variable 'unused'"), "unused info");
  expect(sample.reports(Severity::Warning, "'y' before initialization"), "conditional write");
  expect(!sample.reports(Severity::Warning, "'x' before initialization"), "both branches assign");

  Sample early_return(R"(f: function integer (flag: boolean) = {
  x: integer;
  if (flag) { return 1; } else x = 2;
  return x;
})");
  expect(early_return.diagnostics.all().empty(), "only paths reaching the read matter");

  Sample elements(R"(f: function integer (flag: boolean) = {
  a: array [2] integer;
  if (flag) a[0] = 1; else a[0] = 2;
  print a[0];
  return a[1];
})");
  expect(elements.diagnostics.all().size() == 1 &&
         elements.reports(Severity::Warning, "'a' before initialization") &&
         elements.diagnostics.all().front().location.line == 5, "element-specific initialization");
}

void test_completion() {
  Sample sample(R"(f: function integer (n: integer, s: string);
main: function integer (number: integer) = {
  text: string = "hello";
  other: boolean = true;
  print f(number, te)");
  expect(sample.names_at("f(") == std::vector<std::string>({"number", "f", "main"}),
         "argument type filter");
  expect(sample.names_at("number, te") == std::vector<std::string>({"text"}),
         "prefix and argument type at incomplete EOF");
  expect(sample.names_at("other: bo") == std::vector<std::string>({"boolean"}), "type prefix");
  expect(sample.names_at("print ") == std::vector<std::string>({"number", "other", "text", "f", "main"}),
         "all visible names");
}

}  // namespace

int main() {
  test_scopes();
  test_signatures();
  test_types();
  test_initialization();
  test_completion();
}
