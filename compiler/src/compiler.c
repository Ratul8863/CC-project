/*
 * compiler.c — High-level multi-stage compile pipeline.
 */

#include "compiler.h"

#include "backend.h"
#include "lexer.h"
#include "llvm_lowering.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void compile_result_init(CompileResult *result) {
  if (!result) {
    return;
  }
  memset(result, 0, sizeof(*result));
}

void compile_result_clear(CompileResult *result) {
  if (!result) {
    return;
  }
  ast_free_program(result->program);
  semantic_context_free(result->semantic);
  ir_free_module(result->ir);
  free(result->llvm_text);
  compile_result_init(result);
}

int compile_source(const SourceFile *source, CompileStage max_stage, DiagnosticBag *bag,
                   CompileResult *result) {
  if (!source || !bag || !result) {
    return -1;
  }
  compile_result_clear(result);

  if (max_stage == STAGE_LEX) {
    LexerState lexer;
    lexer_state_init(&lexer, source, bag);
    if (lexer_tokenize_all(&lexer) != 0 || diag_has_errors(bag)) {
      lexer_state_free(&lexer);
      result->success = false;
      return -1;
    }
    lexer_state_free(&lexer);
    result->success = true;
    return 0;
  }

  Program *program = parse_file(source, bag);
  if (!program || diag_has_errors(bag)) {
    result->success = false;
    return -1;
  }
  result->program = program;

  if (max_stage == STAGE_PARSE) {
    result->success = true;
    return 0;
  }

  SemanticContext *ctx = NULL;
  if (!semantic_analyze(program, bag, &ctx)) {
    result->success = false;
    return -1;
  }
  result->semantic = ctx;

  if (max_stage == STAGE_SEMANTIC) {
    result->success = true;
    return 0;
  }

  IRModule *ir = generate_ir(program);
  if (!ir) {
    diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "IR generation failed", source->path, 0, 0);
    result->success = false;
    return -1;
  }
  result->ir = ir;

  {
    char why[512];
    if (ir_validate(ir, why, sizeof(why)) != 0) {
      char msg[640];
      snprintf(msg, sizeof(msg), "internal error: invalid student IR (%s)", why);
      diag_error(bag, DIAG_UNSUPPORTED_FEATURE, msg, source->path, 0, 0);
      result->success = false;
      return -1;
    }
  }

  if (max_stage == STAGE_IR) {
    result->success = true;
    return 0;
  }

  char *llvm_text = NULL;
  if (lower_ir_to_llvm(ir, &llvm_text) != 0 || !llvm_text) {
    diag_error(bag, DIAG_UNSUPPORTED_FEATURE, "LLVM lowering failed", source->path, 0, 0);
    result->success = false;
    return -1;
  }
  result->llvm_text = llvm_text;

  if (max_stage == STAGE_LLVM || max_stage == STAGE_ASM) {
    result->success = true;
    return 0;
  }

  result->success = true;
  return 0;
}