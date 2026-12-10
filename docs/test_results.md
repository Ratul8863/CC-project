# Test results (Phase 2)

## Linux container (Flex + Bison + LLVM 19)

| Metric | Count |
|--------|------:|
| Total executed | 149 |
| PASS | 149 |
| FAIL | 0 |
| BLOCKED | 0 |

### By category (`tests/run_tests.py`, Linux Flex/Bison)

| Category | Count | Result |
|----------|------:|--------|
| CLI | 5 | PASS |
| Positive functional (`--check`) | 14 | PASS |
| Stage dumps | 5 | PASS |
| Negative functional | 24 | PASS |
| Distinct malformed/mutated (robust_000–099) | 100 | PASS (5s timeout each) |
| Native execution (complete pipeline) | 1 | PASS |
| Boundary covered inside positives/negatives | ≥4 (loops, recursion, big int, empty params) | PASS |
| Regression (suite re-run after Flex/Bison fixes) | 149 | PASS |
| Backend failure path | covered via e2e + CLI mutex / missing src | PASS |
| Memory safety (ASan/UBSan) | 0 runnable on Alpine | **BLOCKED** |

Functional positive+negative distinct cases: **38** named + stage dumps; with robustness mutations the suite exceeds SRS ≥50 functional and ≥100 malformed minima (149 executed).

Evidence file: `outputs/verification/test_results_linux.txt`

## Memory safety

| Check | Result |
|-------|--------|
| AddressSanitizer / UBSan link on Alpine musl | **BLOCKED** (`libasan` undefined `__sanitizer::struct_sock_fprog_sz`) |
| Frontend checks under normal build | PASS |

Retry ASan on glibc Ubuntu when Docker Hub pulls work, or via GitHub Actions `ubuntu-24.04`.

## Demo evidence

`outputs/demo/` contains tokens, AST, symbols, student IR, `.ll`, `.s`, `.o`, ELF executable, `execution_result.txt` (exit 0).
