/*
 * diagnostics.c — DiagnosticBag implementation for C Minor.
 */

#include "diagnostics.h"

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

static const char *diag_severity_name(DiagnosticSeverity severity) {
  switch (severity) {
  case DIAG_SEVERITY_ERROR:
    return "error";
  case DIAG_SEVERITY_WARNING:
    return "warning";
  case DIAG_SEVERITY_NOTE:
    return "note";
  default:
    return "error";
  }
}

const char *diag_category_name(DiagnosticCategory category) {
  switch (category) {
  case DIAG_LEXICAL_ERROR:
    return "LEXICAL_ERROR";
  case DIAG_SYNTAX_ERROR:
    return "SYNTAX_ERROR";
  case DIAG_NAME_ERROR:
    return "NAME_ERROR";
  case DIAG_TYPE_ERROR:
    return "TYPE_ERROR";
  case DIAG_CALL_ERROR:
    return "CALL_ERROR";
  case DIAG_RETURN_ERROR:
    return "RETURN_ERROR";
  case DIAG_CONTROL_FLOW_ERROR:
    return "CONTROL_FLOW_ERROR";
  case DIAG_UNSUPPORTED_FEATURE:
    return "UNSUPPORTED_FEATURE";
  case DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE:
    return "UNSUPPORTED_PREPROCESSING_DIRECTIVE";
  case DIAG_UNSUPPORTED_LINE_SPLICING:
    return "UNSUPPORTED_LINE_SPLICING";
  case DIAG_IO_ERROR:
    return "IO_ERROR";
  case DIAG_BACKEND_ERROR:
    return "BACKEND_ERROR";
  case DIAG_COMMAND_ERROR:
    return "COMMAND_ERROR";
  case DIAG_LIMIT_ERROR:
    return "LIMIT_ERROR";
  default:
    return "UNKNOWN_ERROR";
  }
}

static void diag_free_one(Diagnostic *d) {
  if (!d) {
    return;
  }
  free(d->message);
  free(d->path);
  free(d->related_message);
  free(d->related_path);
  memset(d, 0, sizeof(*d));
}

static void diag_ensure_capacity(DiagnosticBag *bag, size_t need) {
  if (bag->capacity >= need) {
    return;
  }
  size_t cap = bag->capacity ? bag->capacity : 8;
  while (cap < need) {
    cap *= 2;
  }
  bag->items = realloc(bag->items, cap * sizeof(Diagnostic));
  if (!bag->items) {
    abort();
  }
  bag->capacity = cap;
}

static void diag_push(DiagnosticBag *bag, DiagnosticCategory category, DiagnosticSeverity severity,
                      const char *message, const char *path, int line, int column,
                      const char *related_path, int related_line, int related_column,
                      const char *related_message) {
  diag_ensure_capacity(bag, bag->count + 1);
  Diagnostic *d = &bag->items[bag->count++];
  memset(d, 0, sizeof(*d));
  d->category = category;
  d->severity = severity;
  d->message = xstrdup(message);
  d->line = line;
  d->column = column;
  if (path && path[0] != '\0') {
    d->path = xstrdup(path);
  }
  if (related_path && related_path[0] != '\0' && related_message) {
    d->related_path = xstrdup(related_path);
    d->related_line = related_line;
    d->related_column = related_column;
    d->related_message = xstrdup(related_message);
  }
}

void diag_init(DiagnosticBag *bag) {
  if (!bag) {
    return;
  }
  memset(bag, 0, sizeof(*bag));
}

void diag_free(DiagnosticBag *bag) {
  if (!bag) {
    return;
  }
  for (size_t i = 0; i < bag->count; i++) {
    diag_free_one(&bag->items[i]);
  }
  free(bag->items);
  memset(bag, 0, sizeof(*bag));
}

void diag_clear(DiagnosticBag *bag) {
  if (!bag) {
    return;
  }
  for (size_t i = 0; i < bag->count; i++) {
    diag_free_one(&bag->items[i]);
  }
  bag->count = 0;
}

void diag_error(DiagnosticBag *bag, DiagnosticCategory category, const char *message, const char *path,
                int line, int column) {
  if (!bag || !message) {
    return;
  }
  diag_push(bag, category, DIAG_SEVERITY_ERROR, message, path, line, column, NULL, 0, 0, NULL);
}

void diag_error_related(DiagnosticBag *bag, DiagnosticCategory category, const char *message,
                        const char *path, int line, int column, const char *related_path,
                        int related_line, int related_column, const char *related_message) {
  if (!bag || !message) {
    return;
  }
  diag_push(bag, category, DIAG_SEVERITY_ERROR, message, path, line, column, related_path, related_line,
            related_column, related_message);
}

bool diag_has_errors(const DiagnosticBag *bag) {
  if (!bag) {
    return false;
  }
  for (size_t i = 0; i < bag->count; i++) {
    if (bag->items[i].severity == DIAG_SEVERITY_ERROR) {
      return true;
    }
  }
  return false;
}

static void diag_print_one(const Diagnostic *d, FILE *out) {
  if (d->path && d->path[0] != '\0') {
    fprintf(out, "%s:%d:%d: ", d->path, d->line, d->column);
  }
  fprintf(out, "%s [%s]: %s", diag_severity_name(d->severity), diag_category_name(d->category),
          d->message ? d->message : "");
  if (d->related_path && d->related_path[0] != '\0' && d->related_message) {
    fprintf(out, "\n%s:%d:%d: note: %s", d->related_path, d->related_line, d->related_column,
            d->related_message);
  }
  fputc('\n', out);
}

void diag_print_all(const DiagnosticBag *bag, FILE *out) {
  if (!bag || !out) {
    return;
  }
  for (size_t i = 0; i < bag->count; i++) {
    diag_print_one(&bag->items[i], out);
  }
}