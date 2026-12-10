# Integration test results

Observed: **2026-12-10**

## Compiler regression

| Suite | Result | Evidence |
|-------|--------|----------|
| Alpine clean (post-web) | **PASS=232 FAIL=0** | `outputs/verification/test_results_linux.txt` |
| Ubuntu ASan (prior release) | PASS=232 FAIL=0 | `outputs/verification/test_results_asan_ubuntu.txt` |

## Backend

| Check | Result |
|-------|--------|
| Parser unit tests (host) | PASS |
| API validation / health / summary (host) | PASS (compiler suite skipped on Windows) |
| Full API integration inside `cminor-studio` | **11/11 PASS** (capabilities, analyze, run exit 0, early-return exit 1, diagnostics) |

## Live API (Docker Studio)

| Call | Result |
|------|--------|
| `GET /api/health` | ok, cminorcc/llc/gcc ready |
| `POST /api/compiler/analyze` (`complete_demo.cm`) | ok; tokens=71, ast nodes=38, symbols=6, cfg=2 |
| `POST /api/compiler/run` | ok; compilerExit=0, runtimeExit=0; assembly+llvm present; executable passed |
| `POST /api/compiler/check` (break outside loop) | ok=false; CONTROL_FLOW_ERROR |

## Frontend

| Check | Result |
|-------|--------|
| Vitest | PASS |
| `vite build` | PASS |
| Playwright e2e against live Studio | **PASS** (`frontend/e2e/studio.spec.ts`) |

## Docker

| Check | Result |
|-------|--------|
| `docker compose build` | PASS (`cminor-studio:local`) |
| `docker compose up` | PASS |
| http://127.0.0.1:5173 | HTTP 200 |
| http://127.0.0.1:3001/api/health | HTTP 200 |
