/*
 * symbol_table.c — Symbol allocation and naming.
 */

#include "symbol_table.h"

#include <stdlib.h>
#include <string.h>

static void *xmalloc(size_t n) {
  void *p = malloc(n);
  if (!p && n != 0) {
    abort();
  }
  return p;
}

static char *xstrdup(const char *s) {
  if (!s) {
    return NULL;
  }
  size_t n = strlen(s) + 1;
  char *copy = xmalloc(n);
  memcpy(copy, s, n);
  return copy;
}

Symbol *symbol_create(const char *name, SymbolKind kind) {
  Symbol *sym = xmalloc(sizeof(*sym));
  memset(sym, 0, sizeof(*sym));
  sym->name = xstrdup(name);
  sym->kind = kind;
  sym->return_type = CM_TYPE_VOID;
  sym->next_in_scope = NULL;
  return sym;
}

void symbol_destroy(Symbol *sym) {
  if (!sym) {
    return;
  }
  free(sym->name);
  free(sym);
}

const char *symbol_kind_name(SymbolKind kind) {
  switch (kind) {
  case SYMBOL_FUNCTION:
    return "function";
  case SYMBOL_PARAM:
    return "param";
  case SYMBOL_LOCAL:
    return "local";
  default:
    return "unknown";
  }
}