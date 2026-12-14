/*
 * lexer_support.c — Handwritten C Minor lexer (primary token source for the
 * driver) plus Flex input helpers. Lab 02/03 style; SRS lexical rules.
 */
#define _POSIX_C_SOURCE 200809L

#include "lexer.h"

#include "compiler.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* yyin is provided by Flex (lex.yy.c). Declare only; do not define here. */
#ifndef CMINOR_USE_FLEX_BISON
FILE *yyin = NULL;
#endif

static void *xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p && n) abort();
  return p;
}

static char *xstrndup(const char *s, size_t n) {
  char *p = xmalloc(n + 1);
  memcpy(p, s, n);
  p[n] = '\0';
  return p;
}

void lexer_state_init(LexerState *state, const SourceFile *source, DiagnosticBag *bag) {
  state->source = source;
  state->bag = bag;
  state->tokens = NULL;
  state->token_count = 0;
  state->token_capacity = 0;
}

void lexer_state_free(LexerState *state) {
  if (!state) return;
  for (size_t i = 0; i < state->token_count; i++) {
    free((void *)state->tokens[i].lexeme);
  }
  free(state->tokens);
  state->tokens = NULL;
  state->token_count = 0;
  state->token_capacity = 0;
}

static void push_tok(LexerState *st, TokenKind kind, const char *lex, size_t len, int line, int col,
                     int end_col, int ival) {
  if (st->token_count >= CMINOR_MAX_TOKENS) {
    diag_error(st->bag, DIAG_LIMIT_ERROR, "token count exceeds 4000", st->source->path, line, col);
    return;
  }
  if (st->token_count == st->token_capacity) {
    size_t nc = st->token_capacity ? st->token_capacity * 2 : 64;
    Token *nt = realloc(st->tokens, nc * sizeof(Token));
    if (!nt) abort();
    st->tokens = nt;
    st->token_capacity = nc;
  }
  Token *t = &st->tokens[st->token_count++];
  t->kind = kind;
  t->lexeme = xstrndup(lex, len);
  t->line = line;
  t->col = col;
  t->end_col = end_col;
  t->path = st->source->path;
  t->int_value = ival;
}

typedef struct {
  const char *buf;
  size_t len;
  size_t i;
  int line;
  int col;
  int at_line_start;
  const char *path;
  DiagnosticBag *bag;
  LexerState *st;
} Scan;

static int peek(Scan *s, size_t n) {
  if (s->i + n >= s->len) return 0;
  return (unsigned char)s->buf[s->i + n];
}

static int adv(Scan *s) {
  if (s->i >= s->len) return 0;
  int ch = (unsigned char)s->buf[s->i++];
  if (ch == '\n') {
    s->line++;
    s->col = 1;
    s->at_line_start = 1;
  } else {
    s->col++;
  }
  return ch;
}

static const char *KW[] = {"int", "void", "if", "else", "while", "for", "break", "continue", "return", NULL};
static const TokenKind KW_KIND[] = {TOK_INT, TOK_VOID, TOK_IF, TOK_ELSE, TOK_WHILE, TOK_FOR, TOK_BREAK,
                                    TOK_CONTINUE, TOK_RETURN};

static int is_reserved_c23(const char *id) {
  static const char *R[] = {
      "auto", "bool", "char", "const", "default", "do", "double", "enum", "extern", "float",
      "goto", "inline", "long", "register", "restrict", "short", "signed", "sizeof", "static",
      "struct", "switch", "typedef", "union", "unsigned", "volatile", "case", "true", "false",
      "nullptr", "alignas", "alignof", "constexpr", "static_assert", "thread_local", "typeof",
      "typeof_unqual", "_Alignas", "_Alignof", "_Atomic", "_BitInt", "_Bool", "_Complex",
      "_Decimal128", "_Decimal32", "_Decimal64", "_Generic", "_Imaginary", "_Noreturn",
      "_Static_assert", "_Thread_local", NULL};
  for (int i = 0; R[i]; i++)
    if (strcmp(id, R[i]) == 0) return 1;
  return 0;
}

static int skip_ws_comments(Scan *s) {
  for (;;) {
    int ch = peek(s, 0);
    if (!ch) return 1;
    if (ch == '\\' && (peek(s, 1) == '\n' || peek(s, 1) == '\r')) {
      int L = s->line, C = s->col;
      adv(s);
      if (peek(s, 0) == '\r') adv(s);
      if (peek(s, 0) == '\n') adv(s);
      diag_error(s->bag, DIAG_UNSUPPORTED_LINE_SPLICING, "backslash line-splicing is not supported",
                 s->path, L, C);
      continue;
    }
    if (ch == ' ' || ch == '\t' || ch == '\v' || ch == '\f') {
      adv(s);
      continue;
    }
    if (ch == '\r') {
      adv(s);
      if (peek(s, 0) == '\n') adv(s);
      continue;
    }
    if (ch == '\n') {
      adv(s);
      continue;
    }
    if (ch == '/' && peek(s, 1) == '/') {
      adv(s);
      adv(s);
      while (peek(s, 0) && peek(s, 0) != '\n' && peek(s, 0) != '\r') adv(s);
      continue;
    }
    if (ch == '/' && peek(s, 1) == '*') {
      int L = s->line, C = s->col;
      adv(s);
      adv(s);
      int closed = 0;
      while (peek(s, 0)) {
        if (peek(s, 0) == '*' && peek(s, 1) == '/') {
          adv(s);
          adv(s);
          closed = 1;
          break;
        }
        adv(s);
      }
      if (!closed) {
        diag_error(s->bag, DIAG_LEXICAL_ERROR, "unterminated block comment", s->path, L, C);
        return 0;
      }
      continue;
    }
    return 1;
  }
}

static int starts_with(Scan *s, const char *op) {
  size_t n = strlen(op);
  for (size_t k = 0; k < n; k++)
    if (peek(s, k) != (unsigned char)op[k]) return 0;
  return 1;
}

static void consume_n(Scan *s, size_t n) {
  while (n--) adv(s);
}

int lexer_handwritten_tokenize(const SourceFile *source, DiagnosticBag *bag, Token **out_tokens,
                               size_t *out_count) {
  LexerState st;
  lexer_state_init(&st, source, bag);
  Scan s = {source->buffer, source->length, 0, 1, 1, 1, source->path, bag, &st};

  static const char *UNSUP_OPS[] = {"<<=", ">>=", "++", "--", "+=", "-=", "*=", "/=", "%=",
                                    "&=",  "|=",  "^=", "<<", ">>", "->", NULL};

  while (!diag_has_errors(bag)) {
    if (!skip_ws_comments(&s)) break;
    if (s.i >= s.len) break;
    int ch = peek(&s, 0);
    if (ch > 127) {
      diag_error(bag, DIAG_LEXICAL_ERROR, "unsupported non-ASCII character", s.path, s.line, s.col);
      adv(&s);
      continue;
    }
    if (s.at_line_start && (ch == '#' || (ch == '%' && peek(&s, 1) == ':'))) {
      int L = s.line, C = s.col;
      if (ch == '#')
        adv(&s);
      else {
        adv(&s);
        adv(&s);
      }
      while (peek(&s, 0) && peek(&s, 0) != '\n' && peek(&s, 0) != '\r') adv(&s);
      diag_error(bag, DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
                 "preprocessing directives are not supported", s.path, L, C);
      continue;
    }

    int L = s.line, C = s.col;
    size_t start = s.i;

    if (isalpha(ch) || ch == '_') {
      adv(&s);
      while (isalnum(peek(&s, 0)) || peek(&s, 0) == '_') adv(&s);
      size_t n = s.i - start;
      char *id = xstrndup(s.buf + start, n);
      TokenKind kind = TOK_IDENT;
      for (int i = 0; KW[i]; i++)
        if (strcmp(id, KW[i]) == 0) {
          kind = KW_KIND[i];
          break;
        }
      if (kind == TOK_IDENT && is_reserved_c23(id)) {
        diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "reserved word is not a C Minor identifier", s.path,
                   L, C);
        free(id);
        continue;
      }
      s.at_line_start = 0;
      push_tok(&st, kind, s.buf + start, n, L, C, s.col, 0);
      free(id);
      continue;
    }

    if (isdigit(ch)) {
      adv(&s);
      if (ch == '0' && isdigit(peek(&s, 0))) {
        while (isdigit(peek(&s, 0))) adv(&s);
        diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "leading-zero integer literal is not supported",
                   s.path, L, C);
        continue;
      }
      if (ch == '0' && (peek(&s, 0) == 'x' || peek(&s, 0) == 'X' || peek(&s, 0) == 'b' ||
                        peek(&s, 0) == 'B')) {
        adv(&s);
        while (isalnum(peek(&s, 0))) adv(&s);
        diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "non-decimal integer literal is not supported",
                   s.path, L, C);
        continue;
      }
      while (isdigit(peek(&s, 0))) adv(&s);
      if (strchr("uUlLfF.", peek(&s, 0)) ||
          ((peek(&s, 0) == 'e' || peek(&s, 0) == 'E') &&
           (isdigit(peek(&s, 1)) || peek(&s, 1) == '+' || peek(&s, 1) == '-'))) {
        while (isalnum(peek(&s, 0)) || strchr(".+-", peek(&s, 0))) adv(&s);
        diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "literal form is not supported", s.path, L, C);
        continue;
      }
      size_t n = s.i - start;
      char tmp[64];
      if (n >= sizeof(tmp)) {
        diag_error(bag, DIAG_LEXICAL_ERROR, "integer literal too long", s.path, L, C);
        continue;
      }
      memcpy(tmp, s.buf + start, n);
      tmp[n] = 0;
      /* Use unsigned long long so 2147483648 is distinguishable on 32-bit long hosts. */
      {
        char *end = NULL;
        unsigned long long v = strtoull(tmp, &end, 10);
        if (end == tmp || *end != '\0' || v > 2147483647ULL) {
          diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "integer literal exceeds 2147483647", s.path, L, C);
          continue;
        }
        s.at_line_start = 0;
        push_tok(&st, TOK_INT_LIT, s.buf + start, n, L, C, s.col, (int)v);
      }
      continue;
    }

    if (ch == '\'' || ch == '"') {
      int q = adv(&s);
      while (peek(&s, 0) && peek(&s, 0) != q && peek(&s, 0) != '\n') {
        if (peek(&s, 0) == '\\' && peek(&s, 1)) adv(&s);
        adv(&s);
      }
      if (peek(&s, 0) == q) adv(&s);
      diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "string/character literals are not supported", s.path,
                 L, C);
      continue;
    }

    int handled = 0;
    for (int i = 0; UNSUP_OPS[i]; i++) {
      if (starts_with(&s, UNSUP_OPS[i])) {
        consume_n(&s, strlen(UNSUP_OPS[i]));
        diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "operator is not supported", s.path, L, C);
        handled = 1;
        break;
      }
    }
    if (handled) continue;
    if (ch == '?') {
      adv(&s);
      diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "operator '?' is not supported", s.path, L, C);
      continue;
    }

    struct {
      const char *op;
      TokenKind k;
    } two[] = {{"<=", TOK_LE}, {">=", TOK_GE}, {"==", TOK_EQ},
               {"!=", TOK_NE}, {"&&", TOK_AND}, {"||", TOK_OR}, {NULL, 0}};
    for (int i = 0; two[i].op; i++) {
      if (starts_with(&s, two[i].op)) {
        consume_n(&s, 2);
        s.at_line_start = 0;
        push_tok(&st, two[i].k, two[i].op, 2, L, C, s.col, 0);
        handled = 1;
        break;
      }
    }
    if (handled) continue;

    if (ch == '%' && peek(&s, 1) == ':') {
      adv(&s);
      adv(&s);
      diag_error(bag, DIAG_LEXICAL_ERROR, "unexpected digraph '%:'", s.path, L, C);
      continue;
    }

    struct {
      int c;
      TokenKind k;
    } one[] = {{'(', TOK_LPAREN}, {')', TOK_RPAREN}, {'{', TOK_LBRACE}, {'}', TOK_RBRACE},
               {';', TOK_SEMI},   {',', TOK_COMMA},  {'+', TOK_PLUS},   {'-', TOK_MINUS},
               {'*', TOK_STAR},   {'/', TOK_SLASH},  {'%', TOK_PERCENT}, {'<', TOK_LT},
               {'>', TOK_GT},     {'!', TOK_NOT},    {'=', TOK_ASSIGN},  {0, 0}};
    for (int i = 0; one[i].c; i++) {
      if (ch == one[i].c) {
        adv(&s);
        s.at_line_start = 0;
        char tmp[2] = {(char)ch, 0};
        push_tok(&st, one[i].k, tmp, 1, L, C, s.col, 0);
        handled = 1;
        break;
      }
    }
    if (handled) continue;

    if (ch == '#') {
      adv(&s);
      diag_error(bag, DIAG_LEXICAL_ERROR, "unexpected '#'", s.path, L, C);
      continue;
    }
    adv(&s);
    diag_error(bag, DIAG_LEXICAL_ERROR, "unknown character", s.path, L, C);
  }

  if (!diag_has_errors(bag)) {
    push_tok(&st, TOK_EOF, "", 0, s.line, s.col, s.col, 0);
  }
  *out_tokens = st.tokens;
  *out_count = st.token_count;
  st.tokens = NULL;
  return diag_has_errors(bag) ? -1 : 0;
}

int lexer_tokenize_all(LexerState *state) {
#ifdef CMINOR_USE_FLEX_BISON
  /* Canonical Linux path: same Flex scanner used by Bison parse. */
  return flex_lexer_tokenize_all((void *)state);
#else
  Token *toks = NULL;
  size_t n = 0;
  int rc = lexer_handwritten_tokenize(state->source, state->bag, &toks, &n);
  state->tokens = toks;
  state->token_count = n;
  state->token_capacity = n;
  return rc;
#endif
}

int lexer_prepare_flex_input(const SourceFile *source, DiagnosticBag *bag) {
  (void)source;
  (void)bag;
  /* Handwritten path does not need Flex input; Flex build uses yy_scan_string. */
  return 0;
}

void dump_tokens(const Token *tokens, size_t count, FILE *out) {
  for (size_t i = 0; i < count; i++) {
    const Token *t = &tokens[i];
    if (t->kind == TOK_EOF)
      fprintf(out, "%d:%d\tEOF\n", t->line, t->col);
    else if (t->kind == TOK_INT_LIT)
      fprintf(out, "%d:%d\tINT_LIT\t%d\n", t->line, t->col, t->int_value);
    else if (t->kind == TOK_IDENT)
      fprintf(out, "%d:%d\tIDENT\t%s\n", t->line, t->col, t->lexeme);
    else
      fprintf(out, "%d:%d\t%s\t%s\n", t->line, t->col, token_kind_name(t->kind), t->lexeme);
  }
}
