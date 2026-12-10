/*
 * source.c — Load C Minor source files into memory.
 */

#include "source.h"

#include "compiler.h"

#include <errno.h>
#include <stdio.h>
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

static int source_fail(SourceFile *out, DiagnosticBag *bag, const char *path, const char *message) {
  source_free(out);
  if (bag) {
    diag_error(bag, DIAG_IO_ERROR, message, path, 0, 0);
  }
  return -1;
}

int source_load(SourceFile *out, const char *path, DiagnosticBag *bag) {
  if (!out || !path) {
    if (bag) {
      diag_error(bag, DIAG_IO_ERROR, "invalid source load arguments", NULL, 0, 0);
    }
    return -1;
  }

  memset(out, 0, sizeof(*out));

  FILE *fp = fopen(path, "rb");
  if (!fp) {
    char msg[256];
    snprintf(msg, sizeof(msg), "cannot open input file '%s': %s", path, strerror(errno));
    return source_fail(out, bag, path, msg);
  }

  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return source_fail(out, bag, path, "cannot seek on input file");
  }

  long end_pos = ftell(fp);
  if (end_pos < 0) {
    fclose(fp);
    return source_fail(out, bag, path, "cannot read input file size");
  }

  if ((size_t)end_pos > CMINOR_MAX_SOURCE_BYTES) {
    fclose(fp);
    if (bag) {
      diag_error(bag, DIAG_LIMIT_ERROR, "input exceeds 32 KiB", path, 0, 0);
    }
    source_free(out);
    return -1;
  }

  if (fseek(fp, 0, SEEK_SET) != 0) {
    fclose(fp);
    return source_fail(out, bag, path, "cannot rewind input file");
  }

  size_t length = (size_t)end_pos;
  char *buffer = xmalloc(length + 1);
  size_t read_bytes = fread(buffer, 1, length, fp);
  fclose(fp);

  if (read_bytes != length) {
    free(buffer);
    return source_fail(out, bag, path, "short read on input file");
  }

  buffer[length] = '\0';

  /* Enforce max source line length (SRS CM-NFR). */
  {
    size_t col = 0;
    int line = 1;
    for (size_t i = 0; i < length; i++) {
      if (buffer[i] == '\n') {
        col = 0;
        line++;
      } else {
        col++;
        if (col > (size_t)CMINOR_MAX_LINE_CHARS) {
          free(buffer);
          if (bag) {
            diag_error(bag, DIAG_LIMIT_ERROR, "source line exceeds 2048 characters", path, line, 1);
          }
          source_free(out);
          return -1;
        }
      }
    }
  }

  out->path = xstrdup(path);
  out->buffer = buffer;
  out->length = length;
  return 0;
}

void source_free(SourceFile *src) {
  if (!src) {
    return;
  }
  free(src->buffer);
  free(src->path);
  memset(src, 0, sizeof(*src));
}