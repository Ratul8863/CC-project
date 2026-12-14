/*
 * c17_sema.c — Extended C mode semantic analysis (phase 3).
 *
 * Computes the type of every expression (C17 6.3 conversions, 6.5 operators),
 * folds sizeof and integer constant expressions, resolves struct/union members
 * and checks the C17 constraints the supported subset relies on: declared
 * names, lvalues, const objects, call arity/argument types, return forms,
 * break/continue/case placement, goto labels and the signature of main.
 * Conversions themselves are materialised by the IR generator.
 */
#include "c17.h"

#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------- type helpers */

static CType *size_type(void) { return ty_long->size == 8 ? ty_ulong : ty_ullong; }
static CType *ptrdiff_type(void) { return ty_long->size == 8 ? ty_long : ty_llong; }

static int rank(const CType *t) {
  switch (t->kind) {
  case TY_BOOL: return 0;
  case TY_CHAR: return 1;
  case TY_SHORT: return 2;
  case TY_INT: case TY_ENUM: return 3;
  case TY_LONG: return 4;
  case TY_LLONG: return 5;
  default: return 3;
  }
}

static CType *promote(CType *t) {
  if (!ty_is_integer(t)) return t;
  if (t->kind == TY_ENUM) return ty_int;
  if (rank(t) < 3) return ty_int;
  return ty_unqual(t);
}

static CType *unsigned_of(CType *t) {
  switch (t->kind) {
  case TY_INT: return ty_uint;
  case TY_LONG: return ty_ulong;
  case TY_LLONG: return ty_ullong;
  default: return t;
  }
}

static CType *usual_arith(CType *a, CType *b) {
  if (a->kind == TY_DOUBLE || b->kind == TY_DOUBLE) return ty_double;
  if (a->kind == TY_FLOAT || b->kind == TY_FLOAT) return ty_float;
  a = promote(a);
  b = promote(b);
  if (a->is_unsigned == b->is_unsigned) return rank(a) >= rank(b) ? a : b;
  CType *u = a->is_unsigned ? a : b;
  CType *s = a->is_unsigned ? b : a;
  if (rank(u) >= rank(s)) return u;
  if (s->size > u->size) return s;
  return unsigned_of(s);
}

static CType *decay(CType *t) {
  if (t->kind == TY_ARRAY) return ty_pointer_to(t->base);
  if (t->kind == TY_FUNC) return ty_pointer_to(t);
  return t;
}

static bool is_null_const(CNode *n) {
  while (n->kind == ND_CAST && (ty_is_integer(n->ty) || (n->ty->kind == TY_PTR && n->ty->base->kind == TY_VOID))) {
    n = n->lhs;
  }
  return n->kind == ND_NUM && ty_is_integer(n->ty ? n->ty : ty_int) && n->ival == 0;
}

static bool is_struct(const CType *t) { return t->kind == TY_STRUCT || t->kind == TY_UNION; }

CNode *c17_new_cast(CNode *expr, CType *ty) {
  c17_add_type(expr);
  CNode *n = c17_alloc(sizeof(CNode));
  n->kind = ND_CAST;
  n->tok = expr->tok;
  n->lhs = expr;
  n->ty = ty;
  n->is_implicit = true;
  n->init_index = -1;
  return n;
}

static CMember *find_member(CType *ty, const char *name) {
  for (CMember *m = ty->members; m; m = m->next) {
    if (m->name && strcmp(m->name->text, name) == 0) return m;
  }
  return NULL;
}

static void type_error(CNode *n, DiagnosticCategory cat, const char *fmt, const char *a, const char *b) {
  c17_error_tok(n->tok, cat, fmt, a, b);
}

/* ------------------------------------------------------------- add_type */

void c17_add_type(CNode *n) {
  if (!n || n->ty) {
    if (n && n->kind == ND_CAST && n->lhs) c17_add_type(n->lhs);
    if (n && n->kind == ND_NUM && !n->ty) n->ty = ty_int;
    return;
  }
  c17_add_type(n->lhs);
  c17_add_type(n->rhs);
  c17_add_type(n->cond);
  c17_add_type(n->then);
  c17_add_type(n->els);
  for (CNode *a = n->args; a; a = a->next) c17_add_type(a);

  switch (n->kind) {
  case ND_NUM:
    n->ty = ty_int;
    return;
  case ND_STR:
    n->ty = ty_array_of(ty_char, n->str_len);
    return;
  case ND_VAR:
    if (n->var && n->var->kind == OBJ_ENUMCONST) {
      n->kind = ND_NUM;
      n->ival = n->var->enum_val;
      n->ty = ty_int;
      return;
    }
    n->ty = n->var ? n->var->ty : ty_int;
    return;
  case ND_ADD:
  case ND_SUB: {
    CType *l = decay(n->lhs->ty), *r = decay(n->rhs->ty);
    if (l->kind == TY_PTR && r->kind == TY_PTR) {
      n->ty = n->kind == ND_SUB ? ptrdiff_type() : ty_int;
    } else if (l->kind == TY_PTR) {
      n->ty = l;
    } else if (r->kind == TY_PTR) {
      n->ty = r;
    } else {
      n->ty = usual_arith(l, r);
    }
    return;
  }
  case ND_MUL:
  case ND_DIV:
  case ND_MOD:
  case ND_BITAND:
  case ND_BITOR:
  case ND_BITXOR:
    n->ty = usual_arith(n->lhs->ty, n->rhs->ty);
    return;
  case ND_SHL:
  case ND_SHR:
    n->ty = promote(n->lhs->ty);
    return;
  case ND_EQ:
  case ND_NE:
  case ND_LT:
  case ND_LE:
  case ND_LOGAND:
  case ND_LOGOR:
  case ND_NOT:
    n->ty = ty_int;
    return;
  case ND_NEG:
  case ND_BITNOT:
    n->ty = promote(n->lhs->ty);
    return;
  case ND_ADDR:
    n->ty = ty_pointer_to(n->lhs->ty);
    return;
  case ND_DEREF: {
    CType *t = decay(n->lhs->ty);
    if (t->kind == TY_PTR) {
      n->ty = t->base;
    } else {
      n->ty = ty_int; /* reported by the checker */
    }
    return;
  }
  case ND_INDEX: {
    CType *l = decay(n->lhs->ty), *r = decay(n->rhs->ty);
    if (l->kind == TY_PTR) n->ty = l->base;
    else if (r->kind == TY_PTR) n->ty = r->base;
    else n->ty = ty_int;
    return;
  }
  case ND_MEMBER: {
    CType *st = n->lhs->ty;
    if (is_struct(st) && n->name) {
      CMember *m = find_member(st, n->name);
      if (m) {
        n->member = m;
        CType *t = m->ty;
        if (st->is_const && !t->is_const) {
          t = ty_copy(t);
          t->is_const = true;
        }
        n->ty = t;
        return;
      }
    } else if (n->member) {
      n->ty = n->member->ty;
      return;
    }
    n->ty = ty_int;
    return;
  }
  case ND_ASSIGN:
  case ND_PREINC:
  case ND_PREDEC:
  case ND_POSTINC:
  case ND_POSTDEC:
    n->ty = n->lhs->ty;
    return;
  case ND_COND: {
    CType *a = n->then->ty, *b = n->els->ty;
    if (a->kind == TY_VOID || b->kind == TY_VOID) n->ty = ty_void;
    else if (ty_is_arith(a) && ty_is_arith(b)) n->ty = usual_arith(a, b);
    else if (decay(a)->kind == TY_PTR) n->ty = (decay(b)->kind == TY_PTR && decay(a)->base->kind == TY_VOID) ? decay(b) : decay(a);
    else if (decay(b)->kind == TY_PTR) n->ty = decay(b);
    else n->ty = a;
    return;
  }
  case ND_COMMA:
    n->ty = n->rhs->ty;
    return;
  case ND_CALL: {
    CType *ft = n->lhs ? n->lhs->ty : NULL;
    if (ft && ft->kind == TY_PTR && ft->base->kind == TY_FUNC) ft = ft->base;
    if (ft && ft->kind == TY_FUNC) {
      n->func_ty = ft;
      n->ty = ft->ret;
    } else {
      n->ty = ty_int;
    }
    return;
  }
  case ND_SIZEOF_EXPR: {
    CType *t = n->lhs->ty;
    n->kind = ND_NUM;
    n->ival = t->size < 0 ? 0 : t->size;
    n->ty = size_type();
    return;
  }
  case ND_SIZEOF_TYPE:
    n->kind = ND_NUM;
    n->ty = size_type();
    return;
  default:
    return;
  }
}

/* ------------------------------------------------------------ const eval */

/* Compile-time conversion of a floating value to an integer type (C17
 * 6.3.1.4): truncation toward zero. Values in [2^63, 2^64) are representable
 * only in unsigned 64-bit types and must go through uint64_t, because
 * converting them to int64_t directly is undefined in the host compiler. */
static int64_t c17_double_to_int(double d, const CType *to) {
  if (to->is_unsigned && d >= 9223372036854775808.0) return (int64_t)(uint64_t)d;
  return (int64_t)d;
}

static int64_t wrap(int64_t v, CType *t) {
  if (!ty_is_integer(t)) return v;
  if (t->kind == TY_BOOL) return v != 0;
  switch (t->size) {
  case 1: return t->is_unsigned ? (int64_t)(uint8_t)v : (int64_t)(int8_t)v;
  case 2: return t->is_unsigned ? (int64_t)(uint16_t)v : (int64_t)(int16_t)v;
  case 4: return t->is_unsigned ? (int64_t)(uint32_t)v : (int64_t)(int32_t)v;
  default: return v;
  }
}

static int64_t eval(CNode *n, bool *ok);

static double eval_double(CNode *n, bool *ok) {
  c17_add_type(n);
  if (ty_is_integer(n->ty)) {
    int64_t v = eval(n, ok);
    return n->ty->is_unsigned ? (double)(uint64_t)v : (double)v;
  }
  switch (n->kind) {
  case ND_NUM: return n->fval;
  case ND_CAST: return eval_double(n->lhs, ok);
  case ND_NEG: return -eval_double(n->lhs, ok);
  case ND_ADD: return eval_double(n->lhs, ok) + eval_double(n->rhs, ok);
  case ND_SUB: return eval_double(n->lhs, ok) - eval_double(n->rhs, ok);
  case ND_MUL: return eval_double(n->lhs, ok) * eval_double(n->rhs, ok);
  case ND_DIV: return eval_double(n->lhs, ok) / eval_double(n->rhs, ok);
  case ND_COND: return eval(n->cond, ok) ? eval_double(n->then, ok) : eval_double(n->els, ok);
  default:
    *ok = false;
    return 0;
  }
}

static int64_t eval(CNode *n, bool *ok) {
  c17_add_type(n);
  if (ty_is_flonum(n->ty) && n->kind != ND_EQ && n->kind != ND_NE && n->kind != ND_LT && n->kind != ND_LE &&
      n->kind != ND_NOT && n->kind != ND_LOGAND && n->kind != ND_LOGOR) {
    return (int64_t)eval_double(n, ok);
  }
  bool u = n->ty->is_unsigned;
  switch (n->kind) {
  case ND_NUM: return n->ival;
  case ND_ADD: return wrap(eval(n->lhs, ok) + eval(n->rhs, ok), n->ty);
  case ND_SUB: return wrap(eval(n->lhs, ok) - eval(n->rhs, ok), n->ty);
  case ND_MUL: return wrap(eval(n->lhs, ok) * eval(n->rhs, ok), n->ty);
  case ND_DIV:
  case ND_MOD: {
    int64_t a = eval(n->lhs, ok), b = eval(n->rhs, ok);
    if (b == 0) {
      *ok = false;
      return 0;
    }
    if (u) return wrap(n->kind == ND_DIV ? (int64_t)((uint64_t)a / (uint64_t)b) : (int64_t)((uint64_t)a % (uint64_t)b), n->ty);
    return wrap(n->kind == ND_DIV ? a / b : a % b, n->ty);
  }
  case ND_BITAND: return eval(n->lhs, ok) & eval(n->rhs, ok);
  case ND_BITOR: return eval(n->lhs, ok) | eval(n->rhs, ok);
  case ND_BITXOR: return eval(n->lhs, ok) ^ eval(n->rhs, ok);
  case ND_SHL: return wrap((int64_t)((uint64_t)eval(n->lhs, ok) << (eval(n->rhs, ok) & 63)), n->ty);
  case ND_SHR: {
    int64_t a = eval(n->lhs, ok), b = eval(n->rhs, ok) & 63;
    return u ? wrap((int64_t)((uint64_t)a >> b), n->ty) : a >> b;
  }
  case ND_EQ:
  case ND_NE:
  case ND_LT:
  case ND_LE: {
    CType *ct = ty_is_arith(n->lhs->ty) && ty_is_arith(n->rhs->ty) ? usual_arith(n->lhs->ty, n->rhs->ty) : ty_long;
    if (ty_is_flonum(ct)) {
      double a = eval_double(n->lhs, ok), b = eval_double(n->rhs, ok);
      return n->kind == ND_EQ ? a == b : n->kind == ND_NE ? a != b : n->kind == ND_LT ? a < b : a <= b;
    }
    int64_t a = wrap(eval(n->lhs, ok), ct), b = wrap(eval(n->rhs, ok), ct);
    if (n->kind == ND_EQ) return a == b;
    if (n->kind == ND_NE) return a != b;
    if (ct->is_unsigned) return n->kind == ND_LT ? (uint64_t)a < (uint64_t)b : (uint64_t)a <= (uint64_t)b;
    return n->kind == ND_LT ? a < b : a <= b;
  }
  case ND_LOGAND: return eval(n->lhs, ok) && eval(n->rhs, ok);
  case ND_LOGOR: return eval(n->lhs, ok) || eval(n->rhs, ok);
  case ND_NOT: return !eval(n->lhs, ok);
  case ND_NEG: return wrap(-eval(n->lhs, ok), n->ty);
  case ND_BITNOT: return wrap(~eval(n->lhs, ok), n->ty);
  case ND_COND: return eval(n->cond, ok) ? eval(n->then, ok) : eval(n->els, ok);
  case ND_COMMA: eval(n->lhs, ok); return eval(n->rhs, ok);
  case ND_CAST:
    if (ty_is_integer(n->ty)) {
      if (ty_is_flonum(n->lhs->ty)) {
        double d = eval_double(n->lhs, ok);
        return n->ty->kind == TY_BOOL ? d != 0 : wrap(c17_double_to_int(d, n->ty), n->ty);
      }
      if (n->ty->kind == TY_BOOL) return eval(n->lhs, ok) != 0;
      return wrap(eval(n->lhs, ok), n->ty);
    }
    if (n->ty->kind == TY_PTR) return eval(n->lhs, ok);
    *ok = false;
    return 0;
  default:
    *ok = false;
    return 0;
  }
}

int64_t c17_const_eval(CNode *node, bool *ok) {
  *ok = true;
  return eval(node, ok);
}

/* --------------------------------------------------------------- checks */

typedef struct Sema {
  CObj *fn;
  int loop_depth;
  int switch_depth;
  CNode *cur_switch;
  CNode *labels[512];
  int nlabels;
  CNode *gotos[512];
  int ngotos;
} Sema;

static Sema S;

static void check_expr(CNode *n);

static bool is_lvalue(CNode *n) {
  switch (n->kind) {
  case ND_VAR: return n->var && n->var->kind == OBJ_VAR;
  case ND_DEREF: return true;
  case ND_INDEX: return true;
  case ND_MEMBER: return n->lhs->kind == ND_CALL ? false : is_lvalue(n->lhs) || n->lhs->kind == ND_DEREF || true;
  default: return false;
  }
}

static bool modifiable(CNode *n, const char *what) {
  if (!is_lvalue(n)) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "expression is not assignable (%s requires a modifiable lvalue)", what);
    return false;
  }
  if (n->ty->kind == TY_ARRAY) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "array type '%s' is not assignable", ty_str(n->ty));
    return false;
  }
  if (n->ty->kind == TY_FUNC) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "function is not assignable");
    return false;
  }
  if (n->ty->is_const) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "cannot assign to a const-qualified object (type '%s')", ty_str(n->ty));
    return false;
  }
  if (is_struct(n->ty)) {
    for (CMember *m = n->ty->members; m; m = m->next) {
      if (m->ty->is_const) {
        c17_error_tok(n->tok, DIAG_TYPE_ERROR, "cannot assign to a struct with a const member");
        return false;
      }
    }
  }
  return true;
}

static void require_scalar(CNode *n, const char *ctx) {
  if (!n) return;
  if (!ty_is_scalar(decay(n->ty))) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "%s requires a scalar value, but the expression has type '%s'", ctx, ty_str(n->ty));
  }
}

static void no_void(CNode *n) {
  if (n && n->ty && n->ty->kind == TY_VOID) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "void value not ignored as it ought to be");
  }
}

/* Lenient pointee compatibility used for pointer assignment. */
static bool ptr_pointees_convertible(CType *a, CType *b) {
  a = ty_unqual(a);
  b = ty_unqual(b);
  if (a->kind == TY_VOID || b->kind == TY_VOID) return true;
  if (ty_is_integer(a) && ty_is_integer(b) && a->size == b->size) return true;
  if (a->kind == TY_PTR && b->kind == TY_PTR) return ptr_pointees_convertible(a->base, b->base);
  return ty_compatible(a, b);
}

/* Constraint check for "simple assignment" (C17 6.5.16.1). */
static void check_assignable(CNode *at, CType *to, CNode *from, const char *ctx) {
  CType *f = decay(from->ty);
  if (to->kind == TY_VOID) return;
  if (f->kind == TY_VOID) {
    c17_error_tok(from->tok, DIAG_TYPE_ERROR, "%s: void value cannot be used", ctx);
    return;
  }
  if (ty_is_arith(to) && ty_is_arith(f)) return;
  if (is_struct(to) || is_struct(f)) {
    if (!ty_compatible(ty_unqual(to), ty_unqual(f))) {
      c17_error_tok(at->tok, DIAG_TYPE_ERROR, "%s: incompatible types ('%s' from '%s')", ctx, ty_str(to), ty_str(from->ty));
    }
    return;
  }
  if (to->kind == TY_PTR) {
    if (f->kind == TY_PTR) {
      /* C17 6.5.16.1p1: the pointees must be compatible (qualifiers aside) or
         one side must be void *. Signedness-only and qualifier differences are
         accepted, as common compilers only warn about them. */
      if (!ptr_pointees_convertible(to->base, f->base)) {
        c17_error_tok(at->tok, DIAG_TYPE_ERROR, "%s: incompatible pointer types ('%s' from '%s')", ctx, ty_str(to), ty_str(f));
      }
      return;
    }
    if (is_null_const(from)) return;
    if (ty_is_integer(f)) {
      c17_error_tok(at->tok, DIAG_TYPE_ERROR, "%s: cannot convert integer to pointer type '%s' without a cast", ctx, ty_str(to));
      return;
    }
    c17_error_tok(at->tok, DIAG_TYPE_ERROR, "%s: incompatible types ('%s' from '%s')", ctx, ty_str(to), ty_str(from->ty));
    return;
  }
  if (ty_is_integer(to) && f->kind == TY_PTR) {
    if (to->kind == TY_BOOL) return;
    c17_error_tok(at->tok, DIAG_TYPE_ERROR, "%s: cannot convert pointer to integer type '%s' without a cast", ctx, ty_str(to));
    return;
  }
  if (ty_is_flonum(to) && f->kind == TY_PTR) {
    c17_error_tok(at->tok, DIAG_TYPE_ERROR, "%s: incompatible types ('%s' from '%s')", ctx, ty_str(to), ty_str(from->ty));
  }
}

static void check_call(CNode *n) {
  if (!n->lhs || (n->lhs->kind == ND_VAR && !n->lhs->var)) {
    const char *name = n->func_name ? n->func_name : (n->lhs && n->lhs->name ? n->lhs->name : "?");
    c17_error_tok(n->tok, DIAG_NAME_ERROR,
                  "implicit declaration of function '%s' is invalid in C17 (missing #include?)", name);
    for (CNode *a = n->args; a; a = a->next) check_expr(a);
    return;
  }
  check_expr(n->lhs);
  for (CNode *a = n->args; a; a = a->next) check_expr(a);
  CType *ft = n->func_ty;
  if (!ft) {
    c17_error_tok(n->tok, DIAG_CALL_ERROR, "called object of type '%s' is not a function or function pointer", ty_str(n->lhs->ty));
    return;
  }
  if (n->lhs->kind == ND_VAR && n->lhs->var) n->lhs->var->is_used = true;
  int nargs = 0;
  for (CNode *a = n->args; a; a = a->next) nargs++;
  if (ft->has_proto) {
    int np = 0;
    for (CType *p = ft->params; p; p = p->next) np++;
    if (nargs < np || (!ft->is_variadic && nargs > np)) {
      c17_error_tok(n->tok, DIAG_CALL_ERROR, "too %s arguments to function call, expected %s%d, have %d",
                    nargs < np ? "few" : "many", ft->is_variadic ? "at least " : "", np, nargs);
      return;
    }
    CType *p = ft->params;
    for (CNode *a = n->args; a; a = a->next) {
      if (p) {
        check_assignable(a, ty_unqual(p), a, "passing argument");
        p = p->next;
      } else {
        no_void(a);
      }
    }
  } else {
    for (CNode *a = n->args; a; a = a->next) no_void(a);
  }
  if (is_struct(ft->ret) && ft->ret->size < 0) {
    c17_error_tok(n->tok, DIAG_TYPE_ERROR, "calling a function with an incomplete return type");
  }
}

static void check_expr_impl(CNode *n) {
  if (!n) return;
  c17_add_type(n);
  switch (n->kind) {
  case ND_NUM:
  case ND_STR:
    return;
  case ND_VAR:
    if (!n->var) {
      c17_error_tok(n->tok, DIAG_NAME_ERROR, "use of undeclared identifier '%s'", n->name ? n->name : n->tok->text);
    } else if (n->var->kind == OBJ_TYPEDEF) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "unexpected type name '%s' in expression", n->var->name);
    } else {
      n->var->is_used = true;
    }
    return;
  case ND_CALL:
    check_call(n);
    return;
  case ND_ASSIGN:
    check_expr(n->lhs);
    check_expr(n->rhs);
    if (!modifiable(n->lhs, "assignment")) return;
    if (n->op) {
      CType *l = decay(n->lhs->ty), *r = decay(n->rhs->ty);
      if ((n->op == ND_ADD || n->op == ND_SUB) && l->kind == TY_PTR) {
        if (!ty_is_integer(r)) c17_error_tok(n->tok, DIAG_TYPE_ERROR, "invalid operands to compound assignment ('%s' and '%s')", ty_str(n->lhs->ty), ty_str(n->rhs->ty));
      } else if (!ty_is_arith(l) || !ty_is_arith(r)) {
        c17_error_tok(n->tok, DIAG_TYPE_ERROR, "invalid operands to compound assignment ('%s' and '%s')", ty_str(n->lhs->ty), ty_str(n->rhs->ty));
      } else if ((n->op == ND_MOD || n->op == ND_SHL || n->op == ND_SHR || n->op == ND_BITAND || n->op == ND_BITOR ||
                  n->op == ND_BITXOR) && (!ty_is_integer(l) || !ty_is_integer(r))) {
        c17_error_tok(n->tok, DIAG_TYPE_ERROR, "invalid operands to compound assignment ('%s' and '%s')", ty_str(n->lhs->ty), ty_str(n->rhs->ty));
      }
      return;
    }
    check_assignable(n, n->lhs->ty, n->rhs, "assignment");
    return;
  case ND_PREINC:
  case ND_PREDEC:
  case ND_POSTINC:
  case ND_POSTDEC:
    check_expr(n->lhs);
    if (modifiable(n->lhs, "increment/decrement") && !ty_is_scalar(n->lhs->ty)) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "cannot increment value of type '%s'", ty_str(n->lhs->ty));
    }
    return;
  case ND_ADDR:
    check_expr(n->lhs);
    if (!is_lvalue(n->lhs) && n->lhs->ty->kind != TY_FUNC && !(n->lhs->kind == ND_VAR && n->lhs->var && n->lhs->var->kind == OBJ_FUNC)) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "cannot take the address of an rvalue");
    }
    return;
  case ND_DEREF: {
    check_expr(n->lhs);
    CType *t = decay(n->lhs->ty);
    if (t->kind != TY_PTR) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "indirection requires a pointer operand ('%s' invalid)", ty_str(n->lhs->ty));
    } else if (t->base->kind == TY_VOID) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "dereferencing a 'void *' pointer");
    }
    return;
  }
  case ND_INDEX: {
    check_expr(n->lhs);
    check_expr(n->rhs);
    CType *l = decay(n->lhs->ty), *r = decay(n->rhs->ty);
    if (!((l->kind == TY_PTR && ty_is_integer(r)) || (r->kind == TY_PTR && ty_is_integer(l)))) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "subscripted value is not an array or pointer, or the index is not an integer");
    } else if ((l->kind == TY_PTR ? l : r)->base->kind == TY_VOID) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "subscript of a 'void *' pointer");
    }
    return;
  }
  case ND_MEMBER:
    check_expr(n->lhs);
    if (!is_struct(n->lhs->ty)) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "member reference base type '%s' is not a structure or union", ty_str(n->lhs->ty));
    } else if (!n->lhs->ty->is_complete) {
      c17_error_tok(n->tok, DIAG_TYPE_ERROR, "member access into incomplete type '%s'", ty_str(n->lhs->ty));
    } else if (!n->member) {
      c17_error_tok(n->tok, DIAG_NAME_ERROR, "no member named '%s' in '%s'", n->name ? n->name : "?", ty_str(n->lhs->ty));
    }
    return;
  case ND_CAST:
    check_expr(n->lhs);
    if (n->ty->kind != TY_VOID) {
      CType *f = decay(n->lhs->ty);
      if (!ty_is_scalar(n->ty) || !ty_is_scalar(f)) {
        c17_error_tok(n->tok, DIAG_TYPE_ERROR, "invalid cast from '%s' to '%s'", ty_str(n->lhs->ty), ty_str(n->ty));
      } else if ((n->ty->kind == TY_PTR && ty_is_flonum(f)) || (ty_is_flonum(n->ty) && f->kind == TY_PTR)) {
        c17_error_tok(n->tok, DIAG_TYPE_ERROR, "invalid cast between pointer and floating type");
      }
    }
    return;
  case ND_COND:
    check_expr(n->cond);
    check_expr(n->then);
    check_expr(n->els);
    require_scalar(n->cond, "conditional operator");
    return;
  case ND_COMMA:
    check_expr(n->lhs);
    check_expr(n->rhs);
    return;
  case ND_NOT:
    check_expr(n->lhs);
    require_scalar(n->lhs, "logical '!'");
    return;
  case ND_LOGAND:
  case ND_LOGOR:
    check_expr(n->lhs);
    check_expr(n->rhs);
    require_scalar(n->lhs, "logical operator");
    require_scalar(n->rhs, "logical operator");
    return;
  case ND_NEG:
    check_expr(n->lhs);
    if (!ty_is_arith(n->lhs->ty)) type_error(n, DIAG_TYPE_ERROR, "invalid argument type '%s' to unary minus%s", ty_str(n->lhs->ty), "");
    return;
  case ND_BITNOT:
    check_expr(n->lhs);
    if (!ty_is_integer(n->lhs->ty)) type_error(n, DIAG_TYPE_ERROR, "invalid argument type '%s' to '~'%s", ty_str(n->lhs->ty), "");
    return;
  default:
    break;
  }
  if (n->lhs && n->rhs) {
    check_expr(n->lhs);
    check_expr(n->rhs);
    no_void(n->lhs);
    no_void(n->rhs);
    CType *l = decay(n->lhs->ty), *r = decay(n->rhs->ty);
    const char *ls = ty_str(n->lhs->ty), *rs = ty_str(n->rhs->ty);
    switch (n->kind) {
    case ND_ADD:
      if ((l->kind == TY_PTR && r->kind == TY_PTR) || (l->kind == TY_PTR && !ty_is_integer(r)) ||
          (r->kind == TY_PTR && !ty_is_integer(l)) || (l->kind != TY_PTR && r->kind != TY_PTR && (!ty_is_arith(l) || !ty_is_arith(r)))) {
        type_error(n, DIAG_TYPE_ERROR, "invalid operands to binary + ('%s' and '%s')", ls, rs);
      }
      break;
    case ND_SUB:
      if (l->kind == TY_PTR && r->kind == TY_PTR) {
        if (!ty_compatible(ty_unqual(l->base), ty_unqual(r->base))) type_error(n, DIAG_TYPE_ERROR, "subtracting pointers to incompatible types ('%s' and '%s')", ls, rs);
      } else if ((l->kind == TY_PTR && !ty_is_integer(r)) || r->kind == TY_PTR || (l->kind != TY_PTR && (!ty_is_arith(l) || !ty_is_arith(r)))) {
        type_error(n, DIAG_TYPE_ERROR, "invalid operands to binary - ('%s' and '%s')", ls, rs);
      }
      break;
    case ND_MUL:
    case ND_DIV:
      if (!ty_is_arith(l) || !ty_is_arith(r)) type_error(n, DIAG_TYPE_ERROR, "invalid operands to binary arithmetic operator ('%s' and '%s')", ls, rs);
      break;
    case ND_MOD:
    case ND_BITAND:
    case ND_BITOR:
    case ND_BITXOR:
    case ND_SHL:
    case ND_SHR:
      if (!ty_is_integer(l) || !ty_is_integer(r)) type_error(n, DIAG_TYPE_ERROR, "invalid operands to an integer-only operator ('%s' and '%s')", ls, rs);
      break;
    case ND_EQ:
    case ND_NE:
    case ND_LT:
    case ND_LE:
      if (ty_is_arith(l) && ty_is_arith(r)) break;
      if (l->kind == TY_PTR && r->kind == TY_PTR) break;
      if ((l->kind == TY_PTR && is_null_const(n->rhs)) || (r->kind == TY_PTR && is_null_const(n->lhs))) break;
      type_error(n, DIAG_TYPE_ERROR, "invalid operands to comparison ('%s' and '%s')", ls, rs);
      break;
    default:
      break;
    }
  }
}

/* Later phases (IR building, LLVM lowering) walk expression trees
 * recursively. A chain such as "x + x + ... + x" with thousands of operands
 * builds a tree thousands of levels deep and would exhaust the native stack
 * there, so such trees are rejected here with a LIMIT_ERROR. */
#define C17_MAX_EXPR_DEPTH 1000
static int g_expr_depth;
static bool g_expr_depth_reported;

static void check_expr(CNode *n) {
  if (!n) return;
  if (g_expr_depth >= C17_MAX_EXPR_DEPTH) {
    if (!g_expr_depth_reported) {
      c17_error_tok(n->tok, DIAG_LIMIT_ERROR, "expression is nested too deeply (more than %d levels)", C17_MAX_EXPR_DEPTH);
      g_expr_depth_reported = true;
    }
    return;
  }
  g_expr_depth++;
  check_expr_impl(n);
  g_expr_depth--;
}

/* ----------------------------------------------------------- statements */

static void check_stmt(CNode *n);

static void check_init(CType *ty, CNode *init, CNode *at) {
  if (!init) return;
  if (init->kind == ND_INIT_LIST) {
    if (ty->kind == TY_ARRAY) {
      for (CNode *e = init->body; e; e = e->next) {
        if (e->kind == ND_INIT_LIST || ty_is_scalar(ty->base) || e->kind == ND_STR) {
          check_init(ty->base, e, at);
        } else {
          check_init(ty->base->kind == TY_ARRAY ? ty->base->base : ty->base, e, at);
        }
      }
      return;
    }
    if (is_struct(ty)) {
      CMember *m = ty->members;
      for (CNode *e = init->body; e; e = e->next) {
        if (e->label) {
          m = find_member(ty, e->label);
          if (!m) {
            c17_error_tok(e->tok, DIAG_NAME_ERROR, "no member named '%s' in '%s'", e->label, ty_str(ty));
            return;
          }
        }
        if (!m) {
          if (e == init->body || ty->kind == TY_UNION) break;
          c17_error_tok(e->tok, DIAG_TYPE_ERROR, "excess elements in struct initializer");
          return;
        }
        if (e->kind == ND_INIT_LIST || ty_is_scalar(m->ty) || e->kind == ND_STR || !is_struct(m->ty)) {
          check_init(m->ty, e, at);
        } else {
          check_expr(e);
        }
        m = m->next;
        if (ty->kind == TY_UNION) break;
      }
      return;
    }
    if (init->body) check_init(ty, init->body, at);
    return;
  }
  if (ty->kind == TY_ARRAY && init->kind == ND_STR && ty->base->kind == TY_CHAR) {
    if (ty->array_len >= 0 && init->str_len - 1 > ty->array_len) {
      c17_error_tok(init->tok, DIAG_TYPE_ERROR, "initializer-string for char array is too long");
    }
    return;
  }
  check_expr(init);
  if (ty->kind == TY_ARRAY) {
    c17_error_tok(init->tok, DIAG_TYPE_ERROR, "array initializer must be an initializer list or string literal");
    return;
  }
  check_assignable(init, ty, init, "initialization");
}

static void check_case_labels(CNode *sw) {
  for (CNode *a = sw->cases; a; a = a->case_next) {
    for (CNode *b = a->case_next; b; b = b->case_next) {
      if (a->case_val == b->case_val) {
        c17_error_tok(b->tok, DIAG_CONTROL_FLOW_ERROR, "duplicate case value '%lld'", (long long)b->case_val);
      }
    }
  }
}

static void check_stmt(CNode *n) {
  if (!n) return;
  switch (n->kind) {
  case ND_BLOCK:
    for (CNode *s = n->body; s; s = s->next) check_stmt(s);
    return;
  case ND_DECL:
    if (n->var && n->var->is_local) {
      if (n->var->ty->size < 0 || (is_struct(n->var->ty) && !n->var->ty->is_complete)) {
        c17_error_tok(n->var->tok ? n->var->tok : n->tok, DIAG_TYPE_ERROR, "variable '%s' has incomplete type '%s'", n->var->name, ty_str(n->var->ty));
      } else if (n->var->ty->kind == TY_VOID) {
        c17_error_tok(n->var->tok ? n->var->tok : n->tok, DIAG_TYPE_ERROR, "variable '%s' has type void", n->var->name);
      }
      check_init(n->var->ty, n->rhs, n);
    } else if (n->var) {
      check_init(n->var->ty, n->var->init, n);
    }
    return;
  case ND_EXPR_STMT:
    check_expr(n->lhs);
    return;
  case ND_IF:
    check_expr(n->cond);
    require_scalar(n->cond, "if condition");
    check_stmt(n->then);
    check_stmt(n->els);
    return;
  case ND_WHILE:
  case ND_DO:
  case ND_FOR:
    if (n->kind == ND_FOR && n->init) {
      if (n->init->kind == ND_BLOCK || n->init->kind == ND_DECL || n->init->kind == ND_EXPR_STMT) check_stmt(n->init);
      else check_expr(n->init);
    }
    check_expr(n->cond);
    if (n->cond) require_scalar(n->cond, "loop condition");
    check_expr(n->inc);
    S.loop_depth++;
    check_stmt(n->then);
    S.loop_depth--;
    return;
  case ND_SWITCH: {
    check_expr(n->cond);
    if (!ty_is_integer(n->cond->ty)) {
      c17_error_tok(n->cond->tok, DIAG_TYPE_ERROR, "statement requires expression of integer type ('%s' invalid)", ty_str(n->cond->ty));
    }
    CNode *saved = S.cur_switch;
    S.cur_switch = n;
    S.switch_depth++;
    check_stmt(n->then);
    S.switch_depth--;
    S.cur_switch = saved;
    check_case_labels(n);
    return;
  }
  case ND_CASE:
  case ND_DEFAULT:
    if (!S.switch_depth) {
      c17_error_tok(n->tok, DIAG_CONTROL_FLOW_ERROR, "'%s' statement not in switch statement", n->kind == ND_CASE ? "case" : "default");
    }
    check_stmt(n->lhs);
    return;
  case ND_BREAK:
    if (!S.loop_depth && !S.switch_depth) {
      c17_error_tok(n->tok, DIAG_CONTROL_FLOW_ERROR, "'break' statement not in loop or switch statement");
    }
    return;
  case ND_CONTINUE:
    if (!S.loop_depth) c17_error_tok(n->tok, DIAG_CONTROL_FLOW_ERROR, "'continue' statement not in loop statement");
    return;
  case ND_RETURN: {
    CType *rt = S.fn->ty->ret;
    if (n->lhs) {
      check_expr(n->lhs);
      if (rt->kind == TY_VOID) {
        if (n->lhs->ty->kind != TY_VOID) {
          c17_error_tok(n->tok, DIAG_RETURN_ERROR, "void function '%s' should not return a value", S.fn->name);
        }
      } else {
        check_assignable(n->lhs, ty_unqual(rt), n->lhs, "returning");
      }
    } else if (rt->kind != TY_VOID) {
      c17_error_tok(n->tok, DIAG_RETURN_ERROR, "non-void function '%s' should return a value", S.fn->name);
    }
    return;
  }
  case ND_GOTO:
    if (S.ngotos < 512) S.gotos[S.ngotos++] = n;
    return;
  case ND_LABEL:
    for (int i = 0; i < S.nlabels; i++) {
      if (strcmp(S.labels[i]->label, n->label) == 0) {
        c17_error_tok(n->tok, DIAG_NAME_ERROR, "redefinition of label '%s'", n->label);
      }
    }
    if (S.nlabels < 512) S.labels[S.nlabels++] = n;
    check_stmt(n->lhs);
    return;
  default:
    return;
  }
}

static void check_function(CObj *fn) {
  memset(&S, 0, sizeof(S));
  S.fn = fn;
  CType *rt = fn->ty->ret;
  if (rt->kind == TY_ARRAY || rt->kind == TY_FUNC) {
    c17_error_tok(fn->tok, DIAG_TYPE_ERROR, "function cannot return an array or function type");
  }
  if (strcmp(fn->name, "main") == 0) {
    int np = 0;
    for (CType *p = fn->ty->params; p; p = p->next) np++;
    bool ok = rt->kind == TY_INT && !rt->is_unsigned;
    if (np == 2) {
      CType *a = fn->ty->params, *b = a->next;
      ok = ok && a->kind == TY_INT && b->kind == TY_PTR && b->base->kind == TY_PTR && b->base->base->kind == TY_CHAR;
    } else if (np != 0) {
      ok = false;
    }
    if (!ok) {
      c17_error_tok(fn->tok, DIAG_TYPE_ERROR, "'main' must be declared as 'int main(void)' or 'int main(int argc, char *argv[])'");
    }
  }
  for (CType *p = fn->ty->params; p; p = p->next) {
    if (p->kind == TY_VOID) {
      c17_error_tok(p->name ? p->name : fn->tok, DIAG_TYPE_ERROR, "parameter has void type");
    }
  }
  for (CNode *s = fn->body; s; s = s->next) check_stmt(s);
  for (int i = 0; i < S.ngotos; i++) {
    bool found = false;
    for (int j = 0; j < S.nlabels; j++) {
      if (strcmp(S.gotos[i]->label, S.labels[j]->label) == 0) found = true;
    }
    if (!found) c17_error_tok(S.gotos[i]->tok, DIAG_NAME_ERROR, "use of undeclared label '%s'", S.gotos[i]->label);
  }
}

bool c17_sema(CProgram *prog) {
  int before = c17_ctx->error_count;
  g_expr_depth = 0;
  g_expr_depth_reported = false;
  c17_flush_deferred();
  bool have_main = false;
  for (CObj *o = prog->globals; o; o = o->next) {
    if (o->kind == OBJ_FUNC) {
      if (o->is_definition) {
        check_function(o);
        if (strcmp(o->name, "main") == 0) have_main = true;
      }
    } else if (o->kind == OBJ_VAR && o->init) {
      check_init(o->ty, o->init, o->init);
    } else if (o->kind == OBJ_VAR && !o->is_extern && o->ty->kind != TY_FUNC &&
               (o->ty->size < 0 || (is_struct(o->ty) && !o->ty->is_complete))) {
      c17_error_tok(o->tok, DIAG_TYPE_ERROR, "variable '%s' has incomplete type '%s'", o->name, ty_str(o->ty));
    }
  }
  if (!have_main) {
    c17_error_tok(NULL, DIAG_NAME_ERROR, "program has no definition of 'main'");
  }
  return c17_ctx->error_count == before;
}
