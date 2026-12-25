#include "highlight/highlight.hpp"

#include <map>
#include <sstream>

namespace bminor {
namespace {

HighlightKind kind_from_token(const Token& tok) {
  switch (tok.type) {
    case TokenType::KwInteger:
    case TokenType::KwBoolean:
    case TokenType::KwChar:
    case TokenType::KwString:
    case TokenType::KwVoid:
      return HighlightKind::Type;

    case TokenType::KwArray:
    case TokenType::KwElse:
    case TokenType::KwFor:
    case TokenType::KwFunction:
    case TokenType::KwIf:
    case TokenType::KwPrint:
    case TokenType::KwReturn:
    case TokenType::KwWhile:
      return HighlightKind::Keyword;

    case TokenType::Identifier:
      return HighlightKind::Variable;

    case TokenType::Integer:
    case TokenType::BoolLiteral:
      return HighlightKind::Literal;

    case TokenType::String:
    case TokenType::Char:
      return HighlightKind::String;

    case TokenType::Comment:
      return HighlightKind::Comment;

    case TokenType::Invalid:
      return HighlightKind::Error;

    case TokenType::EndOfFile:
      return HighlightKind::Default;

    default:
      // operators + delimiters
      return HighlightKind::Operator;
  }
}

std::string html_class(HighlightKind kind) {
  switch (kind) {
    case HighlightKind::Keyword:
      return "kw";
    case HighlightKind::Type:
      return "type";
    case HighlightKind::Function:
      return "fn";
    case HighlightKind::Variable:
      return "var";
    case HighlightKind::Literal:
      return "lit";
    case HighlightKind::String:
      return "str";
    case HighlightKind::Operator:
      return "op";
    case HighlightKind::Comment:
      return "cmt";
    case HighlightKind::Error:
      return "err";
    case HighlightKind::Default:
      return "";
  }
  return "";
}

std::string html_escape(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (char c : s) {
    switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      default:
        out += c;
        break;
    }
  }
  return out;
}

// Mark IDENT tokens whose offset matches a known function name location.
void mark_function_at(std::map<std::size_t, HighlightKind>& by_offset, const Location& loc) {
  by_offset[loc.offset] = HighlightKind::Function;
}

struct RoleVisitor : AstVisitor {
  std::map<std::size_t, HighlightKind>* roles;

  void walk(AstNode* n) {
    if (n) {
      n->accept(*this);
    }
  }

  void visit_program(Program& n) override {
    for (auto& d : n.decls) {
      walk(d.get());
    }
  }

  void visit_func_decl(FuncDecl& n) override {
    mark_function_at(*roles, n.location);  // name token location
    walk(n.return_type.get());
    for (auto& p : n.params) {
      walk(p.get());
    }
    walk(n.body.get());
  }

  void visit_var_decl(VarDecl& n) override {
    (*roles)[n.location.offset] = HighlightKind::Variable;
    walk(n.type.get());
    walk(n.init.get());
  }

  void visit_array_decl(ArrayDecl& n) override {
    (*roles)[n.location.offset] = HighlightKind::Variable;
    walk(n.size.get());
    walk(n.element_type.get());
    for (auto& v : n.init_values) {
      walk(v.get());
    }
  }

  void visit_param(Param& n) override {
    (*roles)[n.location.offset] = HighlightKind::Variable;
    walk(n.type.get());
  }

  void visit_block(Block& n) override {
    for (auto& s : n.statements) {
      walk(s.get());
    }
  }

  void visit_if_stmt(IfStmt& n) override {
    walk(n.condition.get());
    walk(n.then_branch.get());
    walk(n.else_branch.get());
  }

  void visit_for_stmt(ForStmt& n) override {
    walk(n.init.get());
    walk(n.condition.get());
    walk(n.update.get());
    walk(n.body.get());
  }

  void visit_return_stmt(ReturnStmt& n) override { walk(n.value.get()); }

  void visit_print_stmt(PrintStmt& n) override {
    for (auto& a : n.args) {
      walk(a.get());
    }
  }

  void visit_expr_stmt(ExprStmt& n) override { walk(n.expr.get()); }

  void visit_binary_expr(BinaryExpr& n) override {
    walk(n.left.get());
    walk(n.right.get());
  }

  void visit_unary_expr(UnaryExpr& n) override { walk(n.operand.get()); }

  void visit_postfix_expr(PostfixExpr& n) override { walk(n.operand.get()); }

  void visit_assign_expr(AssignExpr& n) override {
    walk(n.left.get());
    walk(n.right.get());
  }

  void visit_call_expr(CallExpr& n) override {
    // callee identifier → Function
    if (n.callee && n.callee->kind == NodeKind::Identifier) {
      mark_function_at(*roles, n.callee->location);
    } else {
      walk(n.callee.get());
    }
    for (auto& a : n.args) {
      walk(a.get());
    }
  }

  void visit_index_expr(IndexExpr& n) override {
    walk(n.array.get());
    walk(n.index.get());
  }

  void visit_type_spec(TypeSpec& n) override { walk(n.array_size.get()); }

  void visit_int_literal(IntLiteral&) override {}
  void visit_bool_literal(BoolLiteral&) override {}
  void visit_string_literal(StringLiteral&) override {}
  void visit_char_literal(CharLiteral&) override {}

  void visit_identifier(Identifier& n) override {
    // Keep existing Function mark if any; otherwise variable.
    if (roles->find(n.location.offset) == roles->end()) {
      (*roles)[n.location.offset] = HighlightKind::Variable;
    }
  }

  void visit_error_node(ErrorNode&) override {}
};

const char* ansi_for(HighlightKind kind) {
  switch (kind) {
    case HighlightKind::Keyword:
      return "\x1b[1;34m";
    case HighlightKind::Type:
      return "\x1b[36m";
    case HighlightKind::Function:
      return "\x1b[33m";
    case HighlightKind::Variable:
      return "\x1b[37m";
    case HighlightKind::Literal:
      return "\x1b[38;5;208m";  // orange
    case HighlightKind::String:
      return "\x1b[32m";
    case HighlightKind::Operator:
      return "\x1b[90m";
    case HighlightKind::Comment:
      return "\x1b[2;37m";
    case HighlightKind::Error:
      return "\x1b[4;31m";
    case HighlightKind::Default:
      return "";
  }
  return "";
}

}  // namespace

std::vector<HighlightSpan> classify_tokens(const std::vector<Token>& tokens, const AstNode* ast) {
  std::map<std::size_t, HighlightKind> roles;
  if (ast) {
    RoleVisitor v;
    v.roles = &roles;
    const_cast<AstNode*>(ast)->accept(v);
  }

  std::vector<HighlightSpan> spans;
  for (const Token& tok : tokens) {
    if (tok.type == TokenType::EndOfFile || tok.location.length == 0) {
      continue;
    }
    HighlightSpan span;
    span.offset = tok.location.offset;
    span.length = tok.location.length;
    span.text = tok.lexeme;
    span.kind = kind_from_token(tok);

    if (tok.type == TokenType::Identifier) {
      auto it = roles.find(tok.location.offset);
      if (it != roles.end()) {
        span.kind = it->second;
      }
    }
    spans.push_back(span);
  }
  return spans;
}

std::string render_ansi(const std::string& source, const std::vector<HighlightSpan>& spans) {
  std::string out;
  std::size_t cursor = 0;
  for (const HighlightSpan& span : spans) {
    if (span.offset > cursor) {
      out.append(source, cursor, span.offset - cursor);
    }
    const char* pre = ansi_for(span.kind);
    if (pre[0] != '\0') {
      out += pre;
      out.append(source, span.offset, span.length);
      out += "\x1b[0m";
    } else {
      out.append(source, span.offset, span.length);
    }
    cursor = span.offset + span.length;
  }
  if (cursor < source.size()) {
    out.append(source, cursor, std::string::npos);
  }
  return out;
}

std::string render_html(const std::string& source, const std::vector<HighlightSpan>& spans) {
  std::ostringstream out;
  out << "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\">\n"
         "<title>bminor highlight</title>\n<style>\n"
         "body{background:#1e1e1e;color:#d4d4d4;}\n"
         "pre{font-family:Consolas,monospace;font-size:14px;}\n"
         ".kw{color:#569cd6;font-weight:bold;}\n"
         ".type{color:#4ec9b0;}\n"
         ".fn{color:#dcdcaa;}\n"
         ".var{color:#d4d4d4;}\n"
         ".lit{color:#ce9178;}\n"
         ".str{color:#6a9955;}\n"
         ".op{color:#d4d4d4;opacity:0.7;}\n"
         ".cmt{color:#6a9955;opacity:0.7;font-style:italic;}\n"
         ".err{color:#f44747;text-decoration:underline;}\n"
         "</style></head><body><pre>";

  std::size_t cursor = 0;
  for (const HighlightSpan& span : spans) {
    if (span.offset > cursor) {
      out << html_escape(source.substr(cursor, span.offset - cursor));
    }
    std::string cls = html_class(span.kind);
    std::string piece = html_escape(source.substr(span.offset, span.length));
    if (!cls.empty()) {
      out << "<span class=\"" << cls << "\">" << piece << "</span>";
    } else {
      out << piece;
    }
    cursor = span.offset + span.length;
  }
  if (cursor < source.size()) {
    out << html_escape(source.substr(cursor));
  }

  out << "</pre></body></html>\n";
  return out.str();
}

std::string strip_ansi(const std::string& ansi_text) {
  std::string out;
  for (std::size_t i = 0; i < ansi_text.size(); ++i) {
    if (ansi_text[i] == '\x1b' && i + 1 < ansi_text.size() && ansi_text[i + 1] == '[') {
      i += 2;
      while (i < ansi_text.size() && ansi_text[i] != 'm') {
        ++i;
      }
      continue;
    }
    out += ansi_text[i];
  }
  return out;
}

std::string strip_html_to_text(const std::string& html) {
  // Very small extractor: take content inside <pre>...</pre> and drop tags / unescape.
  std::size_t start = html.find("<pre>");
  std::size_t end = html.find("</pre>");
  if (start == std::string::npos || end == std::string::npos || end < start) {
    return "";
  }
  start += 5;
  std::string body = html.substr(start, end - start);

  std::string no_tags;
  for (std::size_t i = 0; i < body.size(); ++i) {
    if (body[i] == '<') {
      while (i < body.size() && body[i] != '>') {
        ++i;
      }
      continue;
    }
    no_tags += body[i];
  }

  std::string out;
  for (std::size_t i = 0; i < no_tags.size(); ++i) {
    if (no_tags[i] == '&') {
      if (no_tags.compare(i, 5, "&amp;") == 0) {
        out += '&';
        i += 4;
      } else if (no_tags.compare(i, 4, "&lt;") == 0) {
        out += '<';
        i += 3;
      } else if (no_tags.compare(i, 4, "&gt;") == 0) {
        out += '>';
        i += 3;
      } else if (no_tags.compare(i, 6, "&quot;") == 0) {
        out += '"';
        i += 5;
      } else {
        out += no_tags[i];
      }
    } else {
      out += no_tags[i];
    }
  }
  return out;
}

}  // namespace bminor
