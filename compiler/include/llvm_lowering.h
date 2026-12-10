/*
 * llvm_lowering.h — Lower student IR to textual LLVM IR (i32, System V AMD64).
 */
#ifndef CMINOR_LLVM_LOWERING_H
#define CMINOR_LLVM_LOWERING_H

#include "ir.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Lower module to a single LLVM IR source buffer.
 * Returns 0 on success; *out_text is malloc’d and must be freed with free().
 * Returns -1 on allocation or internal lowering failure (out_text set to NULL).
 */
int lower_ir_to_llvm(const IRModule *module, char **out_text);

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_LLVM_LOWERING_H */