/*
 * c17_ir.c — Extended C mode: typed student IR generation (phase 4), the IR
 * text dump and the IR structural validator.
 */
#include "c17_ir.h"

#include <stdlib.h>
#include <string.h>

static C17IRModule *M;
static IRFn *F;
static int g_cur;       /* current block index in F */
static int g_temps;
static int g_labels;
static int g_slots;
static CObj *g_fn_obj;
static IRV g_sret;
static bool g_has_sret;
static const char **g_break_stack;
static const char **g_cont_stack;
static int g_loop_n, g_loop_cap;
static int g_break_n, g_break_cap;
static IRIns *g_entry_slots;
static int g_nslots, g_capslots;

#define GROW(arr, n, cap)                                    \
  do {                                                       \
    if ((n) >= (cap)) {                                      \
      int nc = (cap) ? (cap) * 2 : 16;                       \
      void *np = c17_alloc(sizeof(*(arr)) * (size_t)nc);     \
      if (arr) memcpy(np, arr, sizeof(*(arr)) * (size_t)(n)); \
      (arr) = np;                                            \
      (cap) = nc;                                            \
    }                                                        \
  } while (0)

/* ------------------------------------------------------------- values */

static IRV vnone(void) { IRV v = {0}; v.k = V_NONE; v.ty = "void"; return v; }
static IRV vconst(int64_t i, const char *ty) { IRV v = {0}; v.k = V_CONST; v.i = i; v.ty = ty; return v; }
static IRV vfconst(double f, const char *ty) { IRV v = {0}; v.k = V_FCONST; v.f = f; v.ty = ty; return v; }
static IRV vnull(void) { IRV v = {0}; v.k = V_NULL; v.ty = "ptr"; return v; }
static IRV vtemp(const char *ty) { IRV v = {0}; v.k = V_TEMP; v.id = ++g_temps; v.ty = ty; return v; }
static IRV vlocal(const char *name) { IRV v = {0}; v.k = V_LOCAL; v.name = name; v.ty = "ptr"; return v; }
static IRV vglobal(const char *name) { IRV v = {0}; v.k = V_GLOBAL; v.name = name; v.ty = "ptr"; return v; }
static IRV varg(int id, const char *ty) { IRV v = {0}; v.k = V_ARG; v.id = id; v.ty = ty; return v; }

const char *c17_irv_text(IRV v) {
  switch (v.k) {
  case V_CONST: return c17_fmt("%lld", (long long)v.i);
  case V_FCONST: return c17_fmt("%.17g", v.f);
  case V_NULL: return "null";
  case V_TEMP: return c17_fmt("t%d", v.id);
  case V_LOCAL: return c17_fmt("%%%s", v.name);
  case V_GLOBAL: return c17_fmt("@%s", v.name);
  case V_ARG: return c17_fmt("arg%d", v.id);
  default: return "<none>";
  }
}

/* ------------------------------------------------------------- blocks */

static const char *new_label(const char *kind) { return c17_fmt("%s%d", kind, ++g_labels); }

static void start_block(const char *label) {
  GROW(F->blocks, F->nblocks, F->capblocks);
  IRBlk *b = &F->blocks[F->nblocks];
  memset(b, 0, sizeof(*b));
  b->label = label;
  g_cur = F->nblocks++;
}

static bool is_term(IROp op) { return op == I_JMP || op == I_BR || op == I_RET || op == I_UNREACHABLE; }

static bool terminated(void) {
  IRBlk *b = &F->blocks[g_cur];
  return b->n > 0 && is_term(b->ins[b->n - 1].op);
}

static IRIns *emit(IROp op) {
  if (terminated()) start_block(new_label("dead"));
  IRBlk *b = &F->blocks[g_cur];
  GROW(b->ins, b->n, b->cap);
  IRIns *i = &b->ins[b->n++];
  memset(i, 0, sizeof(*i));
  i->op = op;
  i->dest = vnone();
  return i;
}

static void jmp(const char *l) {
  if (terminated()) return;
  emit(I_JMP)->l1 = l;
}

static void br(IRV c, const char *t, const char *f) {
  IRIns *i = emit(I_BR);
  i->a = c;
  i->ty = c.ty;
  i->l1 = t;
  i->l2 = f;
}

/* slot in the entry block (temporaries that live across blocks) */
static IRV new_slot(int size, int align) {
  const char *name = c17_fmt("slot.t%d", ++g_slots);
  GROW(g_entry_slots, g_nslots, g_capslots);
  IRIns *i = &g_entry_slots[g_nslots++];
  memset(i, 0, sizeof(*i));
  i->op = I_ALLOCA;
  i->name = name;
  i->size = size < 1 ? 1 : size;
  i->align = align < 1 ? 1 : align;
  i->dest = vnone();
  return vlocal(name);
}

/* ------------------------------------------------------------- types */

static bool is_agg(const CType *t) {
  return t->kind == TY_STRUCT || t->kind == TY_UNION || t->kind == TY_ARRAY || t->kind == TY_FUNC;
}
static bool is_struct(const CType *t) { return t->kind == TY_STRUCT || t->kind == TY_UNION; }

static CType *dk(CType *t) {
  if (t->kind == TY_ARRAY) return ty_pointer_to(t->base);
  if (t->kind == TY_FUNC) return ty_pointer_to(t);
  return t;
}

static int rank(const CType *t) {
  switch (t->kind) {
  case TY_BOOL: return 0;
  case TY_CHAR: return 1;
  case TY_SHORT: return 2;
  case TY_LONG: return 4;
  case TY_LLONG: return 5;
  default: return 3;
  }
}

static CType *promote(CType *t) {
  if (!ty_is_integer(t)) return t;
  if (t->kind == TY_ENUM || rank(t) < 3) return ty_int;
  return t;
}

static CType *usual_arith(CType *a, CType *b) {
  if (a->kind == TY_DOUBLE || b->kind == TY_DOUBLE) return ty_double;
  if (a->kind == TY_FLOAT || b->kind == TY_FLOAT) return ty_float;
  a = promote(a);
  b = promote(b);
  if (a->is_unsigned == b->is_unsigned) return rank(a) >= rank(b) ? a : b;
  CType *u = a->is_unsigned ? a : b, *s = a->is_unsigned ? b : a;
  if (rank(u) >= rank(s)) return u;
  if (s->size > u->size) return s;
  return s->kind == TY_LONG ? ty_ulong : s->kind == TY_LLONG ? ty_ullong : ty_uint;
}

static int int_bits(const char *ty) {
  if (!strcmp(ty, "i8")) return 8;
  if (!strcmp(ty, "i16")) return 16;
  if (!strcmp(ty, "i32")) return 32;
  if (!strcmp(ty, "i64")) return 64;
  return 0;
}

/* Compile-time conversion of a floating value to an integer type (C17
 * 6.3.1.4): truncation toward zero. Values in [2^63, 2^64) are representable
 * only in unsigned 64-bit types and must go through uint64_t, because
 * converting them to int64_t directly is undefined in the host compiler. */
static int64_t c17_double_to_int(double d, const CType *to) {
  if (to->is_unsigned && d >= 9223372036854775808.0) return (int64_t)(uint64_t)d;
  return (int64_t)d;
}

static int64_t wrap_const(int64_t v, const CType *t) {
  if (t->kind == TY_BOOL) return v != 0;
  switch (t->size) {
  case 1: return t->is_unsigned ? (int64_t)(uint8_t)v : (int64_t)(int8_t)v;
  case 2: return t->is_unsigned ? (int64_t)(uint16_t)v : (int64_t)(int16_t)v;
  case 4: return t->is_unsigned ? (int64_t)(uint32_t)v : (int64_t)(int32_t)v;
  default: return v;
  }
}

static IRV cast_ins(const char *op, IRV v, const char *to) {
  IRIns *i = emit(I_CAST);
  i->name = op;
  i->ty = v.ty;
  i->ty2 = to;
  i->a = v;
  i->dest = vtemp(to);
  return i->dest;
}

static IRV cmp_ins(const char *pred, const char *ty, IRV a, IRV b) {
  IRIns *i = emit(I_CMP);
  i->name = pred;
  i->ty = ty;
  i->a = a;
  i->b = b;
  i->dest = vtemp("i32");
  return i->dest;
}

static IRV bin_ins(const char *op, const char *ty, IRV a, IRV b) {
  IRIns *i = emit(I_BIN);
  i->name = op;
  i->ty = ty;
  i->a = a;
  i->b = b;
  i->dest = vtemp(ty);
  return i->dest;
}

static IRV zero_of(const char *ty) {
  if (!strcmp(ty, "ptr")) return vnull();
  if (!strcmp(ty, "float") || !strcmp(ty, "double")) return vfconst(0, ty);
  return vconst(0, ty);
}

/* scalar -> i32 0/1 */
static IRV to_truth(IRV v) {
  if (v.k == V_CONST) return vconst(v.i != 0, "i32");
  if (v.k == V_NULL) return vconst(0, "i32");
  if (v.k == V_GLOBAL || v.k == V_LOCAL) return vconst(1, "i32");
  if (!strcmp(v.ty, "float") || !strcmp(v.ty, "double")) return cmp_ins("une", v.ty, v, zero_of(v.ty));
  return cmp_ins("ne", v.ty, v, zero_of(v.ty));
}

/* Convert a value of C type `from` to C type `to` (C17 6.3). */
static IRV convert(IRV v, CType *from, CType *to) {
  from = dk(from);
  if (to->kind == TY_VOID) return vnone();
  if (is_struct(to) || to->kind == TY_ARRAY || to->kind == TY_FUNC) return v;
  const char *tt = ty_ir(to);
  if (to->kind == TY_BOOL) {
    if (from->kind == TY_BOOL) return v;
    IRV t = to_truth(v);
    if (t.k == V_CONST) return vconst(t.i, "i8");
    return cast_ins("trunc", t, "i8");
  }
  const char *ft = v.ty;
  if (to->kind == TY_PTR) {
    if (!strcmp(ft, "ptr")) return v;
    if (v.k == V_CONST && v.i == 0) return vnull();
    if (int_bits(ft) && int_bits(ft) < 64) v = cast_ins(from->is_unsigned ? "zext" : "sext", v, "i64");
    return cast_ins("inttoptr", v, "ptr");
  }
  if (ty_is_integer(to)) {
    if (!strcmp(ft, "ptr")) {
      if (v.k == V_NULL) return vconst(0, tt);
      return cast_ins("ptrtoint", v, tt);
    }
    if (!strcmp(ft, "float") || !strcmp(ft, "double")) {
      if (v.k == V_FCONST) return vconst(wrap_const(c17_double_to_int(v.f, to), to), tt);
      return cast_ins(to->is_unsigned ? "fptoui" : "fptosi", v, tt);
    }
    if (v.k == V_CONST) return vconst(wrap_const(wrap_const(v.i, from), to), tt);
    int fb = int_bits(ft), tb = int_bits(tt);
    if (fb == tb) return (IRV){.k = v.k, .ty = tt, .i = v.i, .f = v.f, .id = v.id, .name = v.name};
    if (fb > tb) return cast_ins("trunc", v, tt);
    return cast_ins(from->is_unsigned || from->kind == TY_BOOL ? "zext" : "sext", v, tt);
  }
  if (ty_is_flonum(to)) {
    if (!strcmp(ft, tt)) return v;
    if (!strcmp(ft, "float") || !strcmp(ft, "double")) {
      if (v.k == V_FCONST) return vfconst(to->kind == TY_FLOAT ? (double)(float)v.f : v.f, tt);
      return cast_ins(to->kind == TY_DOUBLE ? "fpext" : "fptrunc", v, tt);
    }
    if (v.k == V_CONST) {
      double d = from->is_unsigned && from->size == 8 ? (double)(uint64_t)v.i : (double)wrap_const(v.i, from);
      return vfconst(to->kind == TY_FLOAT ? (double)(float)d : d, tt);
    }
    return cast_ins(from->is_unsigned || from->kind == TY_BOOL ? "uitofp" : "sitofp", v, tt);
  }
  return v;
}

/* ------------------------------------------------------------ memory */

static IRV load(IRV addr, CType *ty) {
  if (is_agg(ty)) return addr;
  IRIns *i = emit(I_LOAD);
  i->ty = ty_ir(ty);
  i->a = addr;
  i->dest = vtemp(i->ty);
  return i->dest;
}

static void store(IRV val, IRV addr, CType *ty) {
  IRIns *i = emit(I_STORE);
  i->ty = ty_ir(ty);
  i->a = val;
  i->b = addr;
}

static void memcpy_ins(IRV dst, IRV src, int64_t size) {
  if (size <= 0) return;
  IRIns *i = emit(I_MEMCPY);
  i->a = dst;
  i->b = src;
  i->size = size;
  M->uses_memcpy = true;
}

static void memset_ins(IRV dst, int64_t size) {
  if (size <= 0) return;
  IRIns *i = emit(I_MEMSET);
  i->a = dst;
  i->size = size;
  M->uses_memset = true;
}

static IRV ptradd(IRV base, IRV off) {
  if (off.k == V_CONST && off.i == 0) return base;
  IRIns *i = emit(I_PTRADD);
  i->a = base;
  i->b = off;
  i->dest = vtemp("ptr");
  return i->dest;
}

static IRV to_i64(IRV v, CType *t) { return convert(v, t, ty_llong); }

static IRV scale(IRV idx, int64_t size) {
  if (idx.k == V_CONST) return vconst(idx.i * size, "i64");
  if (size == 1) return idx;
  return bin_ins("mul", "i64", idx, vconst(size, "i64"));
}

/* -------------------------------------------------------- strings/globals */

static IRV new_string(const char *bytes, int len) {
  GROW(M->strs, M->nstrs, M->capstrs);
  IRStr *s = &M->strs[M->nstrs];
  s->id = M->nstrs;
  s->bytes = bytes;
  s->len = len;
  M->nstrs++;
  return vglobal(c17_fmt(".str.%d", s->id));
}

static IRGlobal *find_global(const char *name) {
  for (int i = 0; i < M->nglobals; i++) {
    if (!strcmp(M->globals[i]->name, name)) return M->globals[i];
  }
  return NULL;
}

static void use_extern_var(CObj *o) {
  if (find_global(o->ir_name)) return;
  IRGlobal *g = c17_alloc(sizeof(IRGlobal));
  g->name = o->ir_name;
  g->is_extern = true;
  g->size = o->ty->size;
  g->align = o->ty->align;
  g->ctype = ty_str(o->ty);
  GROW(M->globals, M->nglobals, M->capglobals);
  M->globals[M->nglobals++] = g;
}

static const char *ext_of(CType *t) {
  if (t->kind == TY_BOOL) return "zeroext";
  if ((t->kind == TY_CHAR || t->kind == TY_SHORT)) return t->is_unsigned ? "zeroext" : "signext";
  return NULL;
}

static IRSig *sig_of(CType *ft, CNode *args, bool *sret) {
  IRSig *s = c17_alloc(sizeof(IRSig));
  bool has_sret = is_struct(ft->ret);
  if (sret) *sret = has_sret;
  s->ret = has_sret ? "void" : ty_ir(ft->ret);
  s->rext = has_sret ? NULL : ext_of(ft->ret);
  s->variadic = ft->is_variadic;
  int n = has_sret ? 1 : 0;
  if (ft->has_proto) {
    for (CType *p = ft->params; p; p = p->next) n++;
  } else {
    for (CNode *a = args; a; a = a->next) n++;
  }
  s->params = c17_alloc(sizeof(char *) * (size_t)(n + 1));
  s->pext = c17_alloc(sizeof(char *) * (size_t)(n + 1));
  int i = 0;
  if (has_sret) s->params[i++] = "ptr";
  if (ft->has_proto) {
    for (CType *p = ft->params; p; p = p->next, i++) {
      s->params[i] = is_struct(p) ? "ptr" : ty_ir(dk(p));
      s->pext[i] = ext_of(p);
    }
  } else {
    for (CNode *a = args; a; a = a->next, i++) {
      CType *t = dk(a->ty);
      if (ty_is_integer(t)) t = promote(t);
      if (t->kind == TY_FLOAT) t = ty_double;
      s->params[i] = is_struct(t) ? "ptr" : ty_ir(t);
    }
  }
  s->nparams = i;
  return s;
}

static void use_extern_fn(CObj *o, IRSig *sig) {
  for (int i = 0; i < M->nexterns; i++) {
    if (!strcmp(M->externs[i].name, o->ir_name)) return;
  }
  GROW(M->externs, M->nexterns, M->capexterns);
  M->externs[M->nexterns].name = o->ir_name;
  M->externs[M->nexterns].sig = sig;
  M->nexterns++;
}

static bool is_defined_fn(CObj *o) { return o->kind == OBJ_FUNC && o->is_definition; }

/* ------------------------------------------------------------ expressions */

static IRV gen_expr(CNode *n);
static IRV gen_addr(CNode *n);
static void gen_stmt(CNode *n);

static IRV var_addr(CObj *o) {
  if (o->kind == OBJ_FUNC) {
    if (!is_defined_fn(o)) use_extern_fn(o, sig_of(o->ty, NULL, NULL));
    return vglobal(o->ir_name);
  }
  if (o->is_local) return vlocal(o->ir_name);
  if (o->is_extern && !o->init) {
    bool defined_elsewhere = false;
    for (int i = 0; i < M->nglobals; i++) {
      if (!strcmp(M->globals[i]->name, o->ir_name) && !M->globals[i]->is_extern) defined_elsewhere = true;
    }
    if (!defined_elsewhere) use_extern_var(o);
  }
  return vglobal(o->ir_name);
}

static IRV gen_addr(CNode *n) {
  switch (n->kind) {
  case ND_VAR:
    if (!n->var) return vnull();
    return var_addr(n->var);
  case ND_DEREF:
    return gen_expr(n->lhs);
  case ND_INDEX: {
    CNode *p = n->lhs, *ix = n->rhs;
    if (dk(p->ty)->kind != TY_PTR) {
      CNode *t = p;
      p = ix;
      ix = t;
    }
    IRV base = gen_expr(p);
    IRV idx = to_i64(gen_expr(ix), ix->ty);
    return ptradd(base, scale(idx, n->ty->size));
  }
  case ND_MEMBER: {
    IRV base = gen_addr(n->lhs);
    return ptradd(base, vconst(n->member ? n->member->offset : 0, "i64"));
  }
  case ND_STR:
    return new_string(n->str, n->str_len);
  case ND_CALL:
  case ND_ASSIGN:
  case ND_COND:
  case ND_COMMA:
  case ND_CAST:
    /* struct-valued rvalues are represented by their address */
    return gen_expr(n);
  default:
    c17_error_tok(n->tok, DIAG_UNSUPPORTED_FEATURE, "expression is not an addressable lvalue");
    return vnull();
  }
}

/* binary arithmetic on IR values with C types; returns result + its C type */
static IRV arith(CNodeKind k, IRV a, CType *at, IRV b, CType *bt, CType **rt) {
  at = dk(at);
  bt = dk(bt);
  if ((k == ND_ADD || k == ND_SUB) && (at->kind == TY_PTR || bt->kind == TY_PTR)) {
    if (at->kind == TY_PTR && bt->kind == TY_PTR) {
      IRV ai = cast_ins("ptrtoint", a, "i64"), bi = cast_ins("ptrtoint", b, "i64");
      IRV d = bin_ins("sub", "i64", ai, bi);
      int64_t sz = at->base->size > 0 ? at->base->size : 1;
      if (sz != 1) d = bin_ins("sdiv", "i64", d, vconst(sz, "i64"));
      *rt = ty_long->size == 8 ? ty_long : ty_llong;
      return convert(d, ty_llong, *rt);
    }
    if (bt->kind == TY_PTR) {
      IRV t = a;
      a = b;
      b = t;
      CType *tt = at;
      at = bt;
      bt = tt;
    }
    IRV idx = to_i64(b, bt);
    int64_t sz = at->base->kind == TY_VOID ? 1 : at->base->size;
    IRV off = scale(idx, sz);
    if (k == ND_SUB) off = off.k == V_CONST ? vconst(-off.i, "i64") : bin_ins("sub", "i64", vconst(0, "i64"), off);
    *rt = at;
    return ptradd(a, off);
  }
  CType *T;
  if (k == ND_SHL || k == ND_SHR) {
    T = promote(at);
  } else {
    T = usual_arith(at, bt);
  }
  IRV x = convert(a, at, T), y = convert(b, bt, T);
  const char *ty = ty_ir(T);
  bool fl = ty_is_flonum(T), u = T->is_unsigned;
  const char *op = NULL;
  switch (k) {
  case ND_ADD: op = fl ? "fadd" : "add"; break;
  case ND_SUB: op = fl ? "fsub" : "sub"; break;
  case ND_MUL: op = fl ? "fmul" : "mul"; break;
  case ND_DIV: op = fl ? "fdiv" : u ? "udiv" : "sdiv"; break;
  case ND_MOD: op = fl ? "frem" : u ? "urem" : "srem"; break;
  case ND_BITAND: op = "and"; break;
  case ND_BITOR: op = "or"; break;
  case ND_BITXOR: op = "xor"; break;
  case ND_SHL: op = "shl"; break;
  case ND_SHR: op = u ? "lshr" : "ashr"; break;
  default: op = "add"; break;
  }
  *rt = T;
  return bin_ins(op, ty, x, y);
}

static IRV compare(CNodeKind k, IRV a, CType *at, IRV b, CType *bt) {
  at = dk(at);
  bt = dk(bt);
  const char *ty;
  bool fl = false, u = false;
  if (at->kind == TY_PTR || bt->kind == TY_PTR) {
    if (at->kind != TY_PTR) a = convert(a, at, bt);
    if (bt->kind != TY_PTR) b = convert(b, bt, at);
    ty = "ptr";
    u = true;
  } else {
    CType *T = usual_arith(at, bt);
    a = convert(a, at, T);
    b = convert(b, bt, T);
    ty = ty_ir(T);
    fl = ty_is_flonum(T);
    u = T->is_unsigned;
  }
  const char *p;
  switch (k) {
  case ND_EQ: p = fl ? "oeq" : "eq"; break;
  case ND_NE: p = fl ? "une" : "ne"; break;
  case ND_LT: p = fl ? "olt" : u ? "ult" : "slt"; break;
  default: p = fl ? "ole" : u ? "ule" : "sle"; break;
  }
  return cmp_ins(p, ty, a, b);
}

static IRV gen_call(CNode *n) {
  CType *ft = n->func_ty;
  if (!ft) return vconst(0, "i32");
  CObj *direct = (n->lhs && n->lhs->kind == ND_VAR && n->lhs->var && n->lhs->var->kind == OBJ_FUNC) ? n->lhs->var : NULL;
  bool sret = false;
  IRSig *sig = sig_of(ft, n->args, &sret);
  IRV callee;
  if (direct) {
    if (!is_defined_fn(direct)) {
      if (sret) {
        c17_error_tok(n->tok, DIAG_UNSUPPORTED_FEATURE, "returning structures by value from library functions is not supported");
      }
      for (CType *p = ft->params; p; p = p->next) {
        if (is_struct(p)) c17_error_tok(n->tok, DIAG_UNSUPPORTED_FEATURE, "passing structures by value to library functions is not supported");
      }
      use_extern_fn(direct, ft->has_proto ? sig : sig_of(ft, n->args, NULL));
    }
    callee = vglobal(direct->ir_name);
  } else {
    callee = gen_expr(n->lhs);
  }
  int nargs = sret ? 1 : 0;
  for (CNode *a = n->args; a; a = a->next) nargs++;
  IRV *args = c17_alloc(sizeof(IRV) * (size_t)(nargs + 1));
  const char **atys = c17_alloc(sizeof(char *) * (size_t)(nargs + 1));
  int i = 0;
  IRV result_slot = vnone();
  if (sret) {
    result_slot = new_slot(ft->ret->size, ft->ret->align);
    args[i] = result_slot;
    atys[i++] = "ptr";
  }
  CType *p = ft->has_proto ? ft->params : NULL;
  for (CNode *a = n->args; a; a = a->next, i++) {
    IRV v = gen_expr(a);
    CType *at = dk(a->ty);
    if (p) {
      if (is_struct(p)) {
        args[i] = v; /* by-address convention for structs (callee copies) */
      } else {
        args[i] = convert(v, at, ty_unqual(p));
      }
      p = p->next;
    } else {
      CType *t = at;
      if (ty_is_integer(t)) t = promote(t);
      if (t->kind == TY_FLOAT) t = ty_double;
      args[i] = is_struct(t) ? v : convert(v, at, t);
    }
    atys[i] = args[i].ty;
  }
  /* the variadic tail of the signature is described by the call's own args */
  IRIns *ins = emit(I_CALL);
  ins->callee = callee;
  ins->sig = sig;
  ins->args = args;
  ins->nargs = nargs;
  ins->ty = sig->ret;
  if (strcmp(sig->ret, "void") != 0) ins->dest = vtemp(sig->ret);
  (void)atys;
  if (sret) return result_slot;
  return ins->dest;
}

static IRV gen_logical(CNode *n) {
  IRV slot = new_slot(4, 4);
  bool is_and = n->kind == ND_LOGAND;
  store(vconst(is_and ? 0 : 1, "i32"), slot, ty_int);
  const char *rhs = new_label(is_and ? "and.rhs" : "or.rhs");
  const char *end = new_label(is_and ? "and.end" : "or.end");
  IRV c = gen_expr(n->lhs);
  IRV t = to_truth(c);
  if (is_and) br(t, rhs, end);
  else br(t, end, rhs);
  start_block(rhs);
  IRV r = to_truth(gen_expr(n->rhs));
  store(r, slot, ty_int);
  jmp(end);
  start_block(end);
  return load(slot, ty_int);
}

static IRV gen_incdec(CNode *n) {
  CType *ty = n->lhs->ty;
  IRV addr = gen_addr(n->lhs);
  IRV old = load(addr, ty);
  CType *rt;
  CNodeKind k = (n->kind == ND_PREINC || n->kind == ND_POSTINC) ? ND_ADD : ND_SUB;
  IRV nv = arith(k, old, ty, vconst(1, "i32"), ty_int, &rt);
  nv = convert(nv, rt, ty);
  store(nv, addr, ty);
  return (n->kind == ND_PREINC || n->kind == ND_PREDEC) ? nv : old;
}

static IRV gen_assign(CNode *n) {
  CType *lt = n->lhs->ty;
  if (is_struct(lt)) {
    IRV src = gen_expr(n->rhs);
    IRV dst = gen_addr(n->lhs);
    memcpy_ins(dst, src, lt->size);
    return dst;
  }
  if (n->op) {
    IRV addr = gen_addr(n->lhs);
    IRV old = load(addr, lt);
    IRV r = gen_expr(n->rhs);
    CType *rt;
    IRV res = arith(n->op, old, lt, r, n->rhs->ty, &rt);
    IRV cv = convert(res, rt, lt);
    store(cv, addr, lt);
    return cv;
  }
  IRV v = convert(gen_expr(n->rhs), n->rhs->ty, lt);
  IRV addr = gen_addr(n->lhs);
  store(v, addr, lt);
  return v;
}

static IRV gen_cond_expr(CNode *n) {
  CType *T = n->ty;
  bool has_val = T->kind != TY_VOID;
  IRV slot = vnone();
  if (has_val) slot = new_slot(8, 8);
  const char *lt = new_label("cond.then"), *lf = new_label("cond.else"), *le = new_label("cond.end");
  br(to_truth(gen_expr(n->cond)), lt, lf);
  start_block(lt);
  IRV a = gen_expr(n->then);
  if (has_val) {
    if (is_struct(T)) store(a, slot, ty_pointer_to(T));
    else store(convert(a, n->then->ty, T), slot, T);
  }
  jmp(le);
  start_block(lf);
  IRV b = gen_expr(n->els);
  if (has_val) {
    if (is_struct(T)) store(b, slot, ty_pointer_to(T));
    else store(convert(b, n->els->ty, T), slot, T);
  }
  jmp(le);
  start_block(le);
  if (!has_val) return vnone();
  if (is_struct(T)) return load(slot, ty_pointer_to(T));
  return load(slot, T);
}

static IRV gen_expr(CNode *n) {
  switch (n->kind) {
  case ND_NUM:
    if (ty_is_flonum(n->ty)) return vfconst(n->ty->kind == TY_FLOAT ? (double)(float)n->fval : n->fval, ty_ir(n->ty));
    return vconst(wrap_const(n->ival, n->ty), ty_ir(n->ty));
  case ND_STR:
    return new_string(n->str, n->str_len);
  case ND_VAR:
    if (!n->var) return vconst(0, "i32");
    if (n->var->kind == OBJ_ENUMCONST) return vconst(n->var->enum_val, "i32");
    return load(var_addr(n->var), n->var->ty);
  case ND_DEREF:
  case ND_INDEX:
  case ND_MEMBER:
    return load(gen_addr(n), n->ty);
  case ND_ADDR:
    return gen_addr(n->lhs);
  case ND_ASSIGN:
    return gen_assign(n);
  case ND_PREINC:
  case ND_PREDEC:
  case ND_POSTINC:
  case ND_POSTDEC:
    return gen_incdec(n);
  case ND_CAST: {
    IRV v = gen_expr(n->lhs);
    return convert(v, n->lhs->ty, n->ty);
  }
  case ND_COMMA:
    gen_expr(n->lhs);
    return gen_expr(n->rhs);
  case ND_COND:
    return gen_cond_expr(n);
  case ND_CALL:
    return gen_call(n);
  case ND_LOGAND:
  case ND_LOGOR:
    return gen_logical(n);
  case ND_NOT: {
    IRV v = gen_expr(n->lhs);
    if (v.k == V_CONST) return vconst(v.i == 0, "i32");
    if (!strcmp(v.ty, "float") || !strcmp(v.ty, "double")) return cmp_ins("oeq", v.ty, v, zero_of(v.ty));
    return cmp_ins("eq", v.ty, v, zero_of(v.ty));
  }
  case ND_NEG: {
    CType *T = promote(n->lhs->ty);
    IRV v = convert(gen_expr(n->lhs), n->lhs->ty, T);
    if (v.k == V_CONST) return vconst(wrap_const(-v.i, T), v.ty);
    if (v.k == V_FCONST) return vfconst(-v.f, v.ty);
    if (ty_is_flonum(T)) {
      IRIns *i = emit(I_FNEG);
      i->ty = v.ty;
      i->a = v;
      i->dest = vtemp(v.ty);
      return i->dest;
    }
    return bin_ins("sub", v.ty, vconst(0, v.ty), v);
  }
  case ND_BITNOT: {
    CType *T = promote(n->lhs->ty);
    IRV v = convert(gen_expr(n->lhs), n->lhs->ty, T);
    if (v.k == V_CONST) return vconst(wrap_const(~v.i, T), v.ty);
    return bin_ins("xor", v.ty, v, vconst(-1, v.ty));
  }
  case ND_EQ:
  case ND_NE:
  case ND_LT:
  case ND_LE: {
    IRV a = gen_expr(n->lhs), b = gen_expr(n->rhs);
    return compare(n->kind, a, n->lhs->ty, b, n->rhs->ty);
  }
  case ND_ADD:
  case ND_SUB:
  case ND_MUL:
  case ND_DIV:
  case ND_MOD:
  case ND_BITAND:
  case ND_BITOR:
  case ND_BITXOR:
  case ND_SHL:
  case ND_SHR: {
    IRV a = gen_expr(n->lhs), b = gen_expr(n->rhs);
    CType *rt;
    IRV r = arith(n->kind, a, n->lhs->ty, b, n->rhs->ty, &rt);
    if (n->kind == ND_SUB && dk(n->lhs->ty)->kind == TY_PTR && dk(n->rhs->ty)->kind == TY_PTR) return r;
    return convert(r, rt, n->ty);
  }
  default:
    c17_error_tok(n->tok, DIAG_UNSUPPORTED_FEATURE, "expression form is not supported by the IR generator");
    return vconst(0, "i32");
  }
}

/* --------------------------------------------------------- initializers */

typedef struct InitSink {
  bool global;
  IRV base;        /* local: base address */
  IRGlobal *g;     /* global: data */
} InitSink;

static CMember *find_member(CType *ty, const char *name) {
  for (CMember *m = ty->members; m; m = m->next) {
    if (m->name && !strcmp(m->name->text, name)) return m;
  }
  return NULL;
}

static void put_bytes(IRGlobal *g, int off, int64_t v, int size) {
  for (int i = 0; i < size && off + i < g->size; i++) g->bytes[off + i] = (unsigned char)((uint64_t)v >> (8 * i));
}

static void add_reloc(IRGlobal *g, int off, const char *sym, int64_t addend) {
  GROW(g->relocs, g->nrelocs, g->caprelocs);
  g->relocs[g->nrelocs].offset = off;
  g->relocs[g->nrelocs].sym = sym;
  g->relocs[g->nrelocs].addend = addend;
  g->nrelocs++;
}

static bool const_addr(CNode *n, const char **sym, int64_t *add);

static bool lvalue_const_addr(CNode *n, const char **sym, int64_t *add) {
  c17_add_type(n);
  switch (n->kind) {
  case ND_VAR:
    if (!n->var || n->var->is_local) return false;
    if (n->var->kind == OBJ_FUNC && !is_defined_fn(n->var)) use_extern_fn(n->var, sig_of(n->var->ty, NULL, NULL));
    if (n->var->kind == OBJ_VAR && n->var->is_extern && !n->var->init) use_extern_var(n->var);
    *sym = n->var->ir_name;
    *add = 0;
    return true;
  case ND_STR: {
    IRV s = new_string(n->str, n->str_len);
    *sym = s.name;
    *add = 0;
    return true;
  }
  case ND_DEREF:
    return const_addr(n->lhs, sym, add);
  case ND_MEMBER:
    if (!lvalue_const_addr(n->lhs, sym, add)) return false;
    *add += n->member ? n->member->offset : 0;
    return true;
  case ND_INDEX: {
    CNode *p = n->lhs, *ix = n->rhs;
    if (dk(p->ty)->kind != TY_PTR) {
      CNode *t = p;
      p = ix;
      ix = t;
    }
    bool ok;
    int64_t i = c17_const_eval(ix, &ok);
    if (!ok || !const_addr(p, sym, add)) return false;
    *add += i * n->ty->size;
    return true;
  }
  default:
    return false;
  }
}

static bool const_addr(CNode *n, const char **sym, int64_t *add) {
  c17_add_type(n);
  switch (n->kind) {
  case ND_CAST:
    return const_addr(n->lhs, sym, add);
  case ND_ADDR:
    return lvalue_const_addr(n->lhs, sym, add);
  case ND_STR:
    return lvalue_const_addr(n, sym, add);
  case ND_VAR:
    if (n->ty->kind == TY_ARRAY || n->ty->kind == TY_FUNC) return lvalue_const_addr(n, sym, add);
    return false;
  case ND_ADD:
  case ND_SUB: {
    CNode *p = n->lhs, *ix = n->rhs;
    if (dk(p->ty)->kind != TY_PTR) {
      if (n->kind == ND_SUB) return false;
      CNode *t = p;
      p = ix;
      ix = t;
    }
    bool ok;
    int64_t i = c17_const_eval(ix, &ok);
    if (!ok || !const_addr(p, sym, add)) return false;
    int64_t sz = dk(p->ty)->base->size;
    *add += (n->kind == ND_SUB ? -i : i) * (sz > 0 ? sz : 1);
    return true;
  }
  default:
    return false;
  }
}

static bool const_double(CNode *n, double *out) {
  c17_add_type(n);
  bool ok = true;
  if (ty_is_integer(n->ty)) {
    int64_t v = c17_const_eval(n, &ok);
    *out = n->ty->is_unsigned ? (double)(uint64_t)v : (double)v;
    return ok;
  }
  double a, b;
  switch (n->kind) {
  case ND_NUM: *out = n->fval; return true;
  case ND_CAST: return const_double(n->lhs, out);
  case ND_NEG: if (!const_double(n->lhs, &a)) return false; *out = -a; return true;
  case ND_ADD: if (!const_double(n->lhs, &a) || !const_double(n->rhs, &b)) return false; *out = a + b; return true;
  case ND_SUB: if (!const_double(n->lhs, &a) || !const_double(n->rhs, &b)) return false; *out = a - b; return true;
  case ND_MUL: if (!const_double(n->lhs, &a) || !const_double(n->rhs, &b)) return false; *out = a * b; return true;
  case ND_DIV: if (!const_double(n->lhs, &a) || !const_double(n->rhs, &b)) return false; *out = a / b; return true;
  default: return false;
  }
}

static void sink_scalar(InitSink *s, int off, CType *ty, CNode *e) {
  if (!s->global) {
    IRV v = convert(gen_expr(e), e->ty, ty);
    store(v, ptradd(s->base, vconst(off, "i64")), ty);
    return;
  }
  c17_add_type(e);
  if (ty_is_flonum(ty)) {
    double d;
    if (!const_double(e, &d)) {
      c17_error_tok(e->tok, DIAG_TYPE_ERROR, "initializer element is not a compile-time constant");
      return;
    }
    if (ty->kind == TY_FLOAT) {
      float f = (float)d;
      uint32_t bits;
      memcpy(&bits, &f, 4);
      put_bytes(s->g, off, bits, 4);
    } else {
      uint64_t bits;
      memcpy(&bits, &d, 8);
      put_bytes(s->g, off, (int64_t)bits, 8);
    }
    return;
  }
  const char *sym = NULL;
  int64_t add = 0;
  if ((ty->kind == TY_PTR || dk(e->ty)->kind == TY_PTR) && const_addr(e, &sym, &add)) {
    if (ty->size != 8) {
      c17_error_tok(e->tok, DIAG_TYPE_ERROR, "initializer element is not a compile-time constant");
      return;
    }
    add_reloc(s->g, off, sym, add);
    return;
  }
  bool ok;
  int64_t v;
  if (ty_is_flonum(e->ty)) {
    double d;
    ok = const_double(e, &d);
    v = ty->kind == TY_BOOL ? d != 0 : c17_double_to_int(d, ty);
  } else {
    v = c17_const_eval(e, &ok);
  }
  if (!ok) {
    c17_error_tok(e->tok, DIAG_TYPE_ERROR, "initializer element is not a compile-time constant");
    return;
  }
  put_bytes(s->g, off, ty->kind == TY_BOOL ? v != 0 : v, ty->size);
}

static void sink_string(InitSink *s, int off, CType *arr, CNode *str) {
  int n = str->str_len;
  if (arr->array_len >= 0 && n > arr->array_len) n = arr->array_len;
  if (s->global) {
    for (int i = 0; i < n; i++) s->g->bytes[off + i] = (unsigned char)str->str[i];
    return;
  }
  memcpy_ins(ptradd(s->base, vconst(off, "i64")), new_string(str->str, str->str_len), n);
}

static void sink_struct(InitSink *s, int off, CType *ty, CNode *e) {
  if (s->global) {
    c17_error_tok(e->tok, DIAG_TYPE_ERROR, "initializer element is not a compile-time constant");
    return;
  }
  IRV src = gen_expr(e);
  memcpy_ins(ptradd(s->base, vconst(off, "i64")), src, ty->size);
}

static void walk_init(InitSink *s, int off, CType *ty, CNode *init);
static void walk_list(InitSink *s, int off, CType *ty, CNode **cur, bool braced);

static void walk_elem(InitSink *s, int off, CType *ty, CNode **cur) {
  CNode *it = *cur;
  c17_add_type(it);
  if (it->kind == ND_INIT_LIST) {
    walk_init(s, off, ty, it);
    *cur = it->next;
  } else if (ty->kind == TY_ARRAY && ty->base->kind == TY_CHAR && it->kind == ND_STR) {
    sink_string(s, off, ty, it);
    *cur = it->next;
  } else if (is_struct(ty) && it->ty && is_struct(it->ty)) {
    sink_struct(s, off, ty, it);
    *cur = it->next;
  } else if (ty->kind == TY_ARRAY || is_struct(ty)) {
    walk_list(s, off, ty, cur, false); /* brace elision */
  } else {
    sink_scalar(s, off, ty, it);
    *cur = it->next;
  }
}

static void walk_list(InitSink *s, int off, CType *ty, CNode **cur, bool braced) {
  if (ty->kind == TY_ARRAY) {
    int i = 0;
    while (*cur) {
      CNode *it = *cur;
      if (it->init_index >= 0) {
        if (!braced) return;
        /* a designator may move back to an earlier element (C17 6.7.9p17) */
        i = it->init_index;
        if (ty->array_len >= 0 && i >= ty->array_len) {
          c17_error_tok(it->tok, DIAG_TYPE_ERROR, "array designator index exceeds array bounds");
          *cur = it->next;
          continue;
        }
      } else if (ty->array_len >= 0 && i >= ty->array_len) {
        break;
      }
      if (it->label && !braced) return;
      walk_elem(s, off + i * ty->base->size, ty->base, cur);
      i++;
    }
    if (braced && *cur) c17_error_tok((*cur)->tok, DIAG_TYPE_ERROR, "excess elements in array initializer");
    return;
  }
  if (is_struct(ty)) {
    CMember *m = ty->members;
    while (*cur) {
      CNode *it = *cur;
      if (it->label) {
        if (!braced) return;
        /* a designator may name any member, also an earlier one */
        m = find_member(ty, it->label);
        if (!m) {
          *cur = it->next;
          return;
        }
      } else if (!m) {
        if (braced) c17_error_tok(it->tok, DIAG_TYPE_ERROR, "excess elements in %s initializer", ty->kind == TY_UNION ? "union" : "struct");
        break;
      }
      if (it->init_index >= 0 && !braced) return;
      walk_elem(s, off + m->offset, m->ty, cur);
      m = ty->kind == TY_UNION ? NULL : m->next;
    }
    return;
  }
  if (*cur) {
    walk_elem(s, off, ty, cur);
  }
  if (braced) *cur = NULL;
}

static void walk_init(InitSink *s, int off, CType *ty, CNode *init) {
  if (!init) return;
  c17_add_type(init);
  if (init->kind == ND_INIT_LIST) {
    CNode *cur = init->body;
    walk_list(s, off, ty, &cur, true);
    return;
  }
  if (ty->kind == TY_ARRAY && init->kind == ND_STR) {
    sink_string(s, off, ty, init);
    return;
  }
  if (is_struct(ty)) {
    sink_struct(s, off, ty, init);
    return;
  }
  sink_scalar(s, off, ty, init);
}

/* ------------------------------------------------------------ statements */

static void push_loop(const char *brk, const char *cont) {
  GROW(g_break_stack, g_break_n, g_break_cap);
  g_break_stack[g_break_n++] = brk;
  GROW(g_cont_stack, g_loop_n, g_loop_cap);
  g_cont_stack[g_loop_n++] = cont;
}

static void gen_local_decl(CNode *n) {
  CObj *v = n->var;
  if (!v || !v->is_local || !n->rhs) return;
  CType *ty = v->ty;
  IRV base = vlocal(v->ir_name);
  CNode *init = n->rhs;
  c17_add_type(init);
  if (init->kind == ND_INIT_LIST || (ty->kind == TY_ARRAY && init->kind == ND_STR)) {
    memset_ins(base, ty->size);
  }
  InitSink s = {false, base, NULL};
  walk_init(&s, 0, ty, init);
}

static void gen_switch(CNode *n) {
  CType *T = promote(n->cond->ty);
  IRV v = convert(gen_expr(n->cond), n->cond->ty, T);
  const char *end = new_label("sw.end");
  for (CNode *c = n->cases; c; c = c->case_next) c->label_id = (char *)new_label("sw.case");
  if (n->default_case) n->default_case->label_id = (char *)new_label("sw.default");
  for (CNode *c = n->cases; c; c = c->case_next) {
    const char *next = new_label("sw.test");
    IRV t = cmp_ins("eq", ty_ir(T), v, vconst(wrap_const(c->case_val, T), ty_ir(T)));
    br(t, c->label_id, next);
    start_block(next);
  }
  jmp(n->default_case ? n->default_case->label_id : end);
  GROW(g_break_stack, g_break_n, g_break_cap);
  g_break_stack[g_break_n++] = end;
  gen_stmt(n->then);
  g_break_n--;
  jmp(end);
  start_block(end);
}

static void gen_return(CNode *n) {
  CType *rt = g_fn_obj->ty->ret;
  if (g_has_sret) {
    if (n->lhs) memcpy_ins(g_sret, gen_expr(n->lhs), rt->size);
    emit(I_RET)->ty = "void";
    return;
  }
  if (!n->lhs || rt->kind == TY_VOID) {
    if (n->lhs) gen_expr(n->lhs);
    emit(I_RET)->ty = "void";
    return;
  }
  IRV v = convert(gen_expr(n->lhs), n->lhs->ty, ty_unqual(rt));
  IRIns *i = emit(I_RET);
  i->ty = v.ty;
  i->a = v;
}

static void gen_stmt(CNode *n) {
  if (!n) return;
  switch (n->kind) {
  case ND_BLOCK:
    for (CNode *s = n->body; s; s = s->next) gen_stmt(s);
    return;
  case ND_DECL:
    gen_local_decl(n);
    return;
  case ND_EXPR_STMT:
    if (n->lhs) gen_expr(n->lhs);
    return;
  case ND_NULL:
    return;
  case ND_IF: {
    const char *lt = new_label("if.then"), *le = new_label("if.else"), *lj = new_label("if.end");
    br(to_truth(gen_expr(n->cond)), lt, n->els ? le : lj);
    start_block(lt);
    gen_stmt(n->then);
    jmp(lj);
    if (n->els) {
      start_block(le);
      gen_stmt(n->els);
      jmp(lj);
    }
    start_block(lj);
    return;
  }
  case ND_WHILE: {
    const char *lc = new_label("while.cond"), *lb = new_label("while.body"), *le = new_label("while.end");
    jmp(lc);
    start_block(lc);
    br(to_truth(gen_expr(n->cond)), lb, le);
    start_block(lb);
    push_loop(le, lc);
    gen_stmt(n->then);
    g_break_n--;
    g_loop_n--;
    jmp(lc);
    start_block(le);
    return;
  }
  case ND_DO: {
    const char *lb = new_label("do.body"), *lc = new_label("do.cond"), *le = new_label("do.end");
    jmp(lb);
    start_block(lb);
    push_loop(le, lc);
    gen_stmt(n->then);
    g_break_n--;
    g_loop_n--;
    jmp(lc);
    start_block(lc);
    br(to_truth(gen_expr(n->cond)), lb, le);
    start_block(le);
    return;
  }
  case ND_FOR: {
    const char *lc = new_label("for.cond"), *lb = new_label("for.body"), *li = new_label("for.inc"),
               *le = new_label("for.end");
    if (n->init) {
      if (n->init->kind == ND_BLOCK || n->init->kind == ND_DECL || n->init->kind == ND_EXPR_STMT) gen_stmt(n->init);
      else gen_expr(n->init);
    }
    jmp(lc);
    start_block(lc);
    if (n->cond) br(to_truth(gen_expr(n->cond)), lb, le);
    else jmp(lb);
    start_block(lb);
    push_loop(le, li);
    gen_stmt(n->then);
    g_break_n--;
    g_loop_n--;
    jmp(li);
    start_block(li);
    if (n->inc) gen_expr(n->inc);
    jmp(lc);
    start_block(le);
    return;
  }
  case ND_SWITCH:
    gen_switch(n);
    return;
  case ND_CASE:
  case ND_DEFAULT:
    if (n->label_id) {
      jmp(n->label_id);
      start_block(n->label_id);
    }
    gen_stmt(n->lhs);
    return;
  case ND_BREAK:
    if (g_break_n) jmp(g_break_stack[g_break_n - 1]);
    return;
  case ND_CONTINUE:
    if (g_loop_n) jmp(g_cont_stack[g_loop_n - 1]);
    return;
  case ND_RETURN:
    gen_return(n);
    return;
  case ND_GOTO:
    jmp(c17_fmt("lbl.%s", n->label));
    return;
  case ND_LABEL: {
    const char *l = c17_fmt("lbl.%s", n->label);
    jmp(l);
    start_block(l);
    gen_stmt(n->lhs);
    return;
  }
  default:
    c17_error_tok(n->tok, DIAG_UNSUPPORTED_FEATURE, "statement form is not supported by the IR generator");
    return;
  }
}

/* ------------------------------------------------------------- functions */

static void add_local_name(const char *name) {
  GROW(F->locals, F->nlocals, F->caplocals);
  F->locals[F->nlocals++] = name;
}

static void gen_function(CObj *fn) {
  F = c17_alloc(sizeof(IRFn));
  F->name = fn->ir_name;
  F->is_static = fn->is_static;
  bool sret = false;
  F->sig = sig_of(fn->ty, NULL, &sret);
  F->has_sret = sret;
  g_fn_obj = fn;
  g_has_sret = sret;
  g_sret = varg(0, "ptr");
  g_temps = g_labels = g_slots = 0;
  g_nslots = 0;
  g_entry_slots = NULL;
  g_capslots = 0;
  g_break_n = g_loop_n = 0;
  start_block("entry");

  /* locals: parser keeps them newest-first; emit in declaration order */
  int nl = 0;
  for (CObj *l = fn->locals; l; l = l->next) nl++;
  CObj **arr = c17_alloc(sizeof(CObj *) * (size_t)(nl + 1));
  int k = nl;
  for (CObj *l = fn->locals; l; l = l->next) arr[--k] = l;
  for (int i = 0; i < nl; i++) {
    CObj *l = arr[i];
    if (!l->is_local) continue;
    IRIns *a = emit(I_ALLOCA);
    a->name = l->ir_name;
    a->size = l->ty->size < 1 ? 1 : l->ty->size;
    a->align = l->ty->align < 1 ? 1 : l->ty->align;
    add_local_name(l->ir_name);
  }
  int np = 0;
  for (CObj *p = fn->params; p; p = p->param_next) np++;
  F->pnames = c17_alloc(sizeof(char *) * (size_t)(np + 2));
  int ai = sret ? 1 : 0;
  int pi = 0;
  if (sret) F->pnames[pi++] = NULL;
  for (CObj *p = fn->params; p; p = p->param_next, ai++) {
    F->pnames[pi++] = p->ir_name;
    if (is_struct(p->ty)) {
      memcpy_ins(vlocal(p->ir_name), varg(ai, "ptr"), p->ty->size);
    } else {
      store(varg(ai, ty_ir(dk(p->ty))), vlocal(p->ir_name), dk(p->ty));
    }
  }
  for (CNode *s = fn->body; s; s = s->next) gen_stmt(s);

  /* falling off the end */
  if (!terminated()) {
    IRIns *r = emit(I_RET);
    if (!strcmp(F->sig->ret, "void")) {
      r->ty = "void";
    } else {
      r->ty = F->sig->ret;
      r->a = zero_of(F->sig->ret); /* main returns 0 (C17 5.1.2.2.3) */
    }
  }
  /* close every unterminated dead block */
  for (int b = 0; b < F->nblocks; b++) {
    IRBlk *blk = &F->blocks[b];
    if (blk->n == 0 || !is_term(blk->ins[blk->n - 1].op)) {
      g_cur = b;
      IRIns *r = emit(I_RET);
      if (!strcmp(F->sig->ret, "void")) {
        r->ty = "void";
      } else {
        r->ty = F->sig->ret;
        r->a = zero_of(F->sig->ret);
      }
    }
  }
  /* entry slots for cross-block temporaries go first in the entry block */
  if (g_nslots) {
    IRBlk *e = &F->blocks[0];
    IRIns *ni = c17_alloc(sizeof(IRIns) * (size_t)(e->n + g_nslots));
    memcpy(ni, g_entry_slots, sizeof(IRIns) * (size_t)g_nslots);
    memcpy(ni + g_nslots, e->ins, sizeof(IRIns) * (size_t)e->n);
    e->ins = ni;
    e->n += g_nslots;
    e->cap = e->n;
    for (int i = 0; i < g_nslots; i++) add_local_name(g_entry_slots[i].name);
  }
  GROW(M->fns, M->nfns, M->capfns);
  M->fns[M->nfns++] = F;
}

static void gen_global(CObj *o) {
  if (o->is_extern && !o->init) return; /* declared only; emitted on use */
  if (find_global(o->ir_name)) {
    IRGlobal *g = find_global(o->ir_name);
    if (!g->is_extern) return;
    /* upgrade an earlier extern reference to a definition */
    g->is_extern = false;
  }
  IRGlobal *g = find_global(o->ir_name);
  if (!g) {
    g = c17_alloc(sizeof(IRGlobal));
    GROW(M->globals, M->nglobals, M->capglobals);
    M->globals[M->nglobals++] = g;
  }
  g->name = o->ir_name;
  g->size = o->ty->size < 0 ? 0 : o->ty->size;
  g->align = o->ty->align;
  g->is_static = o->is_static;
  g->is_const = o->ty->is_const;
  g->ctype = ty_str(o->ty);
  g->bytes = c17_alloc((size_t)g->size + 1);
  InitSink s = {true, vnone(), g};
  walk_init(&s, 0, o->ty, o->init);
}

struct C17IRModule *c17_irgen(CProgram *prog) {
  M = c17_alloc(sizeof(C17IRModule));
  for (CObj *o = prog->globals; o; o = o->next) {
    if (o->kind == OBJ_VAR) gen_global(o);
  }
  for (CObj *o = prog->globals; o; o = o->next) {
    if (o->kind == OBJ_FUNC && o->is_definition) gen_function(o);
  }
  /* an extern declared earlier and defined later: drop the extern entry */
  return M;
}

/* ------------------------------------------------------------------ dump */

static void dump_str(FILE *out, const char *s, int len) {
  fputc('"', out);
  for (int i = 0; i < len - 1; i++) {
    unsigned char c = (unsigned char)s[i];
    if (c == '\n') fputs("\\n", out);
    else if (c == '\t') fputs("\\t", out);
    else if (c == '"') fputs("\\\"", out);
    else if (c == '\\') fputs("\\\\", out);
    else if (c < 32 || c >= 127) fprintf(out, "\\x%02x", c);
    else fputc(c, out);
  }
  fputc('"', out);
}

static void dump_sig_params(FILE *out, IRSig *s) {
  fputc('(', out);
  for (int i = 0; i < s->nparams; i++) fprintf(out, "%s%s", i ? ", " : "", s->params[i]);
  if (s->variadic) fprintf(out, "%s...", s->nparams ? ", " : "");
  fputc(')', out);
}

static const char *V(IRV v) { return c17_irv_text(v); }

static void dump_ins(FILE *out, IRIns *i) {
  fputs("  ", out);
  switch (i->op) {
  case I_ALLOCA: fprintf(out, "%%%s = alloca %lld, align %d", i->name, (long long)i->size, i->align); break;
  case I_LOAD: fprintf(out, "%s = load %s %s", V(i->dest), i->ty, V(i->a)); break;
  case I_STORE: fprintf(out, "store %s %s -> %s", i->ty, V(i->a), V(i->b)); break;
  case I_BIN: fprintf(out, "%s = %s %s %s, %s", V(i->dest), i->name, i->ty, V(i->a), V(i->b)); break;
  case I_CMP: fprintf(out, "%s = cmp %s %s %s, %s", V(i->dest), i->name, i->ty, V(i->a), V(i->b)); break;
  case I_CAST: fprintf(out, "%s = %s %s %s to %s", V(i->dest), i->name, i->ty, V(i->a), i->ty2); break;
  case I_FNEG: fprintf(out, "%s = fneg %s %s", V(i->dest), i->ty, V(i->a)); break;
  case I_PTRADD: fprintf(out, "%s = ptradd %s, %s", V(i->dest), V(i->a), V(i->b)); break;
  case I_CALL:
    if (i->dest.k != V_NONE) fprintf(out, "%s = ", V(i->dest));
    fprintf(out, "call %s %s(", i->sig->ret, V(i->callee));
    for (int a = 0; a < i->nargs; a++) fprintf(out, "%s%s %s", a ? ", " : "", i->args[a].ty, V(i->args[a]));
    fputc(')', out);
    break;
  case I_MEMCPY: fprintf(out, "memcpy %s, %s, %lld", V(i->a), V(i->b), (long long)i->size); break;
  case I_MEMSET: fprintf(out, "memset %s, 0, %lld", V(i->a), (long long)i->size); break;
  case I_JMP: fprintf(out, "jmp %s", i->l1); break;
  case I_BR: fprintf(out, "br %s, %s, %s", V(i->a), i->l1, i->l2); break;
  case I_RET:
    if (!strcmp(i->ty, "void")) fputs("ret void", out);
    else fprintf(out, "ret %s %s", i->ty, V(i->a));
    break;
  case I_UNREACHABLE: fputs("unreachable", out); break;
  }
  fputc('\n', out);
}

void c17_ir_dump(struct C17IRModule *m, FILE *out) {
  fputs("# C17 Student IR\n", out);
  for (int i = 0; i < m->nstrs; i++) {
    fprintf(out, "string @.str.%d = ", m->strs[i].id);
    dump_str(out, m->strs[i].bytes, m->strs[i].len);
    fputc('\n', out);
  }
  for (int i = 0; i < m->nglobals; i++) {
    IRGlobal *g = m->globals[i];
    if (g->is_extern) {
      fprintf(out, "extern global @%s : %s\n", g->name, g->ctype ? g->ctype : "?");
      continue;
    }
    fprintf(out, "global @%s : %s size=%d align=%d%s", g->name, g->ctype, g->size, g->align, g->is_static ? " static" : "");
    bool zero = g->nrelocs == 0;
    for (int b = 0; b < g->size && zero; b++) zero = g->bytes[b] == 0;
    if (zero) {
      fputs(" = zero\n", out);
      continue;
    }
    fputs(" = bytes[", out);
    int shown = g->size > 64 ? 64 : g->size;
    for (int b = 0; b < shown; b++) fprintf(out, "%s%02x", b ? " " : "", g->bytes[b]);
    if (shown < g->size) fputs(" ...", out);
    fputc(']', out);
    for (int r = 0; r < g->nrelocs; r++) {
      fprintf(out, " @%d->@%s%+lld", g->relocs[r].offset, g->relocs[r].sym, (long long)g->relocs[r].addend);
    }
    fputc('\n', out);
  }
  for (int i = 0; i < m->nexterns; i++) {
    fprintf(out, "extern @%s : %s ", m->externs[i].name, m->externs[i].sig->ret);
    dump_sig_params(out, m->externs[i].sig);
    fputc('\n', out);
  }
  for (int f = 0; f < m->nfns; f++) {
    IRFn *fn = m->fns[f];
    fprintf(out, "func %s @%s(", fn->sig->ret, fn->name);
    for (int p = 0; p < fn->sig->nparams; p++) {
      const char *pn = fn->pnames[p] ? fn->pnames[p] : "sret";
      fprintf(out, "%s%s %s", p ? ", " : "", fn->sig->params[p], pn);
    }
    if (fn->sig->nparams == 0) fputs("void", out);
    fputs(") {\n", out);
    fputs("  locals: ", out);
    for (int l = 0; l < fn->nlocals; l++) fprintf(out, "%s%s", l ? ", " : "", fn->locals[l]);
    fputc('\n', out);
    for (int b = 0; b < fn->nblocks; b++) {
      fprintf(out, "%s:\n", fn->blocks[b].label);
      for (int i = 0; i < fn->blocks[b].n; i++) dump_ins(out, &fn->blocks[b].ins[i]);
    }
    fputs("}\n", out);
  }
}

/* -------------------------------------------------------------- validate */

int c17_ir_validate(struct C17IRModule *m, char *err, size_t cap) {
  for (int f = 0; f < m->nfns; f++) {
    IRFn *fn = m->fns[f];
    int maxt = 0;
    for (int b = 0; b < fn->nblocks; b++) {
      for (int i = 0; i < fn->blocks[b].n; i++) {
        IRIns *in = &fn->blocks[b].ins[i];
        if (in->dest.k == V_TEMP && in->dest.id > maxt) maxt = in->dest.id;
      }
    }
    char *defined = calloc((size_t)maxt + 2, 1);
    for (int b = 0; b < fn->nblocks; b++) {
      IRBlk *blk = &fn->blocks[b];
      for (int c = 0; c < b; c++) {
        if (!strcmp(fn->blocks[c].label, blk->label)) {
          snprintf(err, cap, "%s: duplicate label %s", fn->name, blk->label);
          free(defined);
          return -1;
        }
      }
      if (blk->n == 0 || !is_term(blk->ins[blk->n - 1].op)) {
        snprintf(err, cap, "%s: block %s has no terminator", fn->name, blk->label);
        free(defined);
        return -1;
      }
      for (int i = 0; i < blk->n; i++) {
        IRIns *in = &blk->ins[i];
        if (i < blk->n - 1 && is_term(in->op)) {
          snprintf(err, cap, "%s: terminator in the middle of block %s", fn->name, blk->label);
          free(defined);
          return -1;
        }
        IRV uses[3] = {in->a, in->b, in->callee};
        for (int u = 0; u < 3; u++) {
          if (uses[u].k == V_TEMP && !defined[uses[u].id]) {
            snprintf(err, cap, "%s: t%d used before definition", fn->name, uses[u].id);
            free(defined);
            return -1;
          }
        }
        for (int a = 0; a < in->nargs; a++) {
          if (in->args[a].k == V_TEMP && !defined[in->args[a].id]) {
            snprintf(err, cap, "%s: t%d used before definition", fn->name, in->args[a].id);
            free(defined);
            return -1;
          }
        }
        if (in->dest.k == V_TEMP) {
          if (defined[in->dest.id]) {
            snprintf(err, cap, "%s: t%d defined twice", fn->name, in->dest.id);
            free(defined);
            return -1;
          }
          defined[in->dest.id] = 1;
        }
        const char *targets[2] = {in->op == I_JMP || in->op == I_BR ? in->l1 : NULL, in->op == I_BR ? in->l2 : NULL};
        for (int t = 0; t < 2; t++) {
          if (!targets[t]) continue;
          bool found = false;
          for (int c = 0; c < fn->nblocks && !found; c++) found = !strcmp(fn->blocks[c].label, targets[t]);
          if (!found) {
            snprintf(err, cap, "%s: branch to undefined label %s", fn->name, targets[t]);
            free(defined);
            return -1;
          }
        }
      }
    }
    free(defined);
  }
  return 0;
}
