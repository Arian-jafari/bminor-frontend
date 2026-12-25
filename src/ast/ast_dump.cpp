#include "ast/ast.hpp"

#include <sstream>

namespace bminor {
namespace {

struct DumpVisitor : AstVisitor {
  std::ostringstream out;
  int indent = 0;

  void line(const std::string& text) {
    for (int i = 0; i < indent; ++i) {
      out << "  ";
    }
    out << text << '\n';
  }

  void child(AstNode* n) {
    if (!n) {
      line("<null>");
      return;
    }
    ++indent;
    n->accept(*this);
    --indent;
  }

  void visit_program(Program& n) override {
    line("Program");
    for (auto& d : n.decls) {
      child(d.get());
    }
  }

  void visit_func_decl(FuncDecl& n) override {
    line("FuncDecl name=" + n.name);
    line("  return_type:");
    child(n.return_type.get());
    line("  params:");
    for (auto& p : n.params) {
      child(p.get());
    }
    line("  body:");
    child(n.body.get());
  }

  void visit_var_decl(VarDecl& n) override {
    line("VarDecl name=" + n.name);
    child(n.type.get());
    if (n.init) {
      line("  init:");
      child(n.init.get());
    }
  }

  void visit_array_decl(ArrayDecl& n) override {
    line("ArrayDecl name=" + n.name);
    line("  size:");
    child(n.size.get());
    line("  element_type:");
    child(n.element_type.get());
    if (!n.init_values.empty()) {
      line("  init:");
      for (auto& v : n.init_values) {
        child(v.get());
      }
    }
  }

  void visit_param(Param& n) override {
    line("Param name=" + n.name);
    child(n.type.get());
  }

  void visit_block(Block& n) override {
    line("Block");
    for (auto& s : n.statements) {
      child(s.get());
    }
  }

  void visit_if_stmt(IfStmt& n) override {
    line("IfStmt");
    line("  cond:");
    child(n.condition.get());
    line("  then:");
    child(n.then_branch.get());
    if (n.else_branch) {
      line("  else:");
      child(n.else_branch.get());
    }
  }

  void visit_for_stmt(ForStmt& n) override {
    line("ForStmt");
    line("  init:");
    child(n.init.get());
    line("  cond:");
    child(n.condition.get());
    line("  update:");
    child(n.update.get());
    line("  body:");
    child(n.body.get());
  }

  void visit_return_stmt(ReturnStmt& n) override {
    line("ReturnStmt");
    if (n.value) {
      child(n.value.get());
    }
  }

  void visit_print_stmt(PrintStmt& n) override {
    line("PrintStmt");
    for (auto& a : n.args) {
      child(a.get());
    }
  }

  void visit_expr_stmt(ExprStmt& n) override {
    line("ExprStmt");
    child(n.expr.get());
  }

  void visit_binary_expr(BinaryExpr& n) override {
    line("BinaryExpr op=" + n.op);
    child(n.left.get());
    child(n.right.get());
  }

  void visit_unary_expr(UnaryExpr& n) override {
    line("UnaryExpr op=" + n.op);
    child(n.operand.get());
  }

  void visit_postfix_expr(PostfixExpr& n) override {
    line("PostfixExpr op=" + n.op);
    child(n.operand.get());
  }

  void visit_assign_expr(AssignExpr& n) override {
    line("AssignExpr");
    child(n.left.get());
    child(n.right.get());
  }

  void visit_call_expr(CallExpr& n) override {
    line("CallExpr");
    child(n.callee.get());
    for (auto& a : n.args) {
      child(a.get());
    }
  }

  void visit_index_expr(IndexExpr& n) override {
    line("IndexExpr");
    child(n.array.get());
    child(n.index.get());
  }

  void visit_type_spec(TypeSpec& n) override {
    if (n.is_array) {
      line("TypeSpec array of " + n.name);
      if (n.array_size) {
        child(n.array_size.get());
      }
    } else {
      line("TypeSpec " + n.name);
    }
  }

  void visit_int_literal(IntLiteral& n) override { line("IntLiteral " + n.value); }

  void visit_bool_literal(BoolLiteral& n) override {
    line(std::string("BoolLiteral ") + (n.value ? "true" : "false"));
  }

  void visit_string_literal(StringLiteral& n) override { line("StringLiteral " + n.value); }

  void visit_char_literal(CharLiteral& n) override { line("CharLiteral " + n.value); }

  void visit_identifier(Identifier& n) override { line("Identifier " + n.name); }

  void visit_error_node(ErrorNode& n) override { line("ErrorNode " + n.message); }
};

}  // namespace

std::string dump_ast(const AstNode& root) {
  DumpVisitor v;
  const_cast<AstNode&>(root).accept(v);
  return v.out.str();
}

}  // namespace bminor
