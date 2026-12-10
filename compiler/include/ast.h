/*
 * ast.h — Abstract syntax tree for the C Minor language.
 *
 * C Minor supports int locals, void/int functions, prototypes, and the control
 * constructs listed in the course SRS.  Semantic analysis fills optional type
 * fields on expressions when needed.
 */
#ifndef CMINOR_AST_H
#define CMINOR_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum CmType {
  CM_TYPE_INT = 0,
  CM_TYPE_VOID
} CmType;

/* Source location attached to every AST node. */
typedef struct Span {
  const char *path; /* not owned; typically SourceFile::path */
  int start_line;
  int start_col;
  int end_line;
  int end_col;
} Span;

/* -------- Forward declarations -------- */

typedef struct Program Program;
typedef struct Param Param;
typedef struct FuncDecl FuncDecl;
typedef struct FuncDef FuncDef;
typedef struct Block Block;
typedef struct LocalDecl LocalDecl;
typedef struct Stmt Stmt;
typedef struct Expr Expr;

typedef enum ExternalKind {
  EXT_FUNC_DECL = 0,
  EXT_FUNC_DEF
} ExternalKind;

typedef struct External {
  ExternalKind kind;
  Span span;
  union {
    FuncDecl *func_decl;
    FuncDef *func_def;
  } as;
} External;

struct Program {
  Span span;
  External *externals;
  size_t external_count;
};

struct Param {
  Span span;
  char *name; /* NULL for unnamed prototype parameter */
};

struct FuncDecl {
  Span span;
  CmType return_type;
  char *name;
  Param *params;
  size_t param_count;
  bool is_void_params; /* true => “void” in source, param_count ignored */
};

struct FuncDef {
  Span span;
  CmType return_type;
  char *name;
  Param *params;
  size_t param_count;
  bool is_void_params;
  Block *body;
};

typedef enum BlockItemKind {
  BLOCK_LOCAL = 0,
  BLOCK_STMT
} BlockItemKind;

typedef struct BlockItem {
  BlockItemKind kind;
  union {
    LocalDecl *local;
    Stmt *stmt;
  } as;
} BlockItem;

struct Block {
  Span span;
  BlockItem *items;
  size_t item_count;
};

struct LocalDecl {
  Span span;
  char *name;
  Expr *init; /* NULL when omitted */
};

typedef enum StmtKind {
  STMT_EXPR = 0,
  STMT_IF,
  STMT_WHILE,
  STMT_FOR,
  STMT_BREAK,
  STMT_CONTINUE,
  STMT_RETURN,
  STMT_BLOCK
} StmtKind;

struct Stmt {
  StmtKind kind;
  Span span;
  union {
    struct {
      Expr *expr; /* NULL => empty statement (bare ';') */
    } expr_stmt;
    struct {
      Expr *cond;
      Stmt *then_branch;
      Stmt *else_branch; /* NULL when omitted */
    } if_stmt;
    struct {
      Expr *cond;
      Stmt *body;
    } while_stmt;
    struct {
      LocalDecl *init_decl; /* optional “for (int x = …)” */
      Expr *init_expr;
      Expr *cond;
      Expr *update;
      Stmt *body;
    } for_stmt;
    struct {
      Expr *expr; /* NULL for void return */
    } return_stmt;
    struct {
      Block *block;
    } block_stmt;
  } as;
};

typedef enum ExprKind {
  EXPR_INT_LIT = 0,
  EXPR_VAR,
  EXPR_UNARY,
  EXPR_BINARY,
  EXPR_ASSIGN,
  EXPR_CALL,
  EXPR_GROUP
} ExprKind;

typedef enum UnaryOp {
  UNARY_PLUS = 0,
  UNARY_MINUS,
  UNARY_NOT
} UnaryOp;

typedef enum BinaryOp {
  BIN_ADD = 0,
  BIN_SUB,
  BIN_MUL,
  BIN_DIV,
  BIN_MOD,
  BIN_LT,
  BIN_LE,
  BIN_GT,
  BIN_GE,
  BIN_EQ,
  BIN_NE,
  BIN_AND,
  BIN_OR
} BinaryOp;

struct Expr {
  ExprKind kind;
  Span span;
  CmType inferred_type; /* CM_TYPE_INT unless semantic fills otherwise */
  bool is_lvalue;
  void *resolved_symbol; /* Symbol* after semantic; not owned */
  union {
    struct {
      int value;
    } int_lit;
    struct {
      char *name;
    } var;
    struct {
      UnaryOp op;
      Expr *operand;
    } unary;
    struct {
      BinaryOp op;
      Expr *left;
      Expr *right;
    } binary;
    struct {
      Expr *target;
      Expr *value;
    } assign;
    struct {
      char *name;
      Span name_span;
      Expr **args;
      size_t arg_count;
    } call;
    struct {
      Expr *inner;
    } group;
  } as;
};

/* -------- Construction helpers (implemented in ast.c) -------- */

Span span_between(const char *path, int sl, int sc, int el, int ec);
Span span_single_token(const char *path, int line, int col, int end_col);

const char *cm_type_name(CmType ty);
const char *unary_op_name(UnaryOp op);
const char *binary_op_name(BinaryOp op);

/* -------- Destruction -------- */

void ast_free_program(Program *program);
void ast_free_external(External *ext);
void ast_free_func_decl(FuncDecl *decl);
void ast_free_func_def(FuncDef *def);
void ast_free_block(Block *block);
void ast_free_stmt(Stmt *stmt);
void ast_free_expr(Expr *expr);

/* -------- AST printer (undergraduate debug dumps) -------- */

void ast_print_program(const Program *program, FILE *out);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_AST_H */