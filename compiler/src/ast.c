/*
 * ast.c — AST helpers, destruction, and debug printing for C Minor.
 */

#include "ast.h"

#include <stdlib.h>
#include <string.h>

static void print_indent(FILE *out, int indent) {
  for (int i = 0; i < indent; i++) {
    fputs("  ", out);
  }
}

static void print_span_suffix(FILE *out, const Span *span) {
  if (!span) {
    return;
  }
  fprintf(out, " @%d:%d", span->start_line, span->start_col);
}

Span span_between(const char *path, int sl, int sc, int el, int ec) {
  Span span;
  span.path = path;
  span.start_line = sl;
  span.start_col = sc;
  span.end_line = el;
  span.end_col = ec;
  return span;
}

Span span_single_token(const char *path, int line, int col, int end_col) {
  return span_between(path, line, col, line, end_col);
}

const char *cm_type_name(CmType ty) {
  switch (ty) {
  case CM_TYPE_INT:
    return "int";
  case CM_TYPE_VOID:
    return "void";
  default:
    return "?";
  }
}

const char *unary_op_name(UnaryOp op) {
  switch (op) {
  case UNARY_PLUS:
    return "+";
  case UNARY_MINUS:
    return "-";
  case UNARY_NOT:
    return "!";
  default:
    return "?";
  }
}

const char *binary_op_name(BinaryOp op) {
  switch (op) {
  case BIN_ADD:
    return "+";
  case BIN_SUB:
    return "-";
  case BIN_MUL:
    return "*";
  case BIN_DIV:
    return "/";
  case BIN_MOD:
    return "%";
  case BIN_LT:
    return "<";
  case BIN_LE:
    return "<=";
  case BIN_GT:
    return ">";
  case BIN_GE:
    return ">=";
  case BIN_EQ:
    return "==";
  case BIN_NE:
    return "!=";
  case BIN_AND:
    return "&&";
  case BIN_OR:
    return "||";
  default:
    return "?";
  }
}

static void free_params(Param *params, size_t count) {
  if (!params) {
    return;
  }
  for (size_t i = 0; i < count; i++) {
    free(params[i].name);
  }
  free(params);
}

void ast_free_expr(Expr *expr);

static void free_block_items(BlockItem *items, size_t count) {
  if (!items) {
    return;
  }
  for (size_t i = 0; i < count; i++) {
    if (items[i].kind == BLOCK_LOCAL) {
      LocalDecl *local = items[i].as.local;
      if (local) {
        free(local->name);
        ast_free_expr(local->init);
        free(local);
      }
    } else {
      ast_free_stmt(items[i].as.stmt);
    }
  }
  free(items);
}

void ast_free_block(Block *block) {
  if (!block) {
    return;
  }
  free_block_items(block->items, block->item_count);
  free(block);
}

void ast_free_stmt(Stmt *stmt) {
  if (!stmt) {
    return;
  }
  switch (stmt->kind) {
  case STMT_EXPR:
    ast_free_expr(stmt->as.expr_stmt.expr);
    break;
  case STMT_IF:
    ast_free_expr(stmt->as.if_stmt.cond);
    ast_free_stmt(stmt->as.if_stmt.then_branch);
    ast_free_stmt(stmt->as.if_stmt.else_branch);
    break;
  case STMT_WHILE:
    ast_free_expr(stmt->as.while_stmt.cond);
    ast_free_stmt(stmt->as.while_stmt.body);
    break;
  case STMT_FOR:
    if (stmt->as.for_stmt.init_decl) {
      free(stmt->as.for_stmt.init_decl->name);
      ast_free_expr(stmt->as.for_stmt.init_decl->init);
      free(stmt->as.for_stmt.init_decl);
    }
    ast_free_expr(stmt->as.for_stmt.init_expr);
    ast_free_expr(stmt->as.for_stmt.cond);
    ast_free_expr(stmt->as.for_stmt.update);
    ast_free_stmt(stmt->as.for_stmt.body);
    break;
  case STMT_BREAK:
  case STMT_CONTINUE:
    break;
  case STMT_RETURN:
    ast_free_expr(stmt->as.return_stmt.expr);
    break;
  case STMT_BLOCK:
    ast_free_block(stmt->as.block_stmt.block);
    break;
  }
  free(stmt);
}

void ast_free_expr(Expr *expr) {
  if (!expr) {
    return;
  }
  switch (expr->kind) {
  case EXPR_INT_LIT:
    break;
  case EXPR_VAR:
    free(expr->as.var.name);
    break;
  case EXPR_UNARY:
    ast_free_expr(expr->as.unary.operand);
    break;
  case EXPR_BINARY:
    ast_free_expr(expr->as.binary.left);
    ast_free_expr(expr->as.binary.right);
    break;
  case EXPR_ASSIGN:
    ast_free_expr(expr->as.assign.target);
    ast_free_expr(expr->as.assign.value);
    break;
  case EXPR_CALL:
    free(expr->as.call.name);
    if (expr->as.call.args) {
      for (size_t i = 0; i < expr->as.call.arg_count; i++) {
        ast_free_expr(expr->as.call.args[i]);
      }
      free(expr->as.call.args);
    }
    break;
  case EXPR_GROUP:
    ast_free_expr(expr->as.group.inner);
    break;
  }
  free(expr);
}

void ast_free_func_decl(FuncDecl *decl) {
  if (!decl) {
    return;
  }
  free(decl->name);
  free_params(decl->params, decl->param_count);
  free(decl);
}

void ast_free_func_def(FuncDef *def) {
  if (!def) {
    return;
  }
  free(def->name);
  free_params(def->params, def->param_count);
  ast_free_block(def->body);
  free(def);
}

void ast_free_external(External *ext) {
  if (!ext) {
    return;
  }
  if (ext->kind == EXT_FUNC_DECL) {
    ast_free_func_decl(ext->as.func_decl);
  } else {
    ast_free_func_def(ext->as.func_def);
  }
}

void ast_free_program(Program *program) {
  if (!program) {
    return;
  }
  for (size_t i = 0; i < program->external_count; i++) {
    ast_free_external(&program->externals[i]);
  }
  free(program->externals);
  free(program);
}

static void print_params(FILE *out, const Param *params, size_t param_count, bool is_void_params,
                         bool is_def) {
  if (is_void_params || param_count == 0) {
    fputs("void", out);
    return;
  }
  for (size_t i = 0; i < param_count; i++) {
    if (i > 0) {
      fputs(", ", out);
    }
    if (is_def) {
      fputs("int ", out);
      fputs(params[i].name ? params[i].name : "", out);
    } else {
      fputs("int", out);
      if (params[i].name) {
        fputc(' ', out);
        fputs(params[i].name, out);
      }
    }
  }
}

static void ast_print_expr(const Expr *expr, FILE *out, int indent);
static void ast_print_stmt(const Stmt *stmt, FILE *out, int indent);
static void ast_print_block(const Block *block, FILE *out, int indent);

static void ast_print_func_decl(const FuncDecl *decl, FILE *out, int indent) {
  print_indent(out, indent);
  fprintf(out, "FunctionDecl %s %s(", cm_type_name(decl->return_type), decl->name);
  print_params(out, decl->params, decl->param_count, decl->is_void_params, false);
  fputs(")", out);
  print_span_suffix(out, &decl->span);
  fputc('\n', out);
}

static void ast_print_func_def(const FuncDef *def, FILE *out, int indent) {
  print_indent(out, indent);
  fprintf(out, "FunctionDef %s %s(", cm_type_name(def->return_type), def->name);
  print_params(out, def->params, def->param_count, def->is_void_params, true);
  fputs(")", out);
  print_span_suffix(out, &def->span);
  fputc('\n', out);
  ast_print_block(def->body, out, indent + 1);
}

static void ast_print_local(const LocalDecl *local, FILE *out, int indent) {
  print_indent(out, indent);
  if (local->init) {
    fprintf(out, "LocalDecl int %s =", local->name);
    print_span_suffix(out, &local->span);
    fputc('\n', out);
    ast_print_expr(local->init, out, indent + 1);
  } else {
    fprintf(out, "LocalDecl int %s", local->name);
    print_span_suffix(out, &local->span);
    fputc('\n', out);
  }
}

static void ast_print_block(const Block *block, FILE *out, int indent) {
  if (!block) {
    return;
  }
  print_indent(out, indent);
  fputs("Block", out);
  print_span_suffix(out, &block->span);
  fputc('\n', out);
  for (size_t i = 0; i < block->item_count; i++) {
    if (block->items[i].kind == BLOCK_LOCAL) {
      ast_print_local(block->items[i].as.local, out, indent + 1);
    } else {
      ast_print_stmt(block->items[i].as.stmt, out, indent + 1);
    }
  }
}

static void ast_print_stmt(const Stmt *stmt, FILE *out, int indent) {
  if (!stmt) {
    return;
  }
  switch (stmt->kind) {
  case STMT_EXPR:
    if (!stmt->as.expr_stmt.expr) {
      print_indent(out, indent);
      fputs("EmptyStmt", out);
      print_span_suffix(out, &stmt->span);
      fputc('\n', out);
    } else {
      print_indent(out, indent);
      fputs("ExprStmt", out);
      print_span_suffix(out, &stmt->span);
      fputc('\n', out);
      ast_print_expr(stmt->as.expr_stmt.expr, out, indent + 1);
    }
    break;
  case STMT_IF:
    print_indent(out, indent);
    fputs("If", out);
    print_span_suffix(out, &stmt->span);
    fputc('\n', out);
    ast_print_expr(stmt->as.if_stmt.cond, out, indent + 1);
    ast_print_stmt(stmt->as.if_stmt.then_branch, out, indent + 1);
    if (stmt->as.if_stmt.else_branch) {
      print_indent(out, indent);
      fputs("Else\n", out);
      ast_print_stmt(stmt->as.if_stmt.else_branch, out, indent + 1);
    }
    break;
  case STMT_WHILE:
    print_indent(out, indent);
    fputs("While", out);
    print_span_suffix(out, &stmt->span);
    fputc('\n', out);
    ast_print_expr(stmt->as.while_stmt.cond, out, indent + 1);
    ast_print_stmt(stmt->as.while_stmt.body, out, indent + 1);
    break;
  case STMT_FOR:
    print_indent(out, indent);
    fputs("For", out);
    print_span_suffix(out, &stmt->span);
    fputc('\n', out);
    if (stmt->as.for_stmt.init_decl) {
      ast_print_local(stmt->as.for_stmt.init_decl, out, indent + 1);
    } else if (stmt->as.for_stmt.init_expr) {
      ast_print_expr(stmt->as.for_stmt.init_expr, out, indent + 1);
    } else {
      print_indent(out, indent + 1);
      fputs("(no init)\n", out);
    }
    if (stmt->as.for_stmt.cond) {
      ast_print_expr(stmt->as.for_stmt.cond, out, indent + 1);
    } else {
      print_indent(out, indent + 1);
      fputs("(cond true)\n", out);
    }
    if (stmt->as.for_stmt.update) {
      ast_print_expr(stmt->as.for_stmt.update, out, indent + 1);
    } else {
      print_indent(out, indent + 1);
      fputs("(no update)\n", out);
    }
    ast_print_stmt(stmt->as.for_stmt.body, out, indent + 1);
    break;
  case STMT_BREAK:
    print_indent(out, indent);
    fputs("Break", out);
    print_span_suffix(out, &stmt->span);
    fputc('\n', out);
    break;
  case STMT_CONTINUE:
    print_indent(out, indent);
    fputs("Continue", out);
    print_span_suffix(out, &stmt->span);
    fputc('\n', out);
    break;
  case STMT_RETURN:
    print_indent(out, indent);
    fputs("Return", out);
    print_span_suffix(out, &stmt->span);
    fputc('\n', out);
    if (stmt->as.return_stmt.expr) {
      ast_print_expr(stmt->as.return_stmt.expr, out, indent + 1);
    }
    break;
  case STMT_BLOCK:
    ast_print_block(stmt->as.block_stmt.block, out, indent);
    break;
  }
}

static void ast_print_expr(const Expr *expr, FILE *out, int indent) {
  if (!expr) {
    return;
  }
  switch (expr->kind) {
  case EXPR_INT_LIT:
    print_indent(out, indent);
    fprintf(out, "IntLit %d", expr->as.int_lit.value);
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    break;
  case EXPR_VAR:
    print_indent(out, indent);
    fprintf(out, "Var %s", expr->as.var.name);
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    break;
  case EXPR_UNARY:
    print_indent(out, indent);
    fprintf(out, "Unary %s", unary_op_name(expr->as.unary.op));
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    ast_print_expr(expr->as.unary.operand, out, indent + 1);
    break;
  case EXPR_BINARY:
    print_indent(out, indent);
    fprintf(out, "Binary %s", binary_op_name(expr->as.binary.op));
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    ast_print_expr(expr->as.binary.left, out, indent + 1);
    ast_print_expr(expr->as.binary.right, out, indent + 1);
    break;
  case EXPR_ASSIGN:
    print_indent(out, indent);
    fputs("Assign", out);
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    ast_print_expr(expr->as.assign.target, out, indent + 1);
    ast_print_expr(expr->as.assign.value, out, indent + 1);
    break;
  case EXPR_CALL:
    print_indent(out, indent);
    fprintf(out, "Call %s", expr->as.call.name);
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    for (size_t i = 0; i < expr->as.call.arg_count; i++) {
      ast_print_expr(expr->as.call.args[i], out, indent + 1);
    }
    break;
  case EXPR_GROUP:
    print_indent(out, indent);
    fputs("Group", out);
    print_span_suffix(out, &expr->span);
    fputc('\n', out);
    ast_print_expr(expr->as.group.inner, out, indent + 1);
    break;
  }
}

void ast_print_program(const Program *program, FILE *out) {
  if (!program || !out) {
    return;
  }
  print_indent(out, 0);
  fputs("Program", out);
  print_span_suffix(out, &program->span);
  fputc('\n', out);
  for (size_t i = 0; i < program->external_count; i++) {
    const External *ext = &program->externals[i];
    if (ext->kind == EXT_FUNC_DECL) {
      ast_print_func_decl(ext->as.func_decl, out, 1);
    } else {
      ast_print_func_def(ext->as.func_def, out, 1);
    }
  }
}