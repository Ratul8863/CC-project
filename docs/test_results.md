# Test results (final release verification)

Observed: **2026-12-15** (Milestone 1: SRS compulsory gap closure). Previous baseline 2026-12-10: 232/232.

## Clean Linux (Alpine Flex + Bison + LLVM 20.1.8, `docker run --network none`)

| Metric | Count |
|--------|------:|
| Total executed | 275 |
| PASS | 275 |
| FAIL | 0 |
| BLOCKED | 0 |

### By category

| Category | Count | Result |
|----------|------:|--------|
| CLI | 8 | PASS |
| Positive functional (`--check`) | **36** | PASS |
| Negative functional | **36** | PASS |
| Stage dumps | 6 | PASS |
| Resource boundary | 8 | PASS |
| Malformed/mutated (5s timeout) | **100** | PASS |
| Native e2e (36 examples + long-identifier program) | **37** | PASS |
| Backend failure / preserve | 2 | PASS |
| Codegen (IR validator unit, `opt -passes=verify` on all positives, deterministic `.s`) | 3 | PASS |
| SRS regressions (`reg_*`, CM-CHG-003) | **39** | PASS |

Distinct functional inputs (positive + negative): **72** (≥50 SRS minimum).  
Malformed inputs: **100** distinct mutations, each with `TIMEOUT = 5.0` in `tests/run_tests.py`.  
Ledger: `outputs/verification/test_ledger.json`, `test_summary.json`.  
Log: `outputs/verification/test_results_linux.txt`.

## Ubuntu 24.04 ASan/UBSan (optional quality gate)

| Check | Result |
|-------|--------|
| Sanitizer build (`-fsanitize=address,undefined`) | **PASS** — linked on glibc |
| Smoke (`complete_demo`, dumps, short-circuit / loops / logic `.s`, malformed fixtures) | **ASAN_SMOKE_OK** |
| Full suite under sanitizer binary | **PASS=232 FAIL=0** (observed 2026-12-10, before Milestone 1; not re-run) |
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

## SRS regression cases (Milestone 1)

Each corrected compulsory defect has an automated case in `test_srs_regressions()` (`tests/run_tests.py`):

| Defect (before) | Requirement | Regression IDs |
|-----------------|-------------|----------------|
| Every diagnostic/token reported at line 1; spans 1:1; stray newlines on stdout | CM-DIA-001, CM-SYN-003, CM-CLI-003 | `reg_loc_*`, `reg_clean_stdout_*` |
| Directive after whitespace/comment not detected | CM-LEX-005 | `reg_pp_after_spaces`, `reg_pp_after_comment`, `reg_pp_tab_digraph`, `reg_hash_midline_still_lexical` |
| `4u`, `1.0`, `1e5`, `12abc` split into several tokens | CM-LEX-002 | `reg_lit_*` |
| C23 keywords accepted as identifiers | CM-LEX-001, CM-SCP-005 | `reg_kw_*` |
| `int *p` reported as SYNTAX_ERROR | SRS B.5 | `reg_ptr_decl` |
| Call before declaration accepted | CM-LANG-003, CM-SEM-002 | `reg_call_before_decl`, `reg_call_after_proto_ok`, `reg_self_recursion_ok` |
| Flat `a+b+...` chains counted as nesting | CM-NFR-002 | `reg_flat_chain_40_terms`, `reg_nested16_with_ops`, `reg_nested17_rejected`, `reg_unary_400_bounded` |
| Only the first syntax error reported | CM-SYN-005 | `reg_syntax_recovery` |
| Function redefinition without related note | CM-DIA-001 | `reg_loc_func_redef_note` |
| `--backend=foo` exited 1 | CM-CLI-005 | `reg_backend_unknown_exit2` |
| `--capabilities` listed no exclusions | CM-LANG-006 | `reg_capabilities_exclusions` |
| (coverage added) bare declaration as `if`/`while` body | CM-SYN-004 | `reg_syn004_*` |
| (coverage added) no `.s` for invalid source | CM-SEM-005 | `reg_sem005_no_asm_on_error` |
| (coverage added) all dumps byte-identical; student IR distinct from LLVM IL | CM-IR-004, CM-NFR-004 | `reg_dumps_deterministic`, `reg_student_ir_distinct` |

`n_arr` and `n_bitand` now expect `UNSUPPORTED_FEATURE` (SRS B.5 / CM-LEX-004) instead of `SYNTAX_ERROR`/`LEXICAL_ERROR`.

## SRS conformance checks (2026-12-15)

`scripts/srs_conformance_checks.py`, step `srs_conformance` of `scripts/full_verify_linux.sh`, replaces
the former inspection-only evidence for nine compulsory IDs. Linux reference image: **PASS=9 FAIL=0**
(report: `outputs/verification/srs_conformance_results.txt`).

| ID | What the check executes |
|----|-------------------------|
| EXT-005 | Static scan: `llc` is the only spawned tool and its argv is `-O0`/target/asm/output only. Dynamic: a test-only `llc` spy (`CMINOR_LLC`) for all 36 `examples/*.cm` shows the IR handed to `llc` is byte-identical to `--emit-backend-ir`, and the `.s` is unmodified `llc -O0` output |
| EXT-009 | Every direct npm dependency and every toolchain component in use has a license row; generated Flex/Bison files and every AI tool in git `Co-authored-by` trailers are disclosed |
| CM-SEM-007 | 8 programs that would need init/termination/UB proofs are accepted; 4 final-return violations are rejected with `RETURN_ERROR`; requires CM-VER-005 |
| CM-VER-005 | Test-only clang oracle (UBSan traps, `-Werror=uninitialized`, pattern vs zero auto-init) on 81 execution cases (36 e2e + long-identifier case + 44 `srs_probe.py` runs): 0 UB, 0 divergent exits; self-test on planted overflow, divide-by-zero, `INT_MIN/-1` and uninitialized reads; 36/36 negatives exit nonzero with an in-range `path:line:col` |
| CM-DEL-001/002/003/005 | Required docs and sections exist and match the live `--help`, `driver_parse_args`, `--capabilities`, `driver.h` exit codes, SRS Appendix A, installed tool versions, and resolvable `file:function` code pointers |
| CM-VER-001 | 98 SRS IDs (pinned to the PDF SHA-256) each have one complete ledger row whose paths, function names and test_ids resolve to passing tests |
