# Final release verification report

Date: **2026-12-10**  
Compiler: `cminorcc` (C Minor, Flex+Bison+TAC→LLVM `llc`)  
Verdict: **ACCEPTED**

> **Note added 2026-12-15:** this report is a historical record of 2026-12-10 and is kept unchanged. Its **PASS=232** figures predate the suite growth. Current numbers: C Minor suite **275/275** (303 total in `tests/run_tests.py` including the C17 cases), C17 runner `tests/run_c17_tests.py` **65/65** (including the `--opt` reruns), SRS probe `scripts/srs_probe.py` **226/226**, C Minor goldens **180/180** byte-identical. Final numbers and their provenance: [final_report.md](final_report.md) and [test_results.md](test_results.md). Since this report the project also gained the opt-in Extended C mode (`--lang=c17`) with an optional optimizer, and the Studio executors `docker` and `remote` (see [deployment.md](deployment.md)).

## Observed suite results

| Host | Build | Result |
|------|-------|--------|
| Alpine `cminor-verify:alpine` | Clean `USE_FLEX_BISON=1` | **PASS=232 FAIL=0** |
| Ubuntu 24.04 glibc | ASan+UBSan (`scripts/ubuntu_asan_verify.sh`) | **ASAN_SMOKE_OK** + **PASS=232 FAIL=0** |

Category counts: positive **36**, negative **36**, malformed **100** (5s timeout), native e2e **36**, boundary **8**, plus CLI/dumps/backend cases → **232** total.

## Compulsory SRS vs optional tools

| Item | Class | Evidence |
|------|-------|----------|
| ≥50 functional cases | Compulsory | 72 distinct (36+36) |
| ≥100 malformed @ ≤5s | Compulsory | 100 mutations; `TIMEOUT=5.0` |
| Native ELF execution | Compulsory | 36 e2e PASS |
| Resource minima | Compulsory | 8 `bound_*` PASS; capabilities advertise limits |
| Flex+Bison consistency | Compulsory | `frontend: flex+bison`; `yylex`/`yyparse` linked; dump uses Flex |
| Traceability ledger | Compulsory documentation | `docs/requirement_traceability.csv` |
| ASan/UBSan | **Optional** quality tool | VERIFIED Ubuntu; Alpine musl link blocked |
| React + Express | Future host | Contract only — **not implemented** |

## Remaining evidence gaps (non-blocking)

1. **EXT-004**: SRS LLVM 23.1.3 unavailable; verified with LLVM 19.1.7 / 18.1.3.
2. **Remote GitHub Actions**: workflow present (`project/.github/workflows/cminor-linux.yml` and monorepo root); remote run PASS not claimed — local Ubuntu container is the observed sanitizer evidence.
3. **Windows host native run**: not an acceptance target; Linux Docker evidence used instead.

## Web readiness

Ready to integrate: stable CLI exit codes, stage dumps, diagnostics shape, and JSON contract in `docs/web_integration_contract.md`. **Do not begin web development until explicitly requested.**

## Preservation

Prior lab trees (`labs/`, `sec_59_*`) were not modified as part of this release verification.
