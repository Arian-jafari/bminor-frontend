#include "parser/parser.hpp"

#include <utility>

namespace bminor {

Parser::Parser(std::vector<Token> tokens, Diagnostics& diagnostics)
    : tokens_(std::move(tokens)), diagnostics_(diagnostics) {
  skip_comments();
}

// ---------- token helpers ----------

void Parser::skip_comments() {
  while (!at_end() && tokens_[current_].type == TokenType::Comment) {
    ++current_;
  }
}

bool Parser::at_end() const {
  return current_ >= tokens_.size() || tokens_[current_].type == TokenType::EndOfFile;
}

const Token& Parser::peek(std::size_t ahead) const {
  std::size_t i = current_;
  std::size_t seen = 0;
  while (i < tokens_.size()) {
    if (tokens_[i].type == TokenType::Comment) {
      ++i;
      continue;
    }
    if (seen == ahead) {
      return tokens_[i];
    }
    ++seen;
    ++i;
  }
  return tokens_.back();
}

const Token& Parser::previous() const {
  std::size_t i = current_;
  while (i > 0) {
    --i;
    if (tokens_[i].type != TokenType::Comment) {
      return tokens_[i];
    }
  }
  return tokens_.front();
}

bool Parser::check(TokenType type) const { return !at_end() && peek().type == type; }

bool Parser::check_ahead(TokenType type, std::size_t ahead) const {
  return peek(ahead).type == type;
}

const Token& Parser::advance() {
  if (!at_end()) {
    // move past current non-comment token
    while (current_ < tokens_.size() && tokens_[current_].type == TokenType::Comment) {
      ++current_;
    }
    if (current_ < tokens_.size() && tokens_[current_].type != TokenType::EndOfFile) {
      ++current_;
    }
    skip_comments();
  }
  return previous();
}

bool Parser::match(TokenType type) {
  if (!check(type)) {
    return false;
  }
  advance();
  return true;
}

bool Parser::expect(TokenType type, const std::string& what) {
  if (match(type)) {
    return true;
  }
  error_at(peek(), "expected " + what + ", got " + std::string(to_string(peek().type)));
  return false;
}

bool Parser::is_decl_start() const {
  return check(TokenType::Identifier) && check_ahead(TokenType::Colon, 1);
}

void Parser::error_at(const Token& tok, const std::string& message) {
  diagnostics_.error(tok.location, message);
}

void Parser::synchronize() {
  // Always make progress.
  if (!at_end()) {
    advance();
  }
  while (!at_end()) {
    if (previous().type == TokenType::Semicolon || previous().type == TokenType::RBrace) {
      return;
    }
    switch (peek().type) {
      case TokenType::KwIf:
      case TokenType::KwFor:
      case TokenType::KwReturn:
      case TokenType::KwPrint:
      case TokenType::RBrace:
        return;
      default:
        advance();
        break;
    }
  }
}

AstPtr Parser::error_node(const std::string& message, const Token& tok) {
  auto n = std::make_unique<ErrorNode>();
  n->message = message;
  n->location = tok.location;
  return n;
}

// ---------- program / declarations ----------

std::unique_ptr<Program> Parser::parse_program() {
  auto program = std::make_unique<Program>();
  if (!tokens_.empty()) {
    program->location = tokens_.front().location;
  }

  while (!at_end()) {
    if (is_decl_start()) {
      program->decls.push_back(parse_decl());
    } else {
      if (!check(TokenType::Invalid)) {
        error_at(peek(), "expected declaration, got " + std::string(to_string(peek().type)));
      }
      program->decls.push_back(error_node("bad top-level token", peek()));
      synchronize();
    }
  }
  return program;
}

AstPtr Parser::parse_decl() {
  Token name_tok = peek();
  advance();  // IDENT
  expect(TokenType::Colon, "':'");

  if (check(TokenType::KwFunction)) {
    return parse_function_tail(name_tok.lexeme, name_tok.location);
  }
  return parse_var_or_array_tail(name_tok.lexeme, name_tok.location);
}

AstPtr Parser::parse_function_tail(std::string name, const Location& loc) {
  auto fn = std::make_unique<FuncDecl>();
  fn->name = std::move(name);
  fn->location = loc;

  expect(TokenType::KwFunction, "'function'");
  fn->return_type = parse_type();

  // expect '(' — if missing before '{', insert virtually
  if (!check(TokenType::LParen)) {
    if (check(TokenType::LBrace) || check(TokenType::Assign) || check(TokenType::Semicolon)) {
      error_at(peek(), "expected '(', got " + std::string(to_string(peek().type)));
    } else {
      expect(TokenType::LParen, "'('");
    }
  } else {
    advance();
  }

  if (!check(TokenType::RParen) && !check(TokenType::Semicolon) && !check(TokenType::Assign) &&
      !check(TokenType::LBrace)) {
    fn->params.push_back(parse_param());
    while (match(TokenType::Comma)) {
      fn->params.push_back(parse_param());
    }
  }

  // missing ')' before '{' or '=' : report and continue (insertion)
  if (!check(TokenType::RParen)) {
    if (check(TokenType::LBrace) || check(TokenType::Assign) || check(TokenType::Semicolon)) {
      error_at(peek(), "expected ')', got " + std::string(to_string(peek().type)));
    } else {
      expect(TokenType::RParen, "')'");
    }
  } else {
    advance();
  }

  if (match(TokenType::Assign)) {
    fn->body = parse_block();
  } else {
    expect(TokenType::Semicolon, "';' or '='");
  }
  fn->end_offset = fn->body ? fn->body->end_offset
                            : previous().location.offset + previous().location.length;
  return fn;
}

AstPtr Parser::parse_var_or_array_tail(std::string name, const Location& loc) {
  if (match(TokenType::KwArray)) {
    auto arr = std::make_unique<ArrayDecl>();
    arr->name = std::move(name);
    arr->location = loc;
    expect(TokenType::LBracket, "'['");
    if (!check(TokenType::RBracket)) {
      arr->size = parse_expr();
    } else {
      error_at(peek(), "array size required outside function parameters");
    }
    expect(TokenType::RBracket, "']'");
    arr->element_type = parse_type();
    if (match(TokenType::Assign)) {
      expect(TokenType::LBrace, "'{'");
      if (!check(TokenType::RBrace)) {
        arr->init_values.push_back(parse_expr());
        while (match(TokenType::Comma)) {
          arr->init_values.push_back(parse_expr());
        }
      }
      expect(TokenType::RBrace, "'}'");
    }
    expect(TokenType::Semicolon, "';'");
    return arr;
  }

  auto var = std::make_unique<VarDecl>();
  var->name = std::move(name);
  var->location = loc;
  var->type = parse_type();
  if (match(TokenType::Assign)) {
    var->init = parse_expr();
  }
  expect(TokenType::Semicolon, "';'");
  return var;
}

AstPtr Parser::parse_param() {
  auto p = std::make_unique<Param>();
  if (!check(TokenType::Identifier)) {
    error_at(peek(), "expected parameter name");
    return error_node("bad param", peek());
  }
  p->name = peek().lexeme;
  p->location = peek().location;
  advance();
  expect(TokenType::Colon, "':'");
  p->type = parse_param_type();
  return p;
}

AstPtr Parser::parse_type() {
  auto t = std::make_unique<TypeSpec>();
  t->location = peek().location;
  if (match(TokenType::KwInteger)) {
    t->name = "integer";
  } else if (match(TokenType::KwBoolean)) {
    t->name = "boolean";
  } else if (match(TokenType::KwChar)) {
    t->name = "char";
  } else if (match(TokenType::KwString)) {
    t->name = "string";
  } else if (match(TokenType::KwVoid)) {
    t->name = "void";
  } else {
    error_at(peek(), "expected type name");
    t->name = "?";
  }
  return t;
}

AstPtr Parser::parse_param_type() {
  if (match(TokenType::KwArray)) {
    auto t = std::make_unique<TypeSpec>();
    t->location = previous().location;
    t->is_array = true;
    expect(TokenType::LBracket, "'['");
    // size optional in parameters: array [] integer
    if (!check(TokenType::RBracket)) {
      t->array_size = parse_expr();
    }
    expect(TokenType::RBracket, "']'");
    // element type keyword
    if (match(TokenType::KwInteger)) {
      t->name = "integer";
    } else if (match(TokenType::KwBoolean)) {
      t->name = "boolean";
    } else if (match(TokenType::KwChar)) {
      t->name = "char";
    } else if (match(TokenType::KwString)) {
      t->name = "string";
    } else if (match(TokenType::KwVoid)) {
      t->name = "void";
    } else {
      error_at(peek(), "expected element type");
      t->name = "?";
    }
    return t;
  }
  return parse_type();
}

// ---------- statements ----------

AstPtr Parser::parse_stmt() {
  auto stmt = parse_statement_body();
  stmt->end_offset = previous().location.offset + previous().location.length;
  if (at_end() && previous().type != TokenType::RBrace && previous().type != TokenType::Semicolon) {
    stmt->end_offset = peek().location.offset + 1;
  }
  return stmt;
}

AstPtr Parser::parse_statement_body() {
  if (check(TokenType::LBrace)) {
    return parse_block();
  }
  if (check(TokenType::KwIf)) {
    return parse_if();
  }
  if (check(TokenType::KwFor)) {
    return parse_for();
  }
  if (check(TokenType::KwReturn)) {
    return parse_return();
  }
  if (check(TokenType::KwPrint)) {
    return parse_print();
  }
  if (is_decl_start()) {
    return parse_decl();
  }

  // expression statement
  auto stmt = std::make_unique<ExprStmt>();
  stmt->location = peek().location;
  stmt->expr = parse_expr();
  expect(TokenType::Semicolon, "';'");
  return stmt;
}

AstPtr Parser::parse_block() {
  auto block = std::make_unique<Block>();
  block->location = peek().location;
  expect(TokenType::LBrace, "'{'");
  while (!at_end() && !check(TokenType::RBrace)) {
    // Recover if a statement fails badly.
    std::size_t before = current_;
    AstPtr s = parse_stmt();
    block->statements.push_back(std::move(s));
    if (current_ == before && !at_end()) {
      // parse_stmt made no progress — force sync
      error_at(peek(), "unexpected token in block");
      synchronize();
    }
  }
  block->end_offset = peek().location.offset + (at_end() ? 1 : peek().location.length);
  expect(TokenType::RBrace, "'}'");
  return block;
}

AstPtr Parser::parse_if() {
  auto node = std::make_unique<IfStmt>();
  node->location = peek().location;
  expect(TokenType::KwIf, "'if'");
  expect(TokenType::LParen, "'('");
  node->condition = parse_expr();
  // missing ')' before statement: insert
  if (!check(TokenType::RParen)) {
    error_at(peek(), "expected ')', got " + std::string(to_string(peek().type)));
  } else {
    advance();
  }
  node->then_branch = parse_stmt();
  // dangling-else: bind else to nearest if
  if (match(TokenType::KwElse)) {
    node->else_branch = parse_stmt();
  }
  return node;
}

AstPtr Parser::parse_for() {
  auto node = std::make_unique<ForStmt>();
  node->location = peek().location;
  expect(TokenType::KwFor, "'for'");
  expect(TokenType::LParen, "'('");

  if (!check(TokenType::Semicolon)) {
    if (is_decl_start()) {
      // for (i: integer = 0; ...) — parse like a var decl but without requiring
      // a trailing path through parse_decl's array/function forms only.
      Token name_tok = peek();
      advance();
      expect(TokenType::Colon, "':'");
      auto var = std::make_unique<VarDecl>();
      var->name = name_tok.lexeme;
      var->location = name_tok.location;
      var->type = parse_type();
      if (match(TokenType::Assign)) {
        var->init = parse_expr();
      }
      // no semicolon here; for-header consumes it below
      node->init = std::move(var);
    } else {
      node->init = parse_expr();
    }
  }
  expect(TokenType::Semicolon, "';'");

  if (!check(TokenType::Semicolon)) {
    node->condition = parse_expr();
  }
  expect(TokenType::Semicolon, "';'");

  if (!check(TokenType::RParen)) {
    node->update = parse_expr();
  }
  if (!check(TokenType::RParen)) {
    error_at(peek(), "expected ')', got " + std::string(to_string(peek().type)));
  } else {
    advance();
  }

  node->body = parse_stmt();
  return node;
}

AstPtr Parser::parse_return() {
  auto node = std::make_unique<ReturnStmt>();
  node->location = peek().location;
  expect(TokenType::KwReturn, "'return'");
  if (!check(TokenType::Semicolon)) {
    node->value = parse_expr();
  }
  expect(TokenType::Semicolon, "';'");
  return node;
}

AstPtr Parser::parse_print() {
  auto node = std::make_unique<PrintStmt>();
  node->location = peek().location;
  expect(TokenType::KwPrint, "'print'");
  node->args.push_back(parse_expr());
  while (match(TokenType::Comma)) {
    node->args.push_back(parse_expr());
  }
  expect(TokenType::Semicolon, "';'");
  return node;
}

// ---------- expressions ----------

AstPtr Parser::parse_expr() { return parse_assignment(); }

AstPtr Parser::parse_assignment() {
  AstPtr left = parse_logic_or();
  if (match(TokenType::Assign)) {
    auto node = std::make_unique<AssignExpr>();
    node->operator_location = previous().location;
    node->location = left->location;
    node->left = std::move(left);
    node->right = parse_assignment();  // right-associative
    return node;
  }
  return left;
}

AstPtr Parser::parse_logic_or() {
  AstPtr left = parse_logic_and();
  while (match(TokenType::PipePipe)) {
    auto node = std::make_unique<BinaryExpr>();
    node->operator_location = previous().location;
    node->op = "||";
    node->location = left->location;
    node->left = std::move(left);
    node->right = parse_logic_and();
    left = std::move(node);
  }
  return left;
}

AstPtr Parser::parse_logic_and() {
  AstPtr left = parse_comparison();
  while (match(TokenType::AmpAmp)) {
    auto node = std::make_unique<BinaryExpr>();
    node->operator_location = previous().location;
    node->op = "&&";
    node->location = left->location;
    node->left = std::move(left);
    node->right = parse_comparison();
    left = std::move(node);
  }
  return left;
}

AstPtr Parser::parse_comparison() {
  AstPtr left = parse_term();
  for (;;) {
    std::string op;
    if (match(TokenType::EqualEqual)) {
      op = "==";
    } else if (match(TokenType::BangEqual)) {
      op = "!=";
    } else if (match(TokenType::Less)) {
      op = "<";
    } else if (match(TokenType::LessEqual)) {
      op = "<=";
    } else if (match(TokenType::Greater)) {
      op = ">";
    } else if (match(TokenType::GreaterEqual)) {
      op = ">=";
    } else {
      break;
    }
    auto node = std::make_unique<BinaryExpr>();
    node->operator_location = previous().location;
    node->op = op;
    node->location = left->location;
    node->left = std::move(left);
    node->right = parse_term();
    left = std::move(node);
  }
  return left;
}

AstPtr Parser::parse_term() {
  AstPtr left = parse_factor();
  while (check(TokenType::Plus) || check(TokenType::Minus)) {
    std::string op = check(TokenType::Plus) ? "+" : "-";
    advance();
    auto node = std::make_unique<BinaryExpr>();
    node->operator_location = previous().location;
    node->op = op;
    node->location = left->location;
    node->left = std::move(left);
    node->right = parse_factor();
    left = std::move(node);
  }
  return left;
}

AstPtr Parser::parse_factor() {
  AstPtr left = parse_unary();
  while (check(TokenType::Star) || check(TokenType::Slash) || check(TokenType::Percent)) {
    std::string op;
    if (check(TokenType::Star)) {
      op = "*";
    } else if (check(TokenType::Slash)) {
      op = "/";
    } else {
      op = "%";
    }
    advance();
    auto node = std::make_unique<BinaryExpr>();
    node->operator_location = previous().location;
    node->op = op;
    node->location = left->location;
    node->left = std::move(left);
    node->right = parse_unary();
    left = std::move(node);
  }
  return left;
}

AstPtr Parser::parse_unary() {
  if (check(TokenType::Bang) || check(TokenType::Minus)) {
    auto node = std::make_unique<UnaryExpr>();
    node->location = peek().location;
    node->op = check(TokenType::Bang) ? "!" : "-";
    advance();
    node->operand = parse_unary();
    return node;
  }
  return parse_power();
}

AstPtr Parser::parse_power() {
  AstPtr base = parse_postfix();
  if (match(TokenType::Caret)) {
    auto node = std::make_unique<BinaryExpr>();
    node->operator_location = previous().location;
    node->op = "^";
    node->location = base->location;
    node->left = std::move(base);
    // right-associative: exponent is unary-level on the right
    node->right = parse_unary();
    return node;
  }
  return base;
}

AstPtr Parser::parse_postfix() {
  AstPtr expr = parse_primary();
  for (;;) {
    if (match(TokenType::PlusPlus)) {
      auto node = std::make_unique<PostfixExpr>();
      node->operator_location = previous().location;
      node->op = "++";
      node->location = expr->location;
      node->operand = std::move(expr);
      expr = std::move(node);
    } else if (match(TokenType::MinusMinus)) {
      auto node = std::make_unique<PostfixExpr>();
      node->operator_location = previous().location;
      node->op = "--";
      node->location = expr->location;
      node->operand = std::move(expr);
      expr = std::move(node);
    } else if (match(TokenType::LParen)) {
      auto node = std::make_unique<CallExpr>();
      node->location = expr->location;
      node->callee = std::move(expr);
      if (!check(TokenType::RParen)) {
        node->args.push_back(parse_expr());
        while (match(TokenType::Comma)) {
          node->args.push_back(parse_expr());
        }
      }
      expect(TokenType::RParen, "')'");
      expr = std::move(node);
    } else if (match(TokenType::LBracket)) {
      auto node = std::make_unique<IndexExpr>();
      node->location = expr->location;
      node->array = std::move(expr);
      node->index = parse_expr();
      expect(TokenType::RBracket, "']'");
      expr = std::move(node);
    } else {
      break;
    }
  }
  return expr;
}

AstPtr Parser::parse_primary() {
  Token tok = peek();

  if (match(TokenType::Integer)) {
    auto n = std::make_unique<IntLiteral>();
    n->value = tok.lexeme;
    n->location = tok.location;
    return n;
  }
  if (match(TokenType::BoolLiteral)) {
    auto n = std::make_unique<BoolLiteral>();
    n->value = (tok.lexeme == "true");
    n->location = tok.location;
    return n;
  }
  if (match(TokenType::String)) {
    auto n = std::make_unique<StringLiteral>();
    n->value = tok.lexeme;
    n->location = tok.location;
    return n;
  }
  if (match(TokenType::Char)) {
    auto n = std::make_unique<CharLiteral>();
    n->value = tok.lexeme;
    n->location = tok.location;
    return n;
  }
  if (match(TokenType::Identifier)) {
    auto n = std::make_unique<Identifier>();
    n->name = tok.lexeme;
    n->location = tok.location;
    return n;
  }
  if (match(TokenType::LParen)) {
    AstPtr e = parse_expr();
    expect(TokenType::RParen, "')'");
    return e;
  }

  if (tok.type != TokenType::Invalid) {
    error_at(tok, "expected expression, got " + std::string(to_string(tok.type)));
  }
  // Leave delimiters for the enclosing production.
  if (!at_end() && !check(TokenType::Semicolon) && !check(TokenType::Comma) &&
      !check(TokenType::RParen) && !check(TokenType::RBracket) && !check(TokenType::RBrace)) {
    advance();
  }
  return error_node("expected expression", tok);
}

}  // namespace bminor
