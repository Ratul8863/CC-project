# Extended C (C17) feature support matrix

Status meanings:
- **Implemented**: code exists in `compiler/src/c17/`.
- **Partial**: implemented with the stated limits.
- **Not supported**: rejected with a diagnostic.

The **Test evidence** column cites the automated test that exercises each row. Every `tests/c17/<name>.c` program is run by `tests/run_c17_tests.py` (compile with `cminorcc --lang=c17`, link the `.s`, compare stdout and exit code with `<name>.out` / `<name>.exit`, stdin from `<name>.in`), and is run again with `--opt`, where it must produce the same output. On Linux, `tests/run_tests.py` runs the same programs as `c17_run_<name>` and the negatives as `c17_neg_<name>`. Rows marked "no automated test" are implemented but no test targets them. No row claims ISO C17 conformance.

Evidence as of 2026-12-15. Current pass counts are in [final_report.md](final_report.md) and [test_results.md](test_results.md).

| Area | Feature | Status | Test evidence |
|------|---------|--------|---------------|
| Types | `void _Bool char short int long long long`, `signed`/`unsigned`, `float double` | Implemented (`long double` = `double`) | `tests/c17/bits.c` (`unsigned`, `signed char`, `unsigned char`), `recursion.c` (`long long`), `mathlib.c`, `globals.c` (`float`/`double`), `macros.c` (`bool` via `<stdbool.h>`), `opt/wrap.c` (`short`, `long long`, narrowing). `long double`: no automated test |
| Types | Pointers, pointer arithmetic, `ptr - ptr` | Implemented | `tests/c17/pointers.c`, `strings.c` (`p - buf`) |
| Types | Arrays, multidimensional arrays, array decay | Implemented (no VLAs) | `tests/c17/arrays.c` |
| Types | `struct`, `union`, `enum`, `typedef`, member access `.` `->` | Implemented (no bit-fields, no anonymous members) | `tests/c17/structs.c`, `memory.c` (`typedef struct Node`, `->`); `tests/c17/neg/no_member.c` |
| Types | Function pointers | Implemented | `tests/c17/funcptr.c` (including `qsort` comparator) |
| Types | `const` | Implemented (assignment to const diagnosed); `volatile`/`restrict` accepted and ignored | `tests/c17/neg/const_assign.c`. `volatile`/`restrict`: no automated test |
| Types | `_Atomic _Complex _Alignas _Thread_local _Generic` | Not supported | no automated test |
| Storage | `static` globals/functions, `static` locals, `extern` | Implemented | `tests/c17/globals.c` (`static`), `opt/semantics.c`. `extern`: no automated test |
| Expressions | Arithmetic, relational, logical (short-circuit), bitwise, shifts | Implemented | `tests/c17/bits.c` (bitwise, shifts), `control.c`, `opt/semantics.c` (`&&`/`||`) |
| Expressions | Compound assignment, `++`/`--`, `?:`, comma, casts, `sizeof`, `_Alignof` | Implemented | `tests/c17/arrays.c`, `pointers.c`, `control.c`, `structs.c` (`sizeof`), `opt/floats.c` (casts). `_Alignof`: no automated test |
| Expressions | Compound literals, statement expressions | Not supported | no automated test |
| Statements | `if/else`, `while`, `do-while`, `for` (with declarations), `switch/case/default`, `break`, `continue`, `goto`/labels, `return` | Implemented | `tests/c17/control.c`; negatives `neg/break_outside.c`, `neg/dup_case.c`, `neg/bad_goto.c` |
| Functions | Prototypes, recursion, `int main(void)` / `int main(int, char*[])`, implicit `return 0` from `main` | Implemented | `tests/c17/recursion.c`; `exitcode.c` (`exit(42)`); negatives `neg/arity.c`, `neg/implicit_fn.c`, `neg/no_main.c`, `neg/void_return.c`. `main(int, char*[])` and implicit `return 0`: no automated test |
| Functions | User-defined variadic functions (`<stdarg.h>`) | Not supported | no automated test |
| Functions | Struct by value to/from library functions | Not supported (diagnosed) | no automated test |
| Initializers | Scalars, arrays, nested lists, strings for `char[]`, designators `[i]=` / `.m=` | Implemented | `tests/c17/arrays.c` (nested lists), `structs.c` (struct array lists), `globals.c` (global initializers), `opt/semantics.c`. Designators: no dedicated test |
| Literals | Integer (dec/hex/oct/bin + suffixes), floating, char, string (with concatenation) | Implemented | `tests/c17/bits.c` (hex, `u` suffix), `opt/wrap.c` (octal), `mathlib.c` (floating), `arrays.c`/`memory.c` (char escapes). Binary literals and string concatenation: no automated test |
| Literals | Wide/Unicode literals, multi-character constants | Not supported | no automated test |
| Preprocessor | `#include <…>` (bundled headers), `#define` (object/function-like, `#`, `##`, `__VA_ARGS__`), `#undef`, conditionals, `defined`, `#error`, `#pragma once` | Implemented | `tests/c17/macros.c` (function-like macros, `##`, `#if`/`#else`); every test includes bundled headers. `__VA_ARGS__`, `#undef`, `defined`, `#error`, `#pragma once`: no automated test |
| Preprocessor | User header files (`#include "x.h"`) | Not supported (single-file compiler) | no automated test |
| Library | `stdio.h`: `printf scanf getchar putchar puts fgets fprintf sprintf snprintf sscanf …` | Implemented (real libc) | `tests/c17/io_sum.c`, `io_multi.c` (`scanf`, `fprintf(stderr, …)`), `io_getchar.c` (`getchar`), `strings.c` (`sscanf`) |
| Library | `stdlib.h`: `malloc calloc realloc free exit atoi strtol rand qsort …` | Implemented | `tests/c17/memory.c` (`malloc`/`calloc`/`realloc`/`free`), `funcptr.c` (`qsort`), `exitcode.c` (`exit`) |
| Library | `string.h`, `ctype.h`, `math.h` (linked with `-lm`), `assert.h`, `time.h`, `limits.h`, `stdint.h`, `stdbool.h`, `stddef.h` | Implemented | `tests/c17/mathlib.c` (`math.h`), `strings.c` (`string.h`), `io_getchar.c` (`ctype.h`), `macros.c` (`limits.h`, `stdbool.h`). `assert.h`, `time.h`, `stdint.h`: no automated test |
| I/O | stdin from the Studio panel; stdout/stderr captured separately | Implemented | CLI: `tests/c17/io_sum.in`, `io_multi.in`, `io_getchar.in` fed by `run_c17_tests.py`. End to end through the API: `scripts/api_feature_test.mjs` runs every C17 example with its sample stdin, including `c17_sum_scanf` (`12 30\n`) and `c17_uppercase`, and requires exit 0 and non-empty stdout. Separate stderr capture: no assertion |
| Optimization | Optional C17 optimizer (`--opt` / `-O1`): constant folding, constant/copy propagation, local CSE, strength reduction, integer algebraic simplification, dead-code/dead-store/dead-alloca elimination, branch folding, unreachable-block elimination | Implemented (C17 only) | `tests/c17/opt/*.c` + `.check` (`cse`, `deadcode`, `floats`, `fold_return`, `semantics`, `strength`, `wrap`) check `--dump-opt-ir` statistics and contents in `run_c17_tests.py`; all positive programs re-run with `--opt` (`run-O1`, `opt-run-O1`) |
| Optimization | Optimized IR dump (`--dump-opt-ir`) and Studio "Optimized IR" tab | Implemented (C17 only) | `backend/tests/optimizer.test.js` (stat header parsing; real compiler folds to `ret i32 16`), `backend/tests/api.integration.test.js` ("analyze returns optimized IR for C17 only"), `frontend/src/utils/optIr.test.ts` |
| Optimization | C Minor rejects `--opt` / `--dump-opt-ir` (exit 2, `COMMAND_ERROR`) | By design (not in SRS baseline) | `backend/tests/optimizer.test.js` (C Minor `--dump-opt-ir` exits 2) |
