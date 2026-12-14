/*
 * c17_opt.h — optional optimisation passes over the Extended C student IR
 * (`--lang=c17 --opt`). Not used by C Minor mode.
 */
#ifndef C17_OPT_H
#define C17_OPT_H

#include "c17_ir.h"

#include <stdio.h>

typedef struct C17OptStats {
  int const_fold;         /* instructions folded to constants */
  int const_prop;         /* operand uses / loads replaced by constants */
  int copy_prop;          /* operand uses / loads replaced by an equal value */
  int cse;                /* local common subexpressions removed */
  int strength_red;       /* mul/udiv/urem by 2^k rewritten */
  int algebraic;          /* identities such as x+0, x*1, x*0 */
  int dce;                /* unused pure instructions removed */
  int dead_stores;        /* stores to non-address-taken locals never read */
  int dead_allocas;       /* allocas of locals that became unused */
  int branches_folded;    /* br with a constant condition -> jmp */
  int unreachable_blocks; /* blocks removed */
  int iterations;         /* max fixpoint rounds over any function */
  int ins_before, ins_after;
} C17OptStats;

int c17_optimize(C17IRModule *m, C17OptStats *st);
void c17_opt_stats_print(const C17OptStats *st, FILE *out);

#endif
