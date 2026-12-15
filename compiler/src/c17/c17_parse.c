/*
 * c17_parse.c — Extended C mode parser (phase 2: syntax analysis).
 *
 * Recursive-descent parser for the supported C17 subset. It builds the AST and
 * the scope structure (C needs scopes during parsing to recognise typedef
 * names). Errors about meaning — undeclared names, redeclarations, type
 * mismatches — are deferred to the semantic phase; this phase reports only
 * lexical/syntax problems and unsupported constructs.
 */
#include "c17.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------------------------------------------- scopes */

typedef struct VarScope {
  struct VarScope *next;
  char *name;
  CObj *var;
  CObj *type_def;
  CObj *enum_const;
} VarScope;

typedef struct TagScope {
  struct TagScope *next;
  char *name;
  CType *ty;
} TagScope;

typedef struct Scope {
  struct Scope *next;
  VarScope *vars;
  TagScope *tags;
  int id;
  int depth;
} Scope;

typedef struct VarAttr {
  bool is_typedef, is_static, is_extern, is_inline;
} VarAttr;

static Scope *g_scope;
static int g_scope_ids;
static CObj *g_locals;   /* locals of the current function */
static CObj *g_globals;  /* functions + globals in order */
static CObj *g_current_fn;
static CNode *g_current_switch;
static int g_unique;

/* deferred semantic diagnostics */
typedef struct Deferred {
  struct Deferred *next;
  const CTok *tok;
  DiagnosticCategory cat;
  const CTok *related;
  char *related_msg;
  char *msg;
} Deferred;
static Deferred *g_deferred, **g_deferred_tail;

void c17_defer_semantic(const CTok *tok, DiagnosticCategory cat, const CTok *related, const char *related_msg,
                        const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  char buf[1024];
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  Deferred *d = c17_alloc(sizeof(Deferred));
  d->tok = tok;
  d->cat = cat;
  d->related = related;
  d->related_msg = related_msg ? c17_strdup(related_msg) : NULL;
  d->msg = c17_strdup(buf);
  *g_deferred_tail = d;
  g_deferred_tail = &d->next;
}

void c17_flush_deferred(void) {
  for (Deferred *d = g_deferred; d; d = d->next) {
    if (d->related) {
      diag_error_related(c17_ctx->bag, d->cat, d->msg, d->tok->file, d->tok->line, d->tok->col, d->related->file,
                         d->related->line, d->related->col, d->related_msg);
      c17_ctx->error_count++;
    } else {
      c17_error_tok(d->tok, d->cat, "%s", d->msg);
    }
  }
  g_deferred = NULL;
  g_deferred_tail = &g_deferred;
}

static void enter_scope(void) {
  Scope *s = c17_alloc(sizeof(Scope));
  s->next = g_scope;
  s->id = g_scope_ids++;
  s->depth = g_scope ? g_scope->depth + 1 : 0;
  g_scope = s;
}

static void leave_scope(void) { g_scope = g_scope->next; }

static VarScope *find_var_scope(const char *name) {
  for (Scope *s = g_scope; s; s = s->next) {
    for (VarScope *v = s->vars; v; v = v->next) {
      if (strcmp(v->name, name) == 0) return v;
    }
  }
  return NULL;
}

static VarScope *find_var_in_current(const char *name) {
  for (VarScope *v = g_scope->vars; v; v = v->next) {
    if (strcmp(v->name, name) == 0) return v;
  }
  return NULL;
}

static VarScope *push_scope(const char *name) {
  VarScope *v = c17_alloc(sizeof(VarScope));
  v->name = c17_strdup(name);
  v->next = g_scope->vars;
  g_scope->vars = v;
  return v;
}

static CType *find_tag(const char *name) {
  for (Scope *s = g_scope; s; s = s->next) {
    for (TagScope *t = s->tags; t; t = t->next) {
      if (strcmp(t->name, name) == 0) return t->ty;
    }
  }
  return NULL;
}

static void push_tag(const char *name, CType *ty) {
  TagScope *t = c17_alloc(sizeof(TagScope));
  t->name = c17_strdup(name);
  t->ty = ty;
  t->next = g_scope->tags;
  g_scope->tags = t;
}

/* symbols list uses a separate chain so objects can also live in locals/globals */
typedef struct SymLink {
  struct SymLink *next;
  CObj *obj;
} SymLink;
static SymLink *g_symlinks, **g_symlink_tail;

static void add_symbol(CObj *o) {
  SymLink *l = c17_alloc(sizeof(SymLink));
  l->obj = o;
  *g_symlink_tail = l;
  g_symlink_tail = &l->next;
}

static CObj *new_obj(CObjKind kind, const char *name, CType *ty, CTok *tok) {
  CObj *o = c17_alloc(sizeof(CObj));
  o->kind = kind;
  o->name = c17_strdup(name);
  o->ty = ty;
  o->tok = tok;
  o->from_main = tok ? tok->from_main : false;
  o->scope_depth = g_scope->depth;
  o->scope_id = g_scope->id;
  return o;
}

static CObj *new_lvar(const char *name, CType *ty, CTok *tok) {
  CObj *o = new_obj(OBJ_VAR, name, ty, tok);
  o->is_local = true;
  o->ir_name = c17_fmt("%s.%d", name, ++g_unique);
  o->next = g_locals;
  g_locals = o;
  push_scope(name)->var = o;
  add_symbol(o);
  return o;
}

static CObj **g_globals_tail;

static void append_global(CObj *o) {
  o->next = NULL;
  *g_globals_tail = o;
  g_globals_tail = &o->next;
}

/* ---------------------------------------------------------- token cursor */

static CTok *skip(CTok *t, const char *s) {
  if (!c17_equal(t, s)) {
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected '%s' before '%s'", s, t->kind == CT_EOF ? "end of file" : t->text);
    return t;
  }
  return t->next;
}

static bool consume(CTok **rest, CTok *t, const char *s) {
  if (c17_equal(t, s)) {
    *rest = t->next;
    return true;
  }
  *rest = t;
  return false;
}

static char *get_ident(CTok *t) {
  if (t->kind != CT_IDENT) {
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected an identifier before '%s'", t->kind == CT_EOF ? "end of file" : t->text);
    return c17_strdup("<error>");
  }
  return t->text;
}

/* error recovery: skip to the next ';' or '}' at this nesting level */
static CTok *sync_stmt(CTok *t) {
  int depth = 0;
  while (t->kind != CT_EOF) {
    if (depth == 0 && c17_equal(t, ";")) return t->next;
    if (depth == 0 && c17_equal(t, "}")) return t;
    if (c17_equal(t, "{")) depth++;
    if (c17_equal(t, "}")) depth--;
    t = t->next;
  }
  return t;
}


/* ------------------------------------------------------------- node ctors */

static CNode *new_node(CNodeKind kind, CTok *tok) {
  CNode *n = c17_alloc(sizeof(CNode));
  n->kind = kind;
  n->tok = tok;
  n->init_index = -1;
  return n;
}

static CNode *new_binary(CNodeKind kind, CNode *lhs, CNode *rhs, CTok *tok) {
  CNode *n = new_node(kind, tok);
  n->lhs = lhs;
  n->rhs = rhs;
  return n;
}

static CNode *new_unary(CNodeKind kind, CNode *expr, CTok *tok) {
  CNode *n = new_node(kind, tok);
  n->lhs = expr;
  return n;
}

static CNode *new_num(int64_t v, CTok *tok) {
  CNode *n = new_node(ND_NUM, tok);
  n->ival = v;
  n->ty = ty_int;
  return n;
}

static CNode *new_var_node(CObj *var, CTok *tok) {
  CNode *n = new_node(ND_VAR, tok);
  n->var = var;
  n->name = var ? var->name : tok->text;
  return n;
}

/* --------------------------------------------------------- declarations */

/*
 * declarator() returns a copy of the type so it can carry the declared name.
 * A struct/union copy would freeze its size/members at that moment (e.g. a
 * typedef of a struct that is completed later), so objects store the canonical
 * tag type instead.
 */
static CType *stored_type(CType *t) {
  if (t->kind == TY_STRUCT || t->kind == TY_UNION) {
    while (t->origin) t = t->origin;
  }
  return t;
}

static bool is_typename(CTok *t);
static CType *declspec(CTok **rest, CTok *t, VarAttr *attr);
/* ---------- nesting guard ----------
 * The parser is recursive descent; pathological nesting (thousands of '(' or
 * '{') would otherwise exhaust the native stack. C17 5.2.4.1 only requires 63
 * nested parenthesised expressions and 127 nested blocks; every '(' costs two
 * levels here (assignment + cast), so a budget of 512 still allows ~250 nested
 * parentheses or ~500 nested blocks, well above real programs. On overflow one
 * LIMIT_ERROR is reported and the rest of the input is skipped, which
 * guarantees termination. */
#define C17_MAX_NESTING 512
static int g_nesting;
static bool g_nesting_reported;

static CTok *nesting_overflow(CTok *t) {
  if (!g_nesting_reported) {
    c17_error_tok(t, DIAG_LIMIT_ERROR, "nesting of parentheses, blocks or declarators is too deep (parser limit reached)");
    g_nesting_reported = true;
  }
  while (t->kind != CT_EOF) t = t->next;
  return t;
}

static CType *declarator(CTok **rest, CTok *t, CType *ty);
static CType *abstract_declarator(CTok **rest, CTok *t, CType *ty);
static CType *typename_(CTok **rest, CTok *t);
static CNode *expr(CTok **rest, CTok *t);
static CNode *assign(CTok **rest, CTok *t);
static CNode *conditional(CTok **rest, CTok *t);
static CNode *cast(CTok **rest, CTok *t);
static CNode *unary(CTok **rest, CTok *t);
static CNode *compound_stmt(CTok **rest, CTok *t);
static CNode *stmt(CTok **rest, CTok *t);
static CNode *declaration(CTok **rest, CTok *t, CType *basety, VarAttr *attr);
static CType *struct_union_decl(CTok **rest, CTok *t, CTypeKind kind);
static CType *enum_specifier(CTok **rest, CTok *t);

static int64_t const_expr(CTok **rest, CTok *t) {
  CNode *n = conditional(rest, t);
  bool ok = true;
  int64_t v = c17_const_eval(n, &ok);
  if (!ok) {
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected an integer constant expression");
  }
  return v;
}

static CObj *find_typedef(CTok *t) {
  if (t->kind != CT_IDENT) return NULL;
  VarScope *v = find_var_scope(t->text);
  return v ? v->type_def : NULL;
}

static bool is_typename(CTok *t) {
  static const char *kw[] = {"void",     "_Bool",  "char",   "short",    "int",      "long",     "struct",
                             "union",    "typedef", "enum",  "static",   "extern",   "signed",   "unsigned",
                             "const",    "volatile", "auto", "register", "restrict", "__restrict", "float",
                             "double",   "inline", "_Noreturn", "__inline", "_Alignas", "_Atomic",
                             "_Thread_local", "_Complex"};
  if (t->kind == CT_KEYWORD) {
    for (size_t i = 0; i < sizeof(kw) / sizeof(*kw); i++) {
      if (strcmp(t->text, kw[i]) == 0) return true;
    }
    return false;
  }
  return find_typedef(t) != NULL;
}

enum {
  K_VOID = 1 << 0,
  K_BOOL = 1 << 2,
  K_CHAR = 1 << 4,
  K_SHORT = 1 << 6,
  K_INT = 1 << 8,
  K_LONG = 1 << 10,
  K_FLOAT = 1 << 12,
  K_DOUBLE = 1 << 14,
  K_OTHER = 1 << 16,
  K_SIGNED = 1 << 17,
  K_UNSIGNED = 1 << 18,
};

static CType *declspec(CTok **rest, CTok *t, VarAttr *attr) {
  CType *ty = ty_int;
  int counter = 0;
  bool is_const = false;
  CTok *start = t;
  while (is_typename(t)) {
    if (c17_equal(t, "typedef") || c17_equal(t, "static") || c17_equal(t, "extern") || c17_equal(t, "inline") ||
        c17_equal(t, "__inline") || c17_equal(t, "auto") || c17_equal(t, "register") || c17_equal(t, "_Noreturn") ||
        c17_equal(t, "_Thread_local")) {
      if (!attr) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "storage class specifier '%s' is not allowed in this context", t->text);
      } else if (c17_equal(t, "typedef")) {
        attr->is_typedef = true;
      } else if (c17_equal(t, "static")) {
        attr->is_static = true;
      } else if (c17_equal(t, "extern")) {
        attr->is_extern = true;
      } else if (c17_equal(t, "inline") || c17_equal(t, "__inline")) {
        attr->is_inline = true;
      } else if (c17_equal(t, "_Thread_local")) {
        c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "_Thread_local is not supported");
      }
      if (attr && attr->is_typedef + attr->is_static + attr->is_extern > 1) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "multiple storage classes in declaration specifiers");
      }
      t = t->next;
      continue;
    }
    if (c17_equal(t, "const")) {
      is_const = true;
      t = t->next;
      continue;
    }
    if (c17_equal(t, "volatile") || c17_equal(t, "restrict") || c17_equal(t, "__restrict")) {
      t = t->next;
      continue;
    }
    if (c17_equal(t, "_Atomic") || c17_equal(t, "_Complex") || c17_equal(t, "_Alignas")) {
      c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "'%s' is not supported", t->text);
      t = t->next;
      if (c17_equal(t, "(")) {
        int depth = 0;
        do {
          if (c17_equal(t, "(")) depth++;
          if (c17_equal(t, ")")) depth--;
          t = t->next;
        } while (depth > 0 && t->kind != CT_EOF);
      }
      continue;
    }
    CObj *td = find_typedef(t);
    if (c17_equal(t, "struct") || c17_equal(t, "union") || c17_equal(t, "enum") || td) {
      if (counter) break;
      if (c17_equal(t, "struct")) ty = struct_union_decl(&t, t->next, TY_STRUCT);
      else if (c17_equal(t, "union")) ty = struct_union_decl(&t, t->next, TY_UNION);
      else if (c17_equal(t, "enum")) ty = enum_specifier(&t, t->next);
      else {
        ty = td->ty;
        td->is_used = true;
        t = t->next;
      }
      counter += K_OTHER;
      continue;
    }
    if (c17_equal(t, "void")) counter += K_VOID;
    else if (c17_equal(t, "_Bool")) counter += K_BOOL;
    else if (c17_equal(t, "char")) counter += K_CHAR;
    else if (c17_equal(t, "short")) counter += K_SHORT;
    else if (c17_equal(t, "int")) counter += K_INT;
    else if (c17_equal(t, "long")) counter += K_LONG;
    else if (c17_equal(t, "float")) counter += K_FLOAT;
    else if (c17_equal(t, "double")) counter += K_DOUBLE;
    else if (c17_equal(t, "signed")) counter |= K_SIGNED;
    else if (c17_equal(t, "unsigned")) counter |= K_UNSIGNED;
    switch (counter) {
    case K_VOID: ty = ty_void; break;
    case K_BOOL: ty = ty_bool; break;
    case K_CHAR: ty = ty_char; break;
    case K_SIGNED + K_CHAR: ty = ty_schar; break;
    case K_UNSIGNED + K_CHAR: ty = ty_uchar; break;
    case K_SHORT: case K_SHORT + K_INT: case K_SIGNED + K_SHORT: case K_SIGNED + K_SHORT + K_INT: ty = ty_short; break;
    case K_UNSIGNED + K_SHORT: case K_UNSIGNED + K_SHORT + K_INT: ty = ty_ushort; break;
    case K_INT: case K_SIGNED: case K_SIGNED + K_INT: ty = ty_int; break;
    case K_UNSIGNED: case K_UNSIGNED + K_INT: ty = ty_uint; break;
    case K_LONG: case K_LONG + K_INT: case K_SIGNED + K_LONG: case K_SIGNED + K_LONG + K_INT: ty = ty_long; break;
    case K_UNSIGNED + K_LONG: case K_UNSIGNED + K_LONG + K_INT: ty = ty_ulong; break;
    case K_LONG + K_LONG: case K_LONG + K_LONG + K_INT: case K_SIGNED + K_LONG + K_LONG:
    case K_SIGNED + K_LONG + K_LONG + K_INT: ty = ty_llong; break;
    case K_UNSIGNED + K_LONG + K_LONG: case K_UNSIGNED + K_LONG + K_LONG + K_INT: ty = ty_ullong; break;
    case K_FLOAT: ty = ty_float; break;
    case K_DOUBLE: ty = ty_double; break;
    case K_LONG + K_DOUBLE: ty = ty_double; break; /* long double treated as double */
    default:
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "invalid combination of type specifiers");
    }
    t = t->next;
  }
  if (counter == 0 && t == start) {
    /* no specifiers at all */
  }
  if (is_const) {
    ty = ty_copy(ty);
    ty->is_const = true;
  }
  *rest = t;
  return ty;
}

static CType *func_params(CTok **rest, CTok *t, CType *ty) {
  CType *fn = ty_func(ty);
  fn->has_proto = true;
  if (c17_equal(t, "void") && c17_equal(t->next, ")")) {
    *rest = t->next->next;
    return fn;
  }
  if (c17_equal(t, ")")) {
    fn->has_proto = false; /* old-style "()" : unspecified parameters */
    *rest = t->next;
    return fn;
  }
  CType head = {0};
  CType *cur = &head;
  while (!c17_equal(t, ")")) {
    if (cur != &head) {
      CTok *before = t;
      t = skip(t, ",");
      if (t == before) break;
    }
    if (c17_equal(t, "...")) {
      fn->is_variadic = true;
      t = t->next;
      break;
    }
    if (!is_typename(t)) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a parameter declaration before '%s'", t->kind == CT_EOF ? "end of file" : t->text);
      while (!c17_equal(t, ")") && t->kind != CT_EOF && !c17_equal(t, "{") && !c17_equal(t, ";")) t = t->next;
      break;
    }
    CType *pty = declspec(&t, t, NULL);
    pty = declarator(&t, t, pty);
    CTok *name = pty->name;
    CTok *pos = pty->name_pos;
    if (pty->kind == TY_ARRAY) {
      bool c = pty->is_const;
      pty = ty_pointer_to(pty->base);
      pty->is_const = c;
    } else if (pty->kind == TY_FUNC) {
      pty = ty_pointer_to(pty);
    }
    CType *copy = ty_copy(pty);
    copy->name = name;
    copy->name_pos = pos;
    copy->next = NULL;
    cur = cur->next = copy;
  }
  fn->params = head.next;
  *rest = skip(t, ")");
  return fn;
}

static CType *array_dims(CTok **rest, CTok *t, CType *ty);

static CType *type_suffix(CTok **rest, CTok *t, CType *ty) {
  if (c17_equal(t, "(")) return func_params(rest, t->next, ty);
  if (c17_equal(t, "[")) return array_dims(rest, t->next, ty);
  *rest = t;
  return ty;
}

static CType *array_dims(CTok **rest, CTok *t, CType *ty) {
  while (c17_equal(t, "static") || c17_equal(t, "const") || c17_equal(t, "restrict")) t = t->next;
  if (c17_equal(t, "]")) {
    ty = type_suffix(rest, t->next, ty);
    return ty_array_of(ty, -1);
  }
  CTok *start = t;
  CNode *n = conditional(&t, t);
  bool ok = true;
  int64_t len = c17_const_eval(n, &ok);
  if (!ok) {
    c17_error_tok(start, DIAG_UNSUPPORTED_FEATURE, "variable-length arrays are not supported (array size must be a constant)");
    len = 1;
  } else if (len < 0) {
    c17_error_tok(start, DIAG_TYPE_ERROR, "array size is negative");
    len = 1;
  } else if (len > (1 << 26)) {
    c17_error_tok(start, DIAG_LIMIT_ERROR, "array is too large");
    len = 1;
  }
  t = skip(t, "]");
  ty = type_suffix(rest, t, ty);
  return ty_array_of(ty, (int)len);
}

static CType *pointers(CTok **rest, CTok *t, CType *ty) {
  while (consume(&t, t, "*")) {
    ty = ty_pointer_to(ty);
    while (c17_equal(t, "const") || c17_equal(t, "volatile") || c17_equal(t, "restrict") || c17_equal(t, "__restrict")) {
      if (c17_equal(t, "const")) ty->is_const = true;
      t = t->next;
    }
  }
  *rest = t;
  return ty;
}

static CType *declarator_impl(CTok **rest, CTok *t, CType *ty) {
  ty = pointers(&t, t, ty);
  if (c17_equal(t, "(") && !is_typename(t->next) && !c17_equal(t->next, ")")) {
    CTok *start = t;
    CType dummy = {0};
    declarator(&t, start->next, &dummy);
    t = skip(t, ")");
    ty = type_suffix(rest, t, ty);
    return declarator(&t, start->next, ty);
  }
  CTok *name = NULL;
  CTok *pos = t;
  if (t->kind == CT_IDENT) {
    name = t;
    t = t->next;
  }
  ty = type_suffix(rest, t, ty);
  ty = ty_copy(ty);
  ty->name = name;
  ty->name_pos = pos;
  return ty;
}

static CType *declarator(CTok **rest, CTok *t, CType *ty) {
  if (g_nesting >= C17_MAX_NESTING) {
    CTok *end = nesting_overflow(t);
    *rest = end;
    return ty;
  }
  g_nesting++;
  CType *r = declarator_impl(rest, t, ty);
  g_nesting--;
  return r;
}

static CType *abstract_declarator(CTok **rest, CTok *t, CType *ty) {
  ty = pointers(&t, t, ty);
  if (c17_equal(t, "(") && !is_typename(t->next) && !c17_equal(t->next, ")")) {
    CTok *start = t;
    CType dummy = {0};
    abstract_declarator(&t, start->next, &dummy);
    t = skip(t, ")");
    ty = type_suffix(rest, t, ty);
    return abstract_declarator(&t, start->next, ty);
  }
  return type_suffix(rest, t, ty);
}

static CType *typename_(CTok **rest, CTok *t) {
  CType *ty = declspec(&t, t, NULL);
  return abstract_declarator(rest, t, ty);
}

static CType *enum_specifier(CTok **rest, CTok *t) {
  CType *ty = ty_enum();
  CTok *tag = NULL;
  if (t->kind == CT_IDENT) {
    tag = t;
    t = t->next;
  }
  if (tag && !c17_equal(t, "{")) {
    CType *found = find_tag(tag->text);
    if (!found) {
      c17_error_tok(tag, DIAG_UNSUPPORTED_FEATURE, "forward reference to an undefined enum '%s'", tag->text);
      *rest = t;
      return ty;
    }
    *rest = t;
    return found;
  }
  t = skip(t, "{");
  ty->tag = tag ? tag->text : NULL;
  int64_t val = 0;
  int i = 0;
  while (!c17_equal(t, "}") && t->kind != CT_EOF) {
    if (i++ > 0) {
      t = skip(t, ",");
      if (c17_equal(t, "}")) break;
    }
    CTok *nt = t;
    char *name = get_ident(t);
    t = t->next;
    if (c17_equal(t, "=")) val = const_expr(&t, t->next);
    VarScope *prev = find_var_in_current(name);
    if (prev) {
      c17_defer_semantic(nt, DIAG_NAME_ERROR, NULL, NULL, "redeclaration of '%s'", name);
    }
    CObj *c = new_obj(OBJ_ENUMCONST, name, ty_int, nt);
    c->enum_val = val++;
    push_scope(name)->enum_const = c;
    add_symbol(c);
    if (t->kind != CT_PUNCT) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ',' or '}' in enum");
      break;
    }
  }
  t = skip(t, "}");
  if (tag) push_tag(tag->text, ty);
  *rest = t;
  return ty;
}

static void struct_members(CTok **rest, CTok *t, CType *ty) {
  CMember head = {0};
  CMember *cur = &head;
  int idx = 0;
  while (!c17_equal(t, "}") && t->kind != CT_EOF) {
    CTok *start = t;
    if (!is_typename(t)) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a member declaration");
      t = sync_stmt(t);
      continue;
    }
    VarAttr attr = {0};
    CType *basety = declspec(&t, t, &attr);
    int first = 1;
    if (c17_equal(t, ";") && (basety->kind == TY_STRUCT || basety->kind == TY_UNION)) {
      c17_error_tok(start, DIAG_UNSUPPORTED_FEATURE, "anonymous struct/union members are not supported");
      t = t->next;
      continue;
    }
    while (!consume(&t, t, ";")) {
      if (!first) {
        CTok *b = t;
        t = skip(t, ",");
        if (b == t) { t = sync_stmt(t); break; }
      }
      first = 0;
      CMember *m = c17_alloc(sizeof(CMember));
      CType *mty = declarator(&t, t, basety);
      m->name = mty->name;
      m->ty = stored_type(mty);
      m->idx = idx++;
      if (c17_equal(t, ":")) {
        c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "bit-fields are not supported");
        const_expr(&t, t->next);
      }
      if (!m->name) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a member name");
      }
      cur = cur->next = m;
      if (t->kind == CT_EOF) break;
    }
  }
  /* flexible array member */
  if (cur != &head && cur->ty->kind == TY_ARRAY && cur->ty->array_len < 0) {
    cur->ty = ty_array_of(cur->ty->base, 0);
  }
  *rest = skip(t, "}");
  ty->members = head.next;
}

static int align_to(int n, int a) { return (n + a - 1) / a * a; }

static CType *struct_union_decl(CTok **rest, CTok *t, CTypeKind kind) {
  CTok *tag = NULL;
  if (t->kind == CT_IDENT) {
    tag = t;
    t = t->next;
  }
  if (tag && !c17_equal(t, "{")) {
    *rest = t;
    CType *found = find_tag(tag->text);
    if (found) return found;
    CType *ty = ty_struct();
    ty->kind = kind;
    ty->size = -1;
    ty->tag = tag->text;
    push_tag(tag->text, ty);
    return ty;
  }
  if (!c17_equal(t, "{")) {
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected '{' or a tag name");
    *rest = t;
    return ty_int;
  }
  CType *ty = NULL;
  if (tag) {
    for (TagScope *ts = g_scope->tags; ts; ts = ts->next) {
      if (strcmp(ts->name, tag->text) == 0) {
        ty = ts->ty;
        if (ty->is_complete) {
          c17_defer_semantic(tag, DIAG_NAME_ERROR, NULL, NULL, "redefinition of '%s %s'",
                             kind == TY_STRUCT ? "struct" : "union", tag->text);
          ty = NULL;
        }
        break;
      }
    }
  }
  if (!ty) {
    ty = ty_struct();
    ty->kind = kind;
    ty->tag = tag ? tag->text : NULL;
    if (tag) push_tag(tag->text, ty);
  }
  struct_members(rest, t->next, ty);
  ty->align = 1;
  if (kind == TY_STRUCT) {
    int offset = 0;
    for (CMember *m = ty->members; m; m = m->next) {
      if (m->ty->size < 0 || ((m->ty->kind == TY_STRUCT || m->ty->kind == TY_UNION) && !m->ty->is_complete)) {
        c17_defer_semantic(m->name ? m->name : tag, DIAG_TYPE_ERROR, NULL, NULL, "member has incomplete type");
      }
      offset = align_to(offset, m->ty->align);
      m->offset = offset;
      offset += m->ty->size;
      if (ty->align < m->ty->align) ty->align = m->ty->align;
    }
    ty->size = align_to(offset, ty->align);
  } else {
    int size = 0;
    for (CMember *m = ty->members; m; m = m->next) {
      m->offset = 0;
      if (size < m->ty->size) size = m->ty->size;
      if (ty->align < m->ty->align) ty->align = m->ty->align;
    }
    ty->size = align_to(size, ty->align);
  }
  ty->is_complete = true;
  return ty;
}

/* ------------------------------------------------------------ initializers */

static CNode *initializer(CTok **rest, CTok *t);

static CNode *init_list(CTok **rest, CTok *t) {
  CNode *list = new_node(ND_INIT_LIST, t);
  t = skip(t, "{");
  CNode head = {0};
  CNode *cur = &head;
  int i = 0;
  bool chained = false;
  while (!c17_equal(t, "}") && t->kind != CT_EOF) {
    if (i++ > 0) {
      t = skip(t, ",");
      if (c17_equal(t, "}")) break;
    }
    /* designation: a chain of "[const]" and ".member" (C17 6.7.9) */
    enum { MAX_DESIG = 32 };
    int d_idx[MAX_DESIG];
    CTok *d_member[MAX_DESIG];
    CTok *d_tok[MAX_DESIG];
    int nd = 0;
    while (nd < MAX_DESIG) {
      if (c17_equal(t, "[")) {
        d_tok[nd] = t;
        d_member[nd] = NULL;
        d_idx[nd] = (int)const_expr(&t, t->next);
        t = skip(t, "]");
      } else if (c17_equal(t, ".") && t->next->kind == CT_IDENT) {
        d_tok[nd] = t;
        d_member[nd] = t->next;
        d_idx[nd] = -1;
        t = t->next->next;
      } else {
        break;
      }
      nd++;
    }
    if (nd > 0) t = skip(t, "=");
    if (nd == 0 && chained) {
      /* After ".a.b = v" the next positional initializer would continue
         inside ".a"; that continuation is not modelled, so refuse it rather
         than place the value in the wrong subobject. */
      c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE,
                    "a positional initializer after a nested designator (such as '.a.b = ...') is not supported; "
                    "designate this element explicitly");
    }
    chained = nd > 1;
    CNode *item = initializer(&t, t);
    /* ".a[1].b = v" is the same as ".a = { [1] = { .b = v } }" for the
       subobjects it names; earlier values of sibling subobjects are kept
       because initializers are applied in order onto a zero-filled object. */
    for (int k = nd - 1; k >= 0; k--) {
      item->init_index = d_idx[k];
      item->init_member = NULL;
      item->label = d_member[k] ? d_member[k]->text : NULL; /* member designator name; resolved by sema */
      if (k > 0) {
        CNode *wrap = new_node(ND_INIT_LIST, d_tok[k]);
        wrap->body = item;
        item = wrap;
      }
    }
    if (nd == 0) {
      item->init_index = -1;
      item->init_member = NULL;
    }
    cur = cur->next = item;
  }
  list->body = head.next;
  *rest = skip(t, "}");
  return list;
}

static CNode *initializer(CTok **rest, CTok *t) {
  if (c17_equal(t, "{")) return init_list(rest, t);
  return assign(rest, t);
}

/* size of an incomplete array from its initializer */
static int init_count(CNode *init) {
  if (init->kind == ND_STR) return init->str_len;
  if (init->kind != ND_INIT_LIST) return 1;
  int n = 0, max = 0;
  for (CNode *e = init->body; e; e = e->next) {
    if (e->init_index >= 0) n = e->init_index;
    n++;
    if (n > max) max = n;
  }
  return max;
}

/* ------------------------------------------------------------ declarations */

static CObj *declare_global(CTok *nametok, CType *ty, VarAttr *attr, bool is_func) {
  char *name = nametok->text;
  VarScope *vs = find_var_in_current(name);
  if (vs && vs->var) {
    CObj *prev = vs->var;
    bool prev_func = prev->kind == OBJ_FUNC;
    if (prev_func != is_func || !ty_compatible(prev->ty, ty)) {
      c17_defer_semantic(nametok, DIAG_NAME_ERROR, prev->tok, "previous declaration is here",
                         "conflicting types for '%s'", name);
    } else if (!prev->ty->has_proto && ty->has_proto) {
      prev->ty = ty;
    }
    if (is_func && attr->is_static) prev->is_static = true;
    if (!is_func && prev->ty->kind == TY_ARRAY && prev->ty->array_len < 0 && ty->kind == TY_ARRAY) prev->ty = ty;
    return prev;
  }
  if (vs && (vs->type_def || vs->enum_const)) {
    c17_defer_semantic(nametok, DIAG_NAME_ERROR, NULL, NULL, "'%s' redeclared as a different kind of symbol", name);
  }
  CObj *o = new_obj(is_func ? OBJ_FUNC : OBJ_VAR, name, ty, nametok);
  o->is_static = attr->is_static;
  o->is_extern = attr->is_extern;
  o->is_inline = attr->is_inline;
  o->ir_name = c17_strdup(name);
  push_scope(name)->var = o;
  add_symbol(o);
  append_global(o);
  return o;
}

static CNode *function_definition(CTok **rest, CTok *t, CType *ty, CObj *fn) {
  if (fn->is_definition) {
    c17_defer_semantic(ty->name ? ty->name : t, DIAG_NAME_ERROR, fn->tok, "previous definition is here",
                       "redefinition of function '%s'", fn->name);
  }
  fn->is_definition = true;
  fn->ty = ty;
  fn->tok = ty->name ? ty->name : fn->tok;
  fn->from_main = t->from_main;
  g_current_fn = fn;
  g_locals = NULL;
  enter_scope();
  CObj **tail = &fn->params;
  fn->params = NULL;
  for (CType *p = ty->params; p; p = p->next) {
    if (!p->name) {
      c17_error_tok(p->name_pos ? p->name_pos : t, DIAG_SYNTAX_ERROR, "parameter name omitted in function definition");
      continue;
    }
    if (find_var_in_current(p->name->text)) {
      c17_defer_semantic(p->name, DIAG_NAME_ERROR, NULL, NULL, "redefinition of parameter '%s'", p->name->text);
    }
    CObj *v = new_lvar(p->name->text, p, p->name);
    v->is_param = true;
    v->ir_name = c17_fmt("%s.p%d", p->name->text, g_unique);
    *tail = v;
    tail = &v->param_next;
  }
  if (!ty->has_proto && ty->params == NULL) {
    ty->has_proto = true; /* "int f()" in a definition declares no parameters */
  }
  CNode *blk = compound_stmt(rest, t);
  fn->body = blk->body; /* the statement list of the function's compound statement */
  fn->locals = g_locals;
  leave_scope();
  g_current_fn = NULL;
  CNode *n = new_node(ND_BLOCK, fn->tok);
  n->var = fn;
  n->body = fn->body;
  return n;
}

/* ---------------------------------------------------- local declarations */

#define C17_MAX_PARSE_ERRORS 50

static bool too_many_errors(void) { return c17_ctx->error_count > C17_MAX_PARSE_ERRORS; }

static Scope *file_scope(void) {
  Scope *s = g_scope;
  while (s->next) s = s->next;
  return s;
}

/* `extern` declaration or function prototype inside a block: binds the name
 * in this scope to the file-scope object. */
static void declare_block_extern(CTok *name, CType *ty, bool is_func) {
  CObj *o = NULL;
  for (VarScope *v = file_scope()->vars; v; v = v->next) {
    if (v->var && strcmp(v->name, name->text) == 0) {
      o = v->var;
      break;
    }
  }
  if (o) {
    if (!ty_compatible(o->ty, ty)) {
      c17_defer_semantic(name, DIAG_NAME_ERROR, o->tok, "previous declaration is here", "conflicting types for '%s'",
                         name->text);
    }
  } else {
    o = new_obj(is_func ? OBJ_FUNC : OBJ_VAR, name->text, ty, name);
    o->is_extern = true;
    o->ir_name = c17_strdup(name->text);
    o->scope_depth = 0;
    o->scope_id = file_scope()->id;
    add_symbol(o);
    append_global(o);
  }
  VarScope *cur = find_var_in_current(name->text);
  if (cur && cur->var && cur->var != o) {
    c17_defer_semantic(name, DIAG_NAME_ERROR, cur->var->tok, "previous declaration is here", "redeclaration of '%s'",
                       name->text);
  }
  push_scope(name->text)->var = o;
}

static void declare_typedef(CTok *name, CType *ty) {
  VarScope *prev = find_var_in_current(name->text);
  if (prev) {
    if (!(prev->type_def && ty_compatible(prev->type_def->ty, ty))) {
      CTok *ptok = prev->type_def ? prev->type_def->tok : prev->var ? prev->var->tok : NULL;
      c17_defer_semantic(name, DIAG_NAME_ERROR, ptok, ptok ? "previous declaration is here" : NULL,
                         "redefinition of '%s' as a different type or kind of symbol", name->text);
    }
  }
  CObj *td = new_obj(OBJ_TYPEDEF, name->text, stored_type(ty), name);
  push_scope(name->text)->type_def = td;
  add_symbol(td);
}

static void fix_incomplete_array(CObj *var, CNode *init) {
  if (var->ty->kind == TY_ARRAY && var->ty->array_len < 0 && init) {
    if (init->kind != ND_INIT_LIST && init->kind != ND_STR) return; /* sema reports */
    var->ty = ty_array_of(var->ty->base, init_count(init));
  }
}

static CNode *declaration(CTok **rest, CTok *t, CType *basety, VarAttr *attr) {
  CNode head = {0};
  CNode *cur = &head;
  int i = 0;
  while (!c17_equal(t, ";")) {
    if (t->kind == CT_EOF) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ';' at end of declaration");
      break;
    }
    if (i++ > 0) {
      if (!c17_equal(t, ",")) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ',' or ';' before '%s'", t->kind == CT_EOF ? "end of file" : t->text);
        *rest = sync_stmt(t);
        return head.next;
      }
      t = t->next;
    }
    CType *ty = declarator(&t, t, basety);
    CTok *name = ty->name;
    if (!name) {
      c17_error_tok(ty->name_pos ? ty->name_pos : t, DIAG_SYNTAX_ERROR, "expected an identifier in declaration");
      *rest = sync_stmt(t);
      return head.next;
    }
    if (attr && attr->is_typedef) {
      declare_typedef(name, ty);
      continue;
    }
    if (ty->kind == TY_FUNC) {
      declare_block_extern(name, ty, true);
      continue;
    }
    if (attr && attr->is_extern) {
      declare_block_extern(name, stored_type(ty), false);
      continue;
    }
    if (ty->kind == TY_VOID) {
      c17_defer_semantic(name, DIAG_TYPE_ERROR, NULL, NULL, "variable '%s' declared void", name->text);
    }
    VarScope *prev = find_var_in_current(name->text);
    if (prev) {
      CTok *ptok = prev->var ? prev->var->tok : prev->type_def ? prev->type_def->tok : prev->enum_const ? prev->enum_const->tok : NULL;
      c17_defer_semantic(name, DIAG_NAME_ERROR, ptok, ptok ? "previous declaration is here" : NULL,
                         "redefinition of '%s' in the same scope", name->text);
    }
    CObj *var;
    if (attr && attr->is_static) {
      var = new_obj(OBJ_VAR, name->text, stored_type(ty), name);
      var->is_static = true;
      var->is_definition = true;
      var->ir_name = c17_fmt("%s.%s.%d", g_current_fn ? g_current_fn->name : "static", name->text, ++g_unique);
      push_scope(name->text)->var = var;
      add_symbol(var);
      append_global(var);
    } else {
      var = new_lvar(name->text, stored_type(ty), name);
    }
    CNode *init = NULL;
    if (consume(&t, t, "=")) {
      init = initializer(&t, t);
      fix_incomplete_array(var, init);
    }
    var->init = init;
    CNode *n = new_node(ND_DECL, name);
    n->var = var;
    n->rhs = init;
    cur = cur->next = n;
  }
  *rest = t->kind == CT_EOF ? t : t->next;
  return head.next;
}

/* ------------------------------------------------------------ statements */

static void static_assert_decl(CTok **rest, CTok *t) {
  CTok *start = t;
  t = skip(t->next, "(");
  CNode *cond = conditional(&t, t);
  char *msg = NULL;
  if (consume(&t, t, ",")) {
    if (t->kind == CT_STR) {
      msg = t->str;
      t = t->next;
    } else {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a string literal in _Static_assert");
    }
  }
  t = skip(t, ")");
  t = skip(t, ";");
  bool ok = true;
  int64_t v = c17_const_eval(cond, &ok);
  if (!ok) {
    c17_defer_semantic(start, DIAG_TYPE_ERROR, NULL, NULL, "_Static_assert expression is not an integer constant");
  } else if (!v) {
    c17_defer_semantic(start, DIAG_TYPE_ERROR, NULL, NULL, "static assertion failed%s%s", msg ? ": " : "", msg ? msg : "");
  }
  *rest = t;
}

static CTok *expect_semi(CTok *t) {
  if (c17_equal(t, ";")) return t->next;
  c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ';' before '%s'", t->kind == CT_EOF ? "end of file" : t->text);
  return sync_stmt(t);
}

static CNode *link_chain(CNode **tail, CNode *chain) {
  for (CNode *n = chain; n; n = n->next) {
    (*tail)->next = n;
    *tail = n;
  }
  return chain;
}

static CNode *compound_stmt(CTok **rest, CTok *t) {
  CNode *node = new_node(ND_BLOCK, t);
  t = skip(t, "{");
  enter_scope();
  CNode head = {0};
  CNode *cur = &head;
  while (!c17_equal(t, "}") && t->kind != CT_EOF) {
    if (too_many_errors()) break;
    CTok *before = t;
    if (c17_equal(t, "_Static_assert")) {
      static_assert_decl(&t, t);
    } else if (is_typename(t) && !c17_equal(t->next, ":")) {
      VarAttr attr = {0};
      CType *basety = declspec(&t, t, &attr);
      if (c17_equal(t, ";")) {
        t = t->next; /* struct/union/enum declaration only */
      } else {
        CNode *chain = declaration(&t, t, basety, &attr);
        link_chain(&cur, chain);
      }
    } else {
      CNode *s = stmt(&t, t);
      if (s) {
        cur->next = s;
        while (cur->next) cur = cur->next;
      }
    }
    if (t == before) t = t->next; /* guarantee progress */
  }
  leave_scope();
  node->body = head.next;
  if (c17_equal(t, "}")) {
    *rest = t->next;
  } else {
    if (!too_many_errors()) c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected '}' at end of block");
    *rest = t;
  }
  return node;
}

static CNode *stmt_impl(CTok **rest, CTok *t) {
  if (c17_equal(t, "return")) {
    CNode *n = new_node(ND_RETURN, t);
    t = t->next;
    if (!c17_equal(t, ";")) n->lhs = expr(&t, t);
    *rest = expect_semi(t);
    return n;
  }
  if (c17_equal(t, "if")) {
    CNode *n = new_node(ND_IF, t);
    t = skip(t->next, "(");
    n->cond = expr(&t, t);
    t = skip(t, ")");
    n->then = stmt(&t, t);
    if (c17_equal(t, "else")) n->els = stmt(&t, t->next);
    *rest = t;
    return n;
  }
  if (c17_equal(t, "switch")) {
    CNode *n = new_node(ND_SWITCH, t);
    t = skip(t->next, "(");
    n->cond = expr(&t, t);
    t = skip(t, ")");
    CNode *saved = g_current_switch;
    g_current_switch = n;
    n->then = stmt(rest, t);
    g_current_switch = saved;
    return n;
  }
  if (c17_equal(t, "case")) {
    CNode *n = new_node(ND_CASE, t);
    n->case_val = const_expr(&t, t->next);
    if (c17_equal(t, "...")) {
      c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "case ranges are not supported");
      const_expr(&t, t->next);
    }
    t = skip(t, ":");
    if (!g_current_switch) {
      c17_defer_semantic(n->tok, DIAG_CONTROL_FLOW_ERROR, NULL, NULL, "'case' label not within a switch statement");
    } else {
      CNode **pp = &g_current_switch->cases;
      while (*pp) pp = &(*pp)->case_next;
      *pp = n;
    }
    n->lhs = c17_equal(t, "}") ? new_node(ND_NULL, t) : stmt(rest, t);
    if (c17_equal(t, "}")) *rest = t;
    return n;
  }
  if (c17_equal(t, "default")) {
    CNode *n = new_node(ND_DEFAULT, t);
    t = skip(t->next, ":");
    if (!g_current_switch) {
      c17_defer_semantic(n->tok, DIAG_CONTROL_FLOW_ERROR, NULL, NULL, "'default' label not within a switch statement");
    } else if (g_current_switch->default_case) {
      c17_defer_semantic(n->tok, DIAG_CONTROL_FLOW_ERROR, g_current_switch->default_case->tok,
                         "previous default label is here", "multiple default labels in one switch");
    } else {
      g_current_switch->default_case = n;
    }
    n->lhs = c17_equal(t, "}") ? new_node(ND_NULL, t) : stmt(rest, t);
    if (c17_equal(t, "}")) *rest = t;
    return n;
  }
  if (c17_equal(t, "for")) {
    CNode *n = new_node(ND_FOR, t);
    t = skip(t->next, "(");
    enter_scope();
    if (is_typename(t)) {
      VarAttr attr = {0};
      CTok *dt = t;
      CType *basety = declspec(&t, t, &attr);
      if (attr.is_typedef || attr.is_extern) {
        c17_error_tok(dt, DIAG_SYNTAX_ERROR, "only automatic or static variables can be declared in a for initializer");
      }
      CNode *blk = new_node(ND_BLOCK, dt);
      blk->body = declaration(&t, t, basety, &attr);
      n->init = blk;
    } else if (!c17_equal(t, ";")) {
      CNode *e = new_node(ND_EXPR_STMT, t);
      e->lhs = expr(&t, t);
      n->init = e;
      t = skip(t, ";");
    } else {
      t = t->next;
    }
    if (!c17_equal(t, ";")) n->cond = expr(&t, t);
    t = skip(t, ";");
    if (!c17_equal(t, ")")) n->inc = expr(&t, t);
    t = skip(t, ")");
    n->then = stmt(rest, t);
    leave_scope();
    return n;
  }
  if (c17_equal(t, "while")) {
    CNode *n = new_node(ND_WHILE, t);
    t = skip(t->next, "(");
    n->cond = expr(&t, t);
    t = skip(t, ")");
    n->then = stmt(rest, t);
    return n;
  }
  if (c17_equal(t, "do")) {
    CNode *n = new_node(ND_DO, t);
    n->then = stmt(&t, t->next);
    t = skip(t, "while");
    t = skip(t, "(");
    n->cond = expr(&t, t);
    t = skip(t, ")");
    *rest = expect_semi(t);
    return n;
  }
  if (c17_equal(t, "goto")) {
    CNode *n = new_node(ND_GOTO, t);
    if (c17_equal(t->next, "*")) {
      c17_error_tok(t->next, DIAG_UNSUPPORTED_FEATURE, "computed goto is not supported");
    }
    n->label = get_ident(t->next);
    *rest = expect_semi(t->next->kind == CT_IDENT ? t->next->next : t->next);
    return n;
  }
  if (c17_equal(t, "break")) {
    CNode *n = new_node(ND_BREAK, t);
    *rest = expect_semi(t->next);
    return n;
  }
  if (c17_equal(t, "continue")) {
    CNode *n = new_node(ND_CONTINUE, t);
    *rest = expect_semi(t->next);
    return n;
  }
  if (t->kind == CT_IDENT && c17_equal(t->next, ":")) {
    CNode *n = new_node(ND_LABEL, t);
    n->label = t->text;
    t = t->next->next;
    n->lhs = c17_equal(t, "}") ? new_node(ND_NULL, t) : stmt(rest, t);
    if (c17_equal(t, "}")) *rest = t;
    return n;
  }
  if (c17_equal(t, "{")) return compound_stmt(rest, t);
  if (c17_equal(t, ";")) {
    *rest = t->next;
    return new_node(ND_NULL, t);
  }
  if (is_typename(t)) {
    /* declaration as the body of if/while/for without braces: C requires a statement */
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "a declaration is not a statement; enclose it in braces");
    *rest = sync_stmt(t);
    return new_node(ND_NULL, t);
  }
  CNode *n = new_node(ND_EXPR_STMT, t);
  n->lhs = expr(&t, t);
  *rest = expect_semi(t);
  return n;
}

static CNode *stmt(CTok **rest, CTok *t) {
  if (g_nesting >= C17_MAX_NESTING) {
    CTok *end = nesting_overflow(t);
    *rest = end;
    return new_node(ND_BLOCK, end);
  }
  g_nesting++;
  CNode *r = stmt_impl(rest, t);
  g_nesting--;
  return r;
}

/* ----------------------------------------------------------- expressions */

static CNode *expr(CTok **rest, CTok *t) {
  CNode *node = assign(&t, t);
  while (c17_equal(t, ",")) {
    CTok *op = t;
    node = new_binary(ND_COMMA, node, assign(&t, t->next), op);
  }
  *rest = t;
  return node;
}

static CNode *assign_impl(CTok **rest, CTok *t) {
  CNode *node = conditional(&t, t);
  static const struct {
    const char *op;
    CNodeKind kind;
  } ops[] = {{"+=", ND_ADD},     {"-=", ND_SUB},    {"*=", ND_MUL},    {"/=", ND_DIV},
             {"%=", ND_MOD},     {"<<=", ND_SHL},   {">>=", ND_SHR},   {"&=", ND_BITAND},
             {"|=", ND_BITOR},   {"^=", ND_BITXOR}};
  if (c17_equal(t, "=")) {
    CTok *op = t;
    CNode *n = new_binary(ND_ASSIGN, node, assign(rest, t->next), op);
    n->op = (CNodeKind)0;
    return n;
  }
  for (size_t i = 0; i < sizeof(ops) / sizeof(*ops); i++) {
    if (c17_equal(t, ops[i].op)) {
      CTok *op = t;
      CNode *n = new_binary(ND_ASSIGN, node, assign(rest, t->next), op);
      n->op = ops[i].kind;
      return n;
    }
  }
  *rest = t;
  return node;
}

static CNode *assign(CTok **rest, CTok *t) {
  if (g_nesting >= C17_MAX_NESTING) {
    CTok *end = nesting_overflow(t);
    *rest = end;
    return new_num(0, end);
  }
  g_nesting++;
  CNode *r = assign_impl(rest, t);
  g_nesting--;
  return r;
}

static CNode *logor(CTok **rest, CTok *t);

static CNode *conditional(CTok **rest, CTok *t) {
  CNode *cond = logor(&t, t);
  if (!c17_equal(t, "?")) {
    *rest = t;
    return cond;
  }
  CNode *n = new_node(ND_COND, t);
  n->cond = cond;
  if (c17_equal(t->next, ":")) {
    c17_error_tok(t->next, DIAG_UNSUPPORTED_FEATURE, "the GNU '?:' operator with an omitted operand is not supported");
    n->then = cond;
    t = t->next;
  } else {
    n->then = expr(&t, t->next);
  }
  t = skip(t, ":");
  n->els = conditional(rest, t);
  return n;
}

typedef struct BinOp {
  const char *op;
  CNodeKind kind;
  bool swap;
} BinOp;

static const BinOp *find_op(CTok *t, const BinOp *ops, size_t n) {
  if (t->kind != CT_PUNCT) return NULL;
  for (size_t i = 0; i < n; i++) {
    if (strcmp(t->text, ops[i].op) == 0) return &ops[i];
  }
  return NULL;
}

/* binary levels from lowest to highest precedence */
static const BinOp L_LOGOR[] = {{"||", ND_LOGOR, false}};
static const BinOp L_LOGAND[] = {{"&&", ND_LOGAND, false}};
static const BinOp L_BITOR[] = {{"|", ND_BITOR, false}};
static const BinOp L_BITXOR[] = {{"^", ND_BITXOR, false}};
static const BinOp L_BITAND[] = {{"&", ND_BITAND, false}};
static const BinOp L_EQ[] = {{"==", ND_EQ, false}, {"!=", ND_NE, false}};
static const BinOp L_REL[] = {{"<", ND_LT, false}, {"<=", ND_LE, false}, {">", ND_LT, true}, {">=", ND_LE, true}};
static const BinOp L_SHIFT[] = {{"<<", ND_SHL, false}, {">>", ND_SHR, false}};
static const BinOp L_ADD[] = {{"+", ND_ADD, false}, {"-", ND_SUB, false}};
static const BinOp L_MUL[] = {{"*", ND_MUL, false}, {"/", ND_DIV, false}, {"%", ND_MOD, false}};

static const struct {
  const BinOp *ops;
  size_t n;
} LEVELS[] = {
    {L_LOGOR, 1}, {L_LOGAND, 1}, {L_BITOR, 1}, {L_BITXOR, 1}, {L_BITAND, 1},
    {L_EQ, 2},    {L_REL, 4},    {L_SHIFT, 2}, {L_ADD, 2},    {L_MUL, 3},
};
#define NLEVELS ((int)(sizeof(LEVELS) / sizeof(*LEVELS)))

static CNode *binary_level(CTok **rest, CTok *t, int level) {
  if (level >= NLEVELS) return cast(rest, t);
  CNode *node = binary_level(&t, t, level + 1);
  for (;;) {
    const BinOp *op = find_op(t, LEVELS[level].ops, LEVELS[level].n);
    if (!op) break;
    CTok *optok = t;
    CNode *rhs = binary_level(&t, t->next, level + 1);
    node = op->swap ? new_binary(op->kind, rhs, node, optok) : new_binary(op->kind, node, rhs, optok);
  }
  *rest = t;
  return node;
}

static CNode *logor(CTok **rest, CTok *t) { return binary_level(rest, t, 0); }

static CNode *cast_impl(CTok **rest, CTok *t) {
  if (c17_equal(t, "(") && is_typename(t->next)) {
    CTok *start = t;
    CType *ty = typename_(&t, t->next);
    t = skip(t, ")");
    if (c17_equal(t, "{")) {
      c17_error_tok(start, DIAG_UNSUPPORTED_FEATURE, "compound literals are not supported");
      init_list(rest, t);
      return new_num(0, start);
    }
    CNode *n = new_node(ND_CAST, start);
    n->lhs = cast(rest, t);
    n->ty = stored_type(ty);
    return n;
  }
  return unary(rest, t);
}

static CNode *cast(CTok **rest, CTok *t) {
  if (g_nesting >= C17_MAX_NESTING) {
    CTok *end = nesting_overflow(t);
    *rest = end;
    return new_num(0, end);
  }
  g_nesting++;
  CNode *r = cast_impl(rest, t);
  g_nesting--;
  return r;
}

static CNode *postfix(CTok **rest, CTok *t);

static CNode *fold_type_size(CTok *start, CType *ty, bool align) {
  ty = stored_type(ty);
  int64_t v;
  if (ty->kind == TY_FUNC || ty->kind == TY_VOID || ty->size < 0 ||
      ((ty->kind == TY_STRUCT || ty->kind == TY_UNION) && !ty->is_complete) ||
      (ty->kind == TY_ARRAY && ty->array_len < 0)) {
    c17_defer_semantic(start, DIAG_TYPE_ERROR, NULL, NULL, "invalid application of '%s' to type '%s'",
                       align ? "_Alignof" : "sizeof", ty_str(ty));
    v = 1;
  } else {
    v = align ? ty->align : ty->size;
  }
  CNode *n = new_num(v, start);
  n->ty = ty_ulong;
  return n;
}

static CNode *unary(CTok **rest, CTok *t) {
  if (c17_equal(t, "+")) return cast(rest, t->next);
  if (c17_equal(t, "-")) return new_unary(ND_NEG, cast(rest, t->next), t);
  if (c17_equal(t, "!")) return new_unary(ND_NOT, cast(rest, t->next), t);
  if (c17_equal(t, "~")) return new_unary(ND_BITNOT, cast(rest, t->next), t);
  if (c17_equal(t, "&")) return new_unary(ND_ADDR, cast(rest, t->next), t);
  if (c17_equal(t, "*")) return new_unary(ND_DEREF, cast(rest, t->next), t);
  if (c17_equal(t, "&&")) {
    c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "labels as values ('&&label') are not supported");
    return unary(rest, t->next);
  }
  if (c17_equal(t, "++")) return new_unary(ND_PREINC, unary(rest, t->next), t);
  if (c17_equal(t, "--")) return new_unary(ND_PREDEC, unary(rest, t->next), t);
  if (c17_equal(t, "sizeof")) {
    CTok *start = t;
    if (c17_equal(t->next, "(") && is_typename(t->next->next)) {
      CType *ty = typename_(&t, t->next->next);
      *rest = skip(t, ")");
      return fold_type_size(start, ty, false);
    }
    CNode *n = new_node(ND_SIZEOF_EXPR, start);
    n->lhs = unary(rest, t->next);
    return n;
  }
  if (c17_equal(t, "_Alignof")) {
    CTok *start = t;
    t = skip(t->next, "(");
    if (!is_typename(t)) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a type name in _Alignof");
      CNode *e = expr(&t, t);
      (void)e;
      *rest = skip(t, ")");
      return new_num(1, start);
    }
    CType *ty = typename_(&t, t);
    *rest = skip(t, ")");
    return fold_type_size(start, ty, true);
  }
  return postfix(rest, t);
}

static CNode *primary(CTok **rest, CTok *t);

static CNode *funcall(CTok **rest, CTok *t, CNode *callee) {
  CNode *n = new_node(ND_CALL, t);
  n->lhs = callee;
  if (callee->kind == ND_VAR) n->func_name = callee->name;
  t = t->next; /* '(' */
  CNode head = {0};
  CNode *cur = &head;
  while (!c17_equal(t, ")")) {
    if (cur != &head) {
      CTok *before = t;
      t = skip(t, ",");
      if (t == before) break;
    }
    if (t->kind == CT_EOF) break;
    cur = cur->next = assign(&t, t);
  }
  *rest = skip(t, ")");
  n->args = head.next;
  return n;
}

static CNode *postfix(CTok **rest, CTok *t) {
  if (c17_equal(t, "(") && is_typename(t->next)) {
    /* (type){...} reaches here only through cast(); keep a clear error */
  }
  CNode *node = primary(&t, t);
  for (;;) {
    if (c17_equal(t, "(")) {
      node = funcall(&t, t, node);
      continue;
    }
    if (c17_equal(t, "[")) {
      CTok *start = t;
      CNode *idx = expr(&t, t->next);
      t = skip(t, "]");
      node = new_binary(ND_INDEX, node, idx, start);
      continue;
    }
    if (c17_equal(t, ".") || c17_equal(t, "->")) {
      bool arrow = c17_equal(t, "->");
      CTok *optok = t;
      if (arrow) node = new_unary(ND_DEREF, node, optok);
      t = t->next;
      if (t->kind != CT_IDENT) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a member name after '%s'", optok->text);
        break;
      }
      CNode *m = new_node(ND_MEMBER, t);
      m->lhs = node;
      m->name = t->text;
      node = m;
      t = t->next;
      continue;
    }
    if (c17_equal(t, "++")) {
      node = new_unary(ND_POSTINC, node, t);
      t = t->next;
      continue;
    }
    if (c17_equal(t, "--")) {
      node = new_unary(ND_POSTDEC, node, t);
      t = t->next;
      continue;
    }
    break;
  }
  *rest = t;
  return node;
}

static CNode *primary(CTok **rest, CTok *t) {
  if (c17_equal(t, "(") && c17_equal(t->next, "{")) {
    c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "statement expressions are not supported");
    CNode *blk = compound_stmt(&t, t->next);
    (void)blk;
    *rest = skip(t, ")");
    return new_num(0, t);
  }
  if (c17_equal(t, "(")) {
    CNode *n = expr(&t, t->next);
    *rest = skip(t, ")");
    return n;
  }
  if (c17_equal(t, "_Generic")) {
    c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE, "_Generic selections are not supported");
    t = t->next;
    if (c17_equal(t, "(")) {
      int depth = 0;
      do {
        if (c17_equal(t, "(")) depth++;
        if (c17_equal(t, ")")) depth--;
        t = t->next;
      } while (depth > 0 && t->kind != CT_EOF);
    }
    *rest = t;
    return new_num(0, t);
  }
  if (t->kind == CT_IDENT) {
    if (strcmp(t->text, "__func__") == 0 || strcmp(t->text, "__FUNCTION__") == 0) {
      const char *fname = g_current_fn ? g_current_fn->name : "";
      CNode *n = new_node(ND_STR, t);
      n->str_len = (int)strlen(fname) + 1;
      n->str = c17_strdup(fname);
      n->ty = ty_array_of(ty_char, n->str_len);
      *rest = t->next;
      return n;
    }
    VarScope *vs = find_var_scope(t->text);
    if (vs && vs->var) {
      vs->var->is_used = true;
      *rest = t->next;
      return new_var_node(vs->var, t);
    }
    if (vs && vs->enum_const) {
      vs->enum_const->is_used = true;
      *rest = t->next;
      CNode *n = new_num(vs->enum_const->enum_val, t);
      return n;
    }
    if (vs && vs->type_def) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "unexpected type name '%s' in an expression", t->text);
      *rest = t->next;
      return new_num(0, t);
    }
    *rest = t->next;
    CNode *n = new_var_node(NULL, t); /* undeclared: reported by semantic analysis */
    return n;
  }
  if (t->kind == CT_NUM) {
    CNode *n = new_node(ND_NUM, t);
    n->ty = t->ty ? t->ty : ty_int;
    if (ty_is_flonum(n->ty)) n->fval = t->fval;
    else n->ival = t->ival;
    *rest = t->next;
    return n;
  }
  if (t->kind == CT_STR) {
    CNode *n = new_node(ND_STR, t);
    n->str = t->str;
    n->str_len = t->str_len;
    n->ty = t->ty ? t->ty : ty_array_of(ty_char, t->str_len);
    *rest = t->next;
    return n;
  }
  c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected an expression before '%s'", t->kind == CT_EOF ? "end of file" : t->text);
  *rest = t->kind == CT_EOF || c17_equal(t, ";") || c17_equal(t, "}") || c17_equal(t, ")") ? t : t->next;
  return new_num(0, t);
}

/* ----------------------------------------------------------- top level */

static CTok *sync_top(CTok *t) {
  t = sync_stmt(t);
  if (c17_equal(t, "}")) t = t->next;
  return t;
}

static CNode **g_ast_tail;

static void add_top(CNode *n) {
  *g_ast_tail = n;
  g_ast_tail = &n->next;
}

static void global_declaration(CTok **rest, CTok *t, CType *basety, VarAttr *attr) {
  int i = 0;
  while (!c17_equal(t, ";")) {
    if (t->kind == CT_EOF) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ';' at end of declaration");
      *rest = t;
      return;
    }
    if (i++ > 0) {
      if (!c17_equal(t, ",")) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ',' or ';' before '%s'", t->kind == CT_EOF ? "end of file" : t->text);
        *rest = sync_top(t);
        return;
      }
      t = t->next;
    }
    CType *ty = declarator(&t, t, basety);
    CTok *name = ty->name;
    if (!name) {
      c17_error_tok(ty->name_pos ? ty->name_pos : t, DIAG_SYNTAX_ERROR, "expected an identifier in declaration");
      *rest = sync_top(t);
      return;
    }
    if (attr->is_typedef) {
      declare_typedef(name, ty);
      continue;
    }
    if (ty->kind == TY_FUNC) {
      CObj *fn = declare_global(name, ty, attr, true);
      if (c17_equal(t, "{")) {
        if (i > 1) {
          c17_error_tok(t, DIAG_SYNTAX_ERROR, "function definition is not allowed in a declarator list");
        }
        CNode *def = function_definition(rest, t, ty, fn);
        if (def->tok && def->tok->from_main) add_top(def);
        return;
      }
      if (name->from_main) {
        CNode *n = new_node(ND_DECL, name);
        n->var = fn;
        n->func_ty = ty;
        add_top(n);
      }
      continue;
    }
    CObj *var = declare_global(name, stored_type(ty), attr, false);
    if (!attr->is_extern) {
      var->is_extern = false;
      var->is_definition = true;
    }
    CNode *init = NULL;
    if (consume(&t, t, "=")) {
      init = initializer(&t, t);
      if (var->init) {
        c17_defer_semantic(name, DIAG_NAME_ERROR, var->tok, "previous definition is here", "redefinition of '%s'",
                           name->text);
      }
      var->init = init;
      var->is_definition = true;
      fix_incomplete_array(var, init);
    }
    if (name->from_main) {
      CNode *n = new_node(ND_DECL, name);
      n->var = var;
      n->rhs = init;
      add_top(n);
    }
  }
  *rest = t->next;
}

CObj **c17_parse_symbols(int *count) {
  int n = 0;
  for (SymLink *l = g_symlinks; l; l = l->next) n++;
  CObj **arr = c17_alloc(sizeof(CObj *) * (size_t)(n + 1));
  int i = 0;
  for (SymLink *l = g_symlinks; l; l = l->next) arr[i++] = l->obj;
  *count = n;
  return arr;
}

CProgram *c17_parse(CTok *tok) {
  g_scope = NULL;
  g_scope_ids = 0;
  g_locals = NULL;
  g_globals = NULL;
  g_globals_tail = &g_globals;
  g_current_fn = NULL;
  g_current_switch = NULL;
  g_unique = 0;
  g_nesting = 0;
  g_nesting_reported = false;
  g_deferred = NULL;
  g_deferred_tail = &g_deferred;
  g_symlinks = NULL;
  g_symlink_tail = &g_symlinks;
  enter_scope();

  CProgram *prog = c17_alloc(sizeof(CProgram));
  CNode ast_head = {0};
  g_ast_tail = &ast_head.next;

  CTok *t = tok;
  while (t->kind != CT_EOF) {
    if (too_many_errors()) {
      c17_error_tok(t, DIAG_LIMIT_ERROR, "too many errors; parsing stopped");
      break;
    }
    if (c17_equal(t, ";")) {
      t = t->next;
      continue;
    }
    if (c17_equal(t, "_Static_assert")) {
      static_assert_decl(&t, t);
      continue;
    }
    if (!is_typename(t)) {
      if (t->kind == CT_IDENT && c17_equal(t->next, "(")) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR,
                      "type specifier missing for '%s' (implicit int is not allowed in C17)", t->text);
      } else {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a declaration before '%s'", t->text);
      }
      t = sync_top(t);
      continue;
    }
    VarAttr attr = {0};
    CType *basety = declspec(&t, t, &attr);
    if (c17_equal(t, ";")) {
      t = t->next;
      continue;
    }
    CTok *before = t;
    global_declaration(&t, t, basety, &attr);
    if (t == before) t = t->next;
  }
  prog->globals = g_globals;
  prog->ast_top = ast_head.next;
  return prog;
}
