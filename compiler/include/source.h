/*
 * source.h — Load C Minor source files into memory for the lexer.
 *
 * C Minor sources are small (≤ 32 KiB per SRS).  The buffer is NUL-terminated
 * for convenience even though lexing uses the explicit length.
 */
#ifndef CMINOR_SOURCE_H
#define CMINOR_SOURCE_H

#include <stddef.h>

#include "diagnostics.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SourceFile {
  char *path;    /* heap copy of the path string */
  char *buffer;  /* UTF-8 bytes, NUL-terminated */
  size_t length; /* byte length excluding the terminating NUL */
} SourceFile;

/*
 * Read the entire file at path into memory.
 * Returns 0 on success; on failure records DIAG_IO_ERROR in bag and returns -1.
 */
int source_load(SourceFile *out, const char *path, DiagnosticBag *bag);

/* Release buffer and path.  Safe on zero-initialized or partially loaded structs. */
void source_free(SourceFile *src);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_SOURCE_H */