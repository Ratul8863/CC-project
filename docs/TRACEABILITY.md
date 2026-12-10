# Requirement traceability

Machine-readable ledger: [`requirement_traceability.csv`](requirement_traceability.csv).

Status meanings: `NOT_STARTED`, `IN_PROGRESS`, `IMPLEMENTED`, `VERIFIED`, `FAILED`, `BLOCKED`.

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

Suite (clean Alpine + Ubuntu ASan): **PASS=232 FAIL=0**.

## Compulsory requirements lacking perfect toolchain match (still functionally verified)

| ID | Gap | Mitigation / evidence |
|----|-----|------------------------|
| EXT-004 | SRS LLVM **23.1.3** unavailable | LLVM **19.1.7** (Alpine) / **18.1.3** (Ubuntu ASan host); native e2e PASS |
| Remote CI | Actions run not observed here | Local Ubuntu 24.04 + Alpine Docker evidence; workflow ready |

No compulsory language/pipeline requirement remains **FAILED**. Optional ASan is no longer a release blocker on glibc.
