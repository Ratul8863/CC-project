/*
 * ir.h — Three-address student IR for C Minor.
 *
 * This IR is backend-neutral text serialized by ir_dump(); llvm_lowering.h turns
 * it into LLVM IR for llc on Linux x86-64.
 */
#ifndef CMINOR_IR_H
#define CMINOR_IR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum IRValueKind {
  IR_VAL_CONST = 0,
  IR_VAL_TEMP,
  IR_VAL_LOCAL
} IRValueKind;

typedef struct IRValue {
  IRValueKind kind;
  union {
    int constant;
    char *name; /* temp label (t0) or local slot id; owned where appropriate */
  } as;
} IRValue;

typedef enum IRInstrKind {
  IR_INSTR_ALLOC = 0,
  IR_INSTR_STORE,
  IR_INSTR_LOAD,
  IR_INSTR_BINOP,
  IR_INSTR_UNARY,
  IR_INSTR_CALL,
  IR_INSTR_JMP,
  IR_INSTR_BR,
  IR_INSTR_RET
} IRInstrKind;

/*
 * Binary op strings match the student IR text format: add, sub, mul, sdiv, srem,
 * slt, sle, sgt, sge, eq, ne, and, or.
 */
typedef struct IRInstr {
  IRInstrKind kind;
  union {
    struct {
      char *local_name;
    } alloca;
    struct {
      IRValue value;
      char *dest_local;
    } store;
    struct {
      char *dest_temp;
      char *src_local;
    } load;
    struct {
      char *dest_temp;
      char *op;
      IRValue left;
      IRValue right;
    } binop;
    struct {
      char *dest_temp;
      char *op; /* pos, neg, not */
      IRValue operand;
    } unary;
    struct {
      char *dest_temp; /* NULL when calling void function */
      char *func_name;
      IRValue *args;
      size_t arg_count;
    } call;
    struct {
      char *target_label;
    } jump;
    struct {
      IRValue cond;
      char *then_label;
      char *else_label;
    } branch;
    struct {
      IRValue value; /* kind ignored when void return */
      bool has_value;
    } ret;
  } as;
} IRInstr;

typedef struct IRBlock {
  char *label;
  IRInstr *instrs;
  size_t instr_count;
} IRBlock;

typedef struct IRFunction {
  char *name;
  char *return_type; /* "int" or "void" — textual for dumps */
  char **params;     /* unique local ids bound to incoming arguments */
  size_t param_count;
  char **locals;
  size_t local_count;
  IRBlock *blocks;
  size_t block_count;
} IRFunction;

typedef struct IRModule {
  IRFunction *functions;
  size_t function_count;
} IRModule;

/* Value helpers */
IRValue ir_val_const(int value);
IRValue ir_val_temp(const char *name);
IRValue ir_val_local(const char *name);
void ir_value_free(IRValue *val);

/* Module lifecycle */
IRModule *ir_module_create(void);
void ir_module_add_function(IRModule *module, IRFunction *fn);
void ir_free_module(IRModule *module);

/* SRS name for releasing a module. */
static inline void ir_free(IRModule *module) { ir_free_module(module); }

void ir_free_function(IRFunction *fn);
void ir_free_block(IRBlock *block);
void ir_free_instr(IRInstr *instr);

/* Human-readable IR (matches archived Python pretty-printer). */
void ir_dump(const IRModule *module, FILE *out);
char *ir_format(const IRModule *module); /* malloc’d; caller frees */

/*
 * Structural check of generated IR (CM-IR-003): unique block labels, branch
 * targets defined, terminators only at block end, temporaries defined exactly
 * once before use, locals allocated before load/store, known operators, calls
 * to known functions with matching arity/result, and return forms matching the
 * function type. Returns 0 when valid; otherwise -1 with a message in err.
 */
int ir_validate(const IRModule *module, char *err, size_t err_cap);

struct Program;
IRModule *generate_ir(struct Program *program);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_IR_H */