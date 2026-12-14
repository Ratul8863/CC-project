/*
 * c17_opt.c — Optimisation passes over the Extended C typed student IR
 * (`cminorcc --lang=c17 --opt` / `-O1`). C Minor mode never runs these:
 * optimisation is not part of the C Minor SRS baseline.
 *
 * Passes (iterated to a fixpoint, at most C17_OPT_MAX_ITERS rounds per function):
 *   - constant folding        BIN / CMP / CAST / FNEG with constant operands
 *   - constant propagation    of folded temps, and of non-address-taken scalar
 *                             locals inside one basic block (store -> load forwarding)
 *   - copy propagation        temps that are proven equal to another value
 *   - local CSE               per basic block, pure ops only (BIN CMP CAST FNEG PTRADD)
 *   - strength reduction      mul x,2^k -> shl; udiv x,2^k -> lshr; urem x,2^k -> and
 *                             (signed sdiv/srem are never rewritten: rounding differs)
 *   - algebraic simplification on integers only (x+0, x-0, x*1, x*0, x&0, x|0, ...)
 *   - dead code elimination   unused pure temps, dead stores to non-address-taken
 *                             locals (and their now unused allocas), constant branches
 *                             folded to jumps, blocks unreachable from entry dropped
 *
 * Semantics:
 *   - Integer arithmetic wraps at the operand width (i8/i16/i32/i64), exactly like
 *     the emitted LLVM instructions (which carry no nsw/nuw flags). Constants are
 *     kept sign-extended to their width.
 *   - Never folded: division/remainder by zero, INT_MIN / -1, shifts by >= width,
 *     frem, float->int casts out of range, non-finite float results.
 *   - Floating-point algebra is not simplified (x+0.0 is not x for x == -0.0);
 *     float folding uses one IEEE operation rounded to the destination type.
 *   - A local is promoted (forwarded / dead-store-eliminated) only if its address
 *     never escapes: it is used solely as the address of loads and stores, all with
 *     one IR type. The student IR has no volatile accesses, setjmp or signals, so
 *     memory that is not address-taken can only be accessed by those instructions.
 *   - Division instructions that might trap are never deleted as dead code.
 */
#include "c17_opt.h"

#include "compiler.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define C17_OPT_MAX_ITERS 16

typedef struct Slot {
  const char *name;
  const char *ty;  /* single access type, or NULL if none seen yet */
  bool escaped;    /* address taken / mixed types: not promotable */
  int loads;       /* live loads in the function */
  IRV known;       /* value currently held, within the current block */
  int last_store;  /* index of an unread store in the current block, or -1 */
} Slot;

typedef struct FnState {
  IRFn *fn;
  C17OptStats *st;
  IRV *rep;       /* replacement for temp id, k == V_NONE if none */
  bool *is_bool;  /* temp defined by CMP (always i32 0 or 1) */
  int *uses;
  int maxt;
  Slot *slots;
  int nslots;
  bool changed;
} FnState;

/* ---------------------------------------------------------------- helpers */

static bool is_float_ty(const char *t) { return t && (!strcmp(t, "float") || !strcmp(t, "double")); }

static int int_width(const char *t) {
  if (!t) return 0;
  if (!strcmp(t, "i8")) return 8;
  if (!strcmp(t, "i16")) return 16;
  if (!strcmp(t, "i32")) return 32;
  if (!strcmp(t, "i64")) return 64;
  return 0;
}

static int64_t sx(uint64_t v, int w) {
  if (w >= 64) return (int64_t)v;
  uint64_t m = (UINT64_C(1) << w) - 1;
  v &= m;
  if (v >> (w - 1)) v |= ~m;
  return (int64_t)v;
}

static uint64_t zx(uint64_t v, int w) { return w >= 64 ? v : v & ((UINT64_C(1) << w) - 1); }

static IRV mk_int(int64_t i, const char *ty) {
  IRV v = {0};
  v.k = V_CONST;
  v.ty = ty;
  v.i = sx((uint64_t)i, int_width(ty));
  return v;
}

static IRV mk_flt(double f, const char *ty) {
  IRV v = {0};
  v.k = V_FCONST;
  v.ty = ty;
  v.f = !strcmp(ty, "float") ? (double)(float)f : f;
  return v;
}

/* integer constant of an integer type */
static bool get_int(IRV v, int64_t *out) {
  if (v.k != V_CONST || !int_width(v.ty)) return false;
  *out = sx((uint64_t)v.i, int_width(v.ty));
  return true;
}

static bool get_flt(IRV v, double *out) {
  if (!is_float_ty(v.ty)) return false;
  if (v.k == V_FCONST) *out = v.f;
  else if (v.k == V_CONST) *out = (double)v.i;
  else return false;
  if (!strcmp(v.ty, "float")) *out = (double)(float)*out;
  return true;
}

static bool is_const(IRV v) { return v.k == V_CONST || v.k == V_FCONST || v.k == V_NULL; }

static bool irv_eq(IRV x, IRV y) {
  if (x.k != y.k) return false;
  switch (x.k) {
  case V_NONE:
  case V_NULL: return true;
  case V_CONST: {
    if (strcmp(x.ty, y.ty)) return false;
    int w = int_width(x.ty);
    return w ? sx((uint64_t)x.i, w) == sx((uint64_t)y.i, w) : x.i == y.i;
  }
  case V_FCONST: return !strcmp(x.ty, y.ty) && memcmp(&x.f, &y.f, sizeof(double)) == 0;
  case V_TEMP:
  case V_ARG: return x.id == y.id;
  case V_LOCAL:
  case V_GLOBAL: return !strcmp(x.name, y.name);
  }
  return false;
}

static bool str_eq(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }

/* ------------------------------------------------------- replacement map */

static IRV resolve(FnState *S, IRV v) {
  int guard = 0;
  while (v.k == V_TEMP && v.id <= S->maxt && S->rep[v.id].k != V_NONE && guard++ < 1000000) v = S->rep[v.id];
  return v;
}

static void rewrite(FnState *S, IRV *v) {
  if (v->k != V_TEMP) return;
  IRV r = resolve(S, *v);
  if (r.k == V_TEMP && r.id == v->id) return;
  if (is_const(r)) S->st->const_prop++;
  else S->st->copy_prop++;
  *v = r;
  S->changed = true;
}

static void rewrite_operands(FnState *S, IRIns *in) {
  rewrite(S, &in->a);
  rewrite(S, &in->b);
  rewrite(S, &in->callee);
  for (int i = 0; i < in->nargs; i++) rewrite(S, &in->args[i]);
}

static void replace_dest(FnState *S, IRIns *in, IRV v) {
  if (in->dest.k != V_TEMP || in->dest.id > S->maxt) return;
  /* keep the destination's type on constants */
  if (v.k == V_CONST && int_width(in->dest.ty)) v = mk_int(v.i, in->dest.ty);
  S->rep[in->dest.id] = v;
  S->changed = true;
}

/* ---------------------------------------------------------- slot tracking */

static Slot *find_slot(FnState *S, IRV addr) {
  if (addr.k != V_LOCAL) return NULL;
  for (int i = 0; i < S->nslots; i++) {
    if (!strcmp(S->slots[i].name, addr.name)) return &S->slots[i];
  }
  return NULL;
}

static void escape_if_local(FnState *S, IRV v) {
  Slot *s = find_slot(S, v);
  if (s) s->escaped = true;
}

static void access_slot(FnState *S, IRV addr, const char *ty) {
  Slot *s = find_slot(S, addr);
  if (!s) return;
  if (!s->ty) s->ty = ty;
  else if (!str_eq(s->ty, ty)) s->escaped = true;
}

static void analyze_slots(FnState *S) {
  IRFn *fn = S->fn;
  S->nslots = 0;
  for (int b = 0; b < fn->nblocks; b++) {
    for (int i = 0; i < fn->blocks[b].n; i++) {
      IRIns *in = &fn->blocks[b].ins[i];
      if (in->op == I_ALLOCA) {
        Slot *s = &S->slots[S->nslots++];
        memset(s, 0, sizeof(*s));
        s->name = in->name;
        s->last_store = -1;
      }
    }
  }
  for (int b = 0; b < fn->nblocks; b++) {
    for (int i = 0; i < fn->blocks[b].n; i++) {
      IRIns *in = &fn->blocks[b].ins[i];
      if (in->op == I_ALLOCA) continue;
      if (in->op == I_LOAD) {
        access_slot(S, in->a, in->ty);
        Slot *s = find_slot(S, in->a);
        if (s) s->loads++;
        continue;
      }
      if (in->op == I_STORE) {
        escape_if_local(S, in->a);
        access_slot(S, in->b, in->ty);
        continue;
      }
      escape_if_local(S, in->a);
      escape_if_local(S, in->b);
      escape_if_local(S, in->callee);
      for (int a = 0; a < in->nargs; a++) escape_if_local(S, in->args[a]);
    }
  }
}

/* --------------------------------------------------------------- folding */

static bool fold_bin(IRIns *in, IRV *out) {
  const char *op = in->name;
  if (is_float_ty(in->ty)) {
    double x, y, r;
    if (!get_flt(in->a, &x) || !get_flt(in->b, &y)) return false;
    if (!strcmp(op, "fadd")) r = x + y;
    else if (!strcmp(op, "fsub")) r = x - y;
    else if (!strcmp(op, "fmul")) r = x * y;
    else if (!strcmp(op, "fdiv")) {
      if (y == 0.0) return false;
      r = x / y;
    } else return false; /* frem and anything unknown: leave to run time */
    if (!strcmp(in->ty, "float")) r = (double)(float)r;
    if (!isfinite(r)) return false;
    *out = mk_flt(r, in->ty);
    return true;
  }
  int w = int_width(in->ty);
  int64_t x, y;
  if (!w || !get_int(in->a, &x) || !get_int(in->b, &y)) return false;
  uint64_t ux = zx((uint64_t)x, w), uy = zx((uint64_t)y, w);
  int64_t smin = w >= 64 ? INT64_MIN : -(INT64_C(1) << (w - 1));
  uint64_t r;
  if (!strcmp(op, "add")) r = ux + uy;
  else if (!strcmp(op, "sub")) r = ux - uy;
  else if (!strcmp(op, "mul")) r = ux * uy;
  else if (!strcmp(op, "and")) r = ux & uy;
  else if (!strcmp(op, "or")) r = ux | uy;
  else if (!strcmp(op, "xor")) r = ux ^ uy;
  else if (!strcmp(op, "sdiv") || !strcmp(op, "srem")) {
    if (y == 0 || (x == smin && y == -1)) return false;
    r = (uint64_t)(!strcmp(op, "sdiv") ? x / y : x % y);
  } else if (!strcmp(op, "udiv") || !strcmp(op, "urem")) {
    if (uy == 0) return false;
    r = !strcmp(op, "udiv") ? ux / uy : ux % uy;
  } else if (!strcmp(op, "shl") || !strcmp(op, "lshr") || !strcmp(op, "ashr")) {
    if (uy >= (uint64_t)w) return false;
    if (!strcmp(op, "shl")) r = ux << uy;
    else if (!strcmp(op, "lshr")) r = ux >> uy;
    else r = x < 0 ? ~(~(uint64_t)x >> uy) : (uint64_t)x >> uy;
  } else {
    return false;
  }
  *out = mk_int((int64_t)r, in->ty);
  return true;
}

static bool fold_cmp(IRIns *in, IRV *out) {
  const char *p = in->name;
  int res;
  if (is_float_ty(in->ty)) {
    double x, y;
    if (!get_flt(in->a, &x) || !get_flt(in->b, &y)) return false;
    bool uno = isnan(x) || isnan(y);
    if (p[0] != 'o' && p[0] != 'u') return false;
    const char *c = p + 1;
    bool base;
    if (!strcmp(c, "eq")) base = x == y;
    else if (!strcmp(c, "ne")) base = x != y;
    else if (!strcmp(c, "lt")) base = x < y;
    else if (!strcmp(c, "le")) base = x <= y;
    else if (!strcmp(c, "gt")) base = x > y;
    else if (!strcmp(c, "ge")) base = x >= y;
    else return false;
    res = uno ? (p[0] == 'u') : base;
  } else {
    int w = int_width(in->ty);
    int64_t x, y;
    if (!w || !get_int(in->a, &x) || !get_int(in->b, &y)) return false;
    uint64_t ux = zx((uint64_t)x, w), uy = zx((uint64_t)y, w);
    if (!strcmp(p, "eq")) res = x == y;
    else if (!strcmp(p, "ne")) res = x != y;
    else if (!strcmp(p, "slt")) res = x < y;
    else if (!strcmp(p, "sle")) res = x <= y;
    else if (!strcmp(p, "sgt")) res = x > y;
    else if (!strcmp(p, "sge")) res = x >= y;
    else if (!strcmp(p, "ult")) res = ux < uy;
    else if (!strcmp(p, "ule")) res = ux <= uy;
    else if (!strcmp(p, "ugt")) res = ux > uy;
    else if (!strcmp(p, "uge")) res = ux >= uy;
    else return false;
  }
  *out = mk_int(res, in->dest.ty && int_width(in->dest.ty) ? in->dest.ty : "i32");
  return true;
}

static double pow2(int k) { return k >= 64 ? 18446744073709551616.0 : (double)(UINT64_C(1) << k); }

static bool fold_cast(IRIns *in, IRV *out) {
  const char *op = in->name, *to = in->ty2;
  int wf = int_width(in->ty), wt = int_width(to);
  if (!strcmp(op, "sext") || !strcmp(op, "zext") || !strcmp(op, "trunc")) {
    int64_t x;
    if (!wf || !wt || !get_int(in->a, &x)) return false;
    int64_t r = !strcmp(op, "zext") ? (int64_t)zx((uint64_t)x, wf) : x;
    *out = mk_int(r, to);
    return true;
  }
  if (!strcmp(op, "sitofp") || !strcmp(op, "uitofp")) {
    int64_t x;
    if (!wf || !is_float_ty(to) || !get_int(in->a, &x)) return false;
    bool fl = !strcmp(to, "float");
    double r;
    if (!strcmp(op, "sitofp")) r = fl ? (double)(float)x : (double)x;
    else {
      uint64_t u = zx((uint64_t)x, wf);
      r = fl ? (double)(float)u : (double)u;
    }
    *out = mk_flt(r, to);
    return true;
  }
  if (!strcmp(op, "fptosi") || !strcmp(op, "fptoui")) {
    double x;
    if (!wt || !get_flt(in->a, &x) || !isfinite(x)) return false;
    /* in range iff the value truncated toward zero fits (C 6.3.1.4) */
    if (!strcmp(op, "fptosi")) {
      double lo = -pow2(wt - 1), hi = pow2(wt - 1);
      if (!(x > lo - 1.0 && x < hi)) return false;
      *out = mk_int((int64_t)x, to);
    } else {
      if (!(x > -1.0 && x < pow2(wt))) return false;
      *out = mk_int((int64_t)(uint64_t)x, to);
    }
    return true;
  }
  if (!strcmp(op, "fpext") || !strcmp(op, "fptrunc")) {
    double x;
    if (!is_float_ty(to) || !get_flt(in->a, &x)) return false;
    double r = !strcmp(to, "float") ? (double)(float)x : x;
    if (!isfinite(r)) return false;
    *out = mk_flt(r, to);
    return true;
  }
  return false;
}

static bool fold_fneg(IRIns *in, IRV *out) {
  double x;
  if (!get_flt(in->a, &x)) return false;
  *out = mk_flt(-x, in->ty);
  return true;
}

/* ---------------------------------------------- algebra / strength reduction */

static bool commutative(const char *op) {
  return !strcmp(op, "add") || !strcmp(op, "mul") || !strcmp(op, "and") || !strcmp(op, "or") ||
         !strcmp(op, "xor") || !strcmp(op, "fadd") || !strcmp(op, "fmul");
}

static int log2_exact(uint64_t v) {
  if (v == 0 || (v & (v - 1))) return -1;
  int k = 0;
  while (v >>= 1) k++;
  return k;
}

/* returns true and sets *out when the instruction becomes a plain value */
static bool simplify_bin(FnState *S, IRIns *in, IRV *out) {
  int w = int_width(in->ty);
  if (!w) return false; /* floats and pointers: no algebraic identities */
  const char *op = in->name;
  if (commutative(op) && is_const(in->a) && !is_const(in->b)) {
    IRV t = in->a;
    in->a = in->b;
    in->b = t;
  }
  int64_t c;
  bool bc = get_int(in->b, &c);
  uint64_t ones = zx(~UINT64_C(0), w);
  bool same = irv_eq(in->a, in->b) && !is_const(in->a);
  if (bc) {
    if (c == 0 && (!strcmp(op, "add") || !strcmp(op, "sub") || !strcmp(op, "or") || !strcmp(op, "xor") ||
                   !strcmp(op, "shl") || !strcmp(op, "lshr") || !strcmp(op, "ashr"))) {
      *out = in->a;
      return true;
    }
    if (c == 0 && (!strcmp(op, "mul") || !strcmp(op, "and"))) {
      *out = mk_int(0, in->ty);
      return true;
    }
    if (c == 1 && (!strcmp(op, "mul") || !strcmp(op, "sdiv") || !strcmp(op, "udiv"))) {
      *out = in->a;
      return true;
    }
    if (c == 1 && (!strcmp(op, "srem") || !strcmp(op, "urem"))) {
      *out = mk_int(0, in->ty);
      return true;
    }
    if (zx((uint64_t)c, w) == ones && !strcmp(op, "and")) {
      *out = in->a;
      return true;
    }
  }
  if (same) {
    if (!strcmp(op, "sub") || !strcmp(op, "xor")) {
      *out = mk_int(0, in->ty);
      return true;
    }
    if (!strcmp(op, "and") || !strcmp(op, "or")) {
      *out = in->a;
      return true;
    }
  }
  /* strength reduction (in place) */
  if (bc) {
    int k = log2_exact(zx((uint64_t)c, w));
    if (k >= 1 && k < w) {
      if (!strcmp(op, "mul")) {
        in->name = "shl";
        in->b = mk_int(k, in->ty);
        S->st->strength_red++;
        S->changed = true;
      } else if (!strcmp(op, "udiv")) {
        in->name = "lshr";
        in->b = mk_int(k, in->ty);
        S->st->strength_red++;
        S->changed = true;
      } else if (!strcmp(op, "urem")) {
        in->name = "and";
        in->b = mk_int((int64_t)(zx((uint64_t)c, w) - 1), in->ty);
        S->st->strength_red++;
        S->changed = true;
      }
    }
  }
  return false;
}

/* --------------------------------------------------------------- local CSE */

static bool pure_op(IROp op) { return op == I_BIN || op == I_CMP || op == I_CAST || op == I_FNEG || op == I_PTRADD; }

static bool same_expr(const IRIns *x, const IRIns *y) {
  return x->op == y->op && str_eq(x->name, y->name) && str_eq(x->ty, y->ty) && str_eq(x->ty2, y->ty2) &&
         str_eq(x->dest.ty, y->dest.ty) && irv_eq(x->a, y->a) && irv_eq(x->b, y->b);
}

/* ------------------------------------------------------- per-block forward walk */

static void local_block(FnState *S, IRBlk *blk) {
  C17OptStats *st = S->st;
  for (int s = 0; s < S->nslots; s++) {
    S->slots[s].known.k = V_NONE;
    S->slots[s].last_store = -1;
  }
  char *dead = calloc((size_t)blk->n + 1, 1);
  int *avail = malloc(sizeof(int) * ((size_t)blk->n + 1));
  int navail = 0;
  for (int i = 0; i < blk->n; i++) {
    IRIns *in = &blk->ins[i];
    rewrite_operands(S, in);
    IRV v;
    switch (in->op) {
    case I_BIN:
      if (fold_bin(in, &v)) {
        st->const_fold++;
        replace_dest(S, in, v);
        dead[i] = 1;
        continue;
      }
      if (simplify_bin(S, in, &v)) {
        st->algebraic++;
        replace_dest(S, in, v);
        dead[i] = 1;
        continue;
      }
      break;
    case I_CMP:
      if (fold_cmp(in, &v)) {
        st->const_fold++;
        replace_dest(S, in, v);
        dead[i] = 1;
        continue;
      }
      /* cmp ne B, 0 where B is already a 0/1 comparison result is B itself */
      if (!strcmp(in->name, "ne") && in->a.k == V_TEMP && in->a.id <= S->maxt && S->is_bool[in->a.id] &&
          str_eq(in->ty, in->a.ty) && str_eq(in->dest.ty, in->a.ty)) {
        int64_t z;
        if (get_int(in->b, &z) && z == 0) {
          st->algebraic++;
          replace_dest(S, in, in->a);
          dead[i] = 1;
          continue;
        }
      }
      if (in->dest.k == V_TEMP && in->dest.id <= S->maxt) S->is_bool[in->dest.id] = true;
      break;
    case I_CAST:
      if (fold_cast(in, &v)) {
        st->const_fold++;
        replace_dest(S, in, v);
        dead[i] = 1;
        continue;
      }
      break;
    case I_FNEG:
      if (fold_fneg(in, &v)) {
        st->const_fold++;
        replace_dest(S, in, v);
        dead[i] = 1;
        continue;
      }
      break;
    case I_PTRADD: {
      int64_t z;
      if (get_int(in->b, &z) && z == 0) {
        st->algebraic++;
        replace_dest(S, in, in->a);
        dead[i] = 1;
        continue;
      }
      break;
    }
    case I_LOAD: {
      Slot *s = find_slot(S, in->a);
      if (s && !s->escaped) {
        if (s->known.k != V_NONE && in->dest.k == V_TEMP) {
          if (is_const(s->known)) st->const_prop++;
          else st->copy_prop++;
          replace_dest(S, in, s->known);
          s->loads--;
          dead[i] = 1;
          continue;
        }
        s->last_store = -1; /* the pending store is read */
        if (in->dest.k == V_TEMP) s->known = in->dest;
      }
      break;
    }
    case I_STORE: {
      Slot *s = find_slot(S, in->b);
      if (s && !s->escaped) {
        if (s->last_store >= 0) {
          dead[s->last_store] = 1; /* overwritten before any read */
          st->dead_stores++;
          S->changed = true;
        }
        s->last_store = i;
        s->known = in->a;
      }
      break;
    }
    case I_BR: {
      int64_t c;
      double f;
      int taken = -1;
      if (get_int(in->a, &c)) taken = c != 0;
      else if (get_flt(in->a, &f)) taken = f != 0.0;
      else if (in->a.k == V_NULL) taken = 0;
      else if (str_eq(in->l1, in->l2)) taken = 1;
      if (taken >= 0) {
        in->op = I_JMP;
        if (!taken) in->l1 = in->l2;
        in->l2 = NULL;
        in->a.k = V_NONE;
        in->a.ty = "void";
        st->branches_folded++;
        S->changed = true;
      }
      break;
    }
    default:
      break;
    }
    if (pure_op(in->op) && in->dest.k == V_TEMP) {
      bool hit = false;
      for (int k = 0; k < navail; k++) {
        IRIns *prev = &blk->ins[avail[k]];
        if (same_expr(prev, in)) {
          st->cse++;
          replace_dest(S, in, prev->dest);
          if (in->dest.id <= S->maxt && prev->dest.id <= S->maxt && S->is_bool[prev->dest.id])
            S->is_bool[in->dest.id] = true;
          dead[i] = 1;
          hit = true;
          break;
        }
      }
      if (!hit) avail[navail++] = i;
    }
  }
  int w = 0;
  for (int i = 0; i < blk->n; i++) {
    if (!dead[i]) blk->ins[w++] = blk->ins[i];
  }
  blk->n = w;
  free(dead);
  free(avail);
}

/* ------------------------------------------------------------ dead code */

static bool removable_if_unused(const IRIns *in) {
  switch (in->op) {
  case I_CMP:
  case I_CAST:
  case I_FNEG:
  case I_PTRADD:
  case I_LOAD: return true; /* no volatile in the student IR */
  case I_BIN: {
    const char *op = in->name;
    if (!strcmp(op, "sdiv") || !strcmp(op, "srem") || !strcmp(op, "udiv") || !strcmp(op, "urem")) {
      int64_t c;
      if (!get_int(in->b, &c) || c == 0) return false;
      if (c == -1 && (op[0] == 's')) return false; /* INT_MIN / -1 may trap */
    }
    return true;
  }
  default: return false;
  }
}

static void count_use(FnState *S, IRV v, int d) {
  if (v.k == V_TEMP && v.id <= S->maxt) S->uses[v.id] += d;
}

static void count_uses_of(FnState *S, const IRIns *in, int d) {
  count_use(S, in->a, d);
  count_use(S, in->b, d);
  count_use(S, in->callee, d);
  for (int a = 0; a < in->nargs; a++) count_use(S, in->args[a], d);
}

static void dce(FnState *S) {
  IRFn *fn = S->fn;
  memset(S->uses, 0, sizeof(int) * ((size_t)S->maxt + 2));
  for (int b = 0; b < fn->nblocks; b++) {
    for (int i = 0; i < fn->blocks[b].n; i++) count_uses_of(S, &fn->blocks[b].ins[i], 1);
  }
  bool again = true;
  while (again) {
    again = false;
    for (int b = 0; b < fn->nblocks; b++) {
      IRBlk *blk = &fn->blocks[b];
      int w = 0;
      for (int i = 0; i < blk->n; i++) {
        IRIns *in = &blk->ins[i];
        if (in->dest.k == V_TEMP && in->dest.id <= S->maxt && S->uses[in->dest.id] == 0 && removable_if_unused(in)) {
          count_uses_of(S, in, -1);
          S->st->dce++;
          S->changed = true;
          again = true;
          continue;
        }
        blk->ins[w++] = *in;
      }
      blk->n = w;
    }
  }
}

/* stores to (and the alloca of) a promotable local that is never loaded */
static void dead_slots(FnState *S) {
  analyze_slots(S);
  IRFn *fn = S->fn;
  for (int b = 0; b < fn->nblocks; b++) {
    IRBlk *blk = &fn->blocks[b];
    int w = 0;
    for (int i = 0; i < blk->n; i++) {
      IRIns *in = &blk->ins[i];
      Slot *s = NULL;
      if (in->op == I_STORE) s = find_slot(S, in->b);
      else if (in->op == I_ALLOCA) {
        IRV l = {0};
        l.k = V_LOCAL;
        l.name = in->name;
        s = find_slot(S, l);
      }
      if (s && !s->escaped && s->loads == 0) {
        if (in->op == I_STORE) {
          count_uses_of(S, in, -1);
          S->st->dead_stores++;
        } else {
          S->st->dead_allocas++;
          for (int l = 0; l < fn->nlocals; l++) {
            if (!strcmp(fn->locals[l], in->name)) {
              memmove(&fn->locals[l], &fn->locals[l + 1], sizeof(char *) * (size_t)(fn->nlocals - l - 1));
              fn->nlocals--;
              break;
            }
          }
        }
        S->changed = true;
        continue;
      }
      blk->ins[w++] = *in;
    }
    blk->n = w;
  }
}

static int find_block(IRFn *fn, const char *label) {
  for (int b = 0; b < fn->nblocks; b++) {
    if (!strcmp(fn->blocks[b].label, label)) return b;
  }
  return -1;
}

static void drop_unreachable(FnState *S) {
  IRFn *fn = S->fn;
  if (fn->nblocks <= 1) return;
  char *seen = calloc((size_t)fn->nblocks, 1);
  int *work = malloc(sizeof(int) * (size_t)fn->nblocks);
  int nw = 0;
  seen[0] = 1;
  work[nw++] = 0;
  while (nw) {
    IRBlk *blk = &fn->blocks[work[--nw]];
    if (blk->n == 0) continue;
    IRIns *t = &blk->ins[blk->n - 1];
    const char *targets[2] = {t->op == I_JMP || t->op == I_BR ? t->l1 : NULL, t->op == I_BR ? t->l2 : NULL};
    for (int k = 0; k < 2; k++) {
      if (!targets[k]) continue;
      int to = find_block(fn, targets[k]);
      if (to >= 0 && !seen[to]) {
        seen[to] = 1;
        work[nw++] = to;
      }
    }
  }
  int w = 0;
  for (int b = 0; b < fn->nblocks; b++) {
    if (seen[b]) fn->blocks[w++] = fn->blocks[b];
    else {
      S->st->unreachable_blocks++;
      S->changed = true;
    }
  }
  fn->nblocks = w;
  free(seen);
  free(work);
}

/* ------------------------------------------------------------------ driver */

static int count_ins(C17IRModule *m) {
  int n = 0;
  for (int f = 0; f < m->nfns; f++) {
    for (int b = 0; b < m->fns[f]->nblocks; b++) n += m->fns[f]->blocks[b].n;
  }
  return n;
}

static void scan_max(IRV v, int *mx) {
  if (v.k == V_TEMP && v.id > *mx) *mx = v.id;
}

static void optimize_fn(IRFn *fn, C17OptStats *st) {
  FnState S;
  memset(&S, 0, sizeof(S));
  S.fn = fn;
  S.st = st;
  int nalloca = 0;
  for (int b = 0; b < fn->nblocks; b++) {
    for (int i = 0; i < fn->blocks[b].n; i++) {
      IRIns *in = &fn->blocks[b].ins[i];
      scan_max(in->dest, &S.maxt);
      scan_max(in->a, &S.maxt);
      scan_max(in->b, &S.maxt);
      scan_max(in->callee, &S.maxt);
      for (int a = 0; a < in->nargs; a++) scan_max(in->args[a], &S.maxt);
      if (in->op == I_ALLOCA) nalloca++;
    }
  }
  S.rep = calloc((size_t)S.maxt + 2, sizeof(IRV));
  S.is_bool = calloc((size_t)S.maxt + 2, sizeof(bool));
  S.uses = calloc((size_t)S.maxt + 2, sizeof(int));
  S.slots = calloc((size_t)nalloca + 1, sizeof(Slot));
  for (int iter = 0; iter < C17_OPT_MAX_ITERS; iter++) {
    S.changed = false;
    analyze_slots(&S);
    for (int b = 0; b < fn->nblocks; b++) local_block(&S, &fn->blocks[b]);
    drop_unreachable(&S);
    /* rewrite any remaining uses (e.g. in blocks laid out before a definition's
     * replacement was known) before counting uses */
    for (int b = 0; b < fn->nblocks; b++) {
      for (int i = 0; i < fn->blocks[b].n; i++) rewrite_operands(&S, &fn->blocks[b].ins[i]);
    }
    dce(&S);
    dead_slots(&S);
    if (iter + 1 > st->iterations) st->iterations = iter + 1;
    if (!S.changed) break;
  }
  free(S.rep);
  free(S.is_bool);
  free(S.uses);
  free(S.slots);
}

int c17_optimize(C17IRModule *m, C17OptStats *st) {
  if (!m || !st) return -1;
  memset(st, 0, sizeof(*st));
  st->ins_before = count_ins(m);
  for (int f = 0; f < m->nfns; f++) optimize_fn(m->fns[f], st);
  st->ins_after = count_ins(m);
  return 0;
}

void c17_opt_stats_print(const C17OptStats *st, FILE *out) {
  fprintf(out, "# C17 Optimized IR (--opt)\n");
  fprintf(out, "# pass constant-folding: %d\n", st->const_fold);
  fprintf(out, "# pass constant-propagation: %d\n", st->const_prop);
  fprintf(out, "# pass copy-propagation: %d\n", st->copy_prop);
  fprintf(out, "# pass common-subexpression-elimination: %d\n", st->cse);
  fprintf(out, "# pass strength-reduction: %d\n", st->strength_red);
  fprintf(out, "# pass algebraic-simplification: %d\n", st->algebraic);
  fprintf(out, "# pass dead-code-elimination: %d\n", st->dce);
  fprintf(out, "# pass dead-store-elimination: %d\n", st->dead_stores);
  fprintf(out, "# pass dead-alloca-elimination: %d\n", st->dead_allocas);
  fprintf(out, "# pass branch-folding: %d\n", st->branches_folded);
  fprintf(out, "# pass unreachable-block-elimination: %d\n", st->unreachable_blocks);
  fprintf(out, "# instructions: %d -> %d\n", st->ins_before, st->ins_after);
  fprintf(out, "# iterations: %d\n", st->iterations);
}
