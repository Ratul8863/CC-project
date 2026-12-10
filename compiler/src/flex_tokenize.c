/*
 * flex_tokenize.c — Tokenize via GNU Flex for --dump-tokens / STAGE_LEX.
 * Does not include token.h (TOK_* clash with Bison). TokenKind ordinals mirror token.h.
 */
#include "compiler.h"
#include "diagnostics.h"
#include "source.h"

#include <stdlib.h>
#include <string.h>

#ifdef CMINOR_USE_FLEX_BISON

#include "parser.tab.h"

extern char *yytext;
extern int yyleng;
extern YYSTYPE yylval;
extern int yylex(void);
extern void cm_lexer_bind(DiagnosticBag *bag, const char *path);
extern int cm_lexer_tok_line(void);
extern int cm_lexer_tok_col(void);

typedef struct yy_buffer_state *YY_BUFFER_STATE;
extern YY_BUFFER_STATE yy_scan_bytes(const char *bytes, int len);
extern void yy_delete_buffer(YY_BUFFER_STATE b);
extern void yy_switch_to_buffer(YY_BUFFER_STATE new_buffer);

/* Must match Token / LexerState / TokenKind in token.h + lexer.h layout. */
enum {
  K_INT = 0,
  K_VOID,
  K_IF,
  K_ELSE,
  K_WHILE,
  K_FOR,
  K_BREAK,
  K_CONTINUE,
  K_RETURN,
  K_INT_LIT,
  K_IDENT,
  K_LPAREN,
  K_RPAREN,
  K_LBRACE,
  K_RBRACE,
  K_SEMI,
  K_COMMA,
  K_PLUS,
  K_MINUS,
  K_STAR,
  K_SLASH,
  K_PERCENT,
  K_LT,
  K_LE,
  K_GT,
  K_GE,
  K_EQ,
  K_NE,
  K_NOT,
  K_AND,
  K_OR,
  K_ASSIGN,
  K_EOF
};

typedef struct {
  int kind;
  const char *lexeme;
  int line;
  int col;
  int end_col;
  const char *path;
  int int_value;
} TokenMirror;

typedef struct {
  const SourceFile *source;
  DiagnosticBag *bag;
  TokenMirror *tokens;
  size_t token_count;
  size_t token_capacity;
} LexerStateMirror;

static int map_bison_tok(int tok) {
  switch (tok) {
  case TOK_INT:
    return K_INT;
  case TOK_VOID:
    return K_VOID;
  case TOK_IF:
    return K_IF;
  case TOK_ELSE:
    return K_ELSE;
  case TOK_WHILE:
    return K_WHILE;
  case TOK_FOR:
    return K_FOR;
  case TOK_BREAK:
    return K_BREAK;
  case TOK_CONTINUE:
    return K_CONTINUE;
  case TOK_RETURN:
    return K_RETURN;
  case TOK_INT_LIT:
    return K_INT_LIT;
  case TOK_IDENT:
    return K_IDENT;
  case TOK_LPAREN:
    return K_LPAREN;
  case TOK_RPAREN:
    return K_RPAREN;
  case TOK_LBRACE:
    return K_LBRACE;
  case TOK_RBRACE:
    return K_RBRACE;
  case TOK_SEMI:
    return K_SEMI;
  case TOK_COMMA:
    return K_COMMA;
  case TOK_PLUS:
    return K_PLUS;
  case TOK_MINUS:
    return K_MINUS;
  case TOK_STAR:
    return K_STAR;
  case TOK_SLASH:
    return K_SLASH;
  case TOK_PERCENT:
    return K_PERCENT;
  case TOK_LT:
    return K_LT;
  case TOK_LE:
    return K_LE;
  case TOK_GT:
    return K_GT;
  case TOK_GE:
    return K_GE;
  case TOK_EQ:
    return K_EQ;
  case TOK_NE:
    return K_NE;
  case TOK_NOT:
    return K_NOT;
  case TOK_AND:
    return K_AND;
  case TOK_OR:
    return K_OR;
  case TOK_ASSIGN:
    return K_ASSIGN;
  default:
    return -1;
  }
}

static char *xstrdup_len(const char *s, size_t n) {
  char *p = malloc(n + 1);
  if (!p) {
    abort();
  }
  memcpy(p, s, n);
  p[n] = '\0';
  return p;
}

static int push_raw(LexerStateMirror *st, int kind, char *lexeme, int line, int col, int end_col,
                    int ival) {
  if (st->token_count >= (size_t)CMINOR_MAX_TOKENS) {
    diag_error(st->bag, DIAG_LIMIT_ERROR, "token count exceeds 4000", st->source->path, line, col);
    free(lexeme);
    return -1;
  }
  if (st->token_count == st->token_capacity) {
    size_t nc = st->token_capacity ? st->token_capacity * 2 : 64;
    TokenMirror *grown = realloc(st->tokens, nc * sizeof(TokenMirror));
    if (!grown) {
      abort();
    }
    st->tokens = grown;
    st->token_capacity = nc;
  }
  TokenMirror *t = &st->tokens[st->token_count++];
  memset(t, 0, sizeof(*t));
  t->kind = kind;
  t->lexeme = lexeme ? lexeme : "";
  t->line = line;
  t->col = col;
  t->end_col = end_col;
  t->path = st->source->path;
  t->int_value = ival;
  return 0;
}

int flex_lexer_tokenize_all(void *state_void) {
  LexerStateMirror *state = (LexerStateMirror *)state_void;
  if (!state || !state->source || !state->source->buffer) {
    return -1;
  }

  cm_lexer_bind(state->bag, state->source->path);
  YY_BUFFER_STATE buf = yy_scan_bytes(state->source->buffer, (int)state->source->length);
  if (!buf) {
    diag_error(state->bag, DIAG_IO_ERROR, "failed to create Flex scan buffer", state->source->path, 0,
               0);
    return -1;
  }
  yy_switch_to_buffer(buf);

  int rc = 0;
  for (;;) {
    int tok = yylex();
    if (tok == 0) {
      int line = cm_lexer_tok_line();
      int col = cm_lexer_tok_col();
      if (push_raw(state, K_EOF, xstrdup_len("", 0), line, col, col, 0) != 0) {
        rc = -1;
      }
      break;
    }
    int kind = map_bison_tok(tok);
    if (kind < 0) {
      continue;
    }
    int line = cm_lexer_tok_line();
    int col = cm_lexer_tok_col();
    int end_col = col + (yyleng > 0 ? yyleng : 0);
    char *lex = NULL;
    int ival = 0;
    if (tok == TOK_IDENT) {
      lex = yylval.sval ? yylval.sval : xstrdup_len(yytext, (size_t)yyleng);
      yylval.sval = NULL;
    } else if (tok == TOK_INT_LIT) {
      ival = yylval.ival;
      lex = xstrdup_len(yytext, (size_t)yyleng);
    } else {
      lex = xstrdup_len(yytext, (size_t)yyleng);
    }
    if (push_raw(state, kind, lex, line, col, end_col, ival) != 0) {
      rc = -1;
      break;
    }
  }

  yy_delete_buffer(buf);
  if (rc != 0 || diag_has_errors(state->bag)) {
    return -1;
  }
  return 0;
}

#else

int cm_lexer_tok_line(void) { return 1; }
int cm_lexer_tok_col(void) { return 1; }
int cm_lexer_token_count(void) { return 0; }

int flex_lexer_tokenize_all(void *state_void) {
  (void)state_void;
  return -1;
}

#endif /* CMINOR_USE_FLEX_BISON */
