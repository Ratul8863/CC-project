# Final Report — C Minor Compiler Studio → Online C Compiler

Branch `feature/srs-c17-online-compiler`, final verified commit `972e128` (2026-12-15).

## 1. Summary

The Studio is now an online C compiler with two language modes:

| Mode | Flag | Status |
|---|---|---|
| **C Minor** (SRS v1.0) | default, `--lang=cminor` | Unchanged language; all automatable SRS requirements backed by tests |
| **Extended C17** | `--lang=c17` (opt-in) | Large practical subset of C17 with real libc I/O; **not** a claim of ISO C17 conformance |

Both modes use the student-written pipeline end to end (lexer → [preprocessor] → parser → semantic analysis → student IR → [optimizer, C17 only] → LLVM IR → `llc -O0` → assembly → link). GCC/Clang are never given the user's source; they only assemble and link the student-generated assembly.

What changed versus `main` (16 commits):

- **Milestone 1** — closed the compulsory SRS gaps, 98-row traceability ledger, licence list.
- **C17 mode** — `compiler/src/c17/`: lexer, preprocessor with bundled headers, parser, sema, typed IR, LLVM lowering.
- **Optimizer** (C17 only) — constant folding, constant/copy propagation, CSE, strength reduction, algebraic simplification, dead code/store elimination, branch folding; `--opt`, `-O1`, `--dump-opt-ir`; Studio "Optimized IR" tab.
- **Sandboxed execution** — per-job Docker container (`--network none`, 256 MiB, 1 CPU, 64 PIDs, read-only root, `cap-drop ALL`, non-root), `cmrun` supervisor (timeouts, CPU/file-size/address-space/process limits, Landlock write restriction); compose deployment uses a runner sidecar without the Docker socket.
- **Studio UI** — language selector, stdin panel, stdout/stderr console, six phase views including Optimized IR, artifact downloads, cancel.
- **Verification** — `scripts/full_verify.ps1` one-command verification across Linux, Windows, unit and API layers; 180 C Minor golden outputs; SRS conformance checks; sanitizer run.

## 2. SRS compliance

Source: `docs/requirement_traceability.csv`, checked by `scripts/srs_conformance_checks.py` (CM-VER-001) against the 98 IDs pinned from the SRS PDF (`tests/srs_ids.txt`, SHA-256 of the PDF).

| Status | Compulsory IDs |
|---|---|
| `VERIFIED` (backed by a passing automated test) | **96** |
| `TEAM_PENDING` (human process, cannot be automated) | **2** |
| `VERIFIED_BY_INSPECTION` / `FAILED` | 0 / 0 |
| **Total** | **98** |

The two `TEAM_PENDING` items are:

- **CM-VER-006** — live acceptance walkthrough. Clean build and full suite pass; the step-by-step walkthrough script is in `docs/viva_guide.md`. The team must hold the session.
- **CM-CHG-001** — changes to compulsory requirements need instructor-approved revision. No compulsory requirement was changed (C Minor follows SRS v1.0; C17 is a separate opt-in mode reported in `--capabilities`). Approval itself is a course process.

C Minor mode preservation evidence:

- 180 golden outputs (`tests/golden/cminor`, 36 examples × 5 dumps) byte-identical on Linux.
- Independent audit: 1656 old-vs-new binary runs over 184 C Minor inputs, 0 differences.
- C17-only flags (`--opt`, `-O1`, `--dump-opt-ir`) exit 2 in C Minor mode; `--lang=c17` refuses `.cm` sources (OPT-EXT-005).

## 3. Feature matrix

Full matrix with per-row test evidence: `docs/feature_matrix.md`. Summary:

| Area | C Minor | Extended C17 | Evidence |
|---|---|---|---|
| Lexical/syntax/semantic diagnostics with line:col | yes | yes | `run_tests.py` neg cases, `tests/c17/neg/` (32 cases) |
| Six phase views (tokens, AST, symbols, IR, LLVM IR/asm, optimized IR) | yes (no optimizer, by SRS) | yes | `--dump-*` tests, `api_feature_test.mjs`, `optimizer.test.js` |
| `printf`/`scanf`/`getchar`/`putchar`/`fgets`, stdin/stdout/stderr | — (excluded by SRS) | yes | `tests/c17/*.in`, `api_feature_test.mjs` (`c17_sum_scanf`) |
| Pointers, arrays, structs, unions, enums, typedef, function pointers | — | yes | 165 C17 programs in `tests/c17/` |
| `string.h`, `stdlib.h`, `math.h`, `ctype.h`, … (bundled headers) | — | yes | `tests/c17/string_*`, `math_*`, `qsort_structs` |
| Optimization passes | — | yes | `tests/c17/opt/*.check`, every program re-run with `--opt` |
| Sandboxed execution with limits | yes | yes | `backend/tests/sandbox.test.js`, `runner.test.js`, API safety probes |

## 4. Architecture

```mermaid
flowchart LR
  B[Browser<br/>React/Vite Studio] --> V[Vite dev server / static UI]
  V -->|/api| E[Express backend<br/>compilerService.js]
  E -->|CMINOR_EXECUTOR=docker| D["per-job container<br/>cminor-runner:local"]
  E -->|CMINOR_EXECUTOR=remote| R["runner sidecar<br/>runner_agent.mjs"]
  E -->|CMINOR_EXECUTOR=local| L["host toolchain<br/>(no program run unless ALLOW_UNSANDBOXED_RUN=1)"]
  D --> C
  R --> C
  L --> C
  subgraph C[cminorcc]
    direction LR
    M1[C Minor: lexer → parser → sema → student IR] --> LL[LLVM IR]
    X1[C17: lexer → preprocessor → parser → sema → typed IR] --> XO[optimizer<br/>--opt only] --> LL
    LL --> LLC[llc -O0] --> AS[.s] --> LK[gcc/clang assemble + link]
  end
  LK --> P["cmrun: timeouts, rlimits,<br/>Landlock (writes only to /tmp)"]
```

Details: `docs/architecture_overview.md`, `docs/security_model.md`.

## 5. Changed files (versus `main`)

770 files, +27 821 / −818. Of these, 480 are C17 test files (`tests/c17/`) and 180 are C Minor golden outputs (`tests/golden/cminor/`). The rest:

| Area | Files |
|---|---|
| `compiler/src/c17/` (new) | `c17.h`, `c17_lex.c`, `c17_pp.c`, `c17_headers.c`, `c17_parse.c`, `c17_type.c`, `c17_sema.c`, `c17_ir.c/.h`, `c17_opt.c/.h`, `c17_llvm.c`, `c17_dump.c`, `c17_driver.c` |
| `compiler/` (C Minor) | `driver.c`, `include/driver.h` (`--lang`, optimizer gating), `backend.c` (unique temp files), `parser_rd.c` (span), `parser.y` (`%destructor`s), `Makefile` |
| Backend | `services/compilerService.js`, `compiler/sandbox.js`, `compiler/processAdapter.js`, `controllers/compilerController.js`, `config/index.js`, `app.js`, `server.js`; tests `sandbox.test.js`, `runner.test.js`, `optimizer.test.js`, `api.integration.test.js` |
| Sandbox | `Dockerfile.runner`, `docker-compose.yml`, `scripts/sandbox/cmrun.c`, `scripts/sandbox/runner_agent.mjs`, `scripts/build_runner.ps1/.sh` |
| Frontend | language selector, stdin panel, output console, `OptimizedIrViewer.tsx`, `optIr.ts`, `formatC.ts`, `language.ts`, `ArtifactMenu.tsx`, `WorkspacePage.tsx`, `vite.config.ts` |
| Verification | `scripts/full_verify.ps1`, `full_verify_linux.sh`, `srs_probe.py`, `srs_conformance_checks.py`, `api_feature_test.mjs`, `api_stress.mjs`, `tests/run_tests.py`, `tests/run_c17_tests.py`, `tests/c17/run_robust.py`, `tests/srs_ids.txt` |
| Docs | `README.md`, `USER_GUIDE.md`, `DEVELOPER_REPORT.md`, `TRACEABILITY.md`, `requirement_traceability.csv`, `feature_matrix.md`, `c17_mode.md`, `architecture_overview.md`, `security_model.md`, `deployment.md`, `api_reference.md`, `known_limitations.md`, `test_results.md`, `third_party_licenses.md`, `dependency_versions.md`, `ai_assistance_disclosure.md`, `viva_guide.md`, `verification_runbook.md`, this report |

## 6. Test results

`scripts/full_verify.ps1 -Executor docker` on `f393531`: **PASS=23 FAIL=0 SKIPPED=0**. Linux layer re-run on `972e128` (parser.y change): **PASS=9 FAIL=0**.

| Check | Result |
|---|---|
| Linux build (Flex/Bison) warnings | 0 |
| C Minor suite (`tests/run_tests.py`) | 275/275 (472/472 including C17 cases) |
| C Minor goldens | 180/180 byte-identical |
| SRS probe (`scripts/srs_probe.py`) | 226/226 |
| SRS conformance checks | 9/9 |
| C17 runner (`run_c17_tests.py`: programs, negatives, `--opt` reruns, IR checks) | 383/383 |
| C17 robustness corpus | 30/30 |
| Windows build warnings | 0 |
| Windows native runs (C Minor; C17 with stdin) | pass |
| Backend unit (`npm test`) | 43 pass, 0 fail, 2 skipped (Linux-only integration) |
| Frontend `tsc` / Vitest / `vite build` | clean / 15/15 / ok |
| API feature test (docker executor) | 96/96 |
| API stress (32 parallel jobs) | 32/32 |
| Leftover job containers | 0 |
| ASan + UBSan (Ubuntu 24.04, gcc 13) | 0 memory errors, 0 UB, 0 leaks after the `parser.y` fix; `run_tests.py` 303/303, probe 226/226, 2293-run dump sweep |
| Live Studio sweep (through the UI proxy) | 40/40 C17 programs, 26 error-path cases (all correct after the `#error` fix in `05fea9f`), 14/14 C17-only features rejected in C Minor mode; timeouts, memory/fork bombs, network, file-system probes contained |

## 7. Remaining unsupported features (Extended C17)

Full ISO C17 conformance is **not** claimed; no conformance suite has been run.

- User-defined variadic functions / `<stdarg.h>`
- Passing or returning structs by value to/from library functions (`div`, `ldiv`)
- `long double` (treated as `double`; `%Lf` wrong)
- VLAs, compound literals, bit-fields, `_Generic`, `_Atomic`, `_Complex`, `_Thread_local`, `_Alignas`, anonymous struct/union members, statement expressions
- Wide/Unicode/multi-character literals; user header files (only bundled standard headers)
- `volatile`/`restrict` accepted but ignored; no compiler warnings (e.g. missing `&` in `scanf`)
- Initializer edge case: a later `.a = {…}` does not reset parts of `a` set by an earlier designator
- `--check` does not report some initializer errors that a full compile reports

Sandbox notes (see `docs/security_model.md`): in the compose `remote` setup all jobs share one runner container (per-process memory caps, shared process list); `execution.nativeExitCode` reports the `docker exec` status in docker mode.

## 8. Deployment

1. Build the sandbox image: `scripts\build_runner.ps1` (or `sh scripts/build_runner.sh`).
2. Backend: `cd backend && npm ci && CMINOR_EXECUTOR=docker npm start` (port 3001).
3. Frontend: `cd frontend && npm ci && npm run dev` (port 5173; `STUDIO_API_TARGET` overrides the API URL).
4. Or all-in-containers: `docker compose up -d --build` (studio + runner sidecar, no Docker socket).
5. Verify: `powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1`.

Details: `docs/deployment.md`, `docs/verification_runbook.md`.
