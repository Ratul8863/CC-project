/*
 * parser.h — Syntax analysis for C Minor (Bison parser + recursive helpers).
 */
#ifndef CMINOR_PARSER_H
#define CMINOR_PARSER_H

#include "ast.h"
#include "diagnostics.h"
#include "lexer.h"
#include "source.h"
#include "token.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ParserState {
  const Token *tokens;
  size_t token_count;
  size_t current;
  const char *path;
  DiagnosticBag *bag;
  Program *program; /* result owned by caller after success */
} ParserState;

/* Configure the Bison parser and semantic value locations. */
void parser_bind_diagnostics(DiagnosticBag *bag);
void parser_bind_source_path(const char *path);

/*
 * High-level API used by the driver: load tokens (or call yylex internally),
 * then build the AST.
 */
Program *parse_file(const SourceFile *source, DiagnosticBag *bag);

/*
 * Parse from an existing token stream (unit tests / --dump-tokens reuse).
 * Returns NULL when errors are recorded in bag.
 */
Program *parse_tokens(const Token *tokens, size_t token_count, const char *path,
                      DiagnosticBag *bag);

/* Bison-generated entry point (defined in parser.y). */
int yyparse(void);

/* Retrieve the AST produced by yyparse (valid after successful parse). */
Program *parser_get_program(void);

void parser_reset(void);

/* Steal ownership of the AST produced by yyparse (Flex/Bison path). */
Program *cm_parser_steal_program(void);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_PARSER_H */