/*
 * ir_validate_test.c — Regression cases for ir_validate() (CM-IR-003).
 *
 * Valid C Minor source never produces malformed IR, so these cases build IR
 * modules by hand. Built by tests/run_tests.py against compiler/src/ir.c only:
 *   gcc -std=c11 -Icompiler/include tests/unit/ir_validate_test.c compiler/src/ir.c
 * Exit status 0 means every case behaved as expected.
 */
#include "ir.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static IRValue C(int v) {
  IRValue x;
  x.kind = IR_VAL_CONST;
  x.as.constant = v;
  return x;
}
static IRValue T(char *n) {
  IRValue x;
  x.kind = IR_VAL_TEMP;
  x.as.name = n;
  return x;
}

static IRInstr binop(char *dest, char *op, IRValue l, IRValue r) {
  IRInstr i;
  memset(&i, 0, sizeof(i));
  i.kind = IR_INSTR_BINOP;
  i.as.binop.dest_temp = dest;
  i.as.binop.op = op;
  i.as.binop.left = l;
  i.as.binop.right = r;
  return i;
}
static IRInstr ret_val(IRValue v) {
  IRInstr i;
  memset(&i, 0, sizeof(i));
  i.kind = IR_INSTR_RET;
  i.as.ret.value = v;
  i.as.ret.has_value = true;
  return i;
}
static IRInstr ret_void(void) {
  IRInstr i;
  memset(&i, 0, sizeof(i));
  i.kind = IR_INSTR_RET;
  return i;
}
static IRInstr jmp(char *label) {
  IRInstr i;
  memset(&i, 0, sizeof(i));
  i.kind = IR_INSTR_JMP;
  i.as.jump.target_label = label;
  return i;
}
static IRInstr load(char *dest, char *local) {
  IRInstr i;
  memset(&i, 0, sizeof(i));
  i.kind = IR_INSTR_LOAD;
  i.as.load.dest_temp = dest;
  i.as.load.src_local = local;
  return i;
}
static IRInstr call(char *dest, char *fn, IRValue *args, size_t n) {
  IRInstr i;
  memset(&i, 0, sizeof(i));
  i.kind = IR_INSTR_CALL;
  i.as.call.dest_temp = dest;
  i.as.call.func_name = fn;
  i.as.call.args = args;
  i.as.call.arg_count = n;
  return i;
}

/* Validate a one- or two-block "int main(void)" (plus optional callee). */
static void expect(const char *name, IRBlock *blocks, size_t nblocks, const char *ret_type,
                   IRFunction *extra, const char *want /* NULL = valid */) {
  IRFunction fns[2];
  memset(fns, 0, sizeof(fns));
  fns[0].name = "main";
  fns[0].return_type = (char *)ret_type;
  fns[0].blocks = blocks;
  fns[0].block_count = nblocks;
  size_t nf = 1;
  if (extra) {
    fns[1] = *extra;
    nf = 2;
  }
  IRModule m = {fns, nf};
  char err[512];
  int rc = ir_validate(&m, err, sizeof(err));
  int ok = want ? (rc != 0 && strstr(err, want) != NULL) : (rc == 0);
  printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", name, rc ? " :: " : "", rc ? err : "");
  if (!ok) {
    failures++;
  }
}

int main(void) {
  /* 1. Valid: t1 = add 1, 2 ; ret t1 */
  {
    IRInstr ins[] = {binop("t1", "add", C(1), C(2)), ret_val(T("t1"))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("valid_module", b, 1, "int", NULL, NULL);
  }
  /* 2. Jump to a label that does not exist. */
  {
    IRInstr ins[] = {jmp("nowhere")};
    IRBlock b[] = {{"entry", ins, 1}};
    expect("undefined_label", b, 1, "int", NULL, "undefined label nowhere");
  }
  /* 3. Temporary read before it is defined. */
  {
    IRInstr ins[] = {binop("t2", "add", T("t1"), C(1)), ret_val(T("t2"))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("temp_use_before_def", b, 1, "int", NULL, "t1 used before definition");
  }
  /* 4. Temporary defined twice. */
  {
    IRInstr ins[] = {binop("t1", "add", C(1), C(1)), binop("t1", "sub", C(2), C(1)),
                     ret_val(T("t1"))};
    IRBlock b[] = {{"entry", ins, 3}};
    expect("temp_defined_twice", b, 1, "int", NULL, "t1 defined more than once");
  }
  /* 5. Terminator in the middle of a block. */
  {
    IRInstr ins[] = {ret_val(C(0)), binop("t1", "add", C(1), C(1))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("terminator_mid_block", b, 1, "int", NULL, "terminator is not the last");
  }
  /* 6. Load from a local that was never allocated. */
  {
    IRInstr ins[] = {load("t1", "x.1"), ret_val(T("t1"))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("local_without_alloca", b, 1, "int", NULL, "used before alloca");
  }
  /* 7. Call with the wrong number of arguments. */
  {
    IRInstr fins[] = {ret_val(C(1))};
    IRBlock fb[] = {{"entry", fins, 1}};
    char *params[] = {"a.p1"};
    IRFunction f;
    memset(&f, 0, sizeof(f));
    f.name = "f";
    f.return_type = "int";
    f.params = params;
    f.param_count = 1;
    f.blocks = fb;
    f.block_count = 1;
    IRInstr ins[] = {call("t1", "f", NULL, 0), ret_val(T("t1"))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("call_arity_mismatch", b, 1, "int", &f, "passes 0 argument(s), expects 1");
  }
  /* 8. Call to a function that does not exist. */
  {
    IRInstr ins[] = {call("t1", "ghost", NULL, 0), ret_val(T("t1"))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("call_unknown_function", b, 1, "int", NULL, "unknown function @ghost");
  }
  /* 9. `ret` without a value in an int function. */
  {
    IRInstr ins[] = {ret_void()};
    IRBlock b[] = {{"entry", ins, 1}};
    expect("int_function_void_ret", b, 1, "int", NULL, "ret without a value");
  }
  /* 10. Duplicate block labels. */
  {
    IRInstr i1[] = {jmp("entry")};
    IRInstr i2[] = {ret_val(C(0))};
    IRBlock b[] = {{"entry", i1, 1}, {"entry", i2, 1}};
    expect("duplicate_label", b, 2, "int", NULL, "duplicate block label");
  }
  /* 11. Unknown operator. */
  {
    IRInstr ins[] = {binop("t1", "shl", C(1), C(2)), ret_val(T("t1"))};
    IRBlock b[] = {{"entry", ins, 2}};
    expect("unknown_operator", b, 1, "int", NULL, "unknown binary operator 'shl'");
  }
  /* 12. Valid two-block flow with a forward jump and void-style fallthrough. */
  {
    IRInstr i1[] = {jmp("exit1")};
    IRInstr i2[] = {ret_void()};
    IRBlock b[] = {{"entry", i1, 1}, {"exit1", i2, 1}};
    expect("valid_void_two_blocks", b, 2, "void", NULL, NULL);
  }

  printf("ir_validate unit: %s (%d failure(s))\n", failures ? "FAIL" : "PASS", failures);
  return failures ? 1 : 0;
}
