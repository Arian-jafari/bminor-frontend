#include "semantic/analysis.hpp"

#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

#include <charconv>
#include <iostream>

namespace bminor {
namespace {

bool positive_number(const std::string& text, int& number) {
  auto end = text.data() + text.size();
  auto result = std::from_chars(text.data(), end, number);
  return result.ec == std::errc{} && result.ptr == end && number > 0;
}

std::optional<std::size_t> position(const std::string& source, const char* row, const char* col) {
  int line, column;
  if (!positive_number(row, line) || !positive_number(col, column)) return std::nullopt;
  std::size_t start = 0;
  while (--line) {
    auto next = source.find('\n', start);
    if (next == std::string::npos) return std::nullopt;
    start = next + 1;
  }
  auto end = source.find('\n', start);
  auto offset = start + column - 1;
  if (offset > source.size() || offset > end) return std::nullopt;
  return offset;
}

void print_hover(const Symbol* symbol) {
  if (!symbol) {
    std::cout << "null\n";
    return;
  }
  const auto& loc = symbol->definition;
  std::cout << "{\"name\":" << json_string(symbol->name)
            << ",\"kind\":" << json_string(to_string(symbol->kind))
            << ",\"type\":" << json_string(symbol->type)
            << ",\"signature\":" << json_string(symbol->signature())
            << ",\"file\":" << json_string(loc.file)
            << ",\"line\":" << loc.line << ",\"column\":" << loc.column
            << ",\"length\":" << loc.length << "}\n";
}

void print_suggestions(const std::vector<Suggestion>& suggestions) {
  std::cout << '[';
  bool first = true;
  for (const auto& item : suggestions) {
    if (!first) std::cout << ',';
    first = false;
    std::cout << "{\"name\":" << json_string(item.name)
              << ",\"kind\":" << json_string(item.kind)
              << ",\"type\":" << json_string(item.type) << '}';
  }
  std::cout << "]\n";
}

}  // namespace

int semantic_command(char** argv, const std::string& source) {
  std::string command = argv[1];
  Diagnostics diagnostics;
  Lexer lexer(argv[2], source, diagnostics);
  auto tokens = lexer.tokenize();
  Parser parser(tokens, diagnostics);
  auto program = parser.parse_program();
  auto table = analyze(*program, diagnostics);
  if (command == "check") {
    diagnostics.print_json(std::cout);
    return diagnostics.has_errors() ? 1 : 0;
  }
  auto offset = position(source, argv[3], argv[4]);
  if (!offset) {
    std::cerr << "invalid line or column\n";
    return 1;
  }
  if (command == "hover") print_hover(table.hover(*offset));
  else print_suggestions(complete(table, tokens, *offset));
  return 0;
}

}  // namespace bminor
