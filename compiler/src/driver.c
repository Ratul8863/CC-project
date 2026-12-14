/*
 * driver.c — CLI driver for cminorcc.
 */

#include "driver.h"

#include "backend.h"
#include "c17/c17.h"
#include "lexer.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

static void usage(FILE *out) {
  fputs("Usage: cminorcc [options] <source.cm|.c>\n"
        "Options:\n"
        "  -h, --help              Show help\n"
        "  --version               Show version\n"
        "  --capabilities          Show compiler capabilities\n"
        "  --check                 Semantic analysis only\n"
        "  --dump-tokens           Print tokens\n"
        "  --dump-ast              Print AST\n"
        "  --dump-symbols          Print symbol table\n"
        "  --dump-ir               Print student IR\n"
        "  --emit-backend-ir       Emit LLVM IR text\n"
        "  --opt, -O1              Optimise the student IR (--lang=c17 only)\n"
        "  --dump-opt-ir           Print optimised student IR with pass statistics\n"
        "                          (--lang=c17 only)\n"
        "  -o, --output <path>     Output file\n"
        "  --backend=llvm          Backend selection (llvm only)\n"
        "  --lang=cminor|c17       Source language: C Minor SRS baseline (default) or\n"
        "                          Extended C mode (C17 subset, standard library)\n",
        out);
}

void compiler_options_init(CompilerOptions *opts) {
  if (!opts) {
    return;
  }
  memset(opts, 0, sizeof(*opts));
  opts->backend = "llvm";
  opts->lang = "cminor";
}

static int stage_flag_count(const CompilerOptions *opts) {
  int n = 0;
  if (opts->check_only) {
    n++;
  }
  if (opts->dump_tokens) {
    n++;
  }
  if (opts->dump_ast) {
    n++;
  }
  if (opts->dump_symbols) {
    n++;
  }
  if (opts->dump_ir) {
    n++;
  }
  if (opts->emit_backend_ir) {
    n++;
  }
  if (opts->dump_opt_ir) {
    n++;
  }
  return n;
}

int driver_parse_args(int argc, char **argv, CompilerOptions *opts) {
  if (!opts) {
    return DRIVER_EXIT_USAGE;
  }
  compiler_options_init(opts);

  int positional = 0;
  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
    if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
      opts->help = true;
    } else if (strcmp(arg, "--version") == 0) {
      opts->version = true;
    } else if (strcmp(arg, "--capabilities") == 0) {
      opts->capabilities = true;
    } else if (strcmp(arg, "--check") == 0) {
      opts->check_only = true;
    } else if (strcmp(arg, "--dump-tokens") == 0) {
      opts->dump_tokens = true;
    } else if (strcmp(arg, "--dump-ast") == 0) {
      opts->dump_ast = true;
    } else if (strcmp(arg, "--dump-symbols") == 0) {
      opts->dump_symbols = true;
    } else if (strcmp(arg, "--dump-ir") == 0) {
      opts->dump_ir = true;
    } else if (strcmp(arg, "--emit-backend-ir") == 0) {
      opts->emit_backend_ir = true;
    } else if (strcmp(arg, "--opt") == 0 || strcmp(arg, "-O1") == 0) {
      opts->optimize = true;
    } else if (strcmp(arg, "--dump-opt-ir") == 0) {
      opts->dump_opt_ir = true;
      opts->optimize = true;
    } else if (strcmp(arg, "-o") == 0 || strcmp(arg, "--output") == 0) {
      if (i + 1 >= argc) {
        return DRIVER_EXIT_USAGE;
      }
      opts->output_path = argv[++i];
    } else if (strncmp(arg, "--backend=", 10) == 0) {
      opts->backend = arg + 10;
      /* llvm is implemented; qbe is a recognised SRS backend name (reported as unavailable
       * later with BACKEND_ERROR); anything else is a command-line error (exit 2). */
      if (strcmp(opts->backend, "llvm") != 0 && strcmp(opts->backend, "qbe") != 0) {
        return DRIVER_EXIT_USAGE;
      }
    } else if (strncmp(arg, "--lang=", 7) == 0) {
      opts->lang = arg + 7;
      if (strcmp(opts->lang, "cminor") != 0 && strcmp(opts->lang, "c17") != 0) {
        return DRIVER_EXIT_USAGE;
      }
    } else if (arg[0] == '-') {
      return DRIVER_EXIT_USAGE;
    } else if (positional++ == 0) {
      opts->source_path = arg;
    } else {
      return DRIVER_EXIT_USAGE;
    }
  }

  if (stage_flag_count(opts) > 1) {
    return DRIVER_EXIT_USAGE;
  }

  if (!opts->help && !opts->version && !opts->capabilities && !opts->source_path) {
    return DRIVER_EXIT_USAGE;
  }

  return DRIVER_EXIT_OK;
}

char *driver_capabilities_text(void) {
  char *llc_line = backend_llvm_version();
  char buf[2048];
  snprintf(buf, sizeof(buf),
           "language: %s\n"
           "compiler: cminorcc %s\n"
           "target: %s\n"
           "backends: llvm\n"
#ifdef CMINOR_USE_FLEX_BISON
           "frontend: flex+bison\n"
#else
           "frontend: handwritten-fallback\n"
#endif
           "llvm.llc: %s\n"
           "source_forms: .cm .c\n"
           "preprocessing: disabled\n"
           "types: int (i32), void return\n"
           "max_params: %d\n"
           "max_input_bytes: %d\n"
           "max_tokens: %d\n"
           "max_block_nesting: %d\n"
           "max_expr_nesting: %d\n"
           "max_locals_per_block: %d\n"
           "max_line_chars: %d\n"
           "max_functions: %d\n"
           "optional_extensions: c17 (--lang=c17; Extended C mode, off by default); c17-optimizer (--opt/-O1/--dump-opt-ir, --lang=c17 only)\n"
           "languages: cminor c17\n"
           "excluded: char bool unsigned float double pointers arrays structs unions enums "
           "globals typedef; hex/octal/binary/float/suffixed/string/char literals; ++ -- "
           "compound-assignment bitwise shifts ?: casts comma; do-while switch case goto labels; "
           "variadics function-pointers external-library-calls separate-translation-units; "
           "preprocessing line-splicing\n",
           CMINOR_LANGUAGE_VERSION, CMINORCC_VERSION_STRING, CMINOR_TARGET_TRIPLE,
           llc_line ? llc_line : "unknown", CMINOR_MAX_PARAMS, CMINOR_MAX_SOURCE_BYTES,
           CMINOR_MAX_TOKENS, CMINOR_MAX_BLOCK_NESTING, CMINOR_MAX_EXPR_NESTING,
           CMINOR_MAX_LOCALS_PER_BLOCK, CMINOR_MAX_LINE_CHARS, CMINOR_MAX_FUNCTIONS);
  free(llc_line);
  size_t n = strlen(buf) + 1;
  char *copy = malloc(n);
  if (copy) {
    memcpy(copy, buf, n);
  }
  return copy;
}

static bool valid_source_suffix(const char *path) {
  size_t n = strlen(path);
  if (n >= 3 && strcmp(path + n - 3, ".cm") == 0) {
    return true;
  }
  if (n >= 2 && strcmp(path + n - 2, ".c") == 0) {
    return true;
  }
  return false;
}

static int default_output_path(char *buf, size_t cap, const char *src, const char *new_ext) {
  size_t n = strlen(src);
  const char *dot = strrchr(src, '.');
  size_t base_len = dot ? (size_t)(dot - src) : n;
  if (base_len + strlen(new_ext) + 1 > cap) {
    return -1;
  }
  memcpy(buf, src, base_len);
  buf[base_len] = '\0';
  strcat(buf, new_ext);
  return 0;
}

int driver_run(const CompilerOptions *opts) {
  if (!opts) {
    return DRIVER_EXIT_USAGE;
  }

  if (opts->optimize && !(opts->lang && strcmp(opts->lang, "c17") == 0)) {
    DiagnosticBag bag;
    diag_init(&bag);
    diag_error(&bag, DIAG_COMMAND_ERROR,
               "--opt/-O1/--dump-opt-ir require --lang=c17; optimization is not part of the C Minor SRS baseline",
               NULL, 0, 0);
    diag_print_all(&bag, stderr);
    diag_free(&bag);
    return DRIVER_EXIT_USAGE;
  }

  if (opts->help) {
    usage(stdout);
    return DRIVER_EXIT_OK;
  }
  if (opts->version) {
    printf("cminorcc %s\n", CMINORCC_VERSION_STRING);
    return DRIVER_EXIT_OK;
  }
  if (opts->capabilities) {
    char *text = driver_capabilities_text();
    fputs(text, stdout);
    free(text);
    return DRIVER_EXIT_OK;
  }

  if (!opts->source_path || !valid_source_suffix(opts->source_path)) {
    DiagnosticBag bag;
    diag_init(&bag);
    diag_error(&bag, DIAG_COMMAND_ERROR, "source must be a .cm or .c file", NULL, 0, 0);
    diag_print_all(&bag, stderr);
    diag_free(&bag);
    return DRIVER_EXIT_USAGE;
  }

  DiagnosticBag bag;
  diag_init(&bag);

  SourceFile source;
  if (source_load(&source, opts->source_path, &bag) != 0) {
    diag_print_all(&bag, stderr);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_ERROR;
  }

  if (opts->lang && strcmp(opts->lang, "c17") == 0) {
    size_t plen = strlen(opts->source_path);
    if (plen >= 3 && strcmp(opts->source_path + plen - 3, ".cm") == 0) {
      /* C Minor input is never preprocessed or widened (SRS OPT-EXT-005) */
      diag_error(&bag, DIAG_COMMAND_ERROR,
                 "--lang=c17 compiles .c files; .cm files are C Minor sources (drop --lang=c17)", NULL, 0, 0);
      diag_print_all(&bag, stderr);
      source_free(&source);
      diag_free(&bag);
      return DRIVER_EXIT_USAGE;
    }
    int rc = c17_driver_run(opts, &source, &bag);
    source_free(&source);
    diag_free(&bag);
    return rc;
  }

  if (source.length > CMINOR_MAX_SOURCE_BYTES) {
    diag_error(&bag, DIAG_LIMIT_ERROR, "input exceeds 32 KiB", source.path, 0, 0);
    diag_print_all(&bag, stderr);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_ERROR;
  }

  if (opts->dump_tokens) {
    LexerState lexer;
    lexer_state_init(&lexer, &source, &bag);
    if (lexer_tokenize_all(&lexer) != 0 || diag_has_errors(&bag)) {
      diag_print_all(&bag, stderr);
      lexer_state_free(&lexer);
      source_free(&source);
      diag_free(&bag);
      return DRIVER_EXIT_ERROR;
    }
    if (lexer.token_count > (size_t)CMINOR_MAX_TOKENS) {
      diag_error(&bag, DIAG_LIMIT_ERROR, "token count exceeds 4000", source.path, 0, 0);
      diag_print_all(&bag, stderr);
      lexer_state_free(&lexer);
      source_free(&source);
      diag_free(&bag);
      return DRIVER_EXIT_ERROR;
    }
    dump_tokens(lexer.tokens, lexer.token_count, stdout);
    lexer_state_free(&lexer);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_OK;
  }

  CompileStage stage = STAGE_ASM;
  if (opts->check_only) {
    stage = STAGE_SEMANTIC;
  } else if (opts->dump_ast) {
    stage = STAGE_PARSE;
  } else if (opts->dump_symbols) {
    stage = STAGE_SEMANTIC;
  } else if (opts->dump_ir) {
    stage = STAGE_IR;
  } else if (opts->emit_backend_ir) {
    stage = STAGE_LLVM;
  }

  CompileResult result;
  compile_result_init(&result);
  if (compile_source(&source, stage, &bag, &result) != 0 || diag_has_errors(&bag)) {
    diag_print_all(&bag, stderr);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_ERROR;
  }

  if (opts->dump_ast) {
    ast_print_program(result.program, stdout);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_OK;
  }

  if (opts->dump_symbols) {
    semantic_dump_symbols(result.semantic, stdout);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_OK;
  }

  if (opts->check_only) {
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_OK;
  }

  if (opts->dump_ir) {
    ir_dump(result.ir, stdout);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_OK;
  }

  if (opts->backend && strcmp(opts->backend, "llvm") != 0) {
    diag_error(&bag, DIAG_BACKEND_ERROR,
               "QBE backend not implemented in this baseline; use --backend=llvm", NULL, 0, 0);
    diag_print_all(&bag, stderr);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_ERROR;
  }

  if (opts->emit_backend_ir) {
    if (opts->output_path) {
      FILE *f = fopen(opts->output_path, "wb");
      if (!f) {
        diag_error(&bag, DIAG_IO_ERROR, "cannot write output", opts->output_path, 0, 0);
        diag_print_all(&bag, stderr);
        compile_result_clear(&result);
        source_free(&source);
        diag_free(&bag);
        return DRIVER_EXIT_ERROR;
      }
      fputs(result.llvm_text, f);
      fclose(f);
    } else {
      fputs(result.llvm_text, stdout);
    }
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_OK;
  }

  char out_path[4096];
  if (opts->output_path) {
    strncpy(out_path, opts->output_path, sizeof(out_path));
    out_path[sizeof(out_path) - 1] = '\0';
  } else if (default_output_path(out_path, sizeof(out_path), opts->source_path, ".s") != 0) {
    diag_error(&bag, DIAG_IO_ERROR, "output path too long", opts->source_path, 0, 0);
    diag_print_all(&bag, stderr);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_ERROR;
  }

  if (backend_llc_emit_asm(result.llvm_text, out_path, &bag) != 0) {
    diag_print_all(&bag, stderr);
    compile_result_clear(&result);
    source_free(&source);
    diag_free(&bag);
    return DRIVER_EXIT_ERROR;
  }

  compile_result_clear(&result);
  source_free(&source);
  diag_free(&bag);
  return DRIVER_EXIT_OK;
}

int driver_main(int argc, char **argv) {
  CompilerOptions opts;
  int prc = driver_parse_args(argc, argv, &opts);
  if (prc != DRIVER_EXIT_OK) {
    if (!opts.help && !opts.version && !opts.capabilities) {
      DiagnosticBag bag;
      diag_init(&bag);
      diag_error(&bag, DIAG_COMMAND_ERROR, "invalid command-line arguments", NULL, 0, 0);
      diag_print_all(&bag, stderr);
      diag_free(&bag);
      usage(stderr);
    }
    return prc == DRIVER_EXIT_OK ? DRIVER_EXIT_OK : DRIVER_EXIT_USAGE;
  }
  return driver_run(&opts);
}