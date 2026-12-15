# Requirement traceability

Machine-readable ledger: [`requirement_traceability.csv`](requirement_traceability.csv).

Status meanings: `VERIFIED` (automated test passes), `VERIFIED_BY_INSPECTION` (document/code review evidence; no executable test), `TEAM_PENDING` (team or course process action still required), `IMPLEMENTED`, `FAILED`, `BLOCKED`.

## Coverage (2026-12-15, SRS v1.0)

The ledger has one row for every one of the **98 compulsory IDs** (CM-SCP, EXT, CM-LANG, CM-LEX, CM-SYN, CM-SEM, CM-EXP, CM-STM, CM-IR, CM-CG, CM-CLI, CM-DIA, CM-NFR, CM-VER, CM-DEL, CM-CHG). The list of IDs is [`tests/srs_ids.txt`](../tests/srs_ids.txt), generated from the SRS PDF and pinned to its SHA-256.

Compulsory IDs only (the counts sum to 98):

| Status | Count |
|--------|------:|
| VERIFIED | 96 |
| VERIFIED_BY_INSPECTION | 0 |
| TEAM_PENDING | 2 (CM-VER-006 live walkthrough, CM-CHG-001 instructor-approved change control) |
| FAILED | 0 |
| **Total compulsory** | **98** |

The CSV also has two **supplementary rows that are not SRS IDs and are not counted above**:
`CM-NFR-asan` (optional ASan/UBSan quality run, `VERIFIED` on Ubuntu 24.04; not an acceptance gate) and
`WEB-CONTRACT` (Studio web contract, `IMPLEMENTED`).

The nine IDs that used to be `VERIFIED_BY_INSPECTION` (EXT-005, EXT-009, CM-SEM-007, CM-VER-001,
CM-VER-005, CM-DEL-001/002/003/005) are now backed by automated checks in
[`scripts/srs_conformance_checks.py`](../scripts/srs_conformance_checks.py) (test_id
`srs_conformance:<ID>`), run as step `srs_conformance` of `scripts/full_verify_linux.sh`. Each check can
fail: the backend check spies on the real `llc` invocation, the UB check self-tests its oracle on
planted overflow/division/uninitialized cases, and the document checks compare the docs with the live
`--help`, `--capabilities`, `driver.h`, `package.json` files, the installed tool versions and the
source tree. CM-VER-001 itself fails if any compulsory ID is missing, any column is empty, any path,
function name or test_id in the ledger does not resolve, or a `VERIFIED` row lacks a passing automated
test. Report: `outputs/verification/srs_conformance_results.txt`.

CM-VER-006 and CM-CHG-001 stay `TEAM_PENDING`: they are human processes (a live walkthrough, and
instructor approval of requirement changes). The walkthrough script is [`viva_guide.md`](viva_guide.md).

Latest `scripts/full_verify_linux.sh` run (2026-12-15, offline `docker run --network none`, Alpine 3.25,
Flex/Bison, LLVM 20.1.8): build 0 warnings; C Minor suite **275/275** (`tests/run_tests.py` total 472
including 197 C17 cases); SRS probe 226/226; demo exit 0; C Minor goldens 180/180 byte-identical;
`srs_conformance` **9/9 PASS**.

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
