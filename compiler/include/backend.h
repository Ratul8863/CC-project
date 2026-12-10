/*
 * backend.h — Invoke the approved LLVM backend (llc) to produce GNU assembly.
 */
#ifndef CMINOR_BACKEND_H
#define CMINOR_BACKEND_H

#include "diagnostics.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Write ll_text to a temporary .ll file, run:
 *   llc -march=x86-64 -filetype=asm ...
 * and atomically place the result at out_s_path.
 *
 * Returns 0 on success; records DIAG_BACKEND_ERROR in bag on failure.
 */
int backend_llc_emit_asm(const char *ll_text, const char *out_s_path, DiagnosticBag *bag);

/*
 * Optional helpers for --capabilities and tests.
 * find_backend_tool returns a heap path or NULL.
 */
char *backend_find_tool(const char *name);
char *backend_llvm_version(void); /* malloc’d string; caller frees */

#ifdef __cplusplus
}
#endif

#endif /* CMINOR_BACKEND_H */