%code requires {
#include "parser_bundles.h"
}

%{
/*
 * parser.y — GNU Bison grammar for C Minor (AST matches ast.h).
 * Intentionally does not include token.h / lexer.h (TOK_* clash with Bison).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include "ast.h"
#include "compiler.h"
#include "diagnostics.h"
#include "parser_bundles.h"

void yyerror(const char *msg);
void parser_bind_diagnostics(DiagnosticBag *bag);
void parser_bind_source_path(const char *path);
Program *parser_get_program(void);
void parser_reset(void);
Program *cm_parser_steal_program(void);
int yylex(void);

static DiagnosticBag *g_parse_bag = NULL;
static const char *g_parse_path = "";
static Program *g_parse_program = NULL;
static int g_parse_line = 1;
static int g_parse_col = 1;

static void *xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p && n) {
    abort();
  }
  return p;
}

static char *xstrdup(const char *s) {
  size_t n = strlen(s) + 1;
  char *p = xmalloc(n);
  memcpy(p, s, n);
  return p;
}

static ParamBundle param_bundle_empty(void) {
  ParamBundle b;
  memset(&b, 0, sizeof(b));
  b.is_void_params = false;
  return b;
}

static void param_bundle_push(ParamBundle *b, Param p) {
  if (b->count == b->capacity) {
    size_t nc = b->capacity ? b->capacity * 2 : 4;
    b->items = realloc(b->items, nc * sizeof(Param));
    if (!b->items) {
      abort();
    }
    b->capacity = nc;
  }
  b->items[b->count++] = p;
}

static BlockBundle block_bundle_empty(void) {
  BlockBundle b;
  memset(&b, 0, sizeof(b));
  return b;
}

static void block_bundle_push(BlockBundle *b, BlockItem item) {
  if (b->count == b->capacity) {
    size_t nc = b->capacity ? b->capacity * 2 : 8;
    b->items = realloc(b->items, nc * sizeof(BlockItem));
    if (!b->items) {
      abort();
    }
    b->capacity = nc;
  }
  b->items[b->count++] = item;
}

static ExternalBundle external_bundle_empty(void) {
  ExternalBundle b;
  memset(&b, 0, sizeof(b));
  return b;
}

static void external_bundle_push(ExternalBundle *b, External ext) {
  if (b->count == b->capacity) {
    size_t nc = b->capacity ? b->capacity * 2 : 8;
    b->items = realloc(b->items, nc * sizeof(External));
    if (!b->items) {
      abort();
    }
    b->capacity = nc;
  }
  b->items[b->count++] = ext;
}

static ExprBundle expr_bundle_empty(void) {
  ExprBundle b;
  memset(&b, 0, sizeof(b));
  return b;
}

static void expr_bundle_push(ExprBundle *b, Expr *e) {
  if (b->count == b->capacity) {
    size_t nc = b->capacity ? b->capacity * 2 : 4;
    b->items = realloc(b->items, nc * sizeof(Expr *));
    if (!b->items) {
      abort();
    }
    b->capacity = nc;
  }
  b->items[b->count++] = e;
}

static Stmt *stmt_wrap_block(Block *block) {
  Stmt *stmt = xmalloc(sizeof(*stmt));
  memset(stmt, 0, sizeof(*stmt));
  stmt->kind = STMT_BLOCK;
  stmt->span = block->span;
  stmt->as.block_stmt.block = block;
  return stmt;
}

/* Cleanup of semantic values Bison discards on syntax-error paths (see %destructor below). */
static void free_local_decl(LocalDecl *d) {
  if (!d) {
    return;
  }
  free(d->name);
  ast_free_expr(d->init);
  free(d);
}

static void free_block_item(BlockItem *item) {
  if (item->kind == BLOCK_LOCAL) {
    free_local_decl(item->as.local);
  } else {
    ast_free_stmt(item->as.stmt);
  }
}

static void free_block_bundle(BlockBundle *b) {
  for (size_t i = 0; i < b->count; i++) {
    free_block_item(&b->items[i]);
  }
  free(b->items);
}

static void free_param_bundle(ParamBundle *b) {
  for (size_t i = 0; i < b->count; i++) {
    free(b->items[i].name);
  }
  free(b->items);
}

static void free_external_bundle(ExternalBundle *b) {
  for (size_t i = 0; i < b->count; i++) {
    ast_free_external(&b->items[i]);
  }
  free(b->items);
}

static void free_expr_bundle(ExprBundle *b) {
  for (size_t i = 0; i < b->count; i++) {
    ast_free_expr(b->items[i]);
  }
  free(b->items);
}

/* Span of a grammar symbol from Bison's location tracking (%locations; set by the scanner). */
#define LOC_SPAN(loc) \
  span_between(g_parse_path, (loc).first_line, (loc).first_column, (loc).last_line, (loc).last_column)

static void *g_unused_loc_helpers = NULL; /* keeps g_parse_line/col referenced */

%}

%define parse.error verbose
%locations
%expect 0

%precedence TOK_RPAREN
%precedence TOK_ELSE

%union {
  int ival;
  char *sval;
  CmType type;
  Expr *expr;
  Stmt *stmt;
  Block *block;
  LocalDecl *local;
  Param param;
  ParamBundle params;
  BlockBundle block_items;
  BlockItem block_item;
  External external;
  ExternalBundle externals;
  ExprBundle args;
  FuncDecl *func_decl;
  FuncDef *func_def;
  Program *program;
  ForInitVal for_init;
}

%token <ival> TOK_INT_LIT
%token <sval> TOK_IDENT
%token TOK_INT TOK_VOID TOK_IF TOK_ELSE TOK_WHILE TOK_FOR TOK_BREAK TOK_CONTINUE TOK_RETURN
%token TOK_LPAREN TOK_RPAREN TOK_LBRACE TOK_RBRACE TOK_SEMI TOK_COMMA
%token TOK_PLUS TOK_MINUS TOK_STAR TOK_SLASH TOK_PERCENT
%token TOK_LT TOK_LE TOK_GT TOK_GE TOK_EQ TOK_NE TOK_NOT TOK_AND TOK_OR TOK_ASSIGN

%type <program> program
%type <externals> external_list
%type <external> external
%type <type> type_spec
%type <params> param_list_opt param_list
%type <param> param
%type <func_decl> func_proto
%type <func_def> func_def
%type <block> block
%type <block_items> block_items
%type <block_item> block_item
%type <local> local_decl
%type <stmt> stmt if_stmt while_stmt for_stmt return_stmt expr_stmt
%type <expr> assignment_expr logical_or_expr logical_and_expr equality_expr relational_expr
%type <expr> additive_expr multiplicative_expr unary_expr primary_expr
%type <args> arg_list_opt arg_list
%type <for_init> for_init
%type <expr> for_cond_opt for_update_opt

/* Free values discarded during error recovery or on abort (they would otherwise leak).
   <program> has no destructor: Bison discards the start symbol on success, and it is
   owned by g_parse_program. */
%destructor { free($$); } <sval>
%destructor { ast_free_expr($$); } <expr>
%destructor { ast_free_stmt($$); } <stmt>
%destructor { ast_free_block($$); } <block>
%destructor { free_local_decl($$); } <local>
%destructor { ast_free_func_decl($$); } <func_decl>
%destructor { ast_free_func_def($$); } <func_def>
%destructor { free($$.name); } <param>
%destructor { free_param_bundle(&$$); } <params>
%destructor { free_block_item(&$$); } <block_item>
%destructor { free_block_bundle(&$$); } <block_items>
%destructor { ast_free_external(&$$); } <external>
%destructor { free_external_bundle(&$$); } <externals>
%destructor { free_expr_bundle(&$$); } <args>
%destructor { free_local_decl($$.local); ast_free_expr($$.expr); } <for_init>

%start program

%%

program
    : external_list
      {
        Program *p = xmalloc(sizeof(*p));
        p->span = LOC_SPAN(@$);
        p->externals = $1.items;
        p->external_count = $1.count;
        g_parse_program = p;
        $$ = p;
      }
    ;

external_list
    : /* empty */ { $$ = external_bundle_empty(); }
    | external_list external
      {
        $$ = $1;
        external_bundle_push(&$$, $2);
      }
    ;

external
    : func_proto TOK_SEMI
      {
        External e;
        memset(&e, 0, sizeof(e));
        e.kind = EXT_FUNC_DECL;
        e.as.func_decl = $1;
        e.span = $1->span;
        $$ = e;
      }
    | func_def
      {
        External e;
        memset(&e, 0, sizeof(e));
        e.kind = EXT_FUNC_DEF;
        e.as.func_def = $1;
        e.span = $1->span;
        $$ = e;
      }
    ;

type_spec
    : TOK_INT  { $$ = CM_TYPE_INT; }
    | TOK_VOID { $$ = CM_TYPE_VOID; }
    ;

func_proto
    : type_spec TOK_IDENT TOK_LPAREN param_list_opt TOK_RPAREN
      {
        FuncDecl *d = xmalloc(sizeof(*d));
        d->return_type = $1;
        d->name = xstrdup($2);
        free($2);
        d->params = $4.items;
        d->param_count = $4.count;
        d->is_void_params = $4.is_void_params;
        d->span = LOC_SPAN(@$);
        $$ = d;
      }
    ;

func_def
    : type_spec TOK_IDENT TOK_LPAREN param_list_opt TOK_RPAREN block
      {
        FuncDef *d = xmalloc(sizeof(*d));
        d->return_type = $1;
        d->name = xstrdup($2);
        free($2);
        d->params = $4.items;
        d->param_count = $4.count;
        d->is_void_params = $4.is_void_params;
        d->body = $6;
        d->span = LOC_SPAN(@$);
        for (size_t i = 0; i < d->param_count; i++) {
          if (!d->is_void_params && d->params[i].name == NULL) {
            diag_error(g_parse_bag, DIAG_SYNTAX_ERROR,
                       "parameter name required in function definition", g_parse_path,
                       d->params[i].span.start_line, d->params[i].span.start_col);
          }
        }
        $$ = d;
      }
    ;

param_list_opt
    : /* empty */
      {
        $$ = param_bundle_empty();
        $$.is_void_params = true;
        diag_error(g_parse_bag, DIAG_SYNTAX_ERROR, "empty parameter list must be written as (void)",
                   g_parse_path, yylloc.first_line, yylloc.first_column);
      }
    | TOK_VOID
      {
        $$ = param_bundle_empty();
        $$.is_void_params = true;
      }
    | param_list
      {
        $$ = $1;
        $$.is_void_params = false;
      }
    ;

param_list
    : param
      {
        $$ = param_bundle_empty();
        param_bundle_push(&$$, $1);
      }
    | param_list TOK_COMMA param
      {
        $$ = $1;
        param_bundle_push(&$$, $3);
        if ($$.count > CMINOR_MAX_PARAMS) {
          diag_error(g_parse_bag, DIAG_UNSUPPORTED_FEATURE, "functions may have at most 6 parameters",
                     g_parse_path, @3.first_line, @3.first_column);
        }
      }
    ;

param
    : TOK_INT TOK_IDENT
      {
        $$.span = LOC_SPAN(@$);
        $$.name = xstrdup($2);
        free($2);
      }
    | TOK_INT
      {
        $$.span = LOC_SPAN(@$);
        $$.name = NULL;
      }
    ;

block
    : TOK_LBRACE block_items TOK_RBRACE
      {
        Block *b = xmalloc(sizeof(*b));
        b->span = LOC_SPAN(@$);
        b->items = $2.items;
        b->item_count = $2.count;
        $$ = b;
      }
    ;

block_items
    : /* empty */ { $$ = block_bundle_empty(); }
    | block_items block_item
      {
        $$ = $1;
        block_bundle_push(&$$, $2);
      }
    ;

block_item
    : local_decl
      {
        $$.kind = BLOCK_LOCAL;
        $$.as.local = $1;
      }
    | stmt
      {
        $$.kind = BLOCK_STMT;
        $$.as.stmt = $1;
      }
    ;

local_decl
    : TOK_INT TOK_IDENT TOK_SEMI
      {
        LocalDecl *d = xmalloc(sizeof(*d));
        d->span = LOC_SPAN(@2);
        d->name = xstrdup($2);
        free($2);
        d->init = NULL;
        $$ = d;
      }
    | TOK_INT TOK_IDENT TOK_ASSIGN assignment_expr TOK_SEMI
      {
        LocalDecl *d = xmalloc(sizeof(*d));
        d->span = LOC_SPAN(@2);
        d->name = xstrdup($2);
        free($2);
        d->init = $4;
        $$ = d;
      }
    | TOK_INT TOK_STAR pointer_rest
      {
        diag_error(g_parse_bag, DIAG_UNSUPPORTED_FEATURE, "pointer declarations are not supported",
                   g_parse_path, @2.first_line, @2.first_column);
        LocalDecl *d = xmalloc(sizeof(*d));
        d->span = LOC_SPAN(@2);
        d->name = xstrdup("<pointer>");
        d->init = NULL;
        $$ = d;
      }
    ;

/* Consumed only to report int *p cleanly; any pointer form is rejected above. */
pointer_rest
    : TOK_IDENT TOK_SEMI { free($1); }
    | TOK_STAR pointer_rest
    | TOK_IDENT TOK_ASSIGN assignment_expr TOK_SEMI { free($1); ast_free_expr($3); }
    ;

stmt
    : block { $$ = stmt_wrap_block($1); }
    | if_stmt { $$ = $1; }
    | while_stmt { $$ = $1; }
    | for_stmt { $$ = $1; }
    | TOK_BREAK TOK_SEMI
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_BREAK;
        s->span = LOC_SPAN(@$);
        $$ = s;
      }
    | TOK_CONTINUE TOK_SEMI
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_CONTINUE;
        s->span = LOC_SPAN(@$);
        $$ = s;
      }
    | return_stmt { $$ = $1; }
    | expr_stmt { $$ = $1; }
    | error TOK_SEMI
      {
        /* Recover after a syntax error so later independent errors are also reported. */
        yyerrok;
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_EXPR;
        s->span = LOC_SPAN(@$);
        s->as.expr_stmt.expr = NULL;
        $$ = s;
      }
    ;

if_stmt
    : TOK_IF TOK_LPAREN assignment_expr TOK_RPAREN stmt %prec TOK_RPAREN
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_IF;
        s->span = LOC_SPAN(@$);
        s->as.if_stmt.cond = $3;
        s->as.if_stmt.then_branch = $5;
        s->as.if_stmt.else_branch = NULL;
        $$ = s;
      }
    | TOK_IF TOK_LPAREN assignment_expr TOK_RPAREN stmt TOK_ELSE stmt
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_IF;
        s->span = LOC_SPAN(@$);
        s->as.if_stmt.cond = $3;
        s->as.if_stmt.then_branch = $5;
        s->as.if_stmt.else_branch = $7;
        $$ = s;
      }
    ;

while_stmt
    : TOK_WHILE TOK_LPAREN assignment_expr TOK_RPAREN stmt
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_WHILE;
        s->span = LOC_SPAN(@$);
        s->as.while_stmt.cond = $3;
        s->as.while_stmt.body = $5;
        $$ = s;
      }
    ;

for_init
    : TOK_SEMI { $$.local = NULL; $$.expr = NULL; }
    | local_decl { $$.local = $1; $$.expr = NULL; }
    | assignment_expr TOK_SEMI { $$.local = NULL; $$.expr = $1; }
    ;

for_cond_opt
    : TOK_SEMI { $$ = NULL; }
    | assignment_expr TOK_SEMI { $$ = $1; }
    ;

for_update_opt
    : TOK_RPAREN { $$ = NULL; }
    | assignment_expr TOK_RPAREN { $$ = $1; }
    ;

for_stmt
    : TOK_FOR TOK_LPAREN for_init for_cond_opt for_update_opt stmt
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_FOR;
        s->span = LOC_SPAN(@$);
        s->as.for_stmt.init_decl = $3.local;
        s->as.for_stmt.init_expr = $3.expr;
        s->as.for_stmt.cond = $4;
        s->as.for_stmt.update = $5;
        s->as.for_stmt.body = $6;
        $$ = s;
      }
    ;

return_stmt
    : TOK_RETURN TOK_SEMI
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_RETURN;
        s->span = LOC_SPAN(@$);
        s->as.return_stmt.expr = NULL;
        $$ = s;
      }
    | TOK_RETURN assignment_expr TOK_SEMI
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_RETURN;
        s->span = LOC_SPAN(@$);
        s->as.return_stmt.expr = $2;
        $$ = s;
      }
    ;

expr_stmt
    : TOK_SEMI
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_EXPR;
        s->span = LOC_SPAN(@$);
        s->as.expr_stmt.expr = NULL;
        $$ = s;
      }
    | assignment_expr TOK_SEMI
      {
        Stmt *s = xmalloc(sizeof(*s));
        memset(s, 0, sizeof(*s));
        s->kind = STMT_EXPR;
        s->span = LOC_SPAN(@$);
        s->as.expr_stmt.expr = $1;
        $$ = s;
      }
    ;

assignment_expr
    : logical_or_expr { $$ = $1; }
    | logical_or_expr TOK_ASSIGN assignment_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_ASSIGN;
        e->span = LOC_SPAN(@$);
        e->inferred_type = CM_TYPE_INT;
        e->as.assign.target = $1;
        e->as.assign.value = $3;
        $$ = e;
      }
    ;

logical_or_expr
    : logical_and_expr { $$ = $1; }
    | logical_or_expr TOK_OR logical_and_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_OR;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    ;

logical_and_expr
    : equality_expr { $$ = $1; }
    | logical_and_expr TOK_AND equality_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_AND;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    ;

equality_expr
    : relational_expr { $$ = $1; }
    | equality_expr TOK_EQ relational_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_EQ;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | equality_expr TOK_NE relational_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_NE;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    ;

relational_expr
    : additive_expr { $$ = $1; }
    | relational_expr TOK_LT additive_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_LT;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | relational_expr TOK_LE additive_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_LE;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | relational_expr TOK_GT additive_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_GT;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | relational_expr TOK_GE additive_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_GE;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    ;

additive_expr
    : multiplicative_expr { $$ = $1; }
    | additive_expr TOK_PLUS multiplicative_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_ADD;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | additive_expr TOK_MINUS multiplicative_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_SUB;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    ;

multiplicative_expr
    : unary_expr { $$ = $1; }
    | multiplicative_expr TOK_STAR unary_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_MUL;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | multiplicative_expr TOK_SLASH unary_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_DIV;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    | multiplicative_expr TOK_PERCENT unary_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_BINARY;
        e->span = LOC_SPAN(@$);
        e->as.binary.op = BIN_MOD;
        e->as.binary.left = $1;
        e->as.binary.right = $3;
        $$ = e;
      }
    ;

unary_expr
    : primary_expr { $$ = $1; }
    | TOK_PLUS unary_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_UNARY;
        e->span = LOC_SPAN(@$);
        e->as.unary.op = UNARY_PLUS;
        e->as.unary.operand = $2;
        $$ = e;
      }
    | TOK_MINUS unary_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_UNARY;
        e->span = LOC_SPAN(@$);
        e->as.unary.op = UNARY_MINUS;
        e->as.unary.operand = $2;
        $$ = e;
      }
    | TOK_NOT unary_expr
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_UNARY;
        e->span = LOC_SPAN(@$);
        e->as.unary.op = UNARY_NOT;
        e->as.unary.operand = $2;
        $$ = e;
      }
    ;

primary_expr
    : TOK_INT_LIT
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_INT_LIT;
        e->span = LOC_SPAN(@$);
        e->as.int_lit.value = $1;
        $$ = e;
      }
    | TOK_IDENT TOK_LPAREN arg_list_opt TOK_RPAREN
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_CALL;
        e->span = LOC_SPAN(@$);
        e->as.call.name = xstrdup($1);
        e->as.call.name_span = LOC_SPAN(@1);
        e->as.call.args = $3.items;
        e->as.call.arg_count = $3.count;
        free($1);
        $$ = e;
      }
    | TOK_IDENT
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_VAR;
        e->span = LOC_SPAN(@$);
        e->as.var.name = xstrdup($1);
        free($1);
        $$ = e;
      }
    | TOK_LPAREN assignment_expr TOK_RPAREN
      {
        Expr *e = xmalloc(sizeof(*e));
        memset(e, 0, sizeof(*e));
        e->kind = EXPR_GROUP;
        e->span = LOC_SPAN(@$);
        e->as.group.inner = $2;
        $$ = e;
      }
    ;

arg_list_opt
    : /* empty */ { $$ = expr_bundle_empty(); }
    | arg_list { $$ = $1; }
    ;

arg_list
    : assignment_expr
      {
        $$ = expr_bundle_empty();
        expr_bundle_push(&$$, $1);
      }
    | arg_list TOK_COMMA assignment_expr
      {
        $$ = $1;
        expr_bundle_push(&$$, $3);
        if ($$.count > CMINOR_MAX_PARAMS) {
          diag_error(g_parse_bag, DIAG_CALL_ERROR, "at most 6 arguments allowed", g_parse_path,
                     @3.first_line, @3.first_column);
        }
      }
    ;

%%

void yyerror(const char *msg) {
  (void)g_parse_line;
  (void)g_parse_col;
  (void)g_unused_loc_helpers;
  diag_error(g_parse_bag, DIAG_SYNTAX_ERROR, msg, g_parse_path, yylloc.first_line,
             yylloc.first_column);
}

void parser_bind_diagnostics(DiagnosticBag *bag) {
  g_parse_bag = bag;
}

void parser_bind_source_path(const char *path) {
  g_parse_path = path ? path : "";
}

Program *parser_get_program(void) {
  return g_parse_program;
}

void parser_reset(void) {
  if (g_parse_program) {
    ast_free_program(g_parse_program);
    g_parse_program = NULL;
  }
}

/* Transfer ownership of the AST out of the parser globals (Flex/Bison path). */
Program *cm_parser_steal_program(void) {
  Program *p = g_parse_program;
  g_parse_program = NULL;
  return p;
}