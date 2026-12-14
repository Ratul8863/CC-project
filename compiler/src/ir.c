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

/* ---------------------------------------------------------------------------
 * IR validation (CM-IR-003): label destinations, terminator placement,
 * temporary definitions, local slots, operators, calls and return forms.
 * ------------------------------------------------------------------------- */

#include <stdarg.h>
#include <stdio.h>

typedef struct NameSet {
  const char **names;
  size_t count;
  size_t cap;
} NameSet;

static bool nameset_has(const NameSet *s, const char *name) {
  for (size_t i = 0; i < s->count; i++) {
    if (strcmp(s->names[i], name) == 0) {
      return true;
    }
  }
  return false;
}

static void nameset_add(NameSet *s, const char *name) {
  if (s->count == s->cap) {
    size_t nc = s->cap ? s->cap * 2 : 32;
    const char **g = realloc(s->names, nc * sizeof(*g));
    if (!g) {
      abort();
    }
    s->names = g;
    s->cap = nc;
  }
  s->names[s->count++] = name;
}

static int ir_fail(char *err, size_t cap, const IRFunction *fn, const char *block, const char *fmt,
                   ...) {
  if (err && cap) {
    int n = snprintf(err, cap, "@%s%s%s: ", fn ? fn->name : "?", block ? " block " : "",
                     block ? block : "");
    if (n >= 0 && (size_t)n < cap) {
      va_list ap;
      va_start(ap, fmt);
      vsnprintf(err + n, cap - (size_t)n, fmt, ap);
      va_end(ap);
    }
  }
  return -1;
}

static const IRFunction *ir_find_function(const IRModule *m, const char *name) {
  for (size_t i = 0; i < m->function_count; i++) {
    if (strcmp(m->functions[i].name, name) == 0) {
      return &m->functions[i];
    }
  }
  return NULL;
}

static bool ir_op_in(const char *op, const char *const *ops, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (strcmp(op, ops[i]) == 0) {
      return true;
    }
  }
  return false;
}

/* A value read by an instruction must already be defined (program order). */
static int ir_check_use(const IRValue *v, const IRFunction *fn, const IRBlock *blk,
                        const NameSet *temps, const NameSet *locals, char *err, size_t cap) {
  if (v->kind == IR_VAL_CONST) {
    return 0;
  }
  if (!v->as.name) {
    return ir_fail(err, cap, fn, blk->label, "value without a name");
  }
  if (v->kind == IR_VAL_TEMP) {
    if (strncmp(v->as.name, "arg", 3) == 0) {
      unsigned long idx = strtoul(v->as.name + 3, NULL, 10);
      if (idx >= fn->param_count) {
        return ir_fail(err, cap, fn, blk->label, "use of %s but function has %zu parameter(s)",
                       v->as.name, fn->param_count);
      }
      return 0;
    }
    if (!nameset_has(temps, v->as.name)) {
      return ir_fail(err, cap, fn, blk->label, "temporary %s used before definition", v->as.name);
    }
    return 0;
  }
  if (!nameset_has(locals, v->as.name)) {
    return ir_fail(err, cap, fn, blk->label, "local %%%s used before alloca", v->as.name);
  }
  return 0;
}

static int ir_define_temp(const char *name, const IRFunction *fn, const IRBlock *blk, NameSet *temps,
                          char *err, size_t cap) {
  if (!name) {
    return ir_fail(err, cap, fn, blk->label, "instruction result without a temporary");
  }
  if (nameset_has(temps, name)) {
    return ir_fail(err, cap, fn, blk->label, "temporary %s defined more than once", name);
  }
  nameset_add(temps, name);
  return 0;
}

static int ir_validate_function(const IRModule *m, const IRFunction *fn, char *err, size_t cap) {
  static const char *const bin_ops[] = {"add", "sub", "mul", "sdiv", "srem", "slt", "sle",
                                        "sgt", "sge", "eq",  "ne",   "and",  "or"};
  static const char *const un_ops[] = {"pos", "neg", "not"};
  bool returns_int = !(fn->return_type && strcmp(fn->return_type, "void") == 0);
  NameSet labels = {0}, temps = {0}, locals = {0};
  int rc = 0;

  if (fn->block_count == 0) {
    rc = ir_fail(err, cap, fn, NULL, "function has no basic blocks");
    goto done;
  }
  for (size_t b = 0; b < fn->block_count; b++) {
    const char *label = fn->blocks[b].label;
    if (!label || !label[0]) {
      rc = ir_fail(err, cap, fn, NULL, "basic block %zu has no label", b);
      goto done;
    }
    if (nameset_has(&labels, label)) {
      rc = ir_fail(err, cap, fn, label, "duplicate block label");
      goto done;
    }
    nameset_add(&labels, label);
  }

  for (size_t b = 0; b < fn->block_count && rc == 0; b++) {
    const IRBlock *blk = &fn->blocks[b];
    for (size_t i = 0; i < blk->instr_count && rc == 0; i++) {
      const IRInstr *ins = &blk->instrs[i];
      bool term = ins->kind == IR_INSTR_JMP || ins->kind == IR_INSTR_BR || ins->kind == IR_INSTR_RET;
      if (term && i + 1 != blk->instr_count) {
        rc = ir_fail(err, cap, fn, blk->label, "terminator is not the last instruction");
        break;
      }
      switch (ins->kind) {
      case IR_INSTR_ALLOC:
        if (!ins->as.alloca.local_name) {
          rc = ir_fail(err, cap, fn, blk->label, "alloca without a local name");
        } else if (nameset_has(&locals, ins->as.alloca.local_name)) {
          rc = ir_fail(err, cap, fn, blk->label, "local %%%s allocated twice",
                       ins->as.alloca.local_name);
        } else {
          nameset_add(&locals, ins->as.alloca.local_name);
        }
        break;
      case IR_INSTR_STORE: {
        IRValue dst = {IR_VAL_LOCAL, {.name = ins->as.store.dest_local}};
        rc = ir_check_use(&ins->as.store.value, fn, blk, &temps, &locals, err, cap);
        if (rc == 0) {
          rc = ir_check_use(&dst, fn, blk, &temps, &locals, err, cap);
        }
        break;
      }
      case IR_INSTR_LOAD: {
        IRValue src = {IR_VAL_LOCAL, {.name = ins->as.load.src_local}};
        rc = ir_check_use(&src, fn, blk, &temps, &locals, err, cap);
        if (rc == 0) {
          rc = ir_define_temp(ins->as.load.dest_temp, fn, blk, &temps, err, cap);
        }
        break;
      }
      case IR_INSTR_BINOP:
        if (!ins->as.binop.op ||
            !ir_op_in(ins->as.binop.op, bin_ops, sizeof(bin_ops) / sizeof(bin_ops[0]))) {
          rc = ir_fail(err, cap, fn, blk->label, "unknown binary operator '%s'",
                       ins->as.binop.op ? ins->as.binop.op : "(null)");
          break;
        }
        rc = ir_check_use(&ins->as.binop.left, fn, blk, &temps, &locals, err, cap);
        if (rc == 0) {
          rc = ir_check_use(&ins->as.binop.right, fn, blk, &temps, &locals, err, cap);
        }
        if (rc == 0) {
          rc = ir_define_temp(ins->as.binop.dest_temp, fn, blk, &temps, err, cap);
        }
        break;
      case IR_INSTR_UNARY:
        if (!ins->as.unary.op ||
            !ir_op_in(ins->as.unary.op, un_ops, sizeof(un_ops) / sizeof(un_ops[0]))) {
          rc = ir_fail(err, cap, fn, blk->label, "unknown unary operator '%s'",
                       ins->as.unary.op ? ins->as.unary.op : "(null)");
          break;
        }
        rc = ir_check_use(&ins->as.unary.operand, fn, blk, &temps, &locals, err, cap);
        if (rc == 0) {
          rc = ir_define_temp(ins->as.unary.dest_temp, fn, blk, &temps, err, cap);
        }
        break;
      case IR_INSTR_CALL: {
        const IRFunction *callee =
            ins->as.call.func_name ? ir_find_function(m, ins->as.call.func_name) : NULL;
        if (!callee) {
          rc = ir_fail(err, cap, fn, blk->label, "call to unknown function @%s",
                       ins->as.call.func_name ? ins->as.call.func_name : "(null)");
          break;
        }
        if (ins->as.call.arg_count != callee->param_count) {
          rc = ir_fail(err, cap, fn, blk->label, "call @%s passes %zu argument(s), expects %zu",
                       callee->name, ins->as.call.arg_count, callee->param_count);
          break;
        }
        for (size_t a = 0; a < ins->as.call.arg_count && rc == 0; a++) {
          rc = ir_check_use(&ins->as.call.args[a], fn, blk, &temps, &locals, err, cap);
        }
        if (rc != 0) {
          break;
        }
        bool callee_void = callee->return_type && strcmp(callee->return_type, "void") == 0;
        if (callee_void && ins->as.call.dest_temp) {
          rc = ir_fail(err, cap, fn, blk->label, "void call @%s produces a value", callee->name);
        } else if (!callee_void) {
          rc = ir_define_temp(ins->as.call.dest_temp, fn, blk, &temps, err, cap);
        }
        break;
      }
      case IR_INSTR_JMP:
        if (!ins->as.jump.target_label || !nameset_has(&labels, ins->as.jump.target_label)) {
          rc = ir_fail(err, cap, fn, blk->label, "jmp to undefined label %s",
                       ins->as.jump.target_label ? ins->as.jump.target_label : "(null)");
        }
        break;
      case IR_INSTR_BR:
        rc = ir_check_use(&ins->as.branch.cond, fn, blk, &temps, &locals, err, cap);
        if (rc == 0 && (!ins->as.branch.then_label ||
                        !nameset_has(&labels, ins->as.branch.then_label))) {
          rc = ir_fail(err, cap, fn, blk->label, "br to undefined label %s",
                       ins->as.branch.then_label ? ins->as.branch.then_label : "(null)");
        }
        if (rc == 0 && (!ins->as.branch.else_label ||
                        !nameset_has(&labels, ins->as.branch.else_label))) {
          rc = ir_fail(err, cap, fn, blk->label, "br to undefined label %s",
                       ins->as.branch.else_label ? ins->as.branch.else_label : "(null)");
        }
        break;
      case IR_INSTR_RET:
        if (ins->as.ret.has_value != returns_int) {
          rc = ir_fail(err, cap, fn, blk->label, "%s in a function returning %s",
                       ins->as.ret.has_value ? "ret with a value" : "ret without a value",
                       returns_int ? "int" : "void");
        } else if (ins->as.ret.has_value) {
          rc = ir_check_use(&ins->as.ret.value, fn, blk, &temps, &locals, err, cap);
        }
        break;
      default:
        rc = ir_fail(err, cap, fn, blk->label, "unknown instruction kind %d", (int)ins->kind);
        break;
      }
    }
  }

done:
  free(labels.names);
  free(temps.names);
  free(locals.names);
  return rc;
}

int ir_validate(const IRModule *module, char *err, size_t err_cap) {
  if (err && err_cap) {
    err[0] = '\0';
  }
  if (!module) {
    return ir_fail(err, err_cap, NULL, NULL, "no module");
  }
  for (size_t i = 0; i < module->function_count; i++) {
    const IRFunction *fn = &module->functions[i];
    if (ir_find_function(module, fn->name) != fn) {
      return ir_fail(err, err_cap, fn, NULL, "function defined more than once");
    }
    if (ir_validate_function(module, fn, err, err_cap) != 0) {
      return -1;
    }
  }
  return 0;
}
