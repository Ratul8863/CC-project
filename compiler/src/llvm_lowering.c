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

/*
 * Names are heap-allocated at their exact length. C Minor identifiers have no
 * length cap below the 2,048-character line limit; truncating them would merge
 * distinct locals into one LLVM value and produce invalid IR.
 */
static char *mangle_dup(const char *name) {
  size_t n = name ? strlen(name) : 0;
  char *out = malloc(n + 1);
  if (!out) {
    abort();
  }
  for (size_t i = 0; i < n; i++) {
    char c = name[i];
    out[i] = (c == '.' || c == '-' || c == ' ') ? '_' : c;
  }
  out[n] = '\0';
  return out;
}

static char *prefixed_dup(const char *prefix, const char *name) {
  char *m = mangle_dup(name);
  size_t n = strlen(prefix) + strlen(m) + 1;
  char *out = malloc(n);
  if (!out) {
    abort();
  }
  snprintf(out, n, "%s%s", prefix, m);
  free(m);
  return out;
}

/* Operand text for an IR value: constant, %argN, %t_<temp> or %loc_<local>. */
static char *val_dup(const IRValue *v) {
  if (v->kind == IR_VAL_CONST) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", v->as.constant);
    return mangle_dup(buf);
  }
  if (v->kind == IR_VAL_TEMP) {
    /* Function parameters are named arg0..argN in student IR / LLVM formals. */
    if (v->as.name && strncmp(v->as.name, "arg", 3) == 0) {
      return prefixed_dup("%", v->as.name);
    }
    return prefixed_dup("%t_", v->as.name);
  }
  if (v->kind == IR_VAL_LOCAL) {
    return prefixed_dup("%loc_", v->as.name);
  }
  return mangle_dup("0");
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
  int cmp_uid = 0;
  int br_uid = 0;

  for (size_t b = 0; b < fn->block_count; b++) {
    const IRBlock *block = &fn->blocks[b];
    {
      char *lab = mangle_dup(block->label);
      gs_appendf(gs, "%s:\n", lab);
      free(lab);
    }

    for (size_t i = 0; i < block->instr_count; i++) {
      const IRInstr *ins = &block->instrs[i];

      switch (ins->kind) {
      case IR_INSTR_ALLOC: {
        char *loc = mangle_dup(ins->as.alloca.local_name);
        gs_appendf(gs, "  %%loc_%s = alloca i32, align 4\n", loc);
        free(loc);
        break;
      }
      case IR_INSTR_STORE: {
        char *v = val_dup(&ins->as.store.value);
        char *loc = mangle_dup(ins->as.store.dest_local);
        gs_appendf(gs, "  store i32 %s, ptr %%loc_%s, align 4\n", v, loc);
        free(v);
        free(loc);
        break;
      }
      case IR_INSTR_LOAD: {
        char *dest = mangle_dup(ins->as.load.dest_temp);
        char *loc = mangle_dup(ins->as.load.src_local);
        gs_appendf(gs, "  %%t_%s = load i32, ptr %%loc_%s, align 4\n", dest, loc);
        free(dest);
        free(loc);
        break;
      }
      case IR_INSTR_UNARY: {
        char *dest = mangle_dup(ins->as.unary.dest_temp);
        char *v = val_dup(&ins->as.unary.operand);
        if (strcmp(ins->as.unary.op, "pos") == 0) {
          gs_appendf(gs, "  %%t_%s = add i32 %s, 0\n", dest, v);
        } else if (strcmp(ins->as.unary.op, "neg") == 0) {
          gs_appendf(gs, "  %%t_%s = sub i32 0, %s\n", dest, v);
        } else {
          int id = cmp_uid++;
          gs_appendf(gs, "  %%cmp%d = icmp eq i32 %s, 0\n", id, v);
          gs_appendf(gs, "  %%t_%s = zext i1 %%cmp%d to i32\n", dest, id);
        }
        free(dest);
        free(v);
        break;
      }
      case IR_INSTR_BINOP: {
        bool is_cmp = false;
        for (size_t c = 0; c < sizeof(cmp_ops) / sizeof(cmp_ops[0]); c++) {
          if (strcmp(ins->as.binop.op, cmp_ops[c]) == 0) {
            is_cmp = true;
            break;
          }
        }
        char *dest = mangle_dup(ins->as.binop.dest_temp);
        char *l = val_dup(&ins->as.binop.left);
        char *r = val_dup(&ins->as.binop.right);
        if (is_cmp) {
          int id = cmp_uid++;
          gs_appendf(gs, "  %%cmp%d = icmp %s i32 %s, %s\n", id, ins->as.binop.op, l, r);
          gs_appendf(gs, "  %%t_%s = zext i1 %%cmp%d to i32\n", dest, id);
        } else {
          gs_appendf(gs, "  %%t_%s = %s i32 %s, %s\n", dest, ins->as.binop.op, l, r);
        }
        free(dest);
        free(l);
        free(r);
        break;
      }
      case IR_INSTR_CALL: {
        const IRFunction *callee = find_func(mod, ins->as.call.func_name);
        const char *cret =
            callee && callee->return_type && strcmp(callee->return_type, "void") == 0 ? "void" : "i32";
        GrowStr args = {0};
        for (size_t a = 0; a < ins->as.call.arg_count; a++) {
          char *v = val_dup(&ins->as.call.args[a]);
          if (a) {
            gs_append(&args, ", ");
          }
          gs_appendf(&args, "i32 %s", v);
          free(v);
        }
        if (strcmp(cret, "void") == 0) {
          gs_appendf(gs, "  call void @%s(%s)\n", ins->as.call.func_name, args.data ? args.data : "");
        } else {
          char *dest = mangle_dup(ins->as.call.dest_temp);
          gs_appendf(gs, "  %%t_%s = call i32 @%s(%s)\n", dest, ins->as.call.func_name,
                     args.data ? args.data : "");
          free(dest);
        }
        free(args.data);
        break;
      }
      case IR_INSTR_JMP: {
        char *lab = mangle_dup(ins->as.jump.target_label);
        gs_appendf(gs, "  br label %%%s\n", lab);
        free(lab);
        break;
      }
      case IR_INSTR_BR: {
        char *then_l = mangle_dup(ins->as.branch.then_label);
        char *else_l = mangle_dup(ins->as.branch.else_label);
        char *v = val_dup(&ins->as.branch.cond);
        int id = br_uid++;
        gs_appendf(gs, "  %%brcond%d = icmp ne i32 %s, 0\n", id, v);
        gs_appendf(gs, "  br i1 %%brcond%d, label %%%s, label %%%s\n", id, then_l, else_l);
        free(then_l);
        free(else_l);
        free(v);
        break;
      }
      case IR_INSTR_RET:
        if (!ins->as.ret.has_value) {
          gs_append(gs, "  ret void\n");
        } else {
          char *v = val_dup(&ins->as.ret.value);
          gs_appendf(gs, "  ret i32 %s\n", v);
          free(v);
        }
        break;
      default:
        break;
      }
    }

    /*
     * Every LLVM basic block needs a terminator. The student IR leaves one off only
     * where control cannot continue meaningfully: the end of a void body, or an
     * unreachable "dead" block after return/break/continue. ir_validate() guarantees
     * no terminator appears mid-block.
     */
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
  /*
   * A fixed module name keeps llc's ".file" directive independent of the random
   * temporary .ll path, so the emitted .s is deterministic (CM-NFR-004).
   */
  gs_append(&gs, "source_filename = \"cminor\"\n");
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
