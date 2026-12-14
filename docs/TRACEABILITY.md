# Requirement traceability

Machine-readable ledger: [`requirement_traceability.csv`](requirement_traceability.csv).

Status meanings: `VERIFIED` (automated test passes), `VERIFIED_BY_INSPECTION` (document/code review evidence; no executable test), `TEAM_PENDING` (team or course process action still required), `IMPLEMENTED`, `FAILED`, `BLOCKED`.

## Coverage (2026-12-15, SRS v1.0)

The ledger has one row for every one of the **98 compulsory IDs** (CM-SCP, EXT, CM-LANG, CM-LEX, CM-SYN, CM-SEM, CM-EXP, CM-STM, CM-IR, CM-CG, CM-CLI, CM-DIA, CM-NFR, CM-VER, CM-DEL, CM-CHG), plus two supplementary rows (ASan, web contract).

| Status | Count |
|--------|------:|
| VERIFIED | 88 |
| VERIFIED_BY_INSPECTION | 9 (EXT-005, EXT-009, CM-SEM-007, CM-VER-001, CM-VER-005, CM-DEL-001/002/003/005) |
| TEAM_PENDING | 2 (CM-VER-006 live walkthrough, CM-CHG-001 instructor-approved change control) |
| FAILED | 0 |

Suite: **PASS=275 FAIL=0**, offline (`docker run --network none`), Alpine 3.22, Flex/Bison, LLVM 20.1.8.

## Final release summary (2026-12-10)

| Area | Status |
|------|--------|
| Flex dump-tokens + parse | **VERIFIED** |
| Functional 36+36 / malformed 100 @ 5s | **VERIFIED** |
| Native e2e ×36 | **VERIFIED** |
| Resource boundaries (enforced + tested) | **VERIFIED** |
| CLI `[COMMAND_ERROR]` diagnostics | **VERIFIED** |
| `.s` preserve on llc failure | **VERIFIED** |
| ASan/UBSan (optional tool) | **VERIFIED** on Ubuntu 24.04; Alpine musl link **BLOCKED** |
| Web contract doc | **IMPLEMENTED** (not a compulsory runtime feature) |
| GitHub Actions remote | prepared; remote PASS **not claimed** |

Suite 2026-12-10 (clean Alpine + Ubuntu ASan): PASS=232 FAIL=0. Superseded by the 275-case run above.

## Compulsory requirements lacking perfect toolchain match (still functionally verified)

| ID | Gap | Mitigation / evidence |
|----|-----|------------------------|
| EXT-004 | SRS LLVM **23.1.3** unavailable | LLVM **20.1.8** (Alpine) / **18.1.3** (Ubuntu ASan host); native e2e PASS |
| Remote CI | Actions run not observed here | Local Ubuntu 24.04 + Alpine Docker evidence; workflow ready |

No compulsory language/pipeline requirement remains **FAILED**. Optional ASan is no longer a release blocker on glibc.
