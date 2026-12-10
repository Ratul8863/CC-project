/*
 * diagnostics.h — Collect and print compiler diagnostics for C Minor.
 *
 * Every stage (lexer, parser, semantic, IR, backend) reports problems through
 * a shared DiagnosticBag so the driver can decide whether to continue.
 */
#ifndef CMINOR_DIAGNOSTICS_H
#define CMINOR_DIAGNOSTICS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* How loudly we report a problem.  The course project treats warnings as rare. */
typedef enum DiagnosticSeverity {
  DIAG_SEVERITY_ERROR = 0,
  DIAG_SEVERITY_WARNING,
  DIAG_SEVERITY_NOTE
} DiagnosticSeverity;

/*
 * Stable category names required by the SRS traceability matrix.
 * Printed verbatim in diagnostic output.
 */
typedef enum DiagnosticCategory {
  DIAG_LEXICAL_ERROR = 0,
  DIAG_SYNTAX_ERROR,
  DIAG_NAME_ERROR,
  DIAG_TYPE_ERROR,
  DIAG_CALL_ERROR,
  DIAG_RETURN_ERROR,
  DIAG_CONTROL_FLOW_ERROR,
  DIAG_UNSUPPORTED_FEATURE,
  DIAG_UNSUPPORTED_PREPROCESSING_DIRECTIVE,
  DIAG_UNSUPPORTED_LINE_SPLICING,
  DIAG_IO_ERROR,
  DIAG_BACKEND_ERROR,
  DIAG_COMMAND_ERROR,
  DIAG_LIMIT_ERROR
} DiagnosticCategory;

/* One formatted message tied to a source location (and optional related site). */
typedef struct Diagnostic {
  DiagnosticCategory category;
  DiagnosticSeverity severity;
  char *message; /* owned; strdup in implementation */

  char *path;
  int line;
  int column;

  /* Optional “see also” for duplicate declarations, etc. */
  char *related_path;
  int related_line;
  int related_column;
  char *related_message; /* owned when non-NULL */
} Diagnostic;

typedef struct DiagnosticBag {
  Diagnostic *items;
  size_t count;
  size_t capacity;
} DiagnosticBag;

const char *diag_category_name(DiagnosticCategory category);

void diag_init(DiagnosticBag *bag);
void diag_free(DiagnosticBag *bag);
void diag_clear(DiagnosticBag *bag);

/*
 * Record an error at (path, line, column).
 * path may be NULL or "" when no file is associated (e.g. driver usage).
 */
void diag_error(DiagnosticBag *bag, DiagnosticCategory category, const char *message,
                const char *path, int line, int column);

/*
 * Same as diag_error but attaches a related location/note (e.g. previous decl).
 * Pass NULL for related_path to omit the note block.
 */
void diag_error_related(DiagnosticBag *bag, DiagnosticCategory category, const char *message,
                        const char *path, int line, int column, const char *related_path,
                        int related_line, int related_column, const char *related_message);

bool diag_has_errors(const DiagnosticBag *bag);

/* Print all diagnostics to out (typically stderr). */
void diag_print_all(const DiagnosticBag *bag, FILE *out);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_DIAGNOSTICS_H */