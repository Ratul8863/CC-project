/*
 * c17_pp.c — Extended C mode preprocessor (translation phases 3–4).
 *
 * Supports #include of the bundled standard headers, object-like and
 * function-like macros (with #, ## and __VA_ARGS__), #undef, conditional
 * inclusion (#if/#ifdef/#ifndef/#elif/#else/#endif with defined()), #error,
 * #pragma once (other pragmas ignored) and the predefined macros. Macro
 * expansion uses hidesets, so recursive macros terminate.
 *
 * The online compiler compiles exactly one user file, so "file.h" includes of
 * user headers are rejected with a diagnostic.
 */
#include "c17.h"

#include <stdlib.h>
#include <string.h>

typedef struct CHideset {
  struct CHideset *next;
  char *name;
} CHideset;

typedef struct MacroParam {
  struct MacroParam *next;
  char *name;
} MacroParam;

typedef struct Macro {
  struct Macro *next;
  char *name;
  bool is_objlike;
  MacroParam *params;
  bool is_variadic;
  CTok *body;
  bool deleted;
  int builtin; /* 1 = __LINE__, 2 = __FILE__ */
} Macro;

typedef struct MacroArg {
  struct MacroArg *next;
  char *name;
  CTok *tok;
} MacroArg;

typedef struct CondIncl {
  struct CondIncl *next;
  enum { IN_THEN, IN_ELIF, IN_ELSE } ctx;
  CTok *tok;
  bool included;
} CondIncl;

static Macro *g_macros;
static CondIncl *g_cond;
static int g_include_depth;
static char **g_once_files;
static int g_once_count;

/* ---------------------------------------------------------------- helpers */

static bool is_hash(CTok *t) { return t->at_bol && c17_equal(t, "#"); }

static CTok *copy_token(CTok *t) {
  CTok *c = c17_alloc(sizeof(CTok));
  *c = *t;
  c->next = NULL;
  return c;
}

static CTok *new_eof(CTok *t) {
  CTok *c = copy_token(t);
  c->kind = CT_EOF;
  c->len = 0;
  c->text = "";
  return c;
}

static CTok *append(CTok *a, CTok *b) {
  if (!a || a->kind == CT_EOF) {
    return b;
  }
  CTok head = {0};
  CTok *cur = &head;
  for (; a && a->kind != CT_EOF; a = a->next) {
    cur = cur->next = copy_token(a);
  }
  cur->next = b;
  return head.next;
}

static CTok *skip_line(CTok *t) {
  if (t->at_bol) {
    return t;
  }
  bool warned = false;
  while (!t->at_bol) {
    if (!warned) {
      warned = true; /* extra tokens after a directive are ignored */
    }
    t = t->next;
  }
  return t;
}

static CTok *copy_line(CTok **rest, CTok *t) {
  CTok head = {0};
  CTok *cur = &head;
  for (; !t->at_bol; t = t->next) {
    cur = cur->next = copy_token(t);
  }
  cur->next = new_eof(t);
  *rest = t;
  return head.next;
}

/* -------------------------------------------------------------- hidesets */

static CHideset *hs_new(char *name) {
  CHideset *h = c17_alloc(sizeof(CHideset));
  h->name = name;
  return h;
}

static bool hs_contains(CHideset *hs, const char *s) {
  for (; hs; hs = hs->next) {
    if (strcmp(hs->name, s) == 0) {
      return true;
    }
  }
  return false;
}

static CHideset *hs_union(CHideset *a, CHideset *b) {
  CHideset head = {0};
  CHideset *cur = &head;
  for (; a; a = a->next) {
    cur = cur->next = hs_new(a->name);
  }
  cur->next = b;
  return head.next;
}

static CHideset *hs_intersection(CHideset *a, CHideset *b) {
  CHideset head = {0};
  CHideset *cur = &head;
  for (; a; a = a->next) {
    if (hs_contains(b, a->name)) {
      cur = cur->next = hs_new(a->name);
    }
  }
  return head.next;
}

static CTok *add_hideset(CTok *t, CHideset *hs) {
  CTok head = {0};
  CTok *cur = &head;
  for (; t; t = t->next) {
    CTok *c = copy_token(t);
    c->hideset = hs_union(c->hideset, hs);
    cur = cur->next = c;
  }
  return head.next;
}

/* ---------------------------------------------------------------- macros */

static Macro *find_macro(CTok *t) {
  if (t->kind != CT_IDENT) {
    return NULL;
  }
  for (Macro *m = g_macros; m; m = m->next) {
    if (strcmp(m->name, t->text) == 0) {
      return m->deleted ? NULL : m;
    }
  }
  return NULL;
}

static Macro *add_macro(const char *name, bool objlike, CTok *body) {
  Macro *m = c17_alloc(sizeof(Macro));
  m->next = g_macros;
  m->name = c17_strdup(name);
  m->is_objlike = objlike;
  m->body = body;
  g_macros = m;
  return m;
}

static void define_text(const char *name, const char *value) {
  CTok *body = c17_tokenize("<built-in>", value, false);
  add_macro(name, true, body);
}

static MacroParam *read_macro_params(CTok **rest, CTok *t, bool *variadic) {
  MacroParam head = {0};
  MacroParam *cur = &head;
  while (!c17_equal(t, ")")) {
    if (cur != &head) {
      if (!c17_equal(t, ",")) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ',' in macro parameter list");
        break;
      }
      t = t->next;
    }
    if (c17_equal(t, "...")) {
      *variadic = true;
      t = t->next;
      if (!c17_equal(t, ")")) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ')' after '...'");
      }
      break;
    }
    if (t->kind != CT_IDENT) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected a macro parameter name");
      break;
    }
    MacroParam *p = c17_alloc(sizeof(MacroParam));
    p->name = t->text;
    cur = cur->next = p;
    t = t->next;
  }
  while (!c17_equal(t, ")") && !t->at_bol) {
    t = t->next;
  }
  *rest = c17_equal(t, ")") ? t->next : t;
  return head.next;
}

static void read_macro_definition(CTok **rest, CTok *t) {
  if (t->kind != CT_IDENT) {
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "macro name must be an identifier");
    *rest = skip_line(t);
    return;
  }
  char *name = t->text;
  t = t->next;
  if (!t->has_space && c17_equal(t, "(")) {
    bool variadic = false;
    MacroParam *params = read_macro_params(&t, t->next, &variadic);
    Macro *m = add_macro(name, false, copy_line(rest, t));
    m->params = params;
    m->is_variadic = variadic;
  } else {
    add_macro(name, true, copy_line(rest, t));
  }
}

static MacroArg *read_macro_arg_one(CTok **rest, CTok *t, bool read_rest) {
  CTok head = {0};
  CTok *cur = &head;
  int level = 0;
  for (;;) {
    if (level == 0 && c17_equal(t, ")")) break;
    if (level == 0 && !read_rest && c17_equal(t, ",")) break;
    if (t->kind == CT_EOF) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "unterminated macro argument list");
      break;
    }
    if (c17_equal(t, "(")) level++;
    else if (c17_equal(t, ")")) level--;
    cur = cur->next = copy_token(t);
    t = t->next;
  }
  cur->next = new_eof(t);
  MacroArg *arg = c17_alloc(sizeof(MacroArg));
  arg->tok = head.next;
  *rest = t;
  return arg;
}

static MacroArg *read_macro_args(CTok **rest, CTok *t, MacroParam *params, bool variadic) {
  CTok *start = t;
  t = t->next->next; /* skip name and '(' */
  MacroArg head = {0};
  MacroArg *cur = &head;
  MacroParam *pp = params;
  for (; pp; pp = pp->next) {
    if (cur != &head) {
      if (!c17_equal(t, ",")) {
        c17_error_tok(start, DIAG_SYNTAX_ERROR, "too few arguments to function-like macro '%s'", start->text);
        break;
      }
      t = t->next;
    }
    cur = cur->next = read_macro_arg_one(&t, t, false);
    cur->name = pp->name;
  }
  if (variadic) {
    MacroArg *arg;
    if (c17_equal(t, ")")) {
      arg = c17_alloc(sizeof(MacroArg));
      arg->tok = new_eof(t);
    } else {
      if (pp != params) {
        if (!c17_equal(t, ",")) {
          c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected ','");
        } else {
          t = t->next;
        }
      }
      arg = read_macro_arg_one(&t, t, true);
    }
    arg->name = "__VA_ARGS__";
    cur = cur->next = arg;
  } else if (!pp && !c17_equal(t, ")")) {
    c17_error_tok(start, DIAG_SYNTAX_ERROR, "too many arguments to function-like macro '%s'", start->text);
    int level = 0;
    while (t->kind != CT_EOF && !(level == 0 && c17_equal(t, ")"))) {
      if (c17_equal(t, "(")) level++;
      if (c17_equal(t, ")")) level--;
      t = t->next;
    }
  }
  if (!c17_equal(t, ")")) {
    c17_error_tok(start, DIAG_SYNTAX_ERROR, "unterminated macro argument list");
    *rest = t;
    return head.next;
  }
  *rest = t; /* points at ')' */
  return head.next;
}

static MacroArg *find_arg(MacroArg *args, CTok *t) {
  for (MacroArg *a = args; a; a = a->next) {
    if (t->kind == CT_IDENT && strcmp(a->name, t->text) == 0) {
      return a;
    }
  }
  return NULL;
}

static char *join_tokens(CTok *t, CTok *end) {
  C17Buf b = {0};
  for (; t && t != end && t->kind != CT_EOF; t = t->next) {
    if (b.len && t->has_space) {
      c17_buf_puts(&b, " ");
    }
    c17_buf_putn(&b, t->text, (size_t)t->len);
  }
  char *s = c17_strdup(b.data ? b.data : "");
  free(b.data);
  return s;
}

static CTok *stringize(CTok *hash, CTok *arg) {
  char *s = join_tokens(arg, NULL);
  C17Buf b = {0};
  c17_buf_puts(&b, "\"");
  for (char *p = s; *p; p++) {
    if (*p == '\\' || *p == '"') {
      c17_buf_puts(&b, "\\");
    }
    c17_buf_putn(&b, p, 1);
  }
  c17_buf_puts(&b, "\"");
  CTok *t = c17_tokenize(hash->file, b.data, hash->from_main);
  free(b.data);
  t->line = hash->line;
  t->col = hash->col;
  t->next = NULL;
  return t;
}

static CTok *paste(CTok *lhs, CTok *rhs) {
  char *s = c17_fmt("%.*s%.*s", lhs->len, lhs->text, rhs->len, rhs->text);
  CTok *t = c17_tokenize(lhs->file, s, lhs->from_main);
  if (t->next->kind != CT_EOF) {
    c17_error_tok(lhs, DIAG_SYNTAX_ERROR, "pasting forms '%s', an invalid token", s);
  }
  t->line = lhs->line;
  t->col = lhs->col;
  t->next = NULL;
  return t;
}

static CTok *preprocess2(CTok *t);

static CTok *subst(CTok *t, MacroArg *args) {
  CTok head = {0};
  CTok *cur = &head;
  while (t->kind != CT_EOF) {
    if (c17_equal(t, "#")) {
      MacroArg *a = find_arg(args, t->next);
      if (!a) {
        c17_error_tok(t->next, DIAG_SYNTAX_ERROR, "'#' is not followed by a macro parameter");
        t = t->next;
        continue;
      }
      cur = cur->next = stringize(t, a->tok);
      t = t->next->next;
      continue;
    }
    if (c17_equal(t, "##")) {
      if (cur == &head) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "'##' cannot appear at either end of a macro expansion");
        t = t->next;
        continue;
      }
      if (t->next->kind == CT_EOF) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "'##' cannot appear at either end of a macro expansion");
        t = t->next;
        continue;
      }
      MacroArg *a = find_arg(args, t->next);
      if (a) {
        if (a->tok->kind != CT_EOF) {
          *cur = *paste(cur, a->tok);
          for (CTok *x = a->tok->next; x->kind != CT_EOF; x = x->next) {
            cur = cur->next = copy_token(x);
          }
        }
        t = t->next->next;
        continue;
      }
      *cur = *paste(cur, t->next);
      t = t->next->next;
      continue;
    }
    MacroArg *a = find_arg(args, t);
    if (a && c17_equal(t->next, "##")) {
      CTok *rhs = t->next->next;
      if (a->tok->kind == CT_EOF) {
        MacroArg *a2 = find_arg(args, rhs);
        if (a2) {
          for (CTok *x = a2->tok; x->kind != CT_EOF; x = x->next) {
            cur = cur->next = copy_token(x);
          }
        } else {
          cur = cur->next = copy_token(rhs);
        }
        t = rhs->next;
        continue;
      }
      for (CTok *x = a->tok; x->kind != CT_EOF; x = x->next) {
        cur = cur->next = copy_token(x);
      }
      t = t->next;
      continue;
    }
    if (a) {
      CTok *expanded = preprocess2(append(a->tok, new_eof(a->tok)));
      for (CTok *x = expanded; x->kind != CT_EOF; x = x->next) {
        cur = cur->next = copy_token(x);
      }
      t = t->next;
      continue;
    }
    cur = cur->next = copy_token(t);
    t = t->next;
  }
  cur->next = t;
  return head.next;
}

/* Re-locate expanded tokens at the macro use so diagnostics and dumps point there. */
static CTok *relocate(CTok *body, CTok *use) {
  for (CTok *t = body; t && t->kind != CT_EOF; t = t->next) {
    t->origin = use;
    t->file = use->file;
    t->line = use->line;
    t->col = use->col;
    t->from_main = use->from_main;
  }
  return body;
}

static bool expand_macro(CTok **rest, CTok *t) {
  if (hs_contains(t->hideset, t->text)) {
    return false;
  }
  Macro *m = find_macro(t);
  if (!m) {
    return false;
  }
  if (m->builtin) {
    CTok *nt;
    if (m->builtin == 1) {
      const CTok *u = t->origin ? t->origin : t;
      nt = c17_tokenize(t->file, c17_fmt("%d", u->line), t->from_main);
    } else {
      nt = c17_tokenize(t->file, c17_fmt("\"%s\"", t->file), t->from_main);
    }
    nt->line = t->line;
    nt->col = t->col;
    nt->at_bol = t->at_bol;
    nt->has_space = t->has_space;
    nt->next = t->next;
    *rest = nt;
    return true;
  }
  if (m->is_objlike) {
    CHideset *hs = hs_union(t->hideset, hs_new(m->name));
    CTok *body = add_hideset(m->body, hs);
    relocate(body, t);
    *rest = append(body, t->next);
    if (*rest != t->next) {
      (*rest)->at_bol = t->at_bol;
      (*rest)->has_space = t->has_space;
    }
    return true;
  }
  if (!c17_equal(t->next, "(")) {
    return false;
  }
  CTok *macro_tok = t;
  MacroArg *args = read_macro_args(&t, t, m->params, m->is_variadic);
  CTok *rparen = t;
  CHideset *hs = hs_intersection(macro_tok->hideset, rparen->hideset);
  hs = hs_union(hs, hs_new(m->name));
  CTok *body = subst(m->body, args);
  body = add_hideset(body, hs);
  relocate(body, macro_tok);
  *rest = append(body, rparen->next);
  if (*rest != rparen->next) {
    (*rest)->at_bol = macro_tok->at_bol;
    (*rest)->has_space = macro_tok->has_space;
  }
  return true;
}

/* ------------------------------------------------------------ #if expr */

typedef struct PPExpr {
  CTok *t;
  bool err;
} PPExpr;

/* C17 6.10.1p4: in #if every signed integer type acts as intmax_t and every
   unsigned one as uintmax_t, and the usual arithmetic conversions apply, so
   "-1 > 0u" is true. A value carries its signedness for that reason. */
typedef struct PPVal {
  uint64_t v;
  bool u;
} PPVal;

static PPVal ppv(int64_t v) { return (PPVal){(uint64_t)v, false}; }

static PPVal ppe_cond(PPExpr *e);

static PPVal ppe_primary(PPExpr *e) {
  CTok *t = e->t;
  if (c17_equal(t, "(")) {
    e->t = t->next;
    PPVal v = ppe_cond(e);
    if (!c17_equal(e->t, ")")) {
      c17_error_tok(e->t, DIAG_SYNTAX_ERROR, "expected ')' in #if expression");
      e->err = true;
    } else {
      e->t = e->t->next;
    }
    return v;
  }
  if (t->kind == CT_PPNUM || t->kind == CT_NUM) {
    if (t->kind == CT_PPNUM) {
      c17_convert_tokens(t);
    }
    if (t->ty && ty_is_flonum(t->ty)) {
      c17_error_tok(t, DIAG_SYNTAX_ERROR, "floating constant in #if expression");
      e->err = true;
    }
    e->t = t->next;
    PPVal v = {(uint64_t)t->ival, t->ty && !t->is_char && t->ty->is_unsigned};
    return v;
  }
  if (t->kind == CT_IDENT || t->kind == CT_KEYWORD) {
    e->t = t->next; /* identifiers remaining after expansion are 0 */
    return ppv(0);
  }
  c17_error_tok(t, DIAG_SYNTAX_ERROR, "invalid token '%s' in #if expression", t->kind == CT_EOF ? "end of line" : t->text);
  e->err = true;
  e->t = t->kind == CT_EOF ? t : t->next;
  return ppv(0);
}

static PPVal ppe_unary(PPExpr *e) {
  if (c17_equal(e->t, "+")) { e->t = e->t->next; return ppe_unary(e); }
  if (c17_equal(e->t, "-")) { e->t = e->t->next; PPVal x = ppe_unary(e); x.v = 0 - x.v; return x; }
  if (c17_equal(e->t, "!")) { e->t = e->t->next; PPVal x = ppe_unary(e); return ppv(x.v == 0); }
  if (c17_equal(e->t, "~")) { e->t = e->t->next; PPVal x = ppe_unary(e); x.v = ~x.v; return x; }
  return ppe_primary(e);
}

static int prec_of(CTok *t) {
  static const struct { const char *op; int prec; } ops[] = {
      {"*", 10}, {"/", 10}, {"%", 10}, {"+", 9},  {"-", 9},  {"<<", 8}, {">>", 8}, {"<", 7},
      {"<=", 7}, {">", 7},  {">=", 7}, {"==", 6}, {"!=", 6}, {"&", 5},  {"^", 4},  {"|", 3},
      {"&&", 2}, {"||", 1}};
  if (t->kind != CT_PUNCT) return 0;
  for (size_t i = 0; i < sizeof(ops) / sizeof(*ops); i++) {
    if (strcmp(t->text, ops[i].op) == 0) return ops[i].prec;
  }
  return 0;
}

static PPVal ppe_binary(PPExpr *e, int min_prec) {
  PPVal lhs = ppe_unary(e);
  for (;;) {
    CTok *op = e->t;
    int prec = prec_of(op);
    if (prec == 0 || prec < min_prec) return lhs;
    e->t = op->next;
    PPVal rhs = ppe_binary(e, prec + 1);
    const char *s = op->text;
    bool u = lhs.u || rhs.u; /* usual arithmetic conversions */
    uint64_t a = lhs.v, b = rhs.v;
    int64_t sa = (int64_t)a, sb = (int64_t)b;
    if (!strcmp(s, "<<")) { lhs.v = a << (b & 63); continue; }
    if (!strcmp(s, ">>")) { lhs.v = lhs.u ? a >> (b & 63) : (uint64_t)(sa >> (b & 63)); continue; }
    if (!strcmp(s, "&&")) { lhs = ppv(a && b); continue; }
    if (!strcmp(s, "||")) { lhs = ppv(a || b); continue; }
    if (!strcmp(s, "<")) { lhs = ppv(u ? a < b : sa < sb); continue; }
    if (!strcmp(s, "<=")) { lhs = ppv(u ? a <= b : sa <= sb); continue; }
    if (!strcmp(s, ">")) { lhs = ppv(u ? a > b : sa > sb); continue; }
    if (!strcmp(s, ">=")) { lhs = ppv(u ? a >= b : sa >= sb); continue; }
    if (!strcmp(s, "==")) { lhs = ppv(a == b); continue; }
    if (!strcmp(s, "!=")) { lhs = ppv(a != b); continue; }
    lhs.u = u;
    if (!strcmp(s, "*")) lhs.v = a * b;
    else if (!strcmp(s, "/") || !strcmp(s, "%")) {
      if (b == 0) {
        c17_error_tok(op, DIAG_SYNTAX_ERROR, "division by zero in #if expression");
        e->err = true;
        lhs.v = 0;
      } else if (u) {
        lhs.v = !strcmp(s, "/") ? a / b : a % b;
      } else if (sb == -1) {
        lhs.v = !strcmp(s, "/") ? 0 - a : 0; /* avoid INT64_MIN / -1 trapping on the host */
      } else {
        lhs.v = (uint64_t)(!strcmp(s, "/") ? sa / sb : sa % sb);
      }
    } else if (!strcmp(s, "+")) lhs.v = a + b;
    else if (!strcmp(s, "-")) lhs.v = a - b;
    else if (!strcmp(s, "&")) lhs.v = a & b;
    else if (!strcmp(s, "^")) lhs.v = a ^ b;
    else if (!strcmp(s, "|")) lhs.v = a | b;
  }
}

static PPVal ppe_cond(PPExpr *e) {
  PPVal c = ppe_binary(e, 1);
  if (c17_equal(e->t, "?")) {
    e->t = e->t->next;
    PPVal a = ppe_cond(e);
    if (!c17_equal(e->t, ":")) {
      c17_error_tok(e->t, DIAG_SYNTAX_ERROR, "expected ':' in #if expression");
      e->err = true;
      return ppv(0);
    }
    e->t = e->t->next;
    PPVal b = ppe_cond(e);
    PPVal r = c.v ? a : b;
    r.u = a.u || b.u;
    return r;
  }
  return c;
}

static CTok *read_const_expr(CTok **rest, CTok *t) {
  t = copy_line(rest, t);
  CTok head = {0};
  CTok *cur = &head;
  while (t->kind != CT_EOF) {
    if (c17_equal(t, "defined")) {
      CTok *start = t;
      bool paren = c17_equal(t->next, "(");
      t = paren ? t->next->next : t->next;
      if (t->kind != CT_IDENT) {
        c17_error_tok(start, DIAG_SYNTAX_ERROR, "macro name must be an identifier");
      }
      CTok *n = copy_token(start);
      n->kind = CT_NUM;
      n->ty = ty_int;
      n->ival = find_macro(t) ? 1 : 0;
      cur = cur->next = n;
      t = t->next;
      if (paren) {
        if (!c17_equal(t, ")")) {
          c17_error_tok(start, DIAG_SYNTAX_ERROR, "expected ')' after defined");
        } else {
          t = t->next;
        }
      }
      continue;
    }
    cur = cur->next = t;
    t = t->next;
  }
  cur->next = t;
  return head.next;
}

static int64_t eval_const_expr(CTok **rest, CTok *t) {
  CTok *start = t;
  CTok *expr = read_const_expr(rest, t->next);
  expr = preprocess2(expr);
  if (expr->kind == CT_EOF) {
    c17_error_tok(start, DIAG_SYNTAX_ERROR, "#%s with no expression", start->text);
    return 0;
  }
  for (CTok *x = expr; x->kind != CT_EOF; x = x->next) {
    if (x->kind == CT_PPNUM) {
      CTok *saved = x->next;
      x->next = NULL;
      c17_convert_tokens(x);
      x->next = saved;
    }
  }
  PPExpr e = {expr, false};
  PPVal v = ppe_cond(&e);
  if (!e.err && e.t->kind != CT_EOF) {
    c17_error_tok(e.t, DIAG_SYNTAX_ERROR, "extra tokens in #if expression");
  }
  return v.v != 0;
}

static CondIncl *push_cond(CTok *t, bool included) {
  CondIncl *ci = c17_alloc(sizeof(CondIncl));
  ci->next = g_cond;
  ci->ctx = IN_THEN;
  ci->tok = t;
  ci->included = included;
  g_cond = ci;
  return ci;
}

static CTok *skip_cond_incl2(CTok *t) {
  while (t->kind != CT_EOF) {
    if (is_hash(t) && (c17_equal(t->next, "if") || c17_equal(t->next, "ifdef") || c17_equal(t->next, "ifndef"))) {
      t = skip_cond_incl2(t->next->next);
      continue;
    }
    if (is_hash(t) && c17_equal(t->next, "endif")) {
      return t->next->next;
    }
    t = t->next;
  }
  return t;
}

static CTok *skip_cond_incl(CTok *t) {
  while (t->kind != CT_EOF) {
    if (is_hash(t) && (c17_equal(t->next, "if") || c17_equal(t->next, "ifdef") || c17_equal(t->next, "ifndef"))) {
      t = skip_cond_incl2(t->next->next);
      continue;
    }
    if (is_hash(t) && (c17_equal(t->next, "elif") || c17_equal(t->next, "else") || c17_equal(t->next, "endif"))) {
      break;
    }
    t = t->next;
  }
  return t;
}

/* -------------------------------------------------------------- #include */

static bool once_seen(const char *file) {
  for (int i = 0; i < g_once_count; i++) {
    if (strcmp(g_once_files[i], file) == 0) return true;
  }
  return false;
}

/* where each bundled header was first included from (for diagnostics) */
static struct { const char *file; const CTok *site; } g_incl_sites[64];
static int g_incl_site_count;

static bool include_site_known(const char *file) {
  for (int i = 0; i < g_incl_site_count; i++) {
    if (strcmp(g_incl_sites[i].file, file) == 0) return true;
  }
  return false;
}

static const CTok *include_site(const char *file) {
  for (int i = 0; i < g_incl_site_count; i++) {
    if (strcmp(g_incl_sites[i].file, file) == 0) {
      const CTok *s = g_incl_sites[i].site;
      /* a header included from another header: walk up to the user's file */
      return s->from_main ? s : include_site(s->file);
    }
  }
  return NULL;
}

static CTok *include_header(CTok *t, const char *name, CTok *rest) {
  const char *text = c17_builtin_header(name);
  if (!text) {
    c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE,
                  "header <%s> is not available in Extended C mode (available: stdio.h stdlib.h string.h "
                  "ctype.h math.h stdbool.h stddef.h stdint.h limits.h assert.h time.h)",
                  name);
    return rest;
  }
  char *file = c17_fmt("<%s>", name);
  if (once_seen(file)) {
    return rest;
  }
  if (++g_include_depth > 64) {
    c17_error_tok(t, DIAG_LIMIT_ERROR, "#include nested too deeply");
    g_include_depth--;
    return rest;
  }
  if (g_incl_site_count < 64 && !include_site_known(file)) {
    g_incl_sites[g_incl_site_count].file = file;
    g_incl_sites[g_incl_site_count].site = t;
    g_incl_site_count++;
  }
  CTok *tok = c17_tokenize(file, text, false);
  g_include_depth--;
  return append(tok, rest);
}

static CTok *read_include(CTok **rest, CTok *t, CTok *hash) {
  if (t->kind == CT_STR) {
    char *name = c17_strndup(t->str, (size_t)(t->str_len - 1));
    *rest = skip_line(t->next);
    if (c17_builtin_header(name)) {
      return include_header(hash, name, *rest);
    }
    c17_error_tok(t, DIAG_UNSUPPORTED_FEATURE,
                  "#include \"%s\": the online compiler builds a single source file; user header files are not available",
                  name);
    return *rest;
  }
  if (c17_equal(t, "<")) {
    CTok *start = t;
    for (; !c17_equal(t, ">"); t = t->next) {
      if (t->at_bol || t->kind == CT_EOF) {
        c17_error_tok(start, DIAG_SYNTAX_ERROR, "expected '>' in #include");
        *rest = t;
        return t;
      }
    }
    char *name = join_tokens(start->next, t);
    /* join_tokens inserts spaces where the source had them; header names have none */
    *rest = skip_line(t->next);
    return include_header(hash, name, *rest);
  }
  c17_error_tok(t, DIAG_SYNTAX_ERROR, "expected \"FILENAME\" or <FILENAME> after #include");
  *rest = skip_line(t);
  return *rest;
}

/* --------------------------------------------------------------- driver */

/* #line digit-sequence (C17 6.10.4): the next source line gets that number.
   Renumbering the remaining tokens of the same file makes __LINE__ and the
   diagnostics follow it. The '#line N "file"' form is not supported. */
static CTok *read_line_directive(CTok *t) {
  CTok *num = t->next;
  CTok *rest = skip_line(num);
  bool ok = !num->at_bol && num->kind == CT_PPNUM && num->len > 0 && num->len <= 10;
  for (int i = 0; ok && i < num->len; i++) ok = num->text[i] >= '0' && num->text[i] <= '9';
  long long n = ok ? strtoll(num->text, NULL, 10) : 0;
  if (!ok || n < 1 || n > 2147483647) {
    c17_error_tok(t, DIAG_SYNTAX_ERROR, "#line requires a line number between 1 and 2147483647");
    return rest;
  }
  if (!num->next->at_bol && num->next->kind != CT_EOF) {
    c17_error_tok(num->next, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
                  "#line with a file name is not supported; only '#line <number>' is");
    return rest;
  }
  long long delta = n - (t->line + 1);
  for (CTok *x = rest; x && x->kind != CT_EOF; x = x->next) {
    if (x->file != t->file) continue;
    long long l = x->line + delta;
    x->line = l > 2147483647LL ? 2147483647 : (int)l;
  }
  return rest;
}

static CTok *preprocess2(CTok *t) {
  CTok head = {0};
  CTok *cur = &head;
  while (t->kind != CT_EOF) {
    if (expand_macro(&t, t)) {
      continue;
    }
    if (!is_hash(t)) {
      cur = cur->next = t;
      t = t->next;
      continue;
    }
    CTok *hash = t;
    t = t->next;
    if (t->at_bol) {
      continue; /* null directive */
    }
    if (c17_equal(t, "include")) {
      t = read_include(&t, t->next, hash);
      continue;
    }
    if (c17_equal(t, "define")) {
      read_macro_definition(&t, t->next);
      continue;
    }
    if (c17_equal(t, "undef")) {
      t = t->next;
      if (t->kind != CT_IDENT) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "macro name must be an identifier");
      } else {
        Macro *m = add_macro(t->text, true, NULL);
        m->deleted = true;
      }
      t = skip_line(t->next);
      continue;
    }
    if (c17_equal(t, "if")) {
      int64_t v = eval_const_expr(&t, t);
      push_cond(hash, v != 0);
      if (!v) t = skip_cond_incl(t);
      continue;
    }
    if (c17_equal(t, "ifdef") || c17_equal(t, "ifndef")) {
      bool neg = c17_equal(t, "ifndef");
      CTok *name = t->next;
      if (name->kind != CT_IDENT) {
        c17_error_tok(name, DIAG_SYNTAX_ERROR, "macro name must be an identifier");
      }
      bool defined = find_macro(name) != NULL;
      bool inc = neg ? !defined : defined;
      push_cond(hash, inc);
      t = skip_line(name->next);
      if (!inc) t = skip_cond_incl(t);
      continue;
    }
    if (c17_equal(t, "elif")) {
      if (!g_cond || g_cond->ctx == IN_ELSE) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "#elif without matching #if");
        t = skip_line(t->next);
        continue;
      }
      g_cond->ctx = IN_ELIF;
      if (!g_cond->included) {
        int64_t v = eval_const_expr(&t, t);
        if (v) {
          g_cond->included = true;
        } else {
          t = skip_cond_incl(t);
        }
      } else {
        t = skip_cond_incl(skip_line(t->next));
      }
      continue;
    }
    if (c17_equal(t, "else")) {
      if (!g_cond || g_cond->ctx == IN_ELSE) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "#else without matching #if");
        t = skip_line(t->next);
        continue;
      }
      g_cond->ctx = IN_ELSE;
      t = skip_line(t->next);
      if (g_cond->included) {
        t = skip_cond_incl(t);
      }
      continue;
    }
    if (c17_equal(t, "endif")) {
      if (!g_cond) {
        c17_error_tok(t, DIAG_SYNTAX_ERROR, "#endif without matching #if");
      } else {
        g_cond = g_cond->next;
      }
      t = skip_line(t->next);
      continue;
    }
    if (c17_equal(t, "error")) {
      CTok *rest;
      /* the message is the rest of this line only (copy_line stops at the newline) */
      CTok *line = copy_line(&rest, t->next);
      char *msg = join_tokens(line, NULL);
      /* an #error inside a bundled header is reported at the user's #include */
      const CTok *where = hash->from_main ? hash : include_site(hash->file);
      c17_error_tok(where ? where : hash, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE, "#error %s", msg);
      t = rest;
      continue;
    }
    if (c17_equal(t, "warning")) {
      t = skip_line(t->next);
      continue;
    }
    if (c17_equal(t, "pragma")) {
      if (c17_equal(t->next, "once")) {
        g_once_files = realloc(g_once_files, sizeof(char *) * (size_t)(g_once_count + 1));
        g_once_files[g_once_count++] = (char *)t->file;
      }
      t = skip_line(t->next);
      continue;
    }
    if (c17_equal(t, "line")) {
      t = read_line_directive(t);
      continue;
    }
    c17_error_tok(t, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE, "invalid preprocessing directive #%s", t->text);
    t = skip_line(t->next);
  }
  cur->next = t;
  return head.next;
}

static void init_macros(void) {
  g_macros = NULL;
  g_cond = NULL;
  g_include_depth = 0;
  g_incl_site_count = 0;
  free(g_once_files);
  g_once_files = NULL;
  g_once_count = 0;
  define_text("__STDC__", "1");
  define_text("__STDC_VERSION__", "201710L");
  define_text("__STDC_HOSTED__", "1");
  define_text("__STDC_NO_ATOMICS__", "1");
  define_text("__STDC_NO_COMPLEX__", "1");
  define_text("__STDC_NO_THREADS__", "1");
  define_text("__STDC_NO_VLA__", "1");
  define_text("__CMINORCC__", "1");
  define_text("__x86_64__", "1");
  define_text("__x86_64", "1");
  define_text("__CHAR_BIT__", "8");
  define_text("__SIZEOF_INT__", "4");
  define_text("__SIZEOF_POINTER__", "8");
  define_text("__SIZEOF_LONG_LONG__", "8");
  define_text("__SIZEOF_DOUBLE__", "8");
#ifdef _WIN32
  define_text("_WIN32", "1");
  define_text("_WIN64", "1");
  define_text("__SIZEOF_LONG__", "4");
#else
  define_text("__linux__", "1");
  define_text("__linux", "1");
  define_text("__unix__", "1");
  define_text("__SIZEOF_LONG__", "8");
#endif
  /* Fixed values keep output deterministic for identical input (CM-NFR-004). */
  define_text("__DATE__", "\"Jan  1 1970\"");
  define_text("__TIME__", "\"00:00:00\"");
  add_macro("__LINE__", true, NULL)->builtin = 1;
  add_macro("__FILE__", true, NULL)->builtin = 2;
}

CTok *c17_preprocess(CTok *tok) {
  init_macros();
  CTok *t = preprocess2(tok);
  if (g_cond) {
    c17_error_tok(g_cond->tok, DIAG_SYNTAX_ERROR, "unterminated conditional directive");
  }
  c17_convert_tokens(t);
  /* adjacent string literal concatenation (translation phase 6) */
  for (CTok *x = t; x && x->kind != CT_EOF; x = x->next) {
    while (x->kind == CT_STR && x->next->kind == CT_STR) {
      CTok *y = x->next;
      int n = x->str_len - 1 + y->str_len;
      char *buf = c17_alloc((size_t)n);
      memcpy(buf, x->str, (size_t)(x->str_len - 1));
      memcpy(buf + x->str_len - 1, y->str, (size_t)y->str_len);
      x->str = buf;
      x->str_len = n;
      x->ty = ty_array_of(ty_char, n);
      x->text = c17_fmt("%s %s", x->text, y->text);
      x->len = (int)strlen(x->text);
      x->next = y->next;
    }
  }
  return t;
}
