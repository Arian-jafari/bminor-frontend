#pragma once

#include "common/location.hpp"

#include <memory>
#include <string>
#include <vector>

namespace bminor {

class AstVisitor;

enum class NodeKind {
  Program,
  FuncDecl,
  VarDecl,
  ArrayDecl,
  Param,
  Block,
  IfStmt,
  ForStmt,
  ReturnStmt,
  PrintStmt,
  ExprStmt,
  BinaryExpr,
  UnaryExpr,
  PostfixExpr,
  AssignExpr,
  CallExpr,
  IndexExpr,
  TypeSpec,
  IntLiteral,
  BoolLiteral,
  StringLiteral,
  CharLiteral,
  Identifier,
  ErrorNode,
};

struct AstNode {
  NodeKind kind;
  Location location;
  std::string type_annotation;
  std::size_t end_offset = 0;  // Exclusive end of a statement or block.

  explicit AstNode(NodeKind k) : kind(k) {}
  virtual ~AstNode() = default;

  virtual void accept(AstVisitor& v) = 0;
};

using AstPtr = std::unique_ptr<AstNode>;

class AstVisitor {
 public:
  virtual ~AstVisitor() = default;

  virtual void visit_program(struct Program& n) = 0;
  virtual void visit_func_decl(struct FuncDecl& n) = 0;
  virtual void visit_var_decl(struct VarDecl& n) = 0;
  virtual void visit_array_decl(struct ArrayDecl& n) = 0;
  virtual void visit_param(struct Param& n) = 0;
  virtual void visit_block(struct Block& n) = 0;
  virtual void visit_if_stmt(struct IfStmt& n) = 0;
  virtual void visit_for_stmt(struct ForStmt& n) = 0;
  virtual void visit_return_stmt(struct ReturnStmt& n) = 0;
  virtual void visit_print_stmt(struct PrintStmt& n) = 0;
  virtual void visit_expr_stmt(struct ExprStmt& n) = 0;
  virtual void visit_binary_expr(struct BinaryExpr& n) = 0;
  virtual void visit_unary_expr(struct UnaryExpr& n) = 0;
  virtual void visit_postfix_expr(struct PostfixExpr& n) = 0;
  virtual void visit_assign_expr(struct AssignExpr& n) = 0;
  virtual void visit_call_expr(struct CallExpr& n) = 0;
  virtual void visit_index_expr(struct IndexExpr& n) = 0;
  virtual void visit_type_spec(struct TypeSpec& n) = 0;
  virtual void visit_int_literal(struct IntLiteral& n) = 0;
  virtual void visit_bool_literal(struct BoolLiteral& n) = 0;
  virtual void visit_string_literal(struct StringLiteral& n) = 0;
  virtual void visit_char_literal(struct CharLiteral& n) = 0;
  virtual void visit_identifier(struct Identifier& n) = 0;
  virtual void visit_error_node(struct ErrorNode& n) = 0;
};

struct Program : AstNode {
  std::vector<AstPtr> decls;
  Program() : AstNode(NodeKind::Program) {}
  void accept(AstVisitor& v) override { v.visit_program(*this); }
};

struct TypeSpec : AstNode {
  std::string name;  // integer, boolean, char, string, void, or "array"
  bool is_array = false;
  AstPtr array_size;  // null if param-style array [] or not an array

  TypeSpec() : AstNode(NodeKind::TypeSpec) {}
  void accept(AstVisitor& v) override { v.visit_type_spec(*this); }
};

struct Param : AstNode {
  std::string name;
  AstPtr type;

  Param() : AstNode(NodeKind::Param) {}
  void accept(AstVisitor& v) override { v.visit_param(*this); }
};

struct FuncDecl : AstNode {
  std::string name;
  AstPtr return_type;
  std::vector<AstPtr> params;
  AstPtr body;  // Block, or null for prototype (;)

  FuncDecl() : AstNode(NodeKind::FuncDecl) {}
  void accept(AstVisitor& v) override { v.visit_func_decl(*this); }
};

struct VarDecl : AstNode {
  std::string name;
  AstPtr type;
  AstPtr init;  // optional

  VarDecl() : AstNode(NodeKind::VarDecl) {}
  void accept(AstVisitor& v) override { v.visit_var_decl(*this); }
};

struct ArrayDecl : AstNode {
  std::string name;
  AstPtr size;
  AstPtr element_type;
  std::vector<AstPtr> init_values;  // optional { ... }

  ArrayDecl() : AstNode(NodeKind::ArrayDecl) {}
  void accept(AstVisitor& v) override { v.visit_array_decl(*this); }
};

struct Block : AstNode {
  std::vector<AstPtr> statements;

  Block() : AstNode(NodeKind::Block) {}
  void accept(AstVisitor& v) override { v.visit_block(*this); }
};

struct IfStmt : AstNode {
  AstPtr condition;
  AstPtr then_branch;
  AstPtr else_branch;  // optional

  IfStmt() : AstNode(NodeKind::IfStmt) {}
  void accept(AstVisitor& v) override { v.visit_if_stmt(*this); }
};

struct ForStmt : AstNode {
  AstPtr init;      // optional
  AstPtr condition; // optional
  AstPtr update;    // optional
  AstPtr body;

  ForStmt() : AstNode(NodeKind::ForStmt) {}
  void accept(AstVisitor& v) override { v.visit_for_stmt(*this); }
};

struct ReturnStmt : AstNode {
  AstPtr value;  // optional

  ReturnStmt() : AstNode(NodeKind::ReturnStmt) {}
  void accept(AstVisitor& v) override { v.visit_return_stmt(*this); }
};

struct PrintStmt : AstNode {
  std::vector<AstPtr> args;

  PrintStmt() : AstNode(NodeKind::PrintStmt) {}
  void accept(AstVisitor& v) override { v.visit_print_stmt(*this); }
};

struct ExprStmt : AstNode {
  AstPtr expr;

  ExprStmt() : AstNode(NodeKind::ExprStmt) {}
  void accept(AstVisitor& v) override { v.visit_expr_stmt(*this); }
};

struct BinaryExpr : AstNode {
  Location operator_location;
  std::string op;
  AstPtr left;
  AstPtr right;

  BinaryExpr() : AstNode(NodeKind::BinaryExpr) {}
  void accept(AstVisitor& v) override { v.visit_binary_expr(*this); }
};

struct UnaryExpr : AstNode {
  std::string op;
  AstPtr operand;

  UnaryExpr() : AstNode(NodeKind::UnaryExpr) {}
  void accept(AstVisitor& v) override { v.visit_unary_expr(*this); }
};

struct PostfixExpr : AstNode {
  Location operator_location;
  std::string op;  // ++ or --
  AstPtr operand;

  PostfixExpr() : AstNode(NodeKind::PostfixExpr) {}
  void accept(AstVisitor& v) override { v.visit_postfix_expr(*this); }
};

struct AssignExpr : AstNode {
  Location operator_location;
  AstPtr left;
  AstPtr right;

  AssignExpr() : AstNode(NodeKind::AssignExpr) {}
  void accept(AstVisitor& v) override { v.visit_assign_expr(*this); }
};

struct CallExpr : AstNode {
  AstPtr callee;
  std::vector<AstPtr> args;

  CallExpr() : AstNode(NodeKind::CallExpr) {}
  void accept(AstVisitor& v) override { v.visit_call_expr(*this); }
};

struct IndexExpr : AstNode {
  AstPtr array;
  AstPtr index;

  IndexExpr() : AstNode(NodeKind::IndexExpr) {}
  void accept(AstVisitor& v) override { v.visit_index_expr(*this); }
};

struct IntLiteral : AstNode {
  std::string value;

  IntLiteral() : AstNode(NodeKind::IntLiteral) {}
  void accept(AstVisitor& v) override { v.visit_int_literal(*this); }
};

struct BoolLiteral : AstNode {
  bool value = false;

  BoolLiteral() : AstNode(NodeKind::BoolLiteral) {}
  void accept(AstVisitor& v) override { v.visit_bool_literal(*this); }
};

struct StringLiteral : AstNode {
  std::string value;  // raw lexeme including quotes

  StringLiteral() : AstNode(NodeKind::StringLiteral) {}
  void accept(AstVisitor& v) override { v.visit_string_literal(*this); }
};

struct CharLiteral : AstNode {
  std::string value;  // raw lexeme including quotes

  CharLiteral() : AstNode(NodeKind::CharLiteral) {}
  void accept(AstVisitor& v) override { v.visit_char_literal(*this); }
};

struct Identifier : AstNode {
  std::string name;

  Identifier() : AstNode(NodeKind::Identifier) {}
  void accept(AstVisitor& v) override { v.visit_identifier(*this); }
};

struct ErrorNode : AstNode {
  std::string message;

  ErrorNode() : AstNode(NodeKind::ErrorNode) {}
  void accept(AstVisitor& v) override { v.visit_error_node(*this); }
};

std::string dump_ast(const AstNode& root);

}  // namespace bminor
