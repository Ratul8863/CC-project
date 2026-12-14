/*
 * ir_builder.c — AST → student IR (TAC).
 */

#include "ir.h"

#include "ast.h"
#include "symbol_table.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct LocalSlotMap {
  uintptr_t key;
  char *local_name;
} LocalSlotMap;

typedef struct LoopLabels {
  char *continue_label;
  char *break_label;
} LoopLabels;

typedef struct IRBuilder {
  int temp_id;
  int label_id;
  int local_id;
  IRFunction *fn;
  IRBlock *current;
  char **locals;
  size_t local_count;
  char **params;
  size_t param_count;
  LocalSlotMap *slot_map;
  size_t slot_count;
  size_t slot_cap;
  LoopLabels *loop_stack;
  size_t loop_depth;
  size_t loop_cap;
} IRBuilder;

static void *xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p && n) {
    abort();
  }
  return p;
}

static char *xstrdup(const char *s) {
  size_t n = strlen(s) + 1;
  char *copy = xmalloc(n);
  memcpy(copy, s, n);
  return copy;
}

/* "<base><sep><id>" sized exactly, so long identifiers keep their unique suffix. */
static char *xname_with_id(const char *base, const char *sep, int id) {
  int n = snprintf(NULL, 0, "%s%s%d", base, sep, id);
  char *out = xmalloc((size_t)n + 1);
  snprintf(out, (size_t)n + 1, "%s%s%d", base, sep, id);
  return out;
}

static IRValue ir_val_clone(const IRValue *v) {
  if (v->kind == IR_VAL_CONST) {
    return ir_val_const(v->as.constant);
  }
  if (v->kind == IR_VAL_TEMP) {
    return ir_val_temp(v->as.name);
  }
  return ir_val_local(v->as.name);
}

static void grow_locals(IRBuilder *b, const char *name) {
  size_t n = b->local_count + 1;
  char **grown = realloc(b->locals, n * sizeof(char *));
  if (!grown) {
    abort();
  }
  b->locals = grown;
  b->locals[b->local_count++] = xstrdup(name);
}

static IRBlock *start_block(IRBuilder *b, const char *label) {
  size_t n = b->fn->block_count + 1;
  IRBlock *grown = realloc(b->fn->blocks, n * sizeof(IRBlock));
  if (!grown) {
    abort();
  }
  b->fn->blocks = grown;
  IRBlock *block = &b->fn->blocks[b->fn->block_count++];
  memset(block, 0, sizeof(*block));
  block->label = xstrdup(label);
  b->current = block;
  return block;
}

static IRInstr *emit(IRBuilder *b, IRInstrKind kind) {
  IRBlock *block = b->current;
  size_t n = block->instr_count + 1;
  IRInstr *grown = realloc(block->instrs, n * sizeof(IRInstr));
  if (!grown) {
    abort();
  }
  block->instrs = grown;
  IRInstr *ins = &block->instrs[block->instr_count++];
  memset(ins, 0, sizeof(*ins));
  ins->kind = kind;
  return ins;
}

static bool block_sealed(const IRBlock *block) {
  if (!block || block->instr_count == 0) {
    return false;
  }
  IRInstrKind k = block->instrs[block->instr_count - 1].kind;
  return k == IR_INSTR_JMP || k == IR_INSTR_BR || k == IR_INSTR_RET;
}

static void ensure_open(IRBuilder *b) {
  if (block_sealed(b->current)) {
    char buf[64];
    snprintf(buf, sizeof(buf), "dead%d", ++b->label_id);
    start_block(b, buf);
  }
}

static char *new_temp(IRBuilder *b) {
  char buf[32];
  snprintf(buf, sizeof(buf), "t%d", ++b->temp_id);
  return xstrdup(buf);
}

static char *new_label(IRBuilder *b, const char *hint) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%s%d", hint, ++b->label_id);
  return xstrdup(buf);
}

static char *new_local(IRBuilder *b, const char *hint) {
  char *name = xname_with_id(hint, ".", ++b->local_id);
  grow_locals(b, name);
  free(name);
  return b->locals[b->local_count - 1];
}

static const char *slot_for_key(IRBuilder *b, uintptr_t key, const char *hint, bool alloc_slot) {
  for (size_t i = 0; i < b->slot_count; i++) {
    if (b->slot_map[i].key == key) {
      return b->slot_map[i].local_name;
    }
  }
  if (!alloc_slot) {
    return NULL;
  }
  const char *loc = new_local(b, hint);
  if (b->slot_count == b->slot_cap) {
    size_t nc = b->slot_cap ? b->slot_cap * 2 : 8;
    LocalSlotMap *gm = realloc(b->slot_map, nc * sizeof(LocalSlotMap));
    if (!gm) {
      abort();
    }
    b->slot_map = gm;
    b->slot_cap = nc;
  }
  b->slot_map[b->slot_count].key = key;
  b->slot_map[b->slot_count].local_name = xstrdup(loc);
  b->slot_count++;
  IRInstr *ins = emit(b, IR_INSTR_ALLOC);
  ins->as.alloca.local_name = xstrdup(loc);
  return loc;
}

static void push_loop(IRBuilder *b, const char *cont, const char *brk) {
  if (b->loop_depth == b->loop_cap) {
    size_t nc = b->loop_cap ? b->loop_cap * 2 : 4;
    LoopLabels *gm = realloc(b->loop_stack, nc * sizeof(LoopLabels));
    if (!gm) {
      abort();
    }
    b->loop_stack = gm;
    b->loop_cap = nc;
  }
  b->loop_stack[b->loop_depth].continue_label = xstrdup(cont);
  b->loop_stack[b->loop_depth].break_label = xstrdup(brk);
  b->loop_depth++;
}

static void pop_loop(IRBuilder *b) {
  if (b->loop_depth == 0) {
    return;
  }
  b->loop_depth--;
  free(b->loop_stack[b->loop_depth].continue_label);
  free(b->loop_stack[b->loop_depth].break_label);
  b->loop_stack[b->loop_depth].continue_label = NULL;
  b->loop_stack[b->loop_depth].break_label = NULL;
}

static IRValue gen_expr(IRBuilder *b, Expr *expr);
static void gen_stmt(IRBuilder *b, Stmt *stmt);
static void gen_block(IRBuilder *b, Block *block);

static const char *binop_ir_name(BinaryOp op) {
  switch (op) {
  case BIN_ADD:
    return "add";
  case BIN_SUB:
    return "sub";
  case BIN_MUL:
    return "mul";
  case BIN_DIV:
    return "sdiv";
  case BIN_MOD:
    return "srem";
  case BIN_LT:
    return "slt";
  case BIN_LE:
    return "sle";
  case BIN_GT:
    return "sgt";
  case BIN_GE:
    return "sge";
  case BIN_EQ:
    return "eq";
  case BIN_NE:
    return "ne";
  default:
    return "add";
  }
}

static IRValue gen_short_circuit(IRBuilder *b, Expr *expr, bool is_and) {
  char *rhs_l = new_label(b, "sc.rhs");
  char *join_l = new_label(b, "sc.join");
  const char *res = new_local(b, "sc");
  /* Allocate the short-circuit result slot before branching. */
  IRInstr *al = emit(b, IR_INSTR_ALLOC);
  al->as.alloca.local_name = xstrdup(res);

  IRValue left = gen_expr(b, expr->as.binary.left);

  if (is_and) {
    char *false_l = new_label(b, "sc.false");
    IRInstr *br = emit(b, IR_INSTR_BR);
    br->as.branch.cond = ir_val_clone(&left);
    br->as.branch.then_label = xstrdup(rhs_l);
    br->as.branch.else_label = xstrdup(false_l);

    start_block(b, false_l);
    IRInstr *st0 = emit(b, IR_INSTR_STORE);
    st0->as.store.value = ir_val_const(0);
    st0->as.store.dest_local = xstrdup(res);
    IRInstr *j0 = emit(b, IR_INSTR_JMP);
    j0->as.jump.target_label = xstrdup(join_l);

    start_block(b, rhs_l);
    IRValue right = gen_expr(b, expr->as.binary.right);
    char *t = new_temp(b);
    IRInstr *cmp = emit(b, IR_INSTR_BINOP);
    cmp->as.binop.dest_temp = xstrdup(t);
    cmp->as.binop.op = xstrdup("ne");
    cmp->as.binop.left = ir_val_clone(&right);
    cmp->as.binop.right = ir_val_const(0);
    IRInstr *st1 = emit(b, IR_INSTR_STORE);
    st1->as.store.value = ir_val_temp(t);
    st1->as.store.dest_local = xstrdup(res);
    IRInstr *j1 = emit(b, IR_INSTR_JMP);
    j1->as.jump.target_label = xstrdup(join_l);
    ir_value_free(&right);
    free(t);
    free(false_l);
  } else {
    char *true_l = new_label(b, "sc.true");
    IRInstr *br = emit(b, IR_INSTR_BR);
    br->as.branch.cond = ir_val_clone(&left);
    br->as.branch.then_label = xstrdup(true_l);
    br->as.branch.else_label = xstrdup(rhs_l);

    start_block(b, true_l);
    IRInstr *st0 = emit(b, IR_INSTR_STORE);
    st0->as.store.value = ir_val_const(1);
    st0->as.store.dest_local = xstrdup(res);
    IRInstr *j0 = emit(b, IR_INSTR_JMP);
    j0->as.jump.target_label = xstrdup(join_l);

    start_block(b, rhs_l);
    IRValue right = gen_expr(b, expr->as.binary.right);
    char *t = new_temp(b);
    IRInstr *cmp = emit(b, IR_INSTR_BINOP);
    cmp->as.binop.dest_temp = xstrdup(t);
    cmp->as.binop.op = xstrdup("ne");
    cmp->as.binop.left = ir_val_clone(&right);
    cmp->as.binop.right = ir_val_const(0);
    IRInstr *st1 = emit(b, IR_INSTR_STORE);
    st1->as.store.value = ir_val_temp(t);
    st1->as.store.dest_local = xstrdup(res);
    IRInstr *j1 = emit(b, IR_INSTR_JMP);
    j1->as.jump.target_label = xstrdup(join_l);
    ir_value_free(&right);
    free(t);
    free(true_l);
  }

  ir_value_free(&left);
  start_block(b, join_l);
  char *out = new_temp(b);
  IRInstr *ld = emit(b, IR_INSTR_LOAD);
  ld->as.load.dest_temp = xstrdup(out);
  ld->as.load.src_local = xstrdup(res);

  free(rhs_l);
  free(join_l);
  IRValue result = ir_val_temp(out);
  free(out);
  return result;
}

static IRValue gen_expr(IRBuilder *b, Expr *expr) {
  if (!expr) {
    return ir_val_const(0);
  }

  switch (expr->kind) {
  case EXPR_INT_LIT:
    return ir_val_const(expr->as.int_lit.value);

  case EXPR_GROUP:
    return gen_expr(b, expr->as.group.inner);

  case EXPR_VAR: {
    Symbol *sym = (Symbol *)expr->resolved_symbol;
    uintptr_t key =
        sym && sym->ast_node ? (uintptr_t)sym->ast_node : (uintptr_t)expr;
    const char *loc = slot_for_key(b, key, expr->as.var.name, false);
    if (!loc) {
      return ir_val_const(0);
    }
    char *t = new_temp(b);
    IRInstr *ld = emit(b, IR_INSTR_LOAD);
    ld->as.load.dest_temp = xstrdup(t);
    ld->as.load.src_local = xstrdup(loc);
    IRValue v = ir_val_temp(t);
    free(t);
    return v;
  }

  case EXPR_UNARY: {
    IRValue operand = gen_expr(b, expr->as.unary.operand);
    char *t = new_temp(b);
    IRInstr *ins = emit(b, IR_INSTR_UNARY);
    ins->as.unary.dest_temp = xstrdup(t);
    switch (expr->as.unary.op) {
    case UNARY_PLUS:
      ins->as.unary.op = xstrdup("pos");
      break;
    case UNARY_MINUS:
      ins->as.unary.op = xstrdup("neg");
      break;
    case UNARY_NOT:
      ins->as.unary.op = xstrdup("not");
      break;
    default:
      ins->as.unary.op = xstrdup("pos");
      break;
    }
    ins->as.unary.operand = operand;
    IRValue v = ir_val_temp(t);
    free(t);
    return v;
  }

  case EXPR_BINARY:
    if (expr->as.binary.op == BIN_AND) {
      return gen_short_circuit(b, expr, true);
    }
    if (expr->as.binary.op == BIN_OR) {
      return gen_short_circuit(b, expr, false);
    }
    {
      IRValue left = gen_expr(b, expr->as.binary.left);
      IRValue right = gen_expr(b, expr->as.binary.right);
      char *t = new_temp(b);
      IRInstr *ins = emit(b, IR_INSTR_BINOP);
      ins->as.binop.dest_temp = xstrdup(t);
      ins->as.binop.op = xstrdup(binop_ir_name(expr->as.binary.op));
      ins->as.binop.left = left;
      ins->as.binop.right = right;
      IRValue v = ir_val_temp(t);
      free(t);
      return v;
    }

  case EXPR_ASSIGN: {
    IRValue val = gen_expr(b, expr->as.assign.value);
    Expr *target = expr->as.assign.target;
    while (target && target->kind == EXPR_GROUP) {
      target = target->as.group.inner;
    }
    Symbol *sym = target ? (Symbol *)target->resolved_symbol : NULL;
    uintptr_t key = sym && sym->ast_node ? (uintptr_t)sym->ast_node : (uintptr_t)target;
    const char *loc =
        slot_for_key(b, key, target && target->kind == EXPR_VAR ? target->as.var.name : "tmp", false);
    if (loc) {
      IRInstr *st = emit(b, IR_INSTR_STORE);
      st->as.store.value = ir_val_clone(&val);
      st->as.store.dest_local = xstrdup(loc);
    }
    return val;
  }

  case EXPR_CALL: {
    IRValue *args = NULL;
    if (expr->as.call.arg_count) {
      args = xmalloc(expr->as.call.arg_count * sizeof(IRValue));
    }
    for (size_t i = 0; i < expr->as.call.arg_count; i++) {
      args[i] = gen_expr(b, expr->as.call.args[i]);
    }
    if (expr->inferred_type == CM_TYPE_VOID) {
      IRInstr *ins = emit(b, IR_INSTR_CALL);
      ins->as.call.dest_temp = NULL;
      ins->as.call.func_name = xstrdup(expr->as.call.name);
      ins->as.call.args = args;
      ins->as.call.arg_count = expr->as.call.arg_count;
      return ir_val_const(0);
    }
    char *t = new_temp(b);
    IRInstr *ins = emit(b, IR_INSTR_CALL);
    ins->as.call.dest_temp = xstrdup(t);
    ins->as.call.func_name = xstrdup(expr->as.call.name);
    ins->as.call.args = args;
    ins->as.call.arg_count = expr->as.call.arg_count;
    IRValue v = ir_val_temp(t);
    free(t);
    return v;
  }

  default:
    return ir_val_const(0);
  }
}

static void gen_stmt(IRBuilder *b, Stmt *stmt) {
  if (!stmt) {
    return;
  }
  ensure_open(b);

  switch (stmt->kind) {
  case STMT_BLOCK:
    gen_block(b, stmt->as.block_stmt.block);
    break;

  case STMT_EXPR:
    if (stmt->as.expr_stmt.expr) {
      IRValue v = gen_expr(b, stmt->as.expr_stmt.expr);
      ir_value_free(&v);
    }
    break;

  case STMT_IF: {
    char *then_l = new_label(b, "if.then");
    char *else_l = new_label(b, "if.else");
    char *join_l = new_label(b, "if.join");
    IRValue cond = gen_expr(b, stmt->as.if_stmt.cond);
    bool has_else = stmt->as.if_stmt.else_branch != NULL;
    IRInstr *br = emit(b, IR_INSTR_BR);
    br->as.branch.cond = cond;
    br->as.branch.then_label = xstrdup(then_l);
    br->as.branch.else_label = xstrdup(has_else ? else_l : join_l);

    start_block(b, then_l);
    gen_stmt(b, stmt->as.if_stmt.then_branch);
    if (!block_sealed(b->current)) {
      IRInstr *j = emit(b, IR_INSTR_JMP);
      j->as.jump.target_label = xstrdup(join_l);
    }

    if (has_else) {
      start_block(b, else_l);
      gen_stmt(b, stmt->as.if_stmt.else_branch);
      if (!block_sealed(b->current)) {
        IRInstr *j = emit(b, IR_INSTR_JMP);
        j->as.jump.target_label = xstrdup(join_l);
      }
    }

    start_block(b, join_l);
    free(then_l);
    free(else_l);
    free(join_l);
    break;
  }

  case STMT_WHILE: {
    char *cond_l = new_label(b, "while.cond");
    char *body_l = new_label(b, "while.body");
    char *end_l = new_label(b, "while.end");

    IRInstr *j = emit(b, IR_INSTR_JMP);
    j->as.jump.target_label = xstrdup(cond_l);

    start_block(b, cond_l);
    IRValue cond = gen_expr(b, stmt->as.while_stmt.cond);
    IRInstr *br = emit(b, IR_INSTR_BR);
    br->as.branch.cond = cond;
    br->as.branch.then_label = xstrdup(body_l);
    br->as.branch.else_label = xstrdup(end_l);

    start_block(b, body_l);
    push_loop(b, cond_l, end_l);
    gen_stmt(b, stmt->as.while_stmt.body);
    pop_loop(b);
    if (!block_sealed(b->current)) {
      IRInstr *back = emit(b, IR_INSTR_JMP);
      back->as.jump.target_label = xstrdup(cond_l);
    }

    start_block(b, end_l);
    free(cond_l);
    free(body_l);
    free(end_l);
    break;
  }

  case STMT_FOR: {
    char *cond_l = new_label(b, "for.cond");
    char *body_l = new_label(b, "for.body");
    char *step_l = new_label(b, "for.step");
    char *end_l = new_label(b, "for.end");

    if (stmt->as.for_stmt.init_decl) {
      LocalDecl *d = stmt->as.for_stmt.init_decl;
      const char *loc = slot_for_key(b, (uintptr_t)d, d->name, true);
      if (d->init) {
        IRValue v = gen_expr(b, d->init);
        IRInstr *st = emit(b, IR_INSTR_STORE);
        st->as.store.value = v;
        st->as.store.dest_local = xstrdup(loc);
      }
    } else if (stmt->as.for_stmt.init_expr) {
      IRValue v = gen_expr(b, stmt->as.for_stmt.init_expr);
      ir_value_free(&v);
    }

    IRInstr *j0 = emit(b, IR_INSTR_JMP);
    j0->as.jump.target_label = xstrdup(cond_l);

    start_block(b, cond_l);
    if (stmt->as.for_stmt.cond) {
      IRValue cond = gen_expr(b, stmt->as.for_stmt.cond);
      IRInstr *br = emit(b, IR_INSTR_BR);
      br->as.branch.cond = cond;
      br->as.branch.then_label = xstrdup(body_l);
      br->as.branch.else_label = xstrdup(end_l);
    } else {
      IRInstr *j = emit(b, IR_INSTR_JMP);
      j->as.jump.target_label = xstrdup(body_l);
    }

    start_block(b, body_l);
    push_loop(b, step_l, end_l);
    gen_stmt(b, stmt->as.for_stmt.body);
    pop_loop(b);
    if (!block_sealed(b->current)) {
      IRInstr *j = emit(b, IR_INSTR_JMP);
      j->as.jump.target_label = xstrdup(step_l);
    }

    start_block(b, step_l);
    if (stmt->as.for_stmt.update) {
      IRValue v = gen_expr(b, stmt->as.for_stmt.update);
      ir_value_free(&v);
    }
    IRInstr *jback = emit(b, IR_INSTR_JMP);
    jback->as.jump.target_label = xstrdup(cond_l);

    start_block(b, end_l);
    free(cond_l);
    free(body_l);
    free(step_l);
    free(end_l);
    break;
  }

  case STMT_BREAK: {
    if (b->loop_depth > 0) {
      IRInstr *j = emit(b, IR_INSTR_JMP);
      j->as.jump.target_label =
          xstrdup(b->loop_stack[b->loop_depth - 1].break_label);
    }
    break;
  }

  case STMT_CONTINUE: {
    if (b->loop_depth > 0) {
      IRInstr *j = emit(b, IR_INSTR_JMP);
      j->as.jump.target_label =
          xstrdup(b->loop_stack[b->loop_depth - 1].continue_label);
    }
    break;
  }

  case STMT_RETURN:
    if (stmt->as.return_stmt.expr) {
      IRValue v = gen_expr(b, stmt->as.return_stmt.expr);
      IRInstr *ret = emit(b, IR_INSTR_RET);
      ret->as.ret.has_value = true;
      ret->as.ret.value = v;
    } else {
      IRInstr *ret = emit(b, IR_INSTR_RET);
      ret->as.ret.has_value = false;
    }
    break;

  default:
    break;
  }
}

static void gen_block(IRBuilder *b, Block *block) {
  if (!block) {
    return;
  }
  for (size_t i = 0; i < block->item_count; i++) {
    BlockItem *item = &block->items[i];
    if (item->kind == BLOCK_LOCAL) {
      LocalDecl *d = item->as.local;
      const char *loc = slot_for_key(b, (uintptr_t)d, d->name, true);
      if (d->init) {
        IRValue v = gen_expr(b, d->init);
        IRInstr *st = emit(b, IR_INSTR_STORE);
        st->as.store.value = v;
        st->as.store.dest_local = xstrdup(loc);
      }
    } else {
      gen_stmt(b, item->as.stmt);
    }
  }
}

static IRFunction *gen_function(FuncDef *fn) {
  IRBuilder b;
  memset(&b, 0, sizeof(b));

  IRFunction *func = xmalloc(sizeof(*func));
  memset(func, 0, sizeof(*func));
  func->name = xstrdup(fn->name);
  func->return_type = xstrdup(cm_type_name(fn->return_type));
  b.fn = func;

  for (size_t i = 0; i < fn->param_count; i++) {
    Param *p = &fn->params[i];
    if (!p->name) {
      continue;
    }
    char *pname = xname_with_id(p->name, ".p", b.local_id + 1);
    grow_locals(&b, pname);
  if (b.slot_count == b.slot_cap) {
      size_t nc = b.slot_cap ? b.slot_cap * 2 : 8;
      LocalSlotMap *gm = realloc(b.slot_map, nc * sizeof(LocalSlotMap));
      if (!gm) {
        abort();
      }
      b.slot_map = gm;
      b.slot_cap = nc;
    }
    b.slot_map[b.slot_count].key = (uintptr_t)p;
    b.slot_map[b.slot_count].local_name = xstrdup(pname);
    b.slot_count++;
    b.local_id++;

    size_t pn = func->param_count + 1;
    char **pg = realloc(func->params, pn * sizeof(char *));
    if (!pg) {
      abort();
    }
    func->params = pg;
    func->params[func->param_count++] = pname; /* ownership moves to func */
  }

  start_block(&b, "entry");

  for (size_t i = 0; i < func->param_count; i++) {
    IRInstr *a = emit(&b, IR_INSTR_ALLOC);
    a->as.alloca.local_name = xstrdup(func->params[i]);
    char arg_name[16];
    snprintf(arg_name, sizeof(arg_name), "arg%u", (unsigned)i);
    IRInstr *st = emit(&b, IR_INSTR_STORE);
    st->as.store.value = ir_val_temp(arg_name);
    st->as.store.dest_local = xstrdup(func->params[i]);
  }

  gen_block(&b, fn->body);

  if (!block_sealed(b.current)) {
    if (fn->return_type == CM_TYPE_VOID) {
      IRInstr *ret = emit(&b, IR_INSTR_RET);
      ret->as.ret.has_value = false;
    } else {
      IRInstr *ret = emit(&b, IR_INSTR_RET);
      ret->as.ret.has_value = true;
      ret->as.ret.value = ir_val_const(0);
    }
  }

  for (size_t i = 0; i < b.local_count; i++) {
    bool is_param = false;
    for (size_t j = 0; j < func->param_count; j++) {
      if (strcmp(b.locals[i], func->params[j]) == 0) {
        is_param = true;
        break;
      }
    }
    if (!is_param) {
      size_t n = func->local_count + 1;
      char **lg = realloc(func->locals, n * sizeof(char *));
      if (!lg) {
        abort();
      }
      func->locals = lg;
      func->locals[func->local_count++] = xstrdup(b.locals[i]);
    }
  }

  for (size_t i = 0; i < b.local_count; i++) {
    free(b.locals[i]);
  }
  free(b.locals);
  for (size_t i = 0; i < b.slot_count; i++) {
    free(b.slot_map[i].local_name);
  }
  free(b.slot_map);
  for (size_t i = 0; i < b.loop_depth; i++) {
    free(b.loop_stack[i].continue_label);
    free(b.loop_stack[i].break_label);
  }
  free(b.loop_stack);

  return func;
}

IRModule *generate_ir(Program *program) {
  IRModule *mod = ir_module_create();
  if (!program) {
    return mod;
  }
  for (size_t i = 0; i < program->external_count; i++) {
    External *ext = &program->externals[i];
    if (ext->kind == EXT_FUNC_DEF) {
      IRFunction *fn = gen_function(ext->as.func_def);
      ir_module_add_function(mod, fn);
    }
  }
  return mod;
}