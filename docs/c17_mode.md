# Extended C mode (`--lang=c17`)

Opt-in mode that compiles a broader subset of ISO C17 with real standard I/O. The default stays strict C Minor (`--lang=cminor`), which `--capabilities` reports as `optional_extensions: c17 (--lang=c17; Extended C mode, off by default)` (CM-CHG-002). **This is not a claim of ISO C17 conformance.** Only the features listed in [feature_matrix.md](feature_matrix.md) are supported, and their status there is backed by tests.

## Usage

```sh
cminorcc --lang=c17 prog.c -o prog.s     # student pipeline -> LLVM IR -> llc -> .s
gcc prog.s -o prog -lm                    # assemble + link only (never compiles prog.c)
./prog < input.txt
```

Every stage flag works in this mode: `--check`, `--dump-tokens` (tokens after preprocessing, user file only), `--dump-ast`, `--dump-symbols`, `--dump-ir` (typed student IR), `--emit-backend-ir`. The exit codes are the same as in C Minor: 0 ok, 1 source/backend error, 2 usage. Source limit: 256 KiB.

## Pipeline (`compiler/src/c17/`)

| Phase | File | Notes |
|-------|------|-------|
| Lexical analysis | `c17_lex.c` | CRLF and backslash-newline splices, comments, all C17 punctuators incl. digraphs, char/string escapes, integer literal typing (decimal/hex/octal/binary, `u`/`l`/`ll` suffixes), floating literals |
| Preprocessing | `c17_pp.c`, `c17_headers.c` | `#include <…>` of bundled headers, object/function-like macros, `#`, `##`, `__VA_ARGS__`, `#if/#ifdef/#ifndef/#elif/#else/#endif`, `defined`, `#undef`, `#error`, `#pragma once`, `__FILE__`, `__LINE__`; `__DATE__`/`__TIME__` are fixed for deterministic output |
| Syntax analysis | `c17_parse.c` | Recursive descent with typedef-aware scopes; name/type errors are deferred to the semantic phase |
| Semantic analysis | `c17_sema.c` | Promotions, usual arithmetic conversions, pointer arithmetic, implicit conversions, lvalue/const checks, call checks, return checks, break/continue/case placement, goto labels, `main` signature |
| Intermediate code | `c17_ir.c` | Typed three-address IR (every local is an alloca; `switch` → compare chain; `&&`/`||`/`?:` → branches) |
| Target code | `c17_llvm.c` → `backend.c` | Textual LLVM IR (opaque `ptr`), then `llc -O0` |

Data layout is x86-64: `long` is 8 bytes on Linux (LP64) and 4 bytes on native Windows (LLP64); plain `char` is signed.

## Standard library

These headers are bundled. They contain declarations only, and every call goes to the real C library at link time:

`stdio.h stdlib.h string.h ctype.h math.h stdbool.h stddef.h stdint.h limits.h assert.h time.h`

Including any other header, or a user `"file.h"`, is an `UNSUPPORTED_FEATURE` error (the online compiler builds one file). `<stdarg.h>` exists but raises `#error`, because user-defined variadic functions are not supported. Calling the library's variadic functions (`printf`, `scanf`, …) works.

## Not supported (diagnosed, not silently accepted)

- User-defined variadic functions (`<stdarg.h>`)
- `_Atomic`, `_Complex`, `_Thread_local`, `_Alignas`, `_Generic`
- Bit-fields, anonymous struct/union members, compound literals
- Variable-length arrays
- Wide and Unicode literals (`L"…"`, `u'…'`, `U"…"`), multi-character constants
- Passing or returning structs by value to or from **library** functions (between user functions it works)
- `long double` is treated as `double`
- No optimization passes yet (planned milestone)

## Optimizer (`--opt` / `-O1`, `--dump-opt-ir`)

Extended C only (`compiler/src/c17/c17_opt.c`). These flags run optional passes
on the typed student IR after it has been validated, and the result is
validated again. The passes run before `--dump-ir`, `--emit-backend-ir` and `.s`
output. `--dump-opt-ir` prints the optimized IR under a `# pass <name>: N`
statistics header.

The passes are:

- constant folding
- constant propagation, which also forwards stores to loads of locals whose
  address is never taken, within a basic block
- copy propagation
- local CSE of pure operations
- strength reduction: `mul`/`udiv`/`urem` by 2^k become `shl`/`lshr`/`and`;
  signed division is never rewritten
- integer algebraic identities
- dead code, dead store and dead alloca elimination
- folding of constant branches, and removal of blocks that become unreachable

Folding wraps at each operand width. It never folds:

- division or remainder by zero
- `INT_MIN / -1`
- shifts by the type width or more
- `frem`
- out-of-range float-to-int conversions
- floating-point identities such as `x + 0.0`

The student IR has no volatile accesses.

In C Minor mode the flags are rejected with `COMMAND_ERROR` (exit 2), because
optimization is not part of the C Minor SRS baseline. The Studio shows the
optimizer output in the **Optimized IR** tab, but programs are still built
without `--opt`. `tests/run_c17_tests.py` runs every C17 program a second time
with `--opt`, and runs the IR checks in `tests/c17/opt/*.check`.

## Execution in the Studio

The Studio sends `lang: "c17"` and the panel's `stdin`. The backend compiles and runs the job in a per-job Docker container. See [security_model.md](security_model.md) and [deployment.md](deployment.md).
