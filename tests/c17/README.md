# Extended C (C17) mode tests

Run on Windows (MSYS2 UCRT64 tools on `PATH`) or Linux:

```
python tests/run_c17_tests.py      # positive programs, neg/ diagnostics, --opt re-runs
python tests/c17/run_robust.py     # malformed-input robustness corpus
```

## Layout

| Path | Meaning |
|------|---------|
| `<name>.c` + `<name>.out` | Positive program and its exact expected stdout. Optional `<name>.in` is fed to stdin; optional `<name>.exit` holds the expected exit status (default 0). |
| `neg/<name>.c` + `neg/<name>.err` | Program with a student-style mistake. `cminorcc --lang=c17 --check` must exit non-zero and print the diagnostic category named in `.err` (`SYNTAX_ERROR`, `NAME_ERROR`, `TYPE_ERROR`, `CALL_ERROR`, `RETURN_ERROR`, `CONTROL_FLOW_ERROR`, ...). |
| `opt/` | Optimizer checks (see `run_c17_tests.py`). |
| `robust/<name>.c` | Malformed or pathological sources (truncated files, token mutations, unterminated literals, stray bytes, thousands of nested parentheses/blocks/calls, very long binary chains, unbalanced `#if`, missing headers). Each must produce a categorised diagnostic and exit status 1 within 5 seconds: no crash, no hang. |

Every positive program is compiled by the student compiler only
(`cminorcc --lang=c17 x.c -o x.s`); the system toolchain only assembles and
links the generated `.s` file (`gcc -no-pie x.s -lm` on Linux, `clang x.s`
on Windows).

## Where the expected outputs come from

Expected outputs were derived by hand from the C17 standard. For the larger
student-style programs (formatted `printf`, sorting, recursion, data
structures, math library output) the hand-derived values were additionally
cross-checked against a **reference C compiler used only as a test oracle**:
the program was built with `gcc -std=gnu17` inside the `cminor-verify:alpine`
Docker image, run with the same stdin, and its stdout/exit status were
compared with ours. That oracle is part of the test-authoring process only:
it is never invoked by the test runners, the Studio backend or `cminorcc`,
and the product never compiles a `.c` file with gcc or clang.

Programs are written so that the expected output is identical on Linux
(LP64, glibc/musl) and Windows (LLP64, UCRT):

* no `%p` values, no `sizeof(long)` or `long` values outside 32 bits;
* no output that depends on `rand()` values (only that it runs);
* no unspecified evaluation order (e.g. two side-effecting calls in one
  argument list);
* no `%n` (disabled in UCRT) and no `long double`.

The `robust/` corpus is generated deterministically (fixed random seed) from a
small valid program by truncation and token mutation, plus hand-written
pathological cases.
