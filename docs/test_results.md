# Test results (final release verification)

Observed: **2026-12-10**.

## Clean Linux (Alpine Flex + Bison + LLVM 19.1.7)

| Metric | Count |
|--------|------:|
| Total executed | 232 |
| PASS | 232 |
| FAIL | 0 |
| BLOCKED | 0 |

### By category

| Category | Count | Result |
|----------|------:|--------|
| CLI | 7 | PASS |
| Positive functional (`--check`) | **36** | PASS |
| Negative functional | **36** | PASS |
| Stage dumps | 6 | PASS |
| Resource boundary | 8 | PASS |
| Malformed/mutated (5s timeout) | **100** | PASS |
| Native e2e (full pipeline + exe exit) | **36** | PASS |
| Backend failure / preserve / diag | 3 | PASS |

Distinct functional inputs (positive + negative): **72** (≥50 SRS minimum).  
Malformed inputs: **100** distinct mutations, each with `TIMEOUT = 5.0` in `tests/run_tests.py`.  
Ledger: `outputs/verification/test_ledger.json`, `test_summary.json`.  
Log: `outputs/verification/test_results_linux.txt`.

## Ubuntu 24.04 ASan/UBSan (optional quality gate)

| Check | Result |
|-------|--------|
| Sanitizer build (`-fsanitize=address,undefined`) | **PASS** — linked on glibc |
| Smoke (`complete_demo`, dumps, short-circuit / loops / logic `.s`, malformed fixtures) | **ASAN_SMOKE_OK** |
| Full suite under sanitizer binary | **PASS=232 FAIL=0** |
| Alpine musl ASan/UBSan link | **BLOCKED** (missing `__asan_*` / `__ubsan_*` runtime symbols) |

Evidence: `outputs/verification/asan_ubuntu_build.log`, `asan_ubuntu_result.txt`, `test_results_asan_ubuntu.txt`, prior Alpine `asan_build.log`.

**Note:** AddressSanitizer is a recommended memory-safety *tool*, not an explicit compulsory SRS acceptance requirement. It is recorded here as optional verification that now passes on Ubuntu glibc after fixing a short-circuit IR temporary leak (`free(out)` after `ir_val_temp` in `ir_builder.c`).

## Demo

`outputs/demo/` regenerated on clean Alpine rebuild; executable exit **0**.

## Flex scanner consistency

| Check | Observed |
|-------|----------|
| `--capabilities` frontend | `flex+bison` |
| Linked symbols | `yylex`, `yyparse`, `flex_lexer_tokenize_all` present |
| `--dump-tokens examples/basic.cm` | Flex kinds (`TOK_INT`, `IDENT`, …) |

## Resource minima exercised

Boundary cases accept at: nest 16, expr nest 16, 32 functions, 6 params, 64 locals, token budget, 2048-char line, 32 KiB source (`bound_*` in suite).
