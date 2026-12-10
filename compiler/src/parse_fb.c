/*
 * parse_fb.c — Flex + Bison parse_file entry (canonical Linux build).
 */
#define _POSIX_C_SOURCE 200809L

#include "parser.h"

#include "ast.h"
#include "diagnostics.h"
#include "source.h"

#include <stdio.h>
#include <stdlib.h>

extern int yyparse(void);
extern void cm_lexer_bind(DiagnosticBag *bag, const char *path);
extern Program *cm_parser_steal_program(void);

typedef struct yy_buffer_state *YY_BUFFER_STATE;
extern YY_BUFFER_STATE yy_scan_bytes(const char *bytes, int len);
extern void yy_delete_buffer(YY_BUFFER_STATE b);
extern void yy_switch_to_buffer(YY_BUFFER_STATE new_buffer);

Program *parse_file_flex_bison(const SourceFile *source, DiagnosticBag *bag) {
  if (!source || !source->buffer) {
    diag_error(bag, DIAG_IO_ERROR, "no source file", NULL, 0, 0);
    return NULL;
  }

  parser_reset();
  parser_bind_diagnostics(bag);
  parser_bind_source_path(source->path);
  cm_lexer_bind(bag, source->path);

  YY_BUFFER_STATE buf = yy_scan_bytes(source->buffer, (int)source->length);
  if (!buf) {
    diag_error(bag, DIAG_IO_ERROR, "failed to create Flex scan buffer", source->path, 0, 0);
    return NULL;
  }
  yy_switch_to_buffer(buf);

  int rc = yyparse();
  yy_delete_buffer(buf);

  if (rc != 0 || diag_has_errors(bag)) {
    parser_reset();
    return NULL;
  }
  return cm_parser_steal_program();
}
