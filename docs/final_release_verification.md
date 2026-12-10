# Final release verification report

Date: **2026-12-10**  
Compiler: `cminorcc` (C Minor, Flex+Bison+TAC→LLVM `llc`)  
Verdict: **ACCEPTED**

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
