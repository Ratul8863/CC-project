/*
 * c17_ir.h — Typed three-address student IR for Extended C mode.
 *
 * Separate from the C Minor IR (ir.h), which stays i32-only as the SRS
 * requires. Every local lives in an alloca'd slot; "%x.N" denotes its address.
 * Values carry an IR type: i8 i16 i32 i64 float double ptr.
 */
#ifndef C17_IR_H
#define C17_IR_H

#include "c17.h"

typedef enum IRVK { V_NONE, V_CONST, V_FCONST, V_NULL, V_TEMP, V_LOCAL, V_GLOBAL, V_ARG } IRVK;

typedef struct IRV {
  IRVK k;
  const char *ty; /* IR type of the value */
  int64_t i;
  double f;
  int id;           /* temp / arg number */
  const char *name; /* local / global name */
} IRV;

typedef enum IROp {
  I_ALLOCA,
  I_LOAD,
  I_STORE,
  I_BIN,
  I_CMP,
  I_CAST,
  I_FNEG,
  I_PTRADD,
  I_CALL,
  I_MEMCPY,
  I_MEMSET,
  I_JMP,
  I_BR,
  I_RET,
  I_UNREACHABLE
} IROp;

typedef struct IRSig {
  const char *ret;      /* IR return type */
  const char **params;  /* IR param types */
  const char **pext;    /* "signext"/"zeroext"/NULL per param */
  const char *rext;
  int nparams;
  bool variadic;
} IRSig;

typedef struct IRIns {
  IROp op;
  IRV dest;          /* V_TEMP or V_NONE */
  const char *name;  /* alloca slot / bin|cmp|cast opcode */
  const char *ty;    /* operand type */
  const char *ty2;   /* cast target */
  IRV a, b;
  IRV *args;
  int nargs;
  IRSig *sig;
  IRV callee;        /* V_GLOBAL for direct calls */
  int64_t size;
  int align;
  const char *l1, *l2;
} IRIns;

typedef struct IRBlk {
  const char *label;
  IRIns *ins;
  int n, cap;
} IRBlk;

typedef struct IRFn {
  const char *name;
  bool is_static;
  IRSig *sig;
  const char **pnames; /* slot names for params, NULL for the hidden sret */
  bool has_sret;
  IRBlk *blocks;
  int nblocks, capblocks;
  const char **locals;
  int nlocals, caplocals;
} IRFn;

typedef struct IRReloc {
  int offset;
  const char *sym;
  int64_t addend;
} IRReloc;

typedef struct IRGlobal {
  const char *name;
  int size, align;
  bool is_static;
  bool is_const;
  bool is_extern; /* external declaration only */
  unsigned char *bytes;
  IRReloc *relocs;
  int nrelocs, caprelocs;
  const char *ctype; /* C type spelling for the dump */
} IRGlobal;

typedef struct IRStr {
  int id;
  const char *bytes;
  int len; /* including NUL */
} IRStr;

typedef struct IRExtern {
  const char *name;
  IRSig *sig;
} IRExtern;

typedef struct C17IRModule {
  IRFn **fns;
  int nfns, capfns;
  IRGlobal **globals;
  int nglobals, capglobals;
  IRStr *strs;
  int nstrs, capstrs;
  IRExtern *externs;
  int nexterns, capexterns;
  bool uses_memcpy, uses_memset;
} C17IRModule;

const char *c17_irv_text(IRV v); /* dump spelling */

#endif
