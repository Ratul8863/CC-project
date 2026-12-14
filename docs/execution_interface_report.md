# C Minor Compiler Studio — Execution Interface Implementation Report

**Date:** 2026-12-14  
**Scope:** Phases 1–10 execution UX, runtime semantics, cancellation, verification  
**Constraint:** Preserve compiler architecture; no OJ / mocks / external runners

## Previous behavior

- Toolbar **Run** always switched the visualization pane to **Tokens**, hiding execution results.
- Execution tab showed a thin status grid without a terminal-style console.
- Stop used frontend `AbortController` only; the backend did not kill in-flight `cminorcc` / `gcc` / program children for that request.
- API exposed `execution.{exitCode,signal,timedOut,durationMs,stdout,stderr}` but not `cancelled`, `truncated`, `outcome`, or stage timings.
- Empty stdout looked like a blank failure; non-zero `main` returns were easy to misread as crashes.
- Language I/O limits were mentioned briefly, not structured in the API/UI.

## Updated behavior

| Action | Opens |
|--------|--------|
| Check | Diagnostics panel (existing) |
| Analyze | Tokens (analysis entry) |
| Compile | LLVM IR (or Assembly); Execution on compile failure |
| Run | **Execution** tab |

Execution tab now shows compilation/runtime status, compiler & program exit codes, timings, timeout/signal/truncation metadata, diagnostics on compile failure, and a terminal-style console for real stdout/stderr with Copy / Clear.

## Root causes

1. **Tab routing bug** — `WorkspacePage` forced `setTab('tokens')` for analyze/compile/run.
2. **Incomplete cancel** — abort closed HTTP but nothing called `child.kill` for the job’s processes.
3. **Weak execution UX** — status cards only; no console states or I/O honesty banner.
4. **Semantic ambiguity** — `ok` / exit code / crash were not clearly separated in the UI.

## Modified files

### Backend

- `backend/src/compiler/processTracker.js` *(new)* — request-scoped child registry + `cancel()`
- `backend/src/compiler/processAdapter.js` — tracker, `cancelled`, `truncated` on results
- `backend/src/services/compilerService.js` — timings, outcome, cancel checks in `runSource` / `analyzeSourceInner`
- `backend/src/controllers/compilerController.js` — `req` close → tracker cancel; richer `/run` + capabilities notes
- `backend/tests/api.integration.test.js` — exit≠0, syntax fail, timeout, consecutive runs, tracker unit test

### Frontend

- `frontend/src/features/execution/ExecutionPanel.tsx` *(new)*
- `frontend/src/pages/WorkspacePage.tsx` — tab routing, client-cancel flag
- `frontend/src/features/diagnostics/DiagnosticsPanel.tsx` — summary only; console lives in Execution
- `frontend/src/features/compiler/PipelineBar.tsx` — object + run stages
- `frontend/src/types/compiler.ts` — timings / languageNotes / execution fields
- `frontend/e2e/studio.spec.ts` — Run→Execution + compile-failure e2e

### Docs

- `docs/api_reference.md`
- `docs/execution_interface_report.md` *(this file)*
- `docs/security_model.md` *(cancellation note)*

## Architecture changes

No compiler pipeline change. Backend adds a **request-scoped process tracker** for `/run` only. Cancellation is scoped to children registered on that tracker (cminorcc dumps, llc/gcc via same adapter, and the program binary).

```
Browser AbortController
  → HTTP connection close
  → controller attachRequestCancel
  → tracker.cancel('client_aborted')
  → SIGKILL only registered children for this job
```

## Backend response changes

- `timings`, `languageNotes` on job view
- `execution.cancelled`, `execution.truncated`, `execution.outcome`
- `/api/compiler/capabilities` includes `languageNotes`
- `/run` returns `requestCompleted`, `cancelled` flags alongside `ok` / `result`

## Language capability verification (Phase 7)

Inspected grammar/semantics/runtime and Studio docs:

| Capability | Supported? |
|------------|------------|
| stdout / printf-style print | **No** |
| stdin / scanf | **No** |
| Print integers/strings | **No** |
| Program return via `main` | **Yes** |
| External runtime libc I/O | **Not exposed** as language features |

Studio documents this in `languageNotes` and the Execution banner. Empty stdout after a successful run is **expected**.

## Reliability / security (Phase 8)

Preserved: localhost bind, CORS allowlist, source size limits, compile/run timeouts, concurrency gate, job TTL, `shell: false`, path traversal rejection on artifacts.

**Trusted-local model:** not a multi-tenant sandbox. Cancellation improves abandoned-process hygiene for the demo Studio; it is not a substitute for cgroups/seccomp/network isolation.

## Cancellation limitations (honest)

- Stop aborts the fetch; the client **does not** receive the cancelled job JSON (connection already closed). UI sets `clientCancelled` locally while the backend kills scoped children.
- Analyze/check/compile paths are not cancel-wired the same way as `/run` (short-lived; lower risk).
- If a child ignores `SIGKILL` (should not happen on Linux), the existing run timeout remains the backstop.

## Actual test results (2026-12-14)

| Suite | Result |
|-------|--------|
| Backend `npm test` (in `cminor-studio`) | **12/12 pass** (includes timeout, non-zero exit, syntax fail, consecutive runs, process tracker) |
| Frontend production `vite build` | **pass** (Docker image build) |
| Playwright e2e (`studio.spec.ts`) | **3/3 pass** (analyze, Run→Execution, compile-failure→Execution) |
| API smoke (`backend/scripts/smoke_execution.py`) | exit0 / exit3 / syntax semantics as designed |
| Frontend `tsc --noEmit` | Pre-existing failure in `hashStub.test.ts` only (unrelated) |

## Verification matrix

| # | Scenario | How verified | Result |
|---|----------|--------------|--------|
| 1 | Successful compile+run | API + Playwright | **PASS** |
| 2 | Exit 0 | API + Playwright | **PASS** |
| 3 | Intentional non-zero exit | API `p_early_return` / `return 7` / smoke exit3 | **PASS** (`ok:true`, outcome `finished`) |
| 4 | Syntax error | API + Playwright | **PASS** (`compile_error`, `execution:null`) |
| 5 | Semantic error | Existing check path in suite (`break` outside loop) | **PASS** |
| 6 | Runtime crash/signal | Outcome path coded; hard crash not forced in CI | **Partial** — signal field exposed |
| 7 | Infinite loop timeout | API `while(1)` in integration test | **PASS** (`run_timeout`) |
| 8 | Empty stdout | API + Playwright | **PASS** |
| 9 | stdout/stderr if language supports | N/A — language has no I/O | **Documented** |
| 10 | Consecutive executions | API distinct `jobId` + exits | **PASS** |
| 11 | Source modify → stale | Existing `isStale` UI | **PASS** (UI preserved) |
| 12 | Stop / cancel | Tracker unit + controller wiring | **Partial** — backend kill unit-tested; full Stop e2e not claimed |
| 13 | Network failure | ExecutionPanel `networkError` state | **UI present** (not forced in e2e) |
| 14 | Auto tab navigation | Playwright Run→Execution | **PASS** |
| 15 | Stale results | `isStale` banner in Execution | **PASS** (UI) |

## Before / after

| Topic | Before | After |
|-------|--------|-------|
| After Run | Tokens tab | Execution tab |
| Console | None | Terminal-style stdout/stderr + states |
| Stop | Abort HTTP only | Abort + kill request-scoped processes |
| Timings | `durationMs` only | Per-stage timings when measured |
| Exit ≠ 0 | Easy to call “failure” | Finished + program exit shown separately |
| Empty stdout | Blank | Explicit educational message |

## Remaining limitations

- No streaming compile/run progress events (single busy banner only).
- No stdin for programs.
- Trusted-local execution only.
- Runtime crash e2e not forced (would need a deliberate faulting fixture).
- Host Windows cannot run native Linux ELF; Docker/Linux CI remains the authority.
