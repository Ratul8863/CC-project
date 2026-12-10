/*
 * scope.c — Nested scope stack for semantic analysis.
 */

#include "scope.h"

#include <stdlib.h>
#include <string.h>

static void scope_destroy_symbols(Symbol *head) {
  while (head) {
    Symbol *next = head->next_in_scope;
    symbol_destroy(head);
    head = next;
  }
}

void scope_stack_init(ScopeStack *stack) {
  if (!stack) {
    return;
  }
  memset(stack, 0, sizeof(*stack));
}

void scope_stack_free(ScopeStack *stack) {
  if (!stack) {
    return;
  }
  while (stack->current) {
    scope_pop(stack);
  }
  memset(stack, 0, sizeof(*stack));
}

Scope *scope_push(ScopeStack *stack, ScopeKind kind) {
  if (!stack) {
    return NULL;
  }
  Scope *scope = calloc(1, sizeof(*scope));
  if (!scope) {
    abort();
  }
  scope->kind = kind;
  scope->id = stack->next_scope_id++;
  scope->parent = stack->current;
  scope->symbols = NULL;
  stack->current = scope;
  return scope;
}

Scope *scope_pop(ScopeStack *stack) {
  if (!stack || !stack->current) {
    return NULL;
  }
  Scope *leaving = stack->current;
  scope_destroy_symbols(leaving->symbols);
  stack->current = leaving->parent;
  Scope *parent = leaving->parent;
  free(leaving);
  return parent;
}

static Symbol *scope_find_in_chain(Symbol *head, const char *name) {
  for (Symbol *sym = head; sym; sym = sym->next_in_scope) {
    if (strcmp(sym->name, name) == 0) {
      return sym;
    }
  }
  return NULL;
}

Symbol *scope_lookup(const ScopeStack *stack, const char *name) {
  if (!stack || !name) {
    return NULL;
  }
  for (Scope *scope = stack->current; scope; scope = scope->parent) {
    Symbol *sym = scope_find_in_chain(scope->symbols, name);
    if (sym) {
      return sym;
    }
  }
  return NULL;
}

Symbol *scope_lookup_current(const ScopeStack *stack, const char *name) {
  if (!stack || !stack->current || !name) {
    return NULL;
  }
  return scope_find_in_chain(stack->current->symbols, name);
}

Symbol *scope_declare(ScopeStack *stack, Symbol *sym) {
  if (!stack || !stack->current || !sym || !sym->name) {
    return sym;
  }
  Symbol *existing = scope_lookup_current(stack, sym->name);
  if (existing) {
    return existing;
  }
  sym->scope_id = stack->current->id;
  sym->unique_id = stack->next_symbol_id++;
  sym->next_in_scope = stack->current->symbols;
  stack->current->symbols = sym;
  return NULL;
}