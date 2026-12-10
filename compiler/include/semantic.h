/*
 * semantic.h — Name, type, and control-flow checks for C Minor.
 */
#ifndef CMINOR_SEMANTIC_H
#define CMINOR_SEMANTIC_H

#include <stdio.h>

#include "ast.h"
#include "diagnostics.h"
#include "scope.h"
#include "symbol_table.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Opaque semantic context produced during analysis; retained for symbol dumps.
 * Lifetime: valid until semantic_context_free() is called.
 */
typedef struct SemanticContext {
  ScopeStack scopes;
  Symbol **all_symbols;
  size_t symbol_count;
} SemanticContext;

/*
 * Run two-pass semantic analysis on program.
 * Returns 1 on success (no errors in bag), 0 if errors were recorded.
 * ctx_out receives ownership of a heap SemanticContext when non-NULL and analysis
 * runs far enough to collect symbols; caller must semantic_context_free().
 */
int semantic_analyze(Program *program, DiagnosticBag *bag, SemanticContext **ctx_out);

void semantic_context_free(SemanticContext *ctx);

/* Print a tabular symbol listing (functions and locals) to out. */
void semantic_dump_symbols(const SemanticContext *ctx, FILE *out);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_SEMANTIC_H */