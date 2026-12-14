/*
 * c17_lex.c — Extended C mode: memory helpers, diagnostics helpers and the
 * C17 tokenizer (phase 1: lexical analysis). Produces preprocessing tokens;
 * c17_convert_tokens() turns them into C tokens after preprocessing.
 */
#include "c17.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ memory */

typedef struct AllocNode {
  struct AllocNode *next;
} AllocNode;
static AllocNode *g_allocs;

void *c17_alloc(size_t n) {
  AllocNode *node = calloc(1, sizeof(AllocNode) + n + 16);
  if (!node) {
    fputs("cminorcc: out of memory\n", stderr);
    exit(1);
  }
  node->next = g_allocs;
  g_allocs = node;
  return (char *)node + sizeof(AllocNode);
}

void c17_free_all(void) {
  while (g_allocs) {
    AllocNode *n = g_allocs->next;
    free(g_allocs);
    g_allocs = n;
  }
}

char *c17_strndup(const char *s, size_t n) {
  char *p = c17_alloc(n + 1);
  memcpy(p, s, n);
  p[n] = '\0';
  return p;
}

char *c17_strdup(const char *s) { return c17_strndup(s, strlen(s)); }

static char *vfmt(const char *fmt, va_list ap) {
  va_list ap2;
  va_copy(ap2, ap);
  int n = vsnprintf(NULL, 0, fmt, ap2);
  va_end(ap2);
  char *p = c17_alloc((size_t)(n < 0 ? 0 : n) + 1);
  vsnprintf(p, (size_t)n + 1, fmt, ap);
  return p;
}

char *c17_fmt(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  char *p = vfmt(fmt, ap);
  va_end(ap);
  return p;
}

void c17_buf_putn(C17Buf *b, const char *s, size_t n) {
  if (b->len + n + 1 > b->cap) {
    size_t cap = b->cap ? b->cap : 256;
    while (cap < b->len + n + 1) {
      cap *= 2;
    }
    char *p = realloc(b->data, cap);
    if (!p) {
      exit(1);
    }
    b->data = p;
    b->cap = cap;
  }
  memcpy(b->data + b->len, s, n);
  b->len += n;
  b->data[b->len] = '\0';
}

void c17_buf_puts(C17Buf *b, const char *s) { c17_buf_putn(b, s, strlen(s)); }

void c17_buf_printf(C17Buf *b, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  char *p = vfmt(fmt, ap);
  va_end(ap);
  c17_buf_puts(b, p);
}

/* ------------------------------------------------------------- diagnostics */

C17Ctx *c17_ctx;

/* Report at the user-visible location: a token from a header reached through a
 * macro use is reported where the macro was used. */
static const CTok *user_loc(const CTok *tok) {
  const CTok *t = tok;
  while (t && !t->from_main && t->origin) {
    t = t->origin;
  }
  while (t && t->origin && t->origin->from_main && t->file != t->origin->file) {
    t = t->origin;
  }
  return t ? t : tok;
}

void c17_error_tok(const CTok *tok, DiagnosticCategory cat, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  char *msg = vfmt(fmt, ap);
  va_end(ap);
  const CTok *t = tok ? user_loc(tok) : NULL;
  diag_error(c17_ctx->bag, cat, msg, t ? t->file : c17_ctx->main_path, t ? t->line : 0, t ? t->col : 0);
  c17_ctx->error_count++;
}

/* -------------------------------------------------------------- tokenizer */

static const char *g_file;
static bool g_is_main;
static CTok *g_bad_tok_dummy;

static CTok *new_token(CTokKind kind, const char *start, const char *end, int line, int col) {
  CTok *t = c17_alloc(sizeof(CTok));
  t->kind = kind;
  t->text = c17_strndup(start, (size_t)(end - start));
  t->len = (int)(end - start);
  t->file = g_file;
  t->line = line;
  t->col = col;
  t->from_main = g_is_main;
  return t;
}

static void lex_error(int line, int col, DiagnosticCategory cat, const char *msg) {
  diag_error(c17_ctx->bag, cat, msg, g_file, line, col);
  c17_ctx->error_count++;
}

bool c17_equal(const CTok *tok, const char *s) {
  return tok && tok->kind != CT_EOF && tok->kind != CT_STR && strcmp(tok->text, s) == 0;
}

static int read_punct(const char *p) {
  static const char *kw[] = {"<<=", ">>=", "...", "%:%:", "==", "!=", "<=", ">=", "->", "+=", "-=",
                             "*=",  "/=",  "%=",  "&=",   "|=", "^=", "&&", "||", "++", "--", "<<",
                             ">>",  "##",  "<:",  ":>",   "<%", "%>", "%:"};
  for (size_t i = 0; i < sizeof(kw) / sizeof(*kw); i++) {
    size_t n = strlen(kw[i]);
    if (strncmp(p, kw[i], n) == 0) {
      return (int)n;
    }
  }
  return ispunct((unsigned char)*p) && *p != '@' && *p != '$' && *p != '`' && *p != '\\' ? 1 : 0;
}

static const char *digraph(const char *s) {
  if (!strcmp(s, "<:")) return "[";
  if (!strcmp(s, ":>")) return "]";
  if (!strcmp(s, "<%")) return "{";
  if (!strcmp(s, "%>")) return "}";
  if (!strcmp(s, "%:")) return "#";
  if (!strcmp(s, "%:%:")) return "##";
  return NULL;
}

static int from_hex(int c) {
  if ('0' <= c && c <= '9') return c - '0';
  if ('a' <= c && c <= 'f') return c - 'a' + 10;
  return c - 'A' + 10;
}

/* Decode one escape sequence after the backslash; *pp advances. */
static int read_escape(const char **pp, int line, int col) {
  const char *p = *pp;
  int c;
  if ('0' <= *p && *p <= '7') {
    c = *p++ - '0';
    if ('0' <= *p && *p <= '7') {
      c = (c << 3) + (*p++ - '0');
      if ('0' <= *p && *p <= '7') {
        c = (c << 3) + (*p++ - '0');
      }
    }
    *pp = p;
    return c;
  }
  if (*p == 'x') {
    p++;
    if (!isxdigit((unsigned char)*p)) {
      lex_error(line, col, DIAG_LEXICAL_ERROR, "invalid hex escape sequence");
      *pp = p;
      return 0;
    }
    c = 0;
    for (; isxdigit((unsigned char)*p); p++) {
      c = (c << 4) + from_hex(*p);
    }
    *pp = p;
    return c;
  }
  *pp = p + 1;
  switch (*p) {
  case 'a': return '\a';
  case 'b': return '\b';
  case 't': return '\t';
  case 'n': return '\n';
  case 'v': return '\v';
  case 'f': return '\f';
  case 'r': return '\r';
  case 'e': return 27;
  case '\\': case '\'': case '"': case '?': return *p;
  default:
    lex_error(line, col, DIAG_LEXICAL_ERROR, c17_fmt("unknown escape sequence '\\%c'", *p));
    return *p;
  }
}

static const char *string_literal_end(const char *p, int line, int col, bool *ok) {
  const char *start = p;
  for (; *p != '"'; p++) {
    if (*p == '\n' || *p == '\0') {
      lex_error(line, col, DIAG_LEXICAL_ERROR, "unterminated string literal");
      *ok = false;
      return p;
    }
    if (*p == '\\') {
      p++;
    }
  }
  (void)start;
  *ok = true;
  return p;
}

static CTok *read_string(const char *start, const char *quote, int line, int col) {
  bool ok;
  const char *end = string_literal_end(quote + 1, line, col, &ok);
  size_t cap = (size_t)(end - quote);
  char *buf = c17_alloc(cap + 1);
  int len = 0;
  for (const char *p = quote + 1; p < end;) {
    if (*p == '\\') {
      p++;
      buf[len++] = (char)read_escape(&p, line, col);
    } else {
      buf[len++] = *p++;
    }
  }
  CTok *t = new_token(CT_STR, start, ok ? end + 1 : end, line, col);
  t->str = buf;
  t->str_len = len + 1;
  t->ty = ty_array_of(ty_char, len + 1);
  return t;
}

static CTok *read_char(const char *start, const char *quote, int line, int col) {
  const char *p = quote + 1;
  if (*p == '\0' || *p == '\n' || *p == '\'') {
    lex_error(line, col, DIAG_LEXICAL_ERROR, *p == '\'' ? "empty character constant" : "unterminated character constant");
    CTok *t = new_token(CT_NUM, start, *p == '\'' ? p + 1 : p, line, col);
    t->ty = ty_int;
    t->is_char = true;
    return t;
  }
  int c;
  if (*p == '\\') {
    p++;
    c = read_escape(&p, line, col);
  } else {
    c = (unsigned char)*p++;
  }
  const char *end = strchr(p, '\'');
  const char *nl = strchr(p, '\n');
  if (!end || (nl && nl < end)) {
    lex_error(line, col, DIAG_LEXICAL_ERROR, "unterminated character constant");
    end = nl ? nl - 1 : p + strlen(p) - 1;
  } else if (end != p) {
    lex_error(line, col, DIAG_UNSUPPORTED_FEATURE, "multi-character character constants are not supported");
  }
  CTok *t = new_token(CT_NUM, start, end + 1, line, col);
  t->ival = (signed char)c; /* plain char is signed on x86-64 */
  t->ty = ty_int;
  t->is_char = true;
  return t;
}

static bool is_ident1(int c) { return isalpha(c) || c == '_'; }
static bool is_ident2(int c) { return isalnum(c) || c == '_'; }

/* Remove backslash-newline splices and CRLF, keeping line numbers stable by
 * re-emitting the removed newlines after the logical line. */
static char *canonicalize(const char *in) {
  size_t n = strlen(in);
  char *out = c17_alloc(n + 2);
  size_t j = 0;
  int pending = 0;
  for (size_t i = 0; i < n;) {
    if (in[i] == '\r' && in[i + 1] == '\n') {
      i++;
      continue;
    }
    if (in[i] == '\\' && in[i + 1] == '\n') {
      i += 2;
      pending++;
      continue;
    }
    if (in[i] == '\\' && in[i + 1] == '\r' && in[i + 2] == '\n') {
      i += 3;
      pending++;
      continue;
    }
    if (in[i] == '\n') {
      out[j++] = '\n';
      for (; pending > 0; pending--) {
        out[j++] = '\n';
      }
      i++;
      continue;
    }
    out[j++] = in[i++];
  }
  for (; pending > 0; pending--) {
    out[j++] = '\n';
  }
  if (j == 0 || out[j - 1] != '\n') {
    out[j++] = '\n';
  }
  out[j] = '\0';
  return out;
}

CTok *c17_tokenize(const char *file, const char *text, bool is_main) {
  g_file = file;
  g_is_main = is_main;
  (void)g_bad_tok_dummy;
  char *src = canonicalize(text);
  const char *p = src;
  const char *line_start = src;
  int line = 1;
  CTok head = {0};
  CTok *cur = &head;
  bool at_bol = true, has_space = false;

#define COL() ((int)(p - line_start) + 1)
  while (*p) {
    if (p[0] == '/' && p[1] == '/') {
      p += 2;
      while (*p && *p != '\n') p++;
      has_space = true;
      continue;
    }
    if (p[0] == '/' && p[1] == '*') {
      int sl = line, sc = COL();
      const char *q = p + 2;
      while (*q && !(q[0] == '*' && q[1] == '/')) {
        if (*q == '\n') {
          line++;
          line_start = q + 1;
        }
        q++;
      }
      if (!*q) {
        lex_error(sl, sc, DIAG_LEXICAL_ERROR, "unterminated comment");
        p = q;
        break;
      }
      p = q + 2;
      has_space = true;
      continue;
    }
    if (*p == '\n') {
      p++;
      line++;
      line_start = p;
      at_bol = true;
      has_space = false;
      continue;
    }
    if (isspace((unsigned char)*p)) {
      p++;
      has_space = true;
      continue;
    }
    int col = COL();
    CTok *t = NULL;
    if (isdigit((unsigned char)*p) || (*p == '.' && isdigit((unsigned char)p[1]))) {
      const char *q = p++;
      for (;;) {
        if (p[0] && p[1] && strchr("eEpP", p[0]) && strchr("+-", p[1])) {
          p += 2;
        } else if (is_ident2((unsigned char)*p) || *p == '.') {
          p++;
        } else {
          break;
        }
      }
      t = new_token(CT_PPNUM, q, p, line, col);
    } else if (*p == '"') {
      t = read_string(p, p, line, col);
      p += t->len;
    } else if (p[0] == 'u' && p[1] == '8' && p[2] == '"') {
      t = read_string(p, p + 2, line, col);
      p += t->len;
    } else if ((*p == 'L' || *p == 'u' || *p == 'U') && (p[1] == '"' || p[1] == '\'')) {
      lex_error(line, col, DIAG_UNSUPPORTED_FEATURE, "wide and Unicode character/string literals are not supported");
      t = p[1] == '"' ? read_string(p, p + 1, line, col) : read_char(p, p + 1, line, col);
      p += t->len;
    } else if (*p == '\'') {
      t = read_char(p, p, line, col);
      p += t->len;
    } else if (is_ident1((unsigned char)*p)) {
      const char *q = p;
      while (is_ident2((unsigned char)*p)) p++;
      t = new_token(CT_IDENT, q, p, line, col);
    } else {
      int n = read_punct(p);
      if (n == 0) {
        lex_error(line, col, DIAG_LEXICAL_ERROR, c17_fmt("unexpected character '%c'", *p));
        p++;
        continue;
      }
      t = new_token(CT_PUNCT, p, p + n, line, col);
      const char *d = digraph(t->text);
      if (d) {
        t->text = c17_strdup(d);
        t->len = (int)strlen(d);
      }
      p += n;
    }
    t->at_bol = at_bol;
    t->has_space = has_space;
    at_bol = has_space = false;
    cur = cur->next = t;
  }
#undef COL
  CTok *eof = new_token(CT_EOF, p, p, line, 1);
  eof->at_bol = true;
  cur->next = eof;
  return head.next;
}

/* --------------------------------------------- pp-number -> C constant */

static const char *KEYWORDS[] = {
    "auto",     "break",    "case",     "char",     "const",    "continue", "default",
    "do",       "double",   "else",     "enum",     "extern",   "float",    "for",
    "goto",     "if",       "inline",   "int",      "long",     "register", "restrict",
    "return",   "short",    "signed",   "sizeof",   "static",   "struct",   "switch",
    "typedef",  "union",    "unsigned", "void",     "volatile", "while",    "_Alignas",
    "_Alignof", "_Atomic",  "_Bool",    "_Complex", "_Generic", "_Imaginary", "_Noreturn",
    "_Static_assert", "_Thread_local", "__restrict", "__inline", "__attribute__"};

static bool is_keyword(const CTok *t) {
  for (size_t i = 0; i < sizeof(KEYWORDS) / sizeof(*KEYWORDS); i++) {
    if (strcmp(t->text, KEYWORDS[i]) == 0) {
      return true;
    }
  }
  return false;
}

static int strncasecmp_portable(const char *a, const char *b, size_t n) {
  for (size_t i = 0; i < n; i++) {
    int ca = tolower((unsigned char)a[i]), cb = tolower((unsigned char)b[i]);
    if (ca != cb || !ca) return ca - cb;
  }
  return 0;
}

static bool convert_int(CTok *t) {
  const char *p = t->text;
  int base = 10;
  if (!strncasecmp_portable(p, "0x", 2) && isxdigit((unsigned char)p[2])) {
    p += 2;
    base = 16;
  } else if (!strncasecmp_portable(p, "0b", 2) && (p[2] == '0' || p[2] == '1')) {
    p += 2;
    base = 2;
  } else if (*p == '0') {
    base = 8;
  }
  errno = 0;
  char *end;
  unsigned long long val = strtoull(p, &end, base);
  bool overflow = errno == ERANGE;
  bool l = false, u = false;
  int lcount = 0;
  const char *s = end;
  for (;;) {
    if (*s == 'u' || *s == 'U') {
      if (u) return false;
      u = true;
      s++;
    } else if ((s[0] == 'l' && s[1] == 'l') || (s[0] == 'L' && s[1] == 'L')) {
      if (lcount) return false;
      lcount = 2;
      s += 2;
    } else if (*s == 'l' || *s == 'L') {
      if (lcount) return false;
      lcount = 1;
      s++;
    } else {
      break;
    }
  }
  if (*s != '\0' || end == p) {
    return false;
  }
  if (overflow) {
    c17_error_tok(t, DIAG_LEXICAL_ERROR, "integer constant is too large");
  }
  l = lcount > 0;
  CType *ty;
  long long_max = ty_long->size == 8 ? 0x7fffffffffffffffLL : 0x7fffffffLL;
  unsigned long long ulong_max = ty_long->size == 8 ? 0xffffffffffffffffULL : 0xffffffffULL;
  if (base == 10) {
    if (lcount == 2) ty = u ? ty_ullong : ty_llong;
    else if (l) ty = u ? ty_ulong : (val <= (unsigned long long)long_max ? ty_long : ty_llong);
    else if (u) ty = val <= 0xffffffffULL ? ty_uint : ty_ulong;
    else if (val <= 0x7fffffffULL) ty = ty_int;
    else if (val <= (unsigned long long)long_max) ty = ty_long;
    else ty = ty_llong;
  } else {
    if (lcount == 2) ty = (u || val > 0x7fffffffffffffffULL) ? ty_ullong : ty_llong;
    else if (l) ty = (u || val > (unsigned long long)long_max) ? (val <= ulong_max ? ty_ulong : ty_ullong) : ty_long;
    else if (u) ty = val <= 0xffffffffULL ? ty_uint : ty_ulong;
    else if (val <= 0x7fffffffULL) ty = ty_int;
    else if (val <= 0xffffffffULL) ty = ty_uint;
    else if (val <= (unsigned long long)long_max) ty = ty_long;
    else ty = ty_ulong;
  }
  t->kind = CT_NUM;
  t->ival = (int64_t)val;
  t->ty = ty;
  return true;
}

static void convert_number(CTok *t) {
  if (convert_int(t)) {
    return;
  }
  char *end;
  double v = strtod(t->text, &end);
  CType *ty = ty_double;
  if (*end == 'f' || *end == 'F') {
    ty = ty_float;
    end++;
  } else if (*end == 'l' || *end == 'L') {
    end++; /* long double is treated as double (documented limitation) */
  }
  if (end == t->text || *end != '\0' || !(strchr(t->text, '.') || strpbrk(t->text, "eEpP"))) {
    c17_error_tok(t, DIAG_LEXICAL_ERROR, "invalid numeric constant '%s'", t->text);
    t->kind = CT_NUM;
    t->ty = ty_int;
    return;
  }
  t->kind = CT_NUM;
  t->fval = v;
  t->ty = ty;
}

void c17_convert_tokens(CTok *tok) {
  for (CTok *t = tok; t && t->kind != CT_EOF; t = t->next) {
    if (t->kind == CT_IDENT && is_keyword(t)) {
      t->kind = CT_KEYWORD;
    } else if (t->kind == CT_PPNUM) {
      convert_number(t);
    }
  }
}
