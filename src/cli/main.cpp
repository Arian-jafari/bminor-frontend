#include "ast/ast.hpp"
#include "common/diagnostics.hpp"
#include "highlight/highlight.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"

#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace bminor {
int semantic_command(char** argv, const std::string& source);
}

namespace {

void print_usage() {
  std::cerr << "usage:\n"
            << "  bminor lex <file>\n"
            << "  bminor parse <file>\n"
            << "  bminor check <file>\n"
            << "  bminor complete <file> <line> <column>\n"
            << "  bminor hover <file> <line> <column>\n"
            << "  bminor highlight <file> --format=ansi|html [-o out.html]\n";
}

bool read_file(const std::string& path, std::string& out) {
  std::ifstream in(path.c_str(), std::ios::binary);
  if (!in) {
    return false;
  }
  std::ostringstream ss;
  ss << in.rdbuf();
  out = ss.str();
  return true;
}

bool write_file(const std::string& path, const std::string& data) {
  std::ofstream out(path.c_str(), std::ios::binary);
  if (!out) {
    return false;
  }
  out << data;
  return true;
}

int cmd_lex(const std::string& path) {
  std::string source;
  if (!read_file(path, source)) {
    std::cerr << "cannot open file: " << path << '\n';
    return 1;
  }

  bminor::Diagnostics diags;
  bminor::Lexer lexer(path, source, diags);
  std::vector<bminor::Token> tokens = lexer.tokenize();

  for (const bminor::Token& t : tokens) {
    if (t.type == bminor::TokenType::EndOfFile) {
      std::cout << "EOF\n";
      break;
    }
    std::cout << bminor::to_string(t.type) << " '" << t.lexeme << "' "
              << t.location.line << ':' << t.location.column << '\n';
  }

  diags.print(std::cerr);
  return diags.has_errors() ? 1 : 0;
}

int cmd_parse(const std::string& path) {
  std::string source;
  if (!read_file(path, source)) {
    std::cerr << "cannot open file: " << path << '\n';
    return 1;
  }

  bminor::Diagnostics diags;
  bminor::Lexer lexer(path, source, diags);
  std::vector<bminor::Token> tokens = lexer.tokenize();
  bminor::Parser parser(std::move(tokens), diags);
  std::unique_ptr<bminor::Program> program = parser.parse_program();

  std::cout << bminor::dump_ast(*program);
  diags.print(std::cerr);
  return diags.has_errors() ? 1 : 0;
}

int cmd_highlight(const std::vector<std::string>& args) {
  // args: <file> --format=ansi|html [-o out.html]
  if (args.empty()) {
    print_usage();
    return 1;
  }

  std::string path = args[0];
  std::string format = "ansi";
  std::string out_path;

  for (std::size_t i = 1; i < args.size(); ++i) {
    const std::string& a = args[i];
    if (a.rfind("--format=", 0) == 0) {
      format = a.substr(9);
    } else if (a == "-o") {
      if (i + 1 >= args.size()) {
        std::cerr << "missing path after -o\n";
        return 1;
      }
      out_path = args[++i];
    } else {
      std::cerr << "unknown option: " << a << '\n';
      return 1;
    }
  }

  if (format != "ansi" && format != "html") {
    std::cerr << "format must be ansi or html\n";
    return 1;
  }

  std::string source;
  if (!read_file(path, source)) {
    std::cerr << "cannot open file: " << path << '\n';
    return 1;
  }

  bminor::Diagnostics diags;
  bminor::Lexer lexer(path, source, diags);
  std::vector<bminor::Token> tokens = lexer.tokenize();

  // Keep a copy for highlighting (parser consumes the vector).
  std::vector<bminor::Token> tokens_for_hl = tokens;
  bminor::Parser parser(std::move(tokens), diags);
  std::unique_ptr<bminor::Program> program = parser.parse_program();

  std::vector<bminor::HighlightSpan> spans =
      bminor::classify_tokens(tokens_for_hl, program.get());

  std::string rendered;
  if (format == "ansi") {
    rendered = bminor::render_ansi(source, spans);
  } else {
    rendered = bminor::render_html(source, spans);
  }

  if (!out_path.empty()) {
    if (!write_file(out_path, rendered)) {
      std::cerr << "cannot write file: " << out_path << '\n';
      return 1;
    }
  } else {
    std::cout << rendered;
  }

  diags.print(std::cerr);
  return diags.has_errors() ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    print_usage();
    return 1;
  }

  std::string cmd = argv[1];
  if (cmd == "check" || cmd == "complete" || cmd == "hover") {
    if (argc != (cmd == "check" ? 3 : 5)) {
      print_usage();
      return 1;
    }
    std::string source;
    if (!read_file(argv[2], source)) {
      std::cerr << "cannot open file: " << argv[2] << '\n';
      return 1;
    }
    return bminor::semantic_command(argv, source);
  }
  if (cmd == "lex") {
    return cmd_lex(argv[2]);
  }
  if (cmd == "parse") {
    return cmd_parse(argv[2]);
  }
  if (cmd == "highlight") {
    std::vector<std::string> rest;
    for (int i = 2; i < argc; ++i) {
      rest.push_back(argv[i]);
    }
    return cmd_highlight(rest);
  }

  print_usage();
  return 1;
}
