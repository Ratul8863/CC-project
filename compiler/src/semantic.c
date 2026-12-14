/*
 * semantic.c — Two-pass semantic analysis for C Minor.
 */

#include "semantic.h"

#include "compiler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct FunctionEntry {
  char *name;
  Symbol *sym;
  size_t first_external; /* index of the earliest prototype/definition in the file */
} FunctionEntry;

/*
 * Hard cap on raw AST expression depth (operators of any kind). The SRS nesting
 * minimum (16) counts parenthesised sub-expressions and nested calls; this cap only
 * bounds recursion for pathological input such as thousands of unary minus signs.
 */
#define CMINOR_MAX_EXPR_AST_DEPTH 256

typedef struct SemanticPass {
  DiagnosticBag *bag;
  SemanticContext *ctx;
  FunctionEntry functions[CMINOR_MAX_FUNCTIONS];
  size_t function_count;
  FuncDef *current_function;
  int loop_depth;
  int block_depth;
  int expr_depth;     /* SRS nesting: ( ... ) groups and nested calls */
  int expr_ast_depth; /* robustness bound on total operator depth */
  size_t current_external; /* external being collected or analyzed */
  int locals_in_block;
} SemanticPass;

static void track_symbol(SemanticPass *pass, Symbol *sym) {
  SemanticContext *ctx = pass->ctx;
  size_t need = ctx->symbol_count + 1;
  if (need > ctx->symbol_count) {
    Symbol **grown = realloc(ctx->all_symbols, need * sizeof(Symbol *));
    if (!grown) {
      abort();
    }
    ctx->all_symbols = grown;
  }
  ctx->all_symbols[ctx->symbol_count++] = sym;
}

static void scope_pop_keep_syms(ScopeStack *stack) {
  if (!stack || !stack->current) {
    return;
  }
  Scope *leaving = stack->current;
  stack->current = leaving->parent;
  leaving->symbols = NULL;
  free(leaving);
}

static Symbol *find_function(SemanticPass *pass, const char *name) {
  if (!name) {
    return NULL;
  }
  for (size_t i = 0; i < pass->function_count; i++) {
    if (strcmp(pass->functions[i].name, name) == 0) {
      return pass->functions[i].sym;
    }
  }
  return NULL;
}

static void register_function(SemanticPass *pass, Symbol *sym) {
  if (pass->function_count >= CMINOR_MAX_FUNCTIONS) {
    return;
  }
  pass->functions[pass->function_count].name = sym->name;
  pass->functions[pass->function_count].sym = sym;
  pass->functions[pass->function_count].first_external = pass->current_external;
  pass->function_count++;
}

static void declare_function(SemanticPass *pass, Span span, CmType return_type, const char *name,
                             Param *params, size_t param_count, bool is_void_params, bool defined,
                             void *ast_node) {
  (void)params;
  int pcount = is_void_params ? 0 : (int)param_count;
  if (pcount > CMINOR_MAX_PARAMS) {
    diag_error(pass->bag, DIAG_UNSUPPORTED_FEATURE, "at most 6 parameters allowed", span.path,
               span.start_line, span.start_col);
  }

  Symbol *sym = symbol_create(name, SYMBOL_FUNCTION);
  sym->return_type = return_type;
  sym->param_count = pcount;
  sym->is_void_params = is_void_params;
  sym->defined = defined;
  sym->line = span.start_line;
  sym->col = span.start_col;
  sym->ast_node = ast_node;

  Symbol *existing = find_function(pass, name);
  if (existing == NULL) {
    Symbol *conflict = scope_declare(&pass->ctx->scopes, sym);
    if (conflict) {
      diag_error_related(pass->bag, DIAG_NAME_ERROR, "redefinition of function (conflict in scope)",
                         span.path, span.start_line, span.start_col, span.path, conflict->line,
                         conflict->col, "previous declaration");
      symbol_destroy(sym);
      return;
    }
    register_function(pass, sym);
    track_symbol(pass, sym);
  } else {
    if (existing->return_type != return_type || existing->param_count != pcount) {
      diag_error_related(pass->bag, DIAG_TYPE_ERROR, "conflicting declarations of function",
                         span.path, span.start_line, span.start_col, span.path, existing->line,
                         existing->col, "previous declaration");
    }
    if (existing->defined && defined) {
      diag_error_related(pass->bag, DIAG_NAME_ERROR, "redefinition of function", span.path,
                         span.start_line, span.start_col, span.path, existing->line, existing->col,
                         "previous definition");
    }
    if (defined) {
      existing->defined = true;
      existing->ast_node = ast_node;
      existing->line = span.start_line;
      existing->col = span.start_col;
    }
    symbol_destroy(sym);
  }
}

static void require_int(SemanticPass *pass, const Expr *expr, const char *what) {
  if (expr && expr->inferred_type == CM_TYPE_VOID) {
    char buf[256];
    snprintf(buf, sizeof(buf), "%s has void type", what);
    diag_error(pass->bag, DIAG_TYPE_ERROR, buf, expr->span.path, expr->span.start_line,
               expr->span.start_col);
  }
}

static bool is_modifiable_lvalue(const Expr *expr);
static void analyze_expr(SemanticPass *pass, Expr *expr);
static void analyze_stmt(SemanticPass *pass, Stmt *stmt);
static void analyze_local(SemanticPass *pass, LocalDecl *decl);
static void analyze_block(SemanticPass *pass, Block *block, bool new_scope);

static bool is_modifiable_lvalue(const Expr *expr) {
  if (!expr) {
    return false;
  }
  if (expr->kind == EXPR_GROUP) {
    return is_modifiable_lvalue(expr->as.group.inner);
  }
  return expr->kind == EXPR_VAR && expr->is_lvalue;
}

static void analyze_expr(SemanticPass *pass, Expr *expr) {
  if (!expr) {
    return;
  }

  /*
   * Nesting level (CM-NFR-002): a parenthesised sub-expression or a call argument list
   * opens a level. Flat operator chains such as a + b + c + ... do not nest.
   */
  int nest = expr->kind == EXPR_GROUP || expr->kind == EXPR_CALL;
  if (nest) {
    pass->expr_depth++;
    if (pass->expr_depth > CMINOR_MAX_EXPR_NESTING) {
      diag_error(pass->bag, DIAG_LIMIT_ERROR, "expression nesting exceeds 16", expr->span.path,
                 expr->span.start_line, expr->span.start_col);
    }
  }
  pass->expr_ast_depth++;
  if (pass->expr_ast_depth == CMINOR_MAX_EXPR_AST_DEPTH + 1) {
    diag_error(pass->bag, DIAG_LIMIT_ERROR, "expression is too deeply nested", expr->span.path,
               expr->span.start_line, expr->span.start_col);
  }
  if (pass->expr_ast_depth > CMINOR_MAX_EXPR_AST_DEPTH) {
    pass->expr_ast_depth--;
    if (nest) {
      pass->expr_depth--;
    }
    expr->inferred_type = CM_TYPE_INT;
    return;
  }

  expr->is_lvalue = false;
  expr->resolved_symbol = NULL;

  switch (expr->kind) {
  case EXPR_INT_LIT:
    expr->inferred_type = CM_TYPE_INT;
    break;

  case EXPR_VAR: {
    Symbol *sym = scope_lookup(&pass->ctx->scopes, expr->as.var.name);
    if (!sym) {
      char buf[128];
      snprintf(buf, sizeof(buf), "undeclared identifier '%s'", expr->as.var.name);
      diag_error(pass->bag, DIAG_NAME_ERROR, buf, expr->span.path, expr->span.start_line,
                 expr->span.start_col);
      expr->inferred_type = CM_TYPE_INT;
    } else if (sym->kind == SYMBOL_FUNCTION) {
      char buf[128];
      snprintf(buf, sizeof(buf), "function '%s' used as a value", expr->as.var.name);
      diag_error(pass->bag, DIAG_TYPE_ERROR, buf, expr->span.path, expr->span.start_line,
                 expr->span.start_col);
      expr->inferred_type = CM_TYPE_INT;
    } else {
      expr->inferred_type = CM_TYPE_INT;
      expr->is_lvalue = true;
      expr->resolved_symbol = sym;
    }
    break;
  }

  case EXPR_GROUP:
    analyze_expr(pass, expr->as.group.inner);
    expr->inferred_type = expr->as.group.inner->inferred_type;
    expr->is_lvalue = expr->as.group.inner->is_lvalue;
    expr->resolved_symbol = expr->as.group.inner->resolved_symbol;
    break;

  case EXPR_UNARY:
    analyze_expr(pass, expr->as.unary.operand);
    require_int(pass, expr->as.unary.operand, "operand of unary operator");
    expr->inferred_type = CM_TYPE_INT;
    break;

  case EXPR_BINARY:
    analyze_expr(pass, expr->as.binary.left);
    analyze_expr(pass, expr->as.binary.right);
    require_int(pass, expr->as.binary.left, "left operand of binary operator");
    require_int(pass, expr->as.binary.right, "right operand of binary operator");
    expr->inferred_type = CM_TYPE_INT;
    break;

  case EXPR_ASSIGN:
    analyze_expr(pass, expr->as.assign.target);
    analyze_expr(pass, expr->as.assign.value);
    if (!is_modifiable_lvalue(expr->as.assign.target)) {
      diag_error(pass->bag, DIAG_TYPE_ERROR, "assignment target must be a modifiable int variable",
                 expr->as.assign.target->span.path, expr->as.assign.target->span.start_line,
                 expr->as.assign.target->span.start_col);
    }
    require_int(pass, expr->as.assign.value, "assignment value");
    expr->inferred_type = CM_TYPE_INT;
    break;

  case EXPR_CALL: {
    for (size_t i = 0; i < expr->as.call.arg_count; i++) {
      analyze_expr(pass, expr->as.call.args[i]);
      require_int(pass, expr->as.call.args[i], "call argument");
    }
    Symbol *sym = scope_lookup(&pass->ctx->scopes, expr->as.call.name);
    if (!sym || sym->kind != SYMBOL_FUNCTION) {
      char buf[128];
      snprintf(buf, sizeof(buf), "call to undeclared function '%s'", expr->as.call.name);
      diag_error(pass->bag, DIAG_NAME_ERROR, buf, expr->as.call.name_span.path,
                 expr->as.call.name_span.start_line, expr->as.call.name_span.start_col);
      expr->inferred_type = CM_TYPE_INT;
    } else {
      for (size_t f = 0; f < pass->function_count; f++) {
        if (pass->functions[f].sym == sym && pass->functions[f].first_external > pass->current_external) {
          char buf[192];
          snprintf(buf, sizeof(buf),
                   "function '%s' is called before its declaration (add a prototype above)", sym->name);
          diag_error_related(pass->bag, DIAG_NAME_ERROR, buf, expr->as.call.name_span.path,
                             expr->as.call.name_span.start_line, expr->as.call.name_span.start_col,
                             expr->as.call.name_span.path, sym->line, sym->col, "declared here");
          break;
        }
      }
      if ((int)expr->as.call.arg_count != sym->param_count) {
        char buf[160];
        snprintf(buf, sizeof(buf), "function '%s' expects %d argument(s), got %u", sym->name,
                 sym->param_count, (unsigned)expr->as.call.arg_count);
        diag_error(pass->bag, DIAG_CALL_ERROR, buf, expr->span.path, expr->span.start_line,
                   expr->span.start_col);
      }
      expr->inferred_type = sym->return_type;
      expr->resolved_symbol = sym;
    }
    break;
  }

  default:
    expr->inferred_type = CM_TYPE_INT;
    break;
  }

  pass->expr_ast_depth--;
  if (nest) {
    pass->expr_depth--;
  }
}

static void analyze_return(SemanticPass *pass, Stmt *stmt) {
  FuncDef *fn = pass->current_function;
  if (!fn) {
    return;
  }
  Expr *ret_expr = stmt->as.return_stmt.expr;

  if (fn->return_type == CM_TYPE_VOID) {
    if (ret_expr) {
      diag_error(pass->bag, DIAG_RETURN_ERROR, "void function cannot return a value", stmt->span.path,
                 stmt->span.start_line, stmt->span.start_col);
      analyze_expr(pass, ret_expr);
    }
  } else {
    if (!ret_expr) {
      diag_error(pass->bag, DIAG_RETURN_ERROR, "int function must return a value", stmt->span.path,
                 stmt->span.start_line, stmt->span.start_col);
    } else {
      analyze_expr(pass, ret_expr);
      require_int(pass, ret_expr, "return value");
    }
  }
}

static void analyze_local(SemanticPass *pass, LocalDecl *decl) {
  pass->locals_in_block++;
  if (pass->locals_in_block > CMINOR_MAX_LOCALS_PER_BLOCK) {
    diag_error(pass->bag, DIAG_LIMIT_ERROR, "more than 64 local declarations in one block",
               decl->span.path, decl->span.start_line, decl->span.start_col);
  }

  if (decl->init) {
    analyze_expr(pass, decl->init);
    if (decl->init->inferred_type == CM_TYPE_VOID) {
      diag_error(pass->bag, DIAG_TYPE_ERROR, "cannot initialize variable with void expression",
                 decl->span.path, decl->span.start_line, decl->span.start_col);
    }
  }

  Symbol *sym = symbol_create(decl->name, SYMBOL_LOCAL);
  sym->defined = true;
  sym->line = decl->span.start_line;
  sym->col = decl->span.start_col;
  sym->ast_node = decl;

  Symbol *conflict = scope_declare(&pass->ctx->scopes, sym);
  if (conflict) {
    char buf[128];
    snprintf(buf, sizeof(buf), "redefinition of '%s' in the same scope", decl->name);
    diag_error_related(pass->bag, DIAG_NAME_ERROR, buf, decl->span.path, decl->span.start_line,
                       decl->span.start_col, decl->span.path, conflict->line, conflict->col,
                       "previous declaration");
    symbol_destroy(sym);
  } else {
    track_symbol(pass, sym);
  }
}

static void analyze_stmt(SemanticPass *pass, Stmt *stmt) {
  if (!stmt) {
    return;
  }

  switch (stmt->kind) {
  case STMT_EXPR:
    if (stmt->as.expr_stmt.expr) {
      analyze_expr(pass, stmt->as.expr_stmt.expr);
    }
    break;

  case STMT_IF:
    analyze_expr(pass, stmt->as.if_stmt.cond);
    require_int(pass, stmt->as.if_stmt.cond, "if condition");
    analyze_stmt(pass, stmt->as.if_stmt.then_branch);
    if (stmt->as.if_stmt.else_branch) {
      analyze_stmt(pass, stmt->as.if_stmt.else_branch);
    }
    break;

  case STMT_WHILE:
    analyze_expr(pass, stmt->as.while_stmt.cond);
    require_int(pass, stmt->as.while_stmt.cond, "while condition");
    pass->loop_depth++;
    analyze_stmt(pass, stmt->as.while_stmt.body);
    pass->loop_depth--;
    break;

  case STMT_FOR: {
    int saved_locals = pass->locals_in_block;
    pass->block_depth++;
    if (pass->block_depth > CMINOR_MAX_BLOCK_NESTING) {
      diag_error(pass->bag, DIAG_LIMIT_ERROR, "block nesting exceeds 16", stmt->span.path,
                 stmt->span.start_line, stmt->span.start_col);
    }
    pass->locals_in_block = 0;
    scope_push(&pass->ctx->scopes, SCOPE_BLOCK);
    if (stmt->as.for_stmt.init_decl) {
      analyze_local(pass, stmt->as.for_stmt.init_decl);
    } else if (stmt->as.for_stmt.init_expr) {
      analyze_expr(pass, stmt->as.for_stmt.init_expr);
    }
    if (stmt->as.for_stmt.cond) {
      analyze_expr(pass, stmt->as.for_stmt.cond);
      require_int(pass, stmt->as.for_stmt.cond, "for condition");
    }
    if (stmt->as.for_stmt.update) {
      analyze_expr(pass, stmt->as.for_stmt.update);
    }
    pass->loop_depth++;
    analyze_stmt(pass, stmt->as.for_stmt.body);
    pass->loop_depth--;
    scope_pop_keep_syms(&pass->ctx->scopes);
    pass->block_depth--;
    pass->locals_in_block = saved_locals;
    break;
  }

  case STMT_BREAK:
    if (pass->loop_depth == 0) {
      diag_error(pass->bag, DIAG_CONTROL_FLOW_ERROR, "'break' outside loop", stmt->span.path,
                 stmt->span.start_line, stmt->span.start_col);
    }
    break;

  case STMT_CONTINUE:
    if (pass->loop_depth == 0) {
      diag_error(pass->bag, DIAG_CONTROL_FLOW_ERROR, "'continue' outside loop", stmt->span.path,
                 stmt->span.start_line, stmt->span.start_col);
    }
    break;

  case STMT_RETURN:
    analyze_return(pass, stmt);
    break;

  case STMT_BLOCK:
    analyze_block(pass, stmt->as.block_stmt.block, true);
    break;

  default:
    break;
  }
}

static void analyze_block(SemanticPass *pass, Block *block, bool new_scope) {
  if (!block) {
    return;
  }
  int saved_locals = pass->locals_in_block;
  if (new_scope) {
    pass->block_depth++;
    if (pass->block_depth > CMINOR_MAX_BLOCK_NESTING) {
      diag_error(pass->bag, DIAG_LIMIT_ERROR, "block nesting exceeds 16", block->span.path,
                 block->span.start_line, block->span.start_col);
    }
    pass->locals_in_block = 0;
    scope_push(&pass->ctx->scopes, SCOPE_BLOCK);
  }
  for (size_t i = 0; i < block->item_count; i++) {
    BlockItem *item = &block->items[i];
    if (item->kind == BLOCK_LOCAL) {
      analyze_local(pass, item->as.local);
    } else {
      analyze_stmt(pass, item->as.stmt);
    }
  }
  if (new_scope) {
    scope_pop_keep_syms(&pass->ctx->scopes);
    pass->block_depth--;
    pass->locals_in_block = saved_locals;
  }
}

static bool has_final_return(const Block *block) {
  if (!block || block->item_count == 0) {
    return false;
  }
  BlockItem *last = &block->items[block->item_count - 1];
  if (last->kind != BLOCK_STMT || !last->as.stmt) {
    return false;
  }
  Stmt *stmt = last->as.stmt;
  return stmt->kind == STMT_RETURN && stmt->as.return_stmt.expr != NULL;
}

static void analyze_function(SemanticPass *pass, FuncDef *fn) {
  pass->current_function = fn;
  scope_push(&pass->ctx->scopes, SCOPE_FUNCTION);

  for (size_t i = 0; i < fn->param_count; i++) {
    Param *p = &fn->params[i];
    if (!p->name) {
      continue;
    }
    Symbol *sym = symbol_create(p->name, SYMBOL_PARAM);
    sym->defined = true;
    sym->line = p->span.start_line;
    sym->col = p->span.start_col;
    sym->ast_node = p;

    Symbol *conflict = scope_declare(&pass->ctx->scopes, sym);
    if (conflict) {
      char buf[128];
      snprintf(buf, sizeof(buf), "redefinition of parameter '%s'", p->name);
      diag_error(pass->bag, DIAG_NAME_ERROR, buf, p->span.path, p->span.start_line, p->span.start_col);
      symbol_destroy(sym);
    } else {
      track_symbol(pass, sym);
    }
  }

  analyze_block(pass, fn->body, false);

  if (fn->return_type == CM_TYPE_INT && !has_final_return(fn->body)) {
    char buf[128];
    snprintf(buf, sizeof(buf), "int function '%s' must end with a top-level return <expr>;", fn->name);
    diag_error(pass->bag, DIAG_RETURN_ERROR, buf, fn->span.path, fn->span.start_line, fn->span.start_col);
  }

  scope_pop_keep_syms(&pass->ctx->scopes);
  pass->current_function = NULL;
}

static void pass_collect_externals(SemanticPass *pass, Program *program) {
  for (size_t i = 0; i < program->external_count; i++) {
    External *ext = &program->externals[i];
    pass->current_external = i;
    if (ext->kind == EXT_FUNC_DECL) {
      FuncDecl *d = ext->as.func_decl;
      declare_function(pass, d->span, d->return_type, d->name, d->params, d->param_count,
                       d->is_void_params, false, d);
    } else {
      FuncDef *d = ext->as.func_def;
      declare_function(pass, d->span, d->return_type, d->name, d->params, d->param_count,
                       d->is_void_params, true, d);
    }
  }

  Symbol *main_sym = find_function(pass, "main");
  if (!main_sym || !main_sym->defined) {
    diag_error(pass->bag, DIAG_NAME_ERROR, "program must define exactly one int main(void)",
               program->span.path, program->span.start_line, program->span.start_col);
  } else if (main_sym->return_type != CM_TYPE_INT || main_sym->param_count != 0) {
    diag_error(pass->bag, DIAG_TYPE_ERROR, "main must be declared as int main(void)", program->span.path,
               main_sym->line, main_sym->col);
  }

  for (size_t i = 0; i < pass->function_count; i++) {
    Symbol *sym = pass->functions[i].sym;
    if (!sym->defined) {
      char buf[128];
      snprintf(buf, sizeof(buf), "function '%s' declared but not defined", sym->name);
      diag_error(pass->bag, DIAG_NAME_ERROR, buf, program->span.path, sym->line, sym->col);
    }
  }
}

void semantic_context_free(SemanticContext *ctx) {
  if (!ctx) {
    return;
  }
  for (size_t i = 0; i < ctx->symbol_count; i++) {
    symbol_destroy(ctx->all_symbols[i]);
  }
  free(ctx->all_symbols);
  while (ctx->scopes.current) {
    Scope *scope = ctx->scopes.current;
    ctx->scopes.current = scope->parent;
    scope->symbols = NULL;
    free(scope);
  }
  free(ctx);
}

void semantic_dump_symbols(const SemanticContext *ctx, FILE *out) {
  if (!ctx || !out) {
    return;
  }
  fputs("# Symbols\n", out);
  for (size_t i = 0; i < ctx->symbol_count; i++) {
    const Symbol *sym = ctx->all_symbols[i];
    if (sym->kind == SYMBOL_FUNCTION) {
      fputs("function ", out);
      fprintf(out, "%s %s(", cm_type_name(sym->return_type), sym->name);
      if (sym->param_count == 0) {
        fputs("void", out);
      } else {
        for (int p = 0; p < sym->param_count; p++) {
          if (p) {
            fputs(", ", out);
          }
          fputs("int", out);
        }
      }
      fprintf(out, ") scope=%d defined=%s @%d:%d\n", sym->scope_id,
              sym->defined ? "true" : "false", sym->line, sym->col);
    } else {
      fprintf(out, "%s int %s scope=%d @%d:%d\n", symbol_kind_name(sym->kind), sym->name,
              sym->scope_id, sym->line, sym->col);
    }
  }
}

int semantic_analyze(Program *program, DiagnosticBag *bag, SemanticContext **ctx_out) {
  if (!program || !bag) {
    return 0;
  }

  SemanticContext *ctx = calloc(1, sizeof(*ctx));
  if (!ctx) {
    abort();
  }
  scope_stack_init(&ctx->scopes);
  scope_push(&ctx->scopes, SCOPE_FILE);

  SemanticPass pass = {0};
  pass.bag = bag;
  pass.ctx = ctx;

  pass_collect_externals(&pass, program);

  if (!diag_has_errors(bag)) {
    for (size_t i = 0; i < program->external_count; i++) {
      External *ext = &program->externals[i];
      if (ext->kind == EXT_FUNC_DEF) {
        pass.current_external = i;
        analyze_function(&pass, ext->as.func_def);
      }
    }
  }

  if (ctx_out && !diag_has_errors(bag)) {
    *ctx_out = ctx;
  } else {
    if (ctx_out) {
      *ctx_out = NULL;
    }
    semantic_context_free(ctx);
  }

  return diag_has_errors(bag) ? 0 : 1;
}