/*
 * c17_driver.c — Extended C mode pipeline used by `cminorcc --lang=c17`.
 * Exit codes and output conventions match the C Minor driver.
 */
#include "c17.h"
#include "c17_ir.h"
#include "c17_opt.h"

#include "backend.h"
#include "compiler.h"
#include "driver.h"

#include <stdlib.h>
#include <string.h>

#define C17_MAX_SOURCE_BYTES (256 * 1024)

static int finish(int rc, DiagnosticBag *bag) {
  if (rc != DRIVER_EXIT_OK) diag_print_all(bag, stderr);
  c17_free_all();
  return rc;
}

static bool failed(void) { return c17_ctx->error_count > 0 || diag_has_errors(c17_ctx->bag); }

static int default_out(char *buf, size_t cap, const char *src) {
  const char *dot = strrchr(src, '.');
  size_t base = dot ? (size_t)(dot - src) : strlen(src);
  if (base + 3 > cap) return -1;
  memcpy(buf, src, base);
  memcpy(buf + base, ".s", 3);
  return 0;
}

int c17_driver_run(const struct CompilerOptions *opts, SourceFile *source, DiagnosticBag *bag) {
  static C17Ctx ctx;
  ctx.bag = bag;
  ctx.main_path = source->path;
  ctx.error_count = 0;
  c17_ctx = &ctx;

  if (source->length > C17_MAX_SOURCE_BYTES) {
    diag_error(bag, DIAG_LIMIT_ERROR, "input exceeds 256 KiB", source->path, 0, 0);
    return finish(DRIVER_EXIT_ERROR, bag);
  }
  c17_types_init();
  CTok *tok = c17_tokenize(source->path, source->buffer, true);
  tok = c17_preprocess(tok);
  if (failed()) return finish(DRIVER_EXIT_ERROR, bag);
  if (opts->dump_tokens) {
    c17_dump_tokens(tok, stdout);
    return finish(DRIVER_EXIT_OK, bag);
  }
  CProgram *prog = c17_parse(tok);
  if (!prog || failed()) return finish(DRIVER_EXIT_ERROR, bag);
  if (opts->dump_ast) {
    c17_dump_ast(prog, stdout);
    return finish(DRIVER_EXIT_OK, bag);
  }
  if (!c17_sema(prog) || failed()) return finish(DRIVER_EXIT_ERROR, bag);
  if (opts->check_only) return finish(DRIVER_EXIT_OK, bag);
  if (opts->dump_symbols) {
    c17_dump_symbols(prog, stdout);
    return finish(DRIVER_EXIT_OK, bag);
  }
  C17IRModule *m = c17_irgen(prog);
  if (!m || failed()) return finish(DRIVER_EXIT_ERROR, bag);
  {
    char why[512];
    if (c17_ir_validate(m, why, sizeof(why)) != 0) {
      char msg[640];
      snprintf(msg, sizeof(msg), "internal error: invalid student IR (%s)", why);
      diag_error(bag, DIAG_UNSUPPORTED_FEATURE, msg, source->path, 0, 0);
      return finish(DRIVER_EXIT_ERROR, bag);
    }
  }
  if (opts->optimize) {
    C17OptStats stats;
    char why[512];
    c17_optimize(m, &stats);
    if (c17_ir_validate(m, why, sizeof(why)) != 0) {
      char msg[640];
      snprintf(msg, sizeof(msg), "internal error: optimizer produced invalid student IR (%s)", why);
      diag_error(bag, DIAG_UNSUPPORTED_FEATURE, msg, source->path, 0, 0);
      return finish(DRIVER_EXIT_ERROR, bag);
    }
    if (opts->dump_opt_ir) {
      c17_opt_stats_print(&stats, stdout);
      c17_ir_dump(m, stdout);
      return finish(DRIVER_EXIT_OK, bag);
    }
  }
  if (opts->dump_ir) {
    c17_ir_dump(m, stdout);
    return finish(DRIVER_EXIT_OK, bag);
  }
  char *ll = c17_lower_llvm(m);
  if (opts->backend && strcmp(opts->backend, "llvm") != 0) {
    diag_error(bag, DIAG_BACKEND_ERROR, "QBE backend not implemented in this baseline; use --backend=llvm", NULL, 0, 0);
    return finish(DRIVER_EXIT_ERROR, bag);
  }
  if (opts->emit_backend_ir) {
    if (opts->output_path) {
      FILE *f = fopen(opts->output_path, "wb");
      if (!f) {
        diag_error(bag, DIAG_IO_ERROR, "cannot write output", opts->output_path, 0, 0);
        return finish(DRIVER_EXIT_ERROR, bag);
      }
      fputs(ll, f);
      fclose(f);
    } else {
      fputs(ll, stdout);
    }
    return finish(DRIVER_EXIT_OK, bag);
  }
  char out_path[4096];
  if (opts->output_path) {
    snprintf(out_path, sizeof(out_path), "%s", opts->output_path);
  } else if (default_out(out_path, sizeof(out_path), opts->source_path) != 0) {
    diag_error(bag, DIAG_IO_ERROR, "output path too long", opts->source_path, 0, 0);
    return finish(DRIVER_EXIT_ERROR, bag);
  }
  if (backend_llc_emit_asm(ll, out_path, bag) != 0) return finish(DRIVER_EXIT_ERROR, bag);
  return finish(DRIVER_EXIT_OK, bag);
}
