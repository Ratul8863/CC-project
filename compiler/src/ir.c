/*
 * ir.c — Student IR module lifecycle and value helpers.
 */

#include "ir.h"

#include <stdlib.h>
#include <string.h>

static void *xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p && n != 0) {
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

IRValue ir_val_const(int value) {
  IRValue v;
  v.kind = IR_VAL_CONST;
  v.as.constant = value;
  return v;
}

IRValue ir_val_temp(const char *name) {
  IRValue v;
  v.kind = IR_VAL_TEMP;
  v.as.name = xstrdup(name);
  return v;
}

IRValue ir_val_local(const char *name) {
  IRValue v;
  v.kind = IR_VAL_LOCAL;
  v.as.name = xstrdup(name);
  return v;
}

void ir_value_free(IRValue *val) {
  if (!val) {
    return;
  }
  if (val->kind == IR_VAL_TEMP || val->kind == IR_VAL_LOCAL) {
    free(val->as.name);
    val->as.name = NULL;
  }
}

IRModule *ir_module_create(void) {
  IRModule *mod = calloc(1, sizeof(*mod));
  if (!mod) {
    abort();
  }
  return mod;
}

void ir_module_add_function(IRModule *module, IRFunction *fn) {
  if (!module || !fn) {
    return;
  }
  size_t n = module->function_count + 1;
  IRFunction *grown = realloc(module->functions, n * sizeof(IRFunction));
  if (!grown) {
    abort();
  }
  module->functions = grown;
  module->functions[module->function_count++] = *fn;
  free(fn);
}

void ir_free_instr(IRInstr *instr) {
  if (!instr) {
    return;
  }
  switch (instr->kind) {
  case IR_INSTR_ALLOC:
    free(instr->as.alloca.local_name);
    break;
  case IR_INSTR_STORE:
    ir_value_free(&instr->as.store.value);
    free(instr->as.store.dest_local);
    break;
  case IR_INSTR_LOAD:
    free(instr->as.load.dest_temp);
    free(instr->as.load.src_local);
    break;
  case IR_INSTR_BINOP:
    free(instr->as.binop.dest_temp);
    free(instr->as.binop.op);
    ir_value_free(&instr->as.binop.left);
    ir_value_free(&instr->as.binop.right);
    break;
  case IR_INSTR_UNARY:
    free(instr->as.unary.dest_temp);
    free(instr->as.unary.op);
    ir_value_free(&instr->as.unary.operand);
    break;
  case IR_INSTR_CALL:
    free(instr->as.call.dest_temp);
    free(instr->as.call.func_name);
    for (size_t i = 0; i < instr->as.call.arg_count; i++) {
      ir_value_free(&instr->as.call.args[i]);
    }
    free(instr->as.call.args);
    break;
  case IR_INSTR_JMP:
    free(instr->as.jump.target_label);
    break;
  case IR_INSTR_BR:
    ir_value_free(&instr->as.branch.cond);
    free(instr->as.branch.then_label);
    free(instr->as.branch.else_label);
    break;
  case IR_INSTR_RET:
    if (instr->as.ret.has_value) {
      ir_value_free(&instr->as.ret.value);
    }
    break;
  default:
    break;
  }
  memset(instr, 0, sizeof(*instr));
}

void ir_free_block(IRBlock *block) {
  if (!block) {
    return;
  }
  free(block->label);
  for (size_t i = 0; i < block->instr_count; i++) {
    ir_free_instr(&block->instrs[i]);
  }
  free(block->instrs);
  memset(block, 0, sizeof(*block));
}

void ir_free_function(IRFunction *fn) {
  if (!fn) {
    return;
  }
  free(fn->name);
  free(fn->return_type);
  for (size_t i = 0; i < fn->param_count; i++) {
    free(fn->params[i]);
  }
  free(fn->params);
  for (size_t i = 0; i < fn->local_count; i++) {
    free(fn->locals[i]);
  }
  free(fn->locals);
  for (size_t i = 0; i < fn->block_count; i++) {
    ir_free_block(&fn->blocks[i]);
  }
  free(fn->blocks);
  memset(fn, 0, sizeof(*fn));
}

void ir_free_module(IRModule *module) {
  if (!module) {
    return;
  }
  for (size_t i = 0; i < module->function_count; i++) {
    ir_free_function(&module->functions[i]);
  }
  free(module->functions);
  free(module);
}
