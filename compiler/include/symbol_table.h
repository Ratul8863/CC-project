/*
 * symbol_table.h — Symbol records and naming for semantic analysis.
 *
 * Scope structure and push/pop live in scope.h; this header defines what a
 * symbol carries through the compiler pipeline.
 */
#ifndef CMINOR_SYMBOL_TABLE_H
#define CMINOR_SYMBOL_TABLE_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum SymbolKind {
  SYMBOL_FUNCTION = 0,
  SYMBOL_PARAM,
  SYMBOL_LOCAL
} SymbolKind;

/*
 * One binding in a scope.  unique_id is stable for IR/debug dumps; scope_id
 * groups locals/parameters with their declaring scope.
 */
typedef struct Symbol {
  char *name;
  SymbolKind kind;
  CmType return_type; /* meaningful when kind == SYMBOL_FUNCTION */
  int param_count;    /* parameters; 0 means void parameter list */
  bool is_void_params;

  bool defined; /* function body present */
  int line;
  int col;
  int scope_id;
  int unique_id;

  /* Optional links for semantic / IR (not owned by the symbol table). */
  void *ast_node;
  struct Symbol *next_in_scope;
} Symbol;

/* Allocate a symbol; name is copied. */
Symbol *symbol_create(const char *name, SymbolKind kind);

void symbol_destroy(Symbol *sym);

const char *symbol_kind_name(SymbolKind kind);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_SYMBOL_TABLE_H */