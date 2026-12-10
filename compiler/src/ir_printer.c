/*
 * ir_printer.c — Textual dump/format for student IR.
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "ir.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void val_dump(const IRValue *v, FILE *out) {
  switch (v->kind) {
  case IR_VAL_CONST:
    fprintf(out, "%d", v->as.constant);
    break;
  case IR_VAL_TEMP:
    fputs(v->as.name, out);
    break;
  case IR_VAL_LOCAL:
    fprintf(out, "%%%s", v->as.name);
    break;
  default:
    fputs("?", out);
    break;
  }
}

static size_t val_format(char *buf, size_t cap, const IRValue *v) {
  if (!buf || cap == 0) {
    return 0;
  }
  if (v->kind == IR_VAL_CONST) {
    return (size_t)snprintf(buf, cap, "%d", v->as.constant);
  }
  if (v->kind == IR_VAL_TEMP) {
    return (size_t)snprintf(buf, cap, "%s", v->as.name);
  }
  if (v->kind == IR_VAL_LOCAL) {
    return (size_t)snprintf(buf, cap, "%%%s", v->as.name);
  }
  return (size_t)snprintf(buf, cap, "?");
}

static void instr_dump(const IRInstr *ins, FILE *out) {
  fputs("  ", out);
  switch (ins->kind) {
  case IR_INSTR_ALLOC:
    fprintf(out, "alloca %%%s", ins->as.alloca.local_name);
    break;
  case IR_INSTR_STORE:
    fputs("store ", out);
    val_dump(&ins->as.store.value, out);
    fprintf(out, " -> %%%s", ins->as.store.dest_local);
    break;
  case IR_INSTR_LOAD:
    fprintf(out, "%s = load %%%s", ins->as.load.dest_temp, ins->as.load.src_local);
    break;
  case IR_INSTR_BINOP:
    fprintf(out, "%s = %s ", ins->as.binop.dest_temp, ins->as.binop.op);
    val_dump(&ins->as.binop.left, out);
    fputs(", ", out);
    val_dump(&ins->as.binop.right, out);
    break;
  case IR_INSTR_UNARY:
    fprintf(out, "%s = %s ", ins->as.unary.dest_temp, ins->as.unary.op);
    val_dump(&ins->as.unary.operand, out);
    break;
  case IR_INSTR_CALL: {
    const char *args_buf[16];
    char arg_storage[16][64];
    for (size_t i = 0; i < ins->as.call.arg_count && i < 16; i++) {
      val_format(arg_storage[i], sizeof(arg_storage[i]), &ins->as.call.args[i]);
      args_buf[i] = arg_storage[i];
    }
    if (ins->as.call.dest_temp) {
      fprintf(out, "%s = call @%s(", ins->as.call.dest_temp, ins->as.call.func_name);
    } else {
      fprintf(out, "call @%s(", ins->as.call.func_name);
    }
    for (size_t i = 0; i < ins->as.call.arg_count; i++) {
      if (i) {
        fputs(", ", out);
      }
      fputs(args_buf[i], out);
    }
    fputs(")", out);
    break;
  }
  case IR_INSTR_JMP:
    fprintf(out, "jmp %s", ins->as.jump.target_label);
    break;
  case IR_INSTR_BR:
    fputs("br ", out);
    val_dump(&ins->as.branch.cond, out);
    fprintf(out, ", %s, %s", ins->as.branch.then_label, ins->as.branch.else_label);
    break;
  case IR_INSTR_RET:
    if (ins->as.ret.has_value) {
      fputs("ret ", out);
      val_dump(&ins->as.ret.value, out);
    } else {
      fputs("ret void", out);
    }
    break;
  default:
    fputs("; unknown", out);
    break;
  }
  fputc('\n', out);
}

static void function_dump(const IRFunction *fn, FILE *out) {
  fprintf(out, "func %s @%s(", fn->return_type, fn->name);
  if (fn->param_count == 0) {
    fputs("void", out);
  } else {
    for (size_t i = 0; i < fn->param_count; i++) {
      if (i) {
        fputs(", ", out);
      }
      fputs(fn->params[i], out);
    }
  }
  fputs(") {\n", out);

  if (fn->local_count > 0) {
    fputs("  locals: ", out);
    for (size_t i = 0; i < fn->local_count; i++) {
      if (i) {
        fputs(", ", out);
      }
      fputs(fn->locals[i], out);
    }
    fputc('\n', out);
  }

  for (size_t b = 0; b < fn->block_count; b++) {
    const IRBlock *block = &fn->blocks[b];
    fprintf(out, "%s:\n", block->label);
    for (size_t i = 0; i < block->instr_count; i++) {
      instr_dump(&block->instrs[i], out);
    }
  }
  fputs("}\n", out);
}

void ir_dump(const IRModule *module, FILE *out) {
  if (!module || !out) {
    return;
  }
  fputs("# C Minor Student IR\n", out);
  for (size_t i = 0; i < module->function_count; i++) {
    function_dump(&module->functions[i], out);
  }
}

char *ir_format(const IRModule *module) {
#if defined(_WIN32) || !defined(_POSIX_C_SOURCE)
  char tmp_path[L_tmpnam];
  if (!tmpnam(tmp_path)) {
    return NULL;
  }
  FILE *mem = fopen(tmp_path, "w+b");
  if (!mem) {
    return NULL;
  }
  ir_dump(module, mem);
  fseek(mem, 0, SEEK_END);
  long sz = ftell(mem);
  if (sz < 0) {
    fclose(mem);
    remove(tmp_path);
    return NULL;
  }
  fseek(mem, 0, SEEK_SET);
  char *buf = malloc((size_t)sz + 1);
  if (!buf) {
    fclose(mem);
    remove(tmp_path);
    return NULL;
  }
  size_t n = fread(buf, 1, (size_t)sz, mem);
  buf[n] = '\0';
  fclose(mem);
  remove(tmp_path);
  return buf;
#else
  char *line_buf = NULL;
  size_t line_cap = 0;
  FILE *mem = open_memstream(&line_buf, &line_cap);
  if (!mem) {
    return NULL;
  }
  ir_dump(module, mem);
  fclose(mem);
  return line_buf;
#endif
}