/*
 * lexer.h — Lexical analysis (Flex-generated scanner with small C helpers).
 */
#ifndef CMINOR_LEXER_H
#define CMINOR_LEXER_H

#include <stdio.h>

#include "diagnostics.h"
#include "source.h"
#include "token.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Flex/Bison globals — set up before yylex() / yyparse(). */
extern FILE *yyin;

typedef struct LexerState {
  const SourceFile *source;
  DiagnosticBag *bag;
  Token *tokens;
  size_t token_count;
  size_t token_capacity;
} LexerState;

void lexer_state_init(LexerState *state, const SourceFile *source, DiagnosticBag *bag);
void lexer_state_free(LexerState *state);

/*
 * Configure Flex input from an in-memory source (stdio stream backed by
 * source->buffer or a memstream implementation in lexer_support.c).
 */
int lexer_prepare_flex_input(const SourceFile *source, DiagnosticBag *bag);

/* Tokenize entire file without going through Bison (used for --dump-tokens). */
int lexer_tokenize_all(LexerState *state);

/* Pretty-print tokens for debugging. */
void dump_tokens(const Token *tokens, size_t count, FILE *out);

/*
 * Handwritten lexer entry used when Flex is disabled (tests); returns the same
 * token array layout as lexer_tokenize_all.
 */
int lexer_handwritten_tokenize(const SourceFile *source, DiagnosticBag *bag, Token **out_tokens,
                               size_t *out_count);

/* Flex entry point (defined in lexer.l). */
int yylex(void);

/* Bind diagnostics/path for the Flex scanner (defined in lexer.l). */
void cm_lexer_bind(DiagnosticBag *bag, const char *path);

/* Token start location for the most recent Flex match (Flex build). */
int cm_lexer_tok_line(void);
int cm_lexer_tok_col(void);
int cm_lexer_token_count(void);

/* Flex-driven tokenize used by --dump-tokens / STAGE_LEX when Flex is linked. */
int flex_lexer_tokenize_all(void *lexer_state);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_LEXER_H */