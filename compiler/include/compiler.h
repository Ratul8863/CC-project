/*
 * compiler.h — Version identifiers and high-level compile API for cminorcc.
 */
#ifndef CMINOR_COMPILER_H
#define CMINOR_COMPILER_H

#include <stdbool.h>

#include "ast.h"
#include "diagnostics.h"
#include "ir.h"
#include "semantic.h"
#include "source.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CMINORCC_VERSION_MAJOR 0
#define CMINORCC_VERSION_MINOR 1
#define CMINORCC_VERSION_PATCH 0
#define CMINORCC_VERSION_STRING "0.1.0"

#define CMINOR_LANGUAGE_VERSION "C Minor 1.0"
#ifdef _WIN32
#define CMINOR_TARGET_TRIPLE "x86_64-w64-windows-gnu"
#else
#define CMINOR_TARGET_TRIPLE "x86_64-pc-linux-gnu"
#endif

/* SRS limits (enforced in driver / lexer). */
#define CMINOR_MAX_SOURCE_BYTES 32768
#define CMINOR_MAX_TOKENS 4000
#define CMINOR_MAX_FUNCTIONS 32
#define CMINOR_MAX_PARAMS 6
#define CMINOR_MAX_BLOCK_NESTING 16
#define CMINOR_MAX_EXPR_NESTING 16
#define CMINOR_MAX_LOCALS_PER_BLOCK 64
#define CMINOR_MAX_LINE_CHARS 2048

typedef enum CompileStage {
  STAGE_LEX = 1,
  STAGE_PARSE,
  STAGE_SEMANTIC,
  STAGE_IR,
  STAGE_LLVM,
  STAGE_ASM
} CompileStage;

typedef struct CompileResult {
  Program *program;
  SemanticContext *semantic;
  IRModule *ir;
  char *llvm_text;
  bool success;
} CompileResult;

void compile_result_init(CompileResult *result);
void compile_result_clear(CompileResult *result);

/*
 * Run the pipeline up to and including max_stage.
 * Ownership of program/semantic/ir/llvm_text is transferred into result.
 */
int compile_source(const SourceFile *source, CompileStage max_stage, DiagnosticBag *bag,
                   CompileResult *result);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_COMPILER_H */