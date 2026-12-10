/*
 * scope.h — Nested scopes for block and function bodies.
 *
 * A ScopeStack mirrors the parser’s view of the program: file scope at the
 * bottom, nested blocks and the parameter scope for each function.
 */
#ifndef CMINOR_SCOPE_H
#define CMINOR_SCOPE_H

#include <stddef.h>

#include "diagnostics.h"
#include "symbol_table.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum ScopeKind {
  SCOPE_FILE = 0,
  SCOPE_FUNCTION,
  SCOPE_BLOCK
} ScopeKind;

typedef struct Scope {
  ScopeKind kind;
  int id;
  struct Scope *parent;
  Symbol *symbols; /* singly linked via Symbol::next_in_scope */
} Scope;

typedef struct ScopeStack {
  Scope *current;
  int next_scope_id;
  int next_symbol_id;
} ScopeStack;

void scope_stack_init(ScopeStack *stack);
void scope_stack_free(ScopeStack *stack);

/*
 * Enter a nested scope.  Returns the new scope (also installed as current).
 */
Scope *scope_push(ScopeStack *stack, ScopeKind kind);

/*
 * Leave the current scope; frees symbols declared in that scope only.
 * Returns the parent scope or NULL when the stack is empty.
 */
Scope *scope_pop(ScopeStack *stack);

/* Search from innermost scope outward. */
Symbol *scope_lookup(const ScopeStack *stack, const char *name);

/* Lookup in the current scope only (for duplicate detection). */
Symbol *scope_lookup_current(const ScopeStack *stack, const char *name);

/*
 * Insert sym into the current scope.  On duplicate, returns the existing
 * symbol and does not insert; caller reports DIAG_NAME_ERROR.
 * On success returns NULL and takes ownership of sym into the scope table.
 */
Symbol *scope_declare(ScopeStack *stack, Symbol *sym);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_SCOPE_H */