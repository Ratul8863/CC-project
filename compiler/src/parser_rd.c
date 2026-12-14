/*
 * parser_rd.c — Recursive-descent parser for C Minor (default parse_file entry).
 */
#include "parser.h"

#include "compiler.h"

#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define CMINOR_WEAK
#else
#define CMINOR_WEAK __attribute__((weak))
#endif

static void *xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p && n) {
    abort();
  }
  return p;
}

static char *xstrdup(const char *s) {
  if (!s) {
    return NULL;
  }
  size_t n = strlen(s) + 1;
  char *copy = xmalloc(n);
  memcpy(copy, s, n);
  return copy;
}

static Span span_from_token(const Token *t) {
  return span_single_token(t->path ? t->path : "", t->line, t->col, t->end_col);
}

static Span span_between_tokens(const Token *a, const Token *b) {
  const char *path = a->path ? a->path : (b->path ? b->path : "");
  return span_between(path, a->line, a->col, b->line, b->end_col);
}

typedef struct {
  External *data;
  size_t count;
  size_t capacity;
} ExternalList;

typedef struct {
  Param *data;
  size_t count;
  size_t capacity;
} ParamList;

typedef struct {
  BlockItem *data;
  size_t count;
  size_t capacity;
} BlockItemList;

typedef struct {
  Expr **data;
  size_t count;
  size_t capacity;
} ExprList;

static void ext_push(ExternalList *list, External ext) {
  if (list->count == list->capacity) {
    size_t nc = list->capacity ? list->capacity * 2 : 8;
    list->data = realloc(list->data, nc * sizeof(External));
    if (!list->data) {
      abort();
    }
    list->capacity = nc;
  }
  list->data[list->count++] = ext;
}

static void param_push(ParamList *list, Param p) {
  if (list->count == list->capacity) {
    size_t nc = list->capacity ? list->capacity * 2 : 4;
    list->data = realloc(list->data, nc * sizeof(Param));
    if (!list->data) {
      abort();
    }
    list->capacity = nc;
  }
  list->data[list->count++] = p;
}

static void block_item_push(BlockItemList *list, BlockItem item) {
  if (list->count == list->capacity) {
    size_t nc = list->capacity ? list->capacity * 2 : 8;
    list->data = realloc(list->data, nc * sizeof(BlockItem));
    if (!list->data) {
      abort();
    }
    list->capacity = nc;
  }
  list->data[list->count++] = item;
}

static void expr_push(ExprList *list, Expr *expr) {
  if (list->count == list->capacity) {
    size_t nc = list->capacity ? list->capacity * 2 : 4;
    list->data = realloc(list->data, nc * sizeof(Expr *));
    if (!list->data) {
      abort();
    }
    list->capacity = nc;
  }
  list->data[list->count++] = expr;
}

static const Token *at(ParserState *ps) {
  if (ps->current >= ps->token_count) {
    return &ps->tokens[ps->token_count - 1];
  }
  return &ps->tokens[ps->current];
}

static const Token *prev(ParserState *ps) {
  if (ps->current == 0) {
    return &ps->tokens[0];
  }
  return &ps->tokens[ps->current - 1];
}

static bool check(ParserState *ps, TokenKind kind) {
  return at(ps)->kind == kind;
}

static bool check_any(ParserState *ps, const TokenKind *kinds, size_t n) {
  TokenKind k = at(ps)->kind;
  for (size_t i = 0; i < n; i++) {
    if (k == kinds[i]) {
      return true;
    }
  }
  return false;
}

static const Token *advance(ParserState *ps) {
  const Token *tok = at(ps);
  if (tok->kind != TOK_EOF) {
    ps->current++;
  }
  return tok;
}

static bool match(ParserState *ps, TokenKind kind) {
  if (check(ps, kind)) {
    advance(ps);
    return true;
  }
  return false;
}

static const Token *expect(ParserState *ps, TokenKind kind, const char *msg) {
  if (check(ps, kind)) {
    return advance(ps);
  }
  const Token *t = at(ps);
  diag_error(ps->bag, DIAG_SYNTAX_ERROR, msg, ps->path, t->line, t->col);
  return NULL;
}

static void synchronize_external(ParserState *ps) {
  while (!check(ps, TOK_EOF)) {
    if (check(ps, TOK_INT) || check(ps, TOK_VOID)) {
      return;
    }
    if (match(ps, TOK_SEMI) || match(ps, TOK_RBRACE)) {
      return;
    }
    advance(ps);
  }
}

static void synchronize_stmt(ParserState *ps) {
  if (!check(ps, TOK_EOF)) {
    if (match(ps, TOK_SEMI)) {
      return;
    }
    advance(ps);
  }
  static const TokenKind sync_kinds[] = {TOK_SEMI, TOK_IF, TOK_WHILE, TOK_FOR, TOK_BREAK,
                                         TOK_CONTINUE, TOK_RETURN, TOK_RBRACE, TOK_INT};
  while (!check(ps, TOK_EOF)) {
    if (check(ps, TOK_SEMI)) {
      advance(ps);
      return;
    }
  again:
    for (size_t i = 0; i < sizeof(sync_kinds) / sizeof(sync_kinds[0]); i++) {
      if (check(ps, sync_kinds[i])) {
        return;
      }
    }
    advance(ps);
    if (check(ps, TOK_EOF)) {
      return;
    }
    goto again;
  }
}

static CmType parse_return_type(const Token *tok) {
  return tok->kind == TOK_VOID ? CM_TYPE_VOID : CM_TYPE_INT;
}

static ParamList parse_param_list(ParserState *ps, bool is_definition, bool *out_void_params);
static Block *parse_block(ParserState *ps);
static LocalDecl *parse_local_decl(ParserState *ps);
static Stmt *parse_statement(ParserState *ps);
static Expr *parse_assignment_expr(ParserState *ps);
static Span merge_spans(const Span *a, const Span *b);

static BinaryOp binop_from_token(TokenKind kind) {
  switch (kind) {
  case TOK_PLUS:
    return BIN_ADD;
  case TOK_MINUS:
    return BIN_SUB;
  case TOK_STAR:
    return BIN_MUL;
  case TOK_SLASH:
    return BIN_DIV;
  case TOK_PERCENT:
    return BIN_MOD;
  case TOK_LT:
    return BIN_LT;
  case TOK_LE:
    return BIN_LE;
  case TOK_GT:
    return BIN_GT;
  case TOK_GE:
    return BIN_GE;
  case TOK_EQ:
    return BIN_EQ;
  case TOK_NE:
    return BIN_NE;
  case TOK_AND:
    return BIN_AND;
  case TOK_OR:
    return BIN_OR;
  default:
    return BIN_ADD;
  }
}

static UnaryOp unaryop_from_token(TokenKind kind) {
  switch (kind) {
  case TOK_PLUS:
    return UNARY_PLUS;
  case TOK_MINUS:
    return UNARY_MINUS;
  case TOK_NOT:
    return UNARY_NOT;
  default:
    return UNARY_PLUS;
  }
}

static ParamList parse_param_list(ParserState *ps, bool is_definition, bool *out_void_params) {
  ParamList pl = {0};
  *out_void_params = false;

  if (check(ps, TOK_VOID)) {
    if (ps->current + 1 < ps->token_count && ps->tokens[ps->current + 1].kind == TOK_RPAREN) {
      advance(ps);
      *out_void_params = true;
      return pl;
    }
    const Token *t = at(ps);
    diag_error(ps->bag, DIAG_SYNTAX_ERROR, "'void' must be the only parameter marker", ps->path, t->line,
               t->col);
    advance(ps);
    *out_void_params = true;
    return pl;
  }

  if (check(ps, TOK_RPAREN)) {
    const Token *t = at(ps);
    diag_error(ps->bag, DIAG_SYNTAX_ERROR, "empty parameter list must be written as (void)", ps->path,
               t->line, t->col);
    *out_void_params = true;
    return pl;
  }

  while (!check(ps, TOK_EOF)) {
    const Token *start = at(ps);
    if (!expect(ps, TOK_INT, "expected 'int' in parameter")) {
      break;
    }
    char *pname = NULL;
    if (check(ps, TOK_IDENT)) {
      pname = xstrdup(advance(ps)->lexeme);
    } else if (is_definition) {
      const Token *t = at(ps);
      diag_error(ps->bag, DIAG_SYNTAX_ERROR, "parameter name required", ps->path, t->line, t->col);
    }
    const Token *end = prev(ps);
    Param p;
    p.span = span_between_tokens(start, end);
    p.name = pname;
    param_push(&pl, p);

    if (!match(ps, TOK_COMMA)) {
      break;
    }
    if (pl.count >= CMINOR_MAX_PARAMS) {
      const Token *t = at(ps);
      diag_error(ps->bag, DIAG_UNSUPPORTED_FEATURE, "more than 6 parameters are not supported", ps->path,
                 t->line, t->col);
      break;
    }
  }

  if (pl.count > CMINOR_MAX_PARAMS && pl.count > 0) {
    diag_error(ps->bag, DIAG_UNSUPPORTED_FEATURE, "functions may have at most 6 parameters", ps->path,
               pl.data[0].span.start_line, pl.data[0].span.start_col);
  }
  *out_void_params = false;
  return pl;
}

static Expr *parse_logical_or(ParserState *ps);
static Expr *parse_logical_and(ParserState *ps);
static Expr *parse_equality(ParserState *ps);
static Expr *parse_relational(ParserState *ps);
static Expr *parse_additive(ParserState *ps);
static Expr *parse_multiplicative(ParserState *ps);
static Expr *parse_unary(ParserState *ps);
static Expr *parse_primary(ParserState *ps);

static External parse_external(ParserState *ps) {
  External ext;
  memset(&ext, 0, sizeof(ext));

  if (!check(ps, TOK_INT) && !check(ps, TOK_VOID)) {
    const Token *t = at(ps);
    diag_error(ps->bag, DIAG_SYNTAX_ERROR, "expected function declaration or definition", ps->path,
               t->line, t->col);
    advance(ps);
    return ext;
  }

  const Token *start = at(ps);
  const Token *ret_tok = advance(ps);
  CmType ret_ty = parse_return_type(ret_tok);
  const Token *name_tok = expect(ps, TOK_IDENT, "expected function name");
  if (!name_tok) {
    return ext;
  }
  if (!expect(ps, TOK_LPAREN, "expected '(' after function name")) {
    return ext;
  }

  bool is_void_params = false;
  ParamList pl = parse_param_list(ps, false, &is_void_params);
  if (!expect(ps, TOK_RPAREN, "expected ')' after parameter list")) {
    for (size_t i = 0; i < pl.count; i++) {
      free(pl.data[i].name);
    }
    free(pl.data);
    return ext;
  }

  if (match(ps, TOK_SEMI)) {
    FuncDecl *decl = xmalloc(sizeof(*decl));
    decl->return_type = ret_ty;
    decl->name = xstrdup(name_tok->lexeme);
    decl->params = pl.data;
    decl->param_count = pl.count;
    decl->is_void_params = is_void_params;
    decl->span = span_between_tokens(start, prev(ps));
    ext.kind = EXT_FUNC_DECL;
    ext.span = decl->span;
    ext.as.func_decl = decl;
    return ext;
  }

  for (size_t i = 0; i < pl.count; i++) {
    if (!is_void_params && pl.data[i].name == NULL) {
      diag_error(ps->bag, DIAG_SYNTAX_ERROR, "parameter name required in function definition", ps->path,
                 pl.data[i].span.start_line, pl.data[i].span.start_col);
      for (size_t j = 0; j < pl.count; j++) {
        free(pl.data[j].name);
      }
      free(pl.data);
      return ext;
    }
  }

  Block *body = parse_block(ps);
  if (!body) {
    for (size_t i = 0; i < pl.count; i++) {
      free(pl.data[i].name);
    }
    free(pl.data);
    return ext;
  }

  FuncDef *def = xmalloc(sizeof(*def));
  def->return_type = ret_ty;
  def->name = xstrdup(name_tok->lexeme);
  def->params = pl.data;
  def->param_count = pl.count;
  def->is_void_params = is_void_params;
  def->body = body;
  def->span = span_between(start->path, start->line, start->col, body->span.end_line, body->span.end_col);
  ext.kind = EXT_FUNC_DEF;
  ext.span = def->span;
  ext.as.func_def = def;
  return ext;
}

static Expr *parse_assignment_expr(ParserState *ps) {
  Expr *left = parse_logical_or(ps);
  if (!left) {
    return NULL;
  }
  if (match(ps, TOK_ASSIGN)) {
    Expr *value = parse_assignment_expr(ps);
    if (!value) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_ASSIGN;
    expr->span = merge_spans(&left->span, &value->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.assign.target = left;
    expr->as.assign.value = value;
    return expr;
  }
  return left;
}

static Span merge_spans(const Span *a, const Span *b) {
  return span_between(a->path, a->start_line, a->start_col, b->end_line, b->end_col);
}

static Expr *parse_logical_or(ParserState *ps) {
  Expr *left = parse_logical_and(ps);
  if (!left) {
    return NULL;
  }
  while (match(ps, TOK_OR)) {
    BinaryOp op = binop_from_token(TOK_OR);
    Expr *right = parse_logical_and(ps);
    if (!right) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_BINARY;
    expr->span = merge_spans(&left->span, &right->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.binary.op = op;
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    left = expr;
  }
  return left;
}

static Expr *parse_logical_and(ParserState *ps) {
  Expr *left = parse_equality(ps);
  if (!left) {
    return NULL;
  }
  while (match(ps, TOK_AND)) {
    BinaryOp op = binop_from_token(TOK_AND);
    Expr *right = parse_equality(ps);
    if (!right) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_BINARY;
    expr->span = merge_spans(&left->span, &right->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.binary.op = op;
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    left = expr;
  }
  return left;
}

static Expr *parse_equality(ParserState *ps) {
  Expr *left = parse_relational(ps);
  if (!left) {
    return NULL;
  }
  static const TokenKind kinds[] = {TOK_EQ, TOK_NE};
  while (check_any(ps, kinds, 2)) {
    TokenKind k = at(ps)->kind;
    advance(ps);
    Expr *right = parse_relational(ps);
    if (!right) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_BINARY;
    expr->span = merge_spans(&left->span, &right->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.binary.op = binop_from_token(k);
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    left = expr;
  }
  return left;
}

static Expr *parse_relational(ParserState *ps) {
  Expr *left = parse_additive(ps);
  if (!left) {
    return NULL;
  }
  static const TokenKind kinds[] = {TOK_LT, TOK_LE, TOK_GT, TOK_GE};
  while (check_any(ps, kinds, 4)) {
    TokenKind k = at(ps)->kind;
    advance(ps);
    Expr *right = parse_additive(ps);
    if (!right) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_BINARY;
    expr->span = merge_spans(&left->span, &right->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.binary.op = binop_from_token(k);
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    left = expr;
  }
  return left;
}

static Expr *parse_additive(ParserState *ps) {
  Expr *left = parse_multiplicative(ps);
  if (!left) {
    return NULL;
  }
  static const TokenKind kinds[] = {TOK_PLUS, TOK_MINUS};
  while (check_any(ps, kinds, 2)) {
    TokenKind k = at(ps)->kind;
    advance(ps);
    Expr *right = parse_multiplicative(ps);
    if (!right) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_BINARY;
    expr->span = merge_spans(&left->span, &right->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.binary.op = binop_from_token(k);
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    left = expr;
  }
  return left;
}

static Expr *parse_multiplicative(ParserState *ps) {
  Expr *left = parse_unary(ps);
  if (!left) {
    return NULL;
  }
  static const TokenKind kinds[] = {TOK_STAR, TOK_SLASH, TOK_PERCENT};
  while (check_any(ps, kinds, 3)) {
    TokenKind k = at(ps)->kind;
    advance(ps);
    Expr *right = parse_unary(ps);
    if (!right) {
      ast_free_expr(left);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_BINARY;
    expr->span = merge_spans(&left->span, &right->span);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.binary.op = binop_from_token(k);
    expr->as.binary.left = left;
    expr->as.binary.right = right;
    left = expr;
  }
  return left;
}

static Expr *parse_unary(ParserState *ps) {
  static const TokenKind kinds[] = {TOK_PLUS, TOK_MINUS, TOK_NOT};
  if (check_any(ps, kinds, 3)) {
    const Token *op_tok = advance(ps);
    Expr *operand = parse_unary(ps);
    if (!operand) {
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_UNARY;
    expr->span = span_between_tokens(op_tok, prev(ps));
    expr->inferred_type = CM_TYPE_INT;
    expr->as.unary.op = unaryop_from_token(op_tok->kind);
    expr->as.unary.operand = operand;
    return expr;
  }
  return parse_primary(ps);
}

static Expr *parse_primary(ParserState *ps) {
  if (match(ps, TOK_INT_LIT)) {
    const Token *t = prev(ps);
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_INT_LIT;
    expr->span = span_from_token(t);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.int_lit.value = t->int_value;
    return expr;
  }

  if (match(ps, TOK_IDENT)) {
    const Token *t = prev(ps);
    if (match(ps, TOK_LPAREN)) {
      ExprList args = {0};
      if (!check(ps, TOK_RPAREN)) {
        while (!check(ps, TOK_EOF)) {
          Expr *arg = parse_assignment_expr(ps);
          if (!arg) {
            for (size_t i = 0; i < args.count; i++) {
              ast_free_expr(args.data[i]);
            }
            free(args.data);
            return NULL;
          }
          expr_push(&args, arg);
          if (!match(ps, TOK_COMMA)) {
            break;
          }
          if (args.count >= CMINOR_MAX_PARAMS) {
            const Token *at_tok = at(ps);
            diag_error(ps->bag, DIAG_CALL_ERROR, "at most 6 arguments allowed", ps->path, at_tok->line,
                       at_tok->col);
            break;
          }
        }
      }
      if (!expect(ps, TOK_RPAREN, "expected ')' after arguments")) {
        for (size_t i = 0; i < args.count; i++) {
          ast_free_expr(args.data[i]);
        }
        free(args.data);
        return NULL;
      }
      Expr *expr = xmalloc(sizeof(*expr));
      memset(expr, 0, sizeof(*expr));
      expr->kind = EXPR_CALL;
      expr->span = span_between_tokens(t, prev(ps));
      expr->inferred_type = CM_TYPE_INT;
      expr->as.call.name = xstrdup(t->lexeme);
      expr->as.call.name_span = span_from_token(t);
      expr->as.call.args = args.data;
      expr->as.call.arg_count = args.count;
      return expr;
    }

    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_VAR;
    expr->span = span_from_token(t);
    expr->inferred_type = CM_TYPE_INT;
    expr->as.var.name = xstrdup(t->lexeme);
    return expr;
  }

  if (match(ps, TOK_LPAREN)) {
    const Token *lp = prev(ps);
    Expr *inner = parse_assignment_expr(ps);
    if (!inner) {
      return NULL;
    }
    if (!expect(ps, TOK_RPAREN, "expected ')'")) {
      ast_free_expr(inner);
      return NULL;
    }
    Expr *expr = xmalloc(sizeof(*expr));
    memset(expr, 0, sizeof(*expr));
    expr->kind = EXPR_GROUP;
    expr->span = span_between_tokens(lp, prev(ps));
    expr->inferred_type = CM_TYPE_INT;
    expr->as.group.inner = inner;
    return expr;
  }

  const Token *t = at(ps);
  diag_error(ps->bag, DIAG_SYNTAX_ERROR, "expected expression", ps->path, t->line, t->col);
  return NULL;
}

static Stmt *stmt_from_block(Block *block) {
  if (!block) {
    return NULL;
  }
  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_BLOCK;
  stmt->span = block->span;
  stmt->as.block_stmt.block = block;
  return stmt;
}

static LocalDecl *parse_local_decl(ParserState *ps) {
  if (!expect(ps, TOK_INT, "expected 'int'")) {
    return NULL;
  }
  const Token *name_tok = expect(ps, TOK_IDENT, "expected variable name");
  if (!name_tok) {
    return NULL;
  }
  Expr *init = NULL;
  if (match(ps, TOK_ASSIGN)) {
    init = parse_assignment_expr(ps);
    if (!init) {
      return NULL;
    }
  }
  if (!expect(ps, TOK_SEMI, "expected ';' after declaration")) {
    ast_free_expr(init);
    return NULL;
  }
  LocalDecl *local = xmalloc(sizeof(*local));
  local->span = span_between_tokens(name_tok, prev(ps)); /* name position, as in parser.y (@2) */
  local->name = xstrdup(name_tok->lexeme);
  local->init = init;
  return local;
}

static Stmt *parse_return_stmt(ParserState *ps) {
  const Token *start = at(ps);
  advance(ps);
  Expr *expr = NULL;
  if (!check(ps, TOK_SEMI)) {
    expr = parse_assignment_expr(ps);
    if (!expr) {
      return NULL;
    }
  }
  if (!expect(ps, TOK_SEMI, "expected ';' after return")) {
    ast_free_expr(expr);
    return NULL;
  }
  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_RETURN;
  stmt->span = span_between_tokens(start, prev(ps));
  stmt->as.return_stmt.expr = expr;
  return stmt;
}

static Stmt *parse_if_stmt(ParserState *ps) {
  const Token *start = at(ps);
  advance(ps);
  if (!expect(ps, TOK_LPAREN, "expected '(' after if")) {
    return NULL;
  }
  Expr *cond = parse_assignment_expr(ps);
  if (!cond) {
    return NULL;
  }
  if (!expect(ps, TOK_RPAREN, "expected ')' after condition")) {
    ast_free_expr(cond);
    return NULL;
  }
  Stmt *then_b = parse_statement(ps);
  if (!then_b) {
    ast_free_expr(cond);
    return NULL;
  }
  Stmt *else_b = NULL;
  if (match(ps, TOK_ELSE)) {
    else_b = parse_statement(ps);
    if (!else_b) {
      ast_free_expr(cond);
      ast_free_stmt(then_b);
      return NULL;
    }
  }
  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_IF;
  if (else_b) {
    stmt->span = span_between(start->path, start->line, start->col, else_b->span.end_line,
                              else_b->span.end_col);
  } else {
    stmt->span = span_between(start->path, start->line, start->col, then_b->span.end_line,
                              then_b->span.end_col);
  }
  stmt->as.if_stmt.cond = cond;
  stmt->as.if_stmt.then_branch = then_b;
  stmt->as.if_stmt.else_branch = else_b;
  return stmt;
}

static Stmt *parse_while_stmt(ParserState *ps) {
  const Token *start = at(ps);
  advance(ps);
  if (!expect(ps, TOK_LPAREN, "expected '(' after while")) {
    return NULL;
  }
  Expr *cond = parse_assignment_expr(ps);
  if (!cond) {
    return NULL;
  }
  if (!expect(ps, TOK_RPAREN, "expected ')' after condition")) {
    ast_free_expr(cond);
    return NULL;
  }
  Stmt *body = parse_statement(ps);
  if (!body) {
    ast_free_expr(cond);
    return NULL;
  }
  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_WHILE;
  stmt->span = span_between(start->path, start->line, start->col, body->span.end_line, body->span.end_col);
  stmt->as.while_stmt.cond = cond;
  stmt->as.while_stmt.body = body;
  return stmt;
}

static Stmt *parse_for_stmt(ParserState *ps) {
  const Token *start = at(ps);
  advance(ps);
  if (!expect(ps, TOK_LPAREN, "expected '(' after for")) {
    return NULL;
  }

  LocalDecl *init_decl = NULL;
  Expr *init_expr = NULL;
  if (check(ps, TOK_INT) && ps->current + 1 < ps->token_count &&
      ps->tokens[ps->current + 1].kind == TOK_IDENT) {
    init_decl = parse_local_decl(ps);
    if (!init_decl) {
      return NULL;
    }
  } else {
    if (!check(ps, TOK_SEMI)) {
      init_expr = parse_assignment_expr(ps);
      if (!init_expr) {
        return NULL;
      }
    }
    if (!expect(ps, TOK_SEMI, "expected ';' in for init")) {
      ast_free_expr(init_expr);
      return NULL;
    }
  }

  Expr *cond = NULL;
  if (!check(ps, TOK_SEMI)) {
    cond = parse_assignment_expr(ps);
    if (!cond) {
      if (init_decl) {
        free(init_decl->name);
        ast_free_expr(init_decl->init);
        free(init_decl);
      }
      ast_free_expr(init_expr);
      return NULL;
    }
  }
  if (!expect(ps, TOK_SEMI, "expected ';' after for condition")) {
    ast_free_expr(cond);
    if (init_decl) {
      free(init_decl->name);
      ast_free_expr(init_decl->init);
      free(init_decl);
    }
    ast_free_expr(init_expr);
    return NULL;
  }

  Expr *update = NULL;
  if (!check(ps, TOK_RPAREN)) {
    update = parse_assignment_expr(ps);
    if (!update) {
      ast_free_expr(cond);
      if (init_decl) {
        free(init_decl->name);
        ast_free_expr(init_decl->init);
        free(init_decl);
      }
      ast_free_expr(init_expr);
      return NULL;
    }
  }
  if (!expect(ps, TOK_RPAREN, "expected ')' after for clauses")) {
    ast_free_expr(update);
    ast_free_expr(cond);
    if (init_decl) {
      free(init_decl->name);
      ast_free_expr(init_decl->init);
      free(init_decl);
    }
    ast_free_expr(init_expr);
    return NULL;
  }

  Stmt *body = parse_statement(ps);
  if (!body) {
    ast_free_expr(update);
    ast_free_expr(cond);
    if (init_decl) {
      free(init_decl->name);
      ast_free_expr(init_decl->init);
      free(init_decl);
    }
    ast_free_expr(init_expr);
    return NULL;
  }

  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_FOR;
  stmt->span = span_between(start->path, start->line, start->col, body->span.end_line, body->span.end_col);
  stmt->as.for_stmt.init_decl = init_decl;
  stmt->as.for_stmt.init_expr = init_expr;
  stmt->as.for_stmt.cond = cond;
  stmt->as.for_stmt.update = update;
  stmt->as.for_stmt.body = body;
  return stmt;
}

static Stmt *parse_expr_stmt(ParserState *ps) {
  const Token *start = at(ps);
  Expr *expr = NULL;
  if (!check(ps, TOK_SEMI)) {
    expr = parse_assignment_expr(ps);
    if (!expr) {
      return NULL;
    }
  }
  if (!expect(ps, TOK_SEMI, "expected ';' after expression")) {
    ast_free_expr(expr);
    return NULL;
  }
  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_EXPR;
  stmt->span = span_between_tokens(start, prev(ps));
  stmt->as.expr_stmt.expr = expr;
  return stmt;
}

static Stmt *parse_statement(ParserState *ps) {
  if (check(ps, TOK_LBRACE)) {
    Block *block = parse_block(ps);
    return stmt_from_block(block);
  }
  if (check(ps, TOK_IF)) {
    return parse_if_stmt(ps);
  }
  if (check(ps, TOK_WHILE)) {
    return parse_while_stmt(ps);
  }
  if (check(ps, TOK_FOR)) {
    return parse_for_stmt(ps);
  }
  if (check(ps, TOK_BREAK)) {
    const Token *start = at(ps);
    advance(ps);
    if (!expect(ps, TOK_SEMI, "expected ';' after break")) {
      return NULL;
    }
    Stmt *stmt = xmalloc(sizeof(*stmt));
    memset(stmt, 0, sizeof(*stmt));
    stmt->kind = STMT_BREAK;
    stmt->span = span_between_tokens(start, prev(ps));
    return stmt;
  }
  if (check(ps, TOK_CONTINUE)) {
    const Token *start = at(ps);
    advance(ps);
    if (!expect(ps, TOK_SEMI, "expected ';' after continue")) {
      return NULL;
    }
    Stmt *stmt = xmalloc(sizeof(*stmt));
    memset(stmt, 0, sizeof(*stmt));
    stmt->kind = STMT_CONTINUE;
    stmt->span = span_between_tokens(start, prev(ps));
    return stmt;
  }
  if (check(ps, TOK_RETURN)) {
    return parse_return_stmt(ps);
  }
  if (check(ps, TOK_INT) && ps->current + 1 < ps->token_count &&
      ps->tokens[ps->current + 1].kind == TOK_IDENT) {
    const Token *t = at(ps);
    diag_error(ps->bag, DIAG_SYNTAX_ERROR, "declaration is not allowed here; use a block", ps->path,
               t->line, t->col);
    parse_local_decl(ps);
    return NULL;
  }
  return parse_expr_stmt(ps);
}

static Block *parse_block(ParserState *ps) {
  const Token *start = at(ps);
  if (!expect(ps, TOK_LBRACE, "expected '{'")) {
    return NULL;
  }
  BlockItemList items = {0};
  while (!check(ps, TOK_RBRACE) && !check(ps, TOK_EOF)) {
    /* SRS B.5: int *p -> UNSUPPORTED_FEATURE (pointers are outside C Minor). */
    if (check(ps, TOK_INT) && ps->current + 1 < ps->token_count &&
        ps->tokens[ps->current + 1].kind == TOK_STAR) {
      const Token *star = &ps->tokens[ps->current + 1];
      diag_error(ps->bag, DIAG_UNSUPPORTED_FEATURE, "pointer declarations are not supported", ps->path,
                 star->line, star->col);
      synchronize_stmt(ps);
      continue;
    }
    if (check(ps, TOK_INT) && ps->current + 1 < ps->token_count &&
        ps->tokens[ps->current + 1].kind == TOK_IDENT) {
      LocalDecl *decl = parse_local_decl(ps);
      if (decl) {
        BlockItem item;
        item.kind = BLOCK_LOCAL;
        item.as.local = decl;
        block_item_push(&items, item);
      } else {
        synchronize_stmt(ps);
      }
      continue;
    }
    Stmt *stmt = parse_statement(ps);
    if (stmt) {
      BlockItem item;
      item.kind = BLOCK_STMT;
      item.as.stmt = stmt;
      block_item_push(&items, item);
    } else {
      synchronize_stmt(ps);
    }
  }
  if (!expect(ps, TOK_RBRACE, "expected '}'")) {
    for (size_t i = 0; i < items.count; i++) {
      if (items.data[i].kind == BLOCK_LOCAL) {
        free(items.data[i].as.local->name);
        ast_free_expr(items.data[i].as.local->init);
        free(items.data[i].as.local);
      } else {
        ast_free_stmt(items.data[i].as.stmt);
      }
    }
    free(items.data);
    return NULL;
  }
  Block *block = xmalloc(sizeof(*block));
  block->span = span_between_tokens(start, prev(ps));
  block->items = items.data;
  block->item_count = items.count;
  return block;
}

static Program *parse_program(ParserState *ps) {
  const Token *start = at(ps);
  ExternalList externals = {0};
  while (!check(ps, TOK_EOF)) {
    External ext = parse_external(ps);
    if (ext.kind == EXT_FUNC_DECL || ext.kind == EXT_FUNC_DEF) {
      ext_push(&externals, ext);
    } else if (diag_has_errors(ps->bag)) {
      synchronize_external(ps);
    } else {
      break;
    }
  }
  if (diag_has_errors(ps->bag)) {
    for (size_t i = 0; i < externals.count; i++) {
      ast_free_external(&externals.data[i]);
    }
    free(externals.data);
    return NULL;
  }
  Program *program = xmalloc(sizeof(*program));
  const Token *end = prev(ps);
  program->span = span_between_tokens(start, end);
  program->externals = externals.data;
  program->external_count = externals.count;
  return program;
}

Program *parse_tokens(const Token *tokens, size_t token_count, const char *path,
                      DiagnosticBag *bag) {
  if (!tokens || token_count == 0) {
    diag_error(bag, DIAG_SYNTAX_ERROR, "empty token stream", path, 1, 1);
    return NULL;
  }
  ParserState ps;
  memset(&ps, 0, sizeof(ps));
  ps.tokens = tokens;
  ps.token_count = token_count;
  ps.current = 0;
  ps.path = path ? path : "";
  ps.bag = bag;
  return parse_program(&ps);
}

#ifdef CMINOR_USE_FLEX_BISON
Program *parse_file_flex_bison(const SourceFile *source, DiagnosticBag *bag);
#endif

Program *parse_file(const SourceFile *source, DiagnosticBag *bag) {
#ifdef CMINOR_USE_FLEX_BISON
  /* Canonical course build: GNU Flex scanner + GNU Bison parser. */
  return parse_file_flex_bison(source, bag);
#else
  if (!source) {
    diag_error(bag, DIAG_IO_ERROR, "no source file", NULL, 0, 0);
    return NULL;
  }
  LexerState lexer;
  lexer_state_init(&lexer, source, bag);
  if (lexer_tokenize_all(&lexer) != 0 || diag_has_errors(bag)) {
    lexer_state_free(&lexer);
    return NULL;
  }
  Program *program = parse_tokens(lexer.tokens, lexer.token_count, source->path, bag);
  lexer_state_free(&lexer);
  return program;
#endif
}

/* ---- Bison interop stubs (overridden when parser.tab.o is linked) ---- */

static Program *g_bison_program_stub = NULL;
static DiagnosticBag *g_bison_bag_stub = NULL;
static const char *g_bison_path_stub = "";

CMINOR_WEAK void parser_bind_diagnostics(DiagnosticBag *bag) {
  g_bison_bag_stub = bag;
}

CMINOR_WEAK void parser_bind_source_path(const char *path) {
  g_bison_path_stub = path ? path : "";
}

CMINOR_WEAK Program *parser_get_program(void) {
  return g_bison_program_stub;
}

CMINOR_WEAK void parser_reset(void) {
  if (g_bison_program_stub) {
    ast_free_program(g_bison_program_stub);
    g_bison_program_stub = NULL;
  }
}

CMINOR_WEAK int yyparse(void) {
  if (g_bison_bag_stub) {
    diag_error(g_bison_bag_stub, DIAG_SYNTAX_ERROR,
               "GNU Bison parser was not linked; use parse_file / parse_tokens instead",
               g_bison_path_stub, 1, 1);
  }
  return 1;
}