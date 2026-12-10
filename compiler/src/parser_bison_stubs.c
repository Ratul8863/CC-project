/*
 * parser_bison_stubs.c — Weak Flex/Bison symbols for handwritten-only builds.
 */
#include "ast.h"
#include "diagnostics.h"
#include "lexer.h"
#include "parser.h"

#if defined(_MSC_VER)
#define CMINOR_WEAK
#else
#define CMINOR_WEAK __attribute__((weak))
#endif

CMINOR_WEAK int yylex(void) {
  return 0;
}

CMINOR_WEAK int yywrap(void) {
  return 1;
}

CMINOR_WEAK void cm_lexer_bind(DiagnosticBag *bag, const char *path) {
  (void)bag;
  (void)path;
}

CMINOR_WEAK Program *cm_parser_steal_program(void) {
  return NULL;
}
