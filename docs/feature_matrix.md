# Extended C (C17) feature support matrix

Status meanings:
- **Implemented**: code exists in `compiler/src/c17/`.
- **Partial**: implemented with the stated limits.
- **Not supported**: rejected with a diagnostic.

The **Test evidence** column must cite a passing test before a row counts as verified. No row claims ISO C17 conformance.

> TODO (integration): fill in *Test evidence* from the `tests/c17/` run and the Linux suite results. Until a row has evidence, its status means "implemented, pending tests".

| Area | Feature | Status | Test evidence |
|------|---------|--------|---------------|
| Types | `void _Bool char short int long long long`, `signed`/`unsigned`, `float double` | Implemented (`long double` = `double`) | TODO |
| Types | Pointers, pointer arithmetic, `ptr - ptr` | Implemented | TODO (`tests/c17/pointers.c`) |
| Types | Arrays, multidimensional arrays, array decay | Implemented (no VLAs) | TODO (`tests/c17/arrays.c`) |
| Types | `struct`, `union`, `enum`, `typedef`, member access `.` `->` | Implemented (no bit-fields, no anonymous members) | TODO |
| Types | Function pointers | Implemented | TODO (`tests/c17/funcptr.c`) |
| Types | `const` | Implemented (assignment to const diagnosed); `volatile`/`restrict` accepted and ignored | TODO (`tests/c17/neg/const_assign.c`) |
| Types | `_Atomic _Complex _Alignas _Thread_local _Generic` | Not supported | — |
| Storage | `static` globals/functions, `static` locals, `extern` | Implemented | TODO (`tests/c17/globals.c`) |
| Expressions | Arithmetic, relational, logical (short-circuit), bitwise, shifts | Implemented | TODO (`tests/c17/bits.c`) |
| Expressions | Compound assignment, `++`/`--`, `?:`, comma, casts, `sizeof`, `_Alignof` | Implemented | TODO |
| Expressions | Compound literals, statement expressions | Not supported | — |
| Statements | `if/else`, `while`, `do-while`, `for` (with declarations), `switch/case/default`, `break`, `continue`, `goto`/labels, `return` | Implemented | TODO (`tests/c17/control.c`) |
| Functions | Prototypes, recursion, `int main(void)` / `int main(int, char*[])`, implicit `return 0` from `main` | Implemented | TODO |
| Functions | User-defined variadic functions (`<stdarg.h>`) | Not supported | — |
| Functions | Struct by value to/from library functions | Not supported (diagnosed) | — |
| Initializers | Scalars, arrays, nested lists, strings for `char[]`, designators `[i]=` / `.m=` | Implemented | TODO |
| Literals | Integer (dec/hex/oct/bin + suffixes), floating, char, string (with concatenation) | Implemented | TODO |
| Literals | Wide/Unicode literals, multi-character constants | Not supported | — |
| Preprocessor | `#include <…>` (bundled headers), `#define` (object/function-like, `#`, `##`, `__VA_ARGS__`), `#undef`, conditionals, `defined`, `#error`, `#pragma once` | Implemented | TODO (`tests/c17/macros.c`) |
| Preprocessor | User header files (`#include "x.h"`) | Not supported (single-file compiler) | — |
| Library | `stdio.h`: `printf scanf getchar putchar puts fgets fprintf sprintf snprintf sscanf …` | Implemented (real libc) | TODO (`tests/c17/io_*.c`) |
| Library | `stdlib.h`: `malloc calloc realloc free exit atoi strtol rand qsort …` | Implemented | TODO (`tests/c17/memory.c`) |
| Library | `string.h`, `ctype.h`, `math.h` (linked with `-lm`), `assert.h`, `time.h`, `limits.h`, `stdint.h`, `stdbool.h`, `stddef.h` | Implemented | TODO (`tests/c17/mathlib.c`, `strings.c`) |
| I/O | stdin from the Studio panel; stdout/stderr captured separately | Implemented in backend/frontend (in progress: end-to-end verification) | TODO |
| Optimization | Constant folding, DCE, CSE, strength reduction; optimized-IR view | **Not implemented yet** (planned milestone) | — |
