/*
 * driver.h — Command-line driver for the C Minor compiler (cminorcc).
 */
#ifndef CMINOR_DRIVER_H
#define CMINOR_DRIVER_H

#include <stdbool.h>

#include "compiler.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum DriverExitCode {
  DRIVER_EXIT_OK = 0,
  DRIVER_EXIT_ERROR = 1,
  DRIVER_EXIT_USAGE = 2
} DriverExitCode;

typedef struct CompilerOptions {
  const char *source_path;
  const char *output_path;

  bool help;
  bool version;
  bool capabilities;

  bool check_only;
  bool dump_tokens;
  bool dump_ast;
  bool dump_symbols;
  bool dump_ir;
  bool emit_backend_ir;

  /* Extended C mode only (--lang=c17): run the student IR optimiser. */
  bool optimize;    /* --opt / -O1 */
  bool dump_opt_ir; /* --dump-opt-ir: print optimised IR with pass statistics */

  /* Reserved for SRS optional QBE path; implementation may ignore. */
  const char *backend; /* "llvm" */

  /* Source language: "cminor" (SRS baseline, default) or "c17" (Extended C mode). */
  const char *lang;
} CompilerOptions;

void compiler_options_init(CompilerOptions *opts);

/*
 * Parse argv into opts.  Returns DRIVER_EXIT_OK on success, DRIVER_EXIT_USAGE
 * when flags are invalid or mutually exclusive.
 */
int driver_parse_args(int argc, char **argv, CompilerOptions *opts);

/* Execute the selected compilation mode. */
int driver_run(const CompilerOptions *opts);

/* Entry point for main(). */
int driver_main(int argc, char **argv);

/* Human-readable --capabilities block (malloc’d). */
char *driver_capabilities_text(void);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_DRIVER_H */