/*
 * llvm_lowering.c — Lower student IR to textual LLVM IR.
 */

#include "llvm_lowering.h"

#include "compiler.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct GrowStr {
  char *data;
  size_t len;
  size_t cap;
} GrowStr;

static void gs_append(GrowStr *gs, const char *s) {
  size_t add = strlen(s);
  if (gs->len + add + 1 > gs->cap) {
    size_t cap = gs->cap ? gs->cap : 512;
    while (cap < gs->len + add + 1) {
      cap *= 2;
    }
    char *p = realloc(gs->data, cap);
    if (!p) {
      abort();
    }
    gs->data = p;
    gs->cap = cap;
  }
  memcpy(gs->data + gs->len, s, add);
  gs->len += add;
  gs->data[gs->len] = '\0';
}

static void gs_appendf(GrowStr *gs, const char *fmt, ...) {
  char stack[256];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(stack, sizeof(stack), fmt, ap);
  va_end(ap);
  if (n < 0) {
    return;
  }
  if ((size_t)n < sizeof(stack)) {
    gs_append(gs, stack);
    return;
  }
  char *heap = malloc((size_t)n + 1);
  if (!heap) {
    abort();
  }
  va_start(ap, fmt);
  vsnprintf(heap, (size_t)n + 1, fmt, ap);
  va_end(ap);
  gs_append(gs, heap);
  free(heap);
}

static const char *mangle_local(const char *name) {
  static char buf[128];
  size_t j = 0;
  for (size_t i = 0; name[i] && j + 1 < sizeof(buf); i++) {
    buf[j++] = name[i] == '.' ? '_' : name[i];
  }
  buf[j] = '\0';
  return buf;
}

static void val_str(char *out, size_t cap, const IRValue *v) {
  if (v->kind == IR_VAL_CONST) {
    snprintf(out, cap, "%d", v->as.constant);
  } else if (v->kind == IR_VAL_TEMP) {
    snprintf(out, cap, "%%%s", v->as.name);
  } else if (v->kind == IR_VAL_LOCAL) {
    snprintf(out, cap, "%%%s", mangle_local(v->as.name));
  } else {
    snprintf(out, cap, "0");
  }
}

static const IRFunction *find_func(const IRModule *mod, const char *name) {
  for (size_t i = 0; i < mod->function_count; i++) {
    if (strcmp(mod->functions[i].name, name) == 0) {
      return &mod->functions[i];
    }
  }
  return NULL;
}

static bool is_terminator(IRInstrKind k) {
  return k == IR_INSTR_JMP || k == IR_INSTR_BR || k == IR_INSTR_RET;
}

static void lower_function(GrowStr *gs, const IRFunction *fn, const IRModule *mod) {
  const char *ret = fn->return_type && strcmp(fn->return_type, "void") == 0 ? "void" : "i32";
  gs_append(gs, "define ");
  gs_append(gs, ret);
  gs_appendf(gs, " @%s(", fn->name);
  for (size_t i = 0; i < fn->param_count; i++) {
    if (i) {
      gs_append(gs, ", ");
    }
    gs_appendf(gs, "i32 %%arg%zu", i);
  }
  gs_append(gs, ") {\n");

  static const char *cmp_ops[] = {"slt", "sle", "sgt", "sge", "eq", "ne"};
  static const char *bin_ops[] = {"add", "sub", "mul", "sdiv", "srem"};

  for (size_t b = 0; b < fn->block_count; b++) {
    const IRBlock *block = &fn->blocks[b];
    gs_appendf(gs, "%s:\n", block->label);

    int branch_hint = 0;
    for (size_t i = 0; i < block->instr_count; i++) {
      const IRInstr *ins = &block->instrs[i];
      char vbuf[64];
      char vbuf2[64];

      switch (ins->kind) {
      case IR_INSTR_ALLOC:
        gs_appendf(gs, "  %%%s = alloca i32, align 4\n", mangle_local(ins->as.alloca.local_name));
        break;
      case IR_INSTR_STORE:
        val_str(vbuf, sizeof(vbuf), &ins->as.store.value);
        gs_appendf(gs, "  store i32 %s, ptr %%%s, align 4\n", vbuf,
                   mangle_local(ins->as.store.dest_local));
        break;
      case IR_INSTR_LOAD:
        gs_appendf(gs, "  %%%s = load i32, ptr %%%s, align 4\n", ins->as.load.dest_temp,
                   mangle_local(ins->as.load.src_local));
        break;
      case IR_INSTR_UNARY:
        val_str(vbuf, sizeof(vbuf), &ins->as.unary.operand);
        if (strcmp(ins->as.unary.op, "pos") == 0) {
          gs_appendf(gs, "  %%%s = add i32 %s, 0\n", ins->as.unary.dest_temp, vbuf);
        } else if (strcmp(ins->as.unary.op, "neg") == 0) {
          gs_appendf(gs, "  %%%s = sub i32 0, %s\n", ins->as.unary.dest_temp, vbuf);
        } else {
          gs_appendf(gs, "  %%%s.cmp = icmp eq i32 %s, 0\n", ins->as.unary.dest_temp, vbuf);
          gs_appendf(gs, "  %%%s = zext i1 %%%s.cmp to i32\n", ins->as.unary.dest_temp,
                     ins->as.unary.dest_temp);
        }
        break;
      case IR_INSTR_BINOP: {
        bool is_cmp = false;
        for (size_t c = 0; c < sizeof(cmp_ops) / sizeof(cmp_ops[0]); c++) {
          if (strcmp(ins->as.binop.op, cmp_ops[c]) == 0) {
            is_cmp = true;
            break;
          }
        }
        val_str(vbuf, sizeof(vbuf), &ins->as.binop.left);
        val_str(vbuf2, sizeof(vbuf2), &ins->as.binop.right);
        if (is_cmp) {
          gs_appendf(gs, "  %%%s.cmp = icmp %s i32 %s, %s\n", ins->as.binop.dest_temp,
                     ins->as.binop.op, vbuf, vbuf2);
          gs_appendf(gs, "  %%%s = zext i1 %%%s.cmp to i32\n", ins->as.binop.dest_temp,
                     ins->as.binop.dest_temp);
        } else {
          gs_appendf(gs, "  %%%s = %s i32 %s, %s\n", ins->as.binop.dest_temp, ins->as.binop.op,
                     vbuf, vbuf2);
        }
        (void)bin_ops;
        break;
      }
      case IR_INSTR_CALL: {
        const IRFunction *callee = find_func(mod, ins->as.call.func_name);
        const char *cret =
            callee && callee->return_type && strcmp(callee->return_type, "void") == 0 ? "void" : "i32";
        GrowStr args = {0};
        for (size_t a = 0; a < ins->as.call.arg_count; a++) {
          val_str(vbuf, sizeof(vbuf), &ins->as.call.args[a]);
          if (a) {
            gs_append(&args, ", ");
          }
          gs_appendf(&args, "i32 %s", vbuf);
        }
        if (strcmp(cret, "void") == 0) {
          gs_appendf(gs, "  call void @%s(%s)\n", ins->as.call.func_name, args.data ? args.data : "");
        } else {
          gs_appendf(gs, "  %%%s = call i32 @%s(%s)\n", ins->as.call.dest_temp,
                     ins->as.call.func_name, args.data ? args.data : "");
        }
        free(args.data);
        break;
      }
      case IR_INSTR_JMP:
        gs_appendf(gs, "  br label %%%s\n", ins->as.jump.target_label);
        break;
      case IR_INSTR_BR:
        val_str(vbuf, sizeof(vbuf), &ins->as.branch.cond);
        gs_appendf(gs, "  %%c%d_%s = icmp ne i32 %s, 0\n", branch_hint++, block->label, vbuf);
        gs_appendf(gs, "  br i1 %%c%d_%s, label %%%s, label %%%s\n", branch_hint - 1, block->label,
                   ins->as.branch.then_label, ins->as.branch.else_label);
        break;
      case IR_INSTR_RET:
        if (!ins->as.ret.has_value) {
          gs_append(gs, "  ret void\n");
        } else {
          val_str(vbuf, sizeof(vbuf), &ins->as.ret.value);
          gs_appendf(gs, "  ret i32 %s\n", vbuf);
        }
        break;
      default:
        break;
      }
    }

    if (block->instr_count == 0 || !is_terminator(block->instrs[block->instr_count - 1].kind)) {
      if (strcmp(ret, "void") == 0) {
        gs_append(gs, "  ret void\n");
      } else {
        gs_append(gs, "  ret i32 0\n");
      }
    }
  }

  gs_append(gs, "}\n");
}

int lower_ir_to_llvm(const IRModule *module, char **out_text) {
  if (out_text) {
    *out_text = NULL;
  }
  if (!module || !out_text) {
    return -1;
  }

  GrowStr gs = {0};
  gs_append(&gs, "; Generated by cminorcc\n");
  gs_append(&gs, "target triple = \"");
  gs_append(&gs, CMINOR_TARGET_TRIPLE);
  gs_append(&gs, "\"\n\n");

  for (size_t i = 0; i < module->function_count; i++) {
    lower_function(&gs, &module->functions[i], module);
    gs_append(&gs, "\n");
  }

  *out_text = gs.data;
  return 0;
}