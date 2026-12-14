/*
 * c17_type.c — Extended C mode type system (x86-64 data layout: LP64 on Linux,
 * LLP64 on Windows).
 */
#include "c17.h"

#include <stdlib.h>
#include <string.h>

CType *ty_void, *ty_bool, *ty_char, *ty_schar, *ty_uchar, *ty_short, *ty_ushort, *ty_int, *ty_uint,
    *ty_long, *ty_ulong, *ty_llong, *ty_ullong, *ty_float, *ty_double;

static CType *new_type(CTypeKind kind, int size, int align, bool is_unsigned) {
  CType *t = c17_alloc(sizeof(CType));
  t->kind = kind;
  t->size = size;
  t->align = align;
  t->is_unsigned = is_unsigned;
  return t;
}

void c17_types_init(void) {
  ty_void = new_type(TY_VOID, 1, 1, false);
  ty_bool = new_type(TY_BOOL, 1, 1, true);
  ty_char = new_type(TY_CHAR, 1, 1, false);
  ty_schar = new_type(TY_CHAR, 1, 1, false);
  ty_uchar = new_type(TY_CHAR, 1, 1, true);
  ty_short = new_type(TY_SHORT, 2, 2, false);
  ty_ushort = new_type(TY_SHORT, 2, 2, true);
  ty_int = new_type(TY_INT, 4, 4, false);
  ty_uint = new_type(TY_INT, 4, 4, true);
#ifdef _WIN32
  ty_long = new_type(TY_LONG, 4, 4, false);
  ty_ulong = new_type(TY_LONG, 4, 4, true);
#else
  ty_long = new_type(TY_LONG, 8, 8, false);
  ty_ulong = new_type(TY_LONG, 8, 8, true);
#endif
  ty_llong = new_type(TY_LLONG, 8, 8, false);
  ty_ullong = new_type(TY_LLONG, 8, 8, true);
  ty_float = new_type(TY_FLOAT, 4, 4, false);
  ty_double = new_type(TY_DOUBLE, 8, 8, false);
}

bool ty_is_integer(const CType *t) {
  CTypeKind k = t->kind;
  return k == TY_BOOL || k == TY_CHAR || k == TY_SHORT || k == TY_INT || k == TY_LONG || k == TY_LLONG ||
         k == TY_ENUM;
}

bool ty_is_flonum(const CType *t) { return t->kind == TY_FLOAT || t->kind == TY_DOUBLE; }
bool ty_is_arith(const CType *t) { return ty_is_integer(t) || ty_is_flonum(t); }
bool ty_is_scalar(const CType *t) { return ty_is_arith(t) || t->kind == TY_PTR; }
bool ty_is_ptrlike(const CType *t) { return t->kind == TY_PTR || t->kind == TY_ARRAY; }

CType *ty_copy(const CType *t) {
  CType *c = c17_alloc(sizeof(CType));
  *c = *t;
  c->origin = (CType *)t;
  return c;
}

CType *ty_unqual(CType *t) {
  if (!t->is_const) {
    return t;
  }
  CType *c = ty_copy(t);
  c->is_const = false;
  return c;
}

CType *ty_pointer_to(CType *base) {
  CType *t = new_type(TY_PTR, 8, 8, true);
  t->base = base;
  return t;
}

CType *ty_array_of(CType *base, int len) {
  CType *t = new_type(TY_ARRAY, base->size * (len < 0 ? 0 : len), base->align, false);
  t->base = base;
  t->array_len = len;
  return t;
}

CType *ty_func(CType *ret) {
  CType *t = new_type(TY_FUNC, 1, 1, false);
  t->ret = ret;
  return t;
}

CType *ty_enum(void) { return new_type(TY_ENUM, 4, 4, false); }

CType *ty_struct(void) { return new_type(TY_STRUCT, 0, 1, false); }

static const CType *orig(const CType *t) {
  while (t->origin) {
    t = t->origin;
  }
  return t;
}

bool ty_compatible(const CType *a, const CType *b) {
  if (a == b) return true;
  if (a->origin) return ty_compatible(a->origin, b);
  if (b->origin) return ty_compatible(a, b->origin);
  if (a->kind != b->kind) return false;
  switch (a->kind) {
  case TY_CHAR:
  case TY_SHORT:
  case TY_INT:
  case TY_LONG:
  case TY_LLONG:
    return a->is_unsigned == b->is_unsigned;
  case TY_VOID:
  case TY_BOOL:
  case TY_FLOAT:
  case TY_DOUBLE:
    return true;
  case TY_PTR:
    return ty_compatible(a->base, b->base);
  case TY_ARRAY:
    if (!ty_compatible(a->base, b->base)) return false;
    return a->array_len < 0 || b->array_len < 0 || a->array_len == b->array_len;
  case TY_FUNC: {
    if (!ty_compatible(a->ret, b->ret)) return false;
    if (!a->has_proto || !b->has_proto) return true;
    if (a->is_variadic != b->is_variadic) return false;
    const CType *p = a->params, *q = b->params;
    for (; p && q; p = p->next, q = q->next) {
      if (!ty_compatible(ty_unqual((CType *)p), ty_unqual((CType *)q))) return false;
    }
    return p == NULL && q == NULL;
  }
  default:
    return orig(a) == orig(b);
  }
}

static void base_name(C17Buf *b, const CType *t) {
  if (t->is_const) c17_buf_puts(b, "const ");
  switch (t->kind) {
  case TY_VOID: c17_buf_puts(b, "void"); break;
  case TY_BOOL: c17_buf_puts(b, "_Bool"); break;
  case TY_CHAR: c17_buf_puts(b, t == ty_schar ? "signed char" : t->is_unsigned ? "unsigned char" : "char"); break;
  case TY_SHORT: c17_buf_puts(b, t->is_unsigned ? "unsigned short" : "short"); break;
  case TY_INT: c17_buf_puts(b, t->is_unsigned ? "unsigned int" : "int"); break;
  case TY_LONG: c17_buf_puts(b, t->is_unsigned ? "unsigned long" : "long"); break;
  case TY_LLONG: c17_buf_puts(b, t->is_unsigned ? "unsigned long long" : "long long"); break;
  case TY_FLOAT: c17_buf_puts(b, "float"); break;
  case TY_DOUBLE: c17_buf_puts(b, "double"); break;
  case TY_ENUM: c17_buf_printf(b, "enum %s", t->tag ? t->tag : "<anonymous>"); break;
  case TY_STRUCT: c17_buf_printf(b, "struct %s", t->tag ? t->tag : "<anonymous>"); break;
  case TY_UNION: c17_buf_printf(b, "union %s", t->tag ? t->tag : "<anonymous>"); break;
  default: break;
  }
}

static void type_name(C17Buf *b, const CType *t) {
  switch (t->kind) {
  case TY_PTR:
    if (t->base->kind == TY_FUNC) {
      type_name(b, t->base->ret);
      c17_buf_puts(b, " (*)(");
      int i = 0;
      for (const CType *p = t->base->params; p; p = p->next, i++) {
        if (i) c17_buf_puts(b, ", ");
        type_name(b, p);
      }
      if (t->base->is_variadic) c17_buf_puts(b, i ? ", ..." : "...");
      else if (!i && t->base->has_proto) c17_buf_puts(b, "void");
      c17_buf_puts(b, ")");
      return;
    }
    type_name(b, t->base);
    c17_buf_puts(b, t->base->kind == TY_PTR ? "*" : " *");
    if (t->is_const) c17_buf_puts(b, " const");
    return;
  case TY_ARRAY:
    type_name(b, t->base);
    if (t->array_len < 0) c17_buf_puts(b, "[]");
    else c17_buf_printf(b, "[%d]", t->array_len);
    return;
  case TY_FUNC: {
    type_name(b, t->ret);
    c17_buf_puts(b, "(");
    int i = 0;
    for (const CType *p = t->params; p; p = p->next, i++) {
      if (i) c17_buf_puts(b, ", ");
      type_name(b, p);
    }
    if (t->is_variadic) c17_buf_puts(b, i ? ", ..." : "...");
    else if (!i && t->has_proto) c17_buf_puts(b, "void");
    c17_buf_puts(b, ")");
    return;
  }
  default:
    base_name(b, t);
  }
}

char *ty_str(const CType *t) {
  C17Buf b = {0};
  type_name(&b, t);
  char *s = c17_strdup(b.data ? b.data : "?");
  free(b.data);
  return s;
}

char *ty_str_compact(const CType *t) {
  char *s = ty_str(t);
  char *out = c17_alloc(strlen(s) + 1);
  size_t j = 0;
  for (size_t i = 0; s[i]; i++) {
    if (s[i] == ' ') {
      /* drop spaces next to punctuation; join words with '_' */
      char prev = j ? out[j - 1] : '\0';
      char next = s[i + 1];
      if (prev == '*' || prev == '(' || prev == ',' || next == '*' || next == '(' || next == ')' || next == '[' || prev == ')') {
        continue;
      }
      out[j++] = '_';
    } else {
      out[j++] = s[i];
    }
  }
  out[j] = '\0';
  return out;
}

const char *ty_ir(const CType *t) {
  switch (t->kind) {
  case TY_VOID: return "void";
  case TY_BOOL:
  case TY_CHAR: return "i8";
  case TY_SHORT: return "i16";
  case TY_INT:
  case TY_ENUM: return "i32";
  case TY_LONG: return t->size == 8 ? "i64" : "i32";
  case TY_LLONG: return "i64";
  case TY_FLOAT: return "float";
  case TY_DOUBLE: return "double";
  default: return "ptr";
  }
}
