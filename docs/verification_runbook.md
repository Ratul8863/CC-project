# Verification runbook

One command runs every automated check and prints a PASS / FAIL / SKIPPED table. It exits non-zero if any step fails; SKIPPED steps (a missing tool, or C17 not in the build) do not fail the run.

```powershell
# from the repository root (Windows PowerShell 5.1+)
powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1
```

| Option | Meaning |
|---|---|
| `-Executor docker` (default) / `local` | `CMINOR_EXECUTOR` used for the temporary API backend |
| `-Port 3008` | Port for the temporary API backend. It must be free; the script never stops other processes. |
| `-CminorOnly` | Build the Linux reference with HEAD's `Makefile`, `driver.c` and `driver.h`, i.e. C Minor only. Use this before C17 is integrated. It also reuses the existing `cminorcc.exe` on Windows. |
| `-Skip linux,windows,unit,api` | Skip whole sections |

Linux-only (inside the reference container, repository mounted read-only and copied to `/tmp/w`):

```sh
docker run --rm --network none -v "$PWD:/work:ro" cminor-verify:alpine \
  sh -c "tr -d '\r' < /work/scripts/full_verify_linux.sh > /tmp/v.sh; sh /tmp/v.sh"
```

## What runs

| Section | Step | Check |
|---|---|---|
| linux | `build` | Clean `make USE_FLEX_BISON=1`; any warning or Bison conflict line is a failure |
| linux | `suite_cminor` | `tests/run_tests.py`, every non-`c17_` case (C Minor SRS suite, 275 cases) |
| linux | `suite_c17` | The `c17_*` cases in `run_tests.py`. SKIPPED when the build has no `--lang=c17` |
| linux | `srs_probe` | `scripts/srs_probe.py`: 226 independent SRS checks (CM-LEX, SYN, SEM, IR, CG, CLI, DIA, NFR, VER). The IR-004 heuristic now looks for LLVM syntax (`define `, `alloca i32`, `icmp `, ...), not the word "alloca", which student IR legitimately uses. |
| linux | `demo` | `scripts/run_demo.sh`; executable exit status 0 |
| linux | `cminor_golden` | Default-mode `--dump-tokens/ast/symbols/ir` and `--emit-backend-ir` of every `examples/*.cm` must be byte-identical to `tests/golden/cminor/` (36 × 5 = 180 files) |
| linux | `c17_tests` | `tests/run_c17_tests.py` (C17 programs with stdin/stdout; `.s` assembled and linked by gcc, never the `.c`) |
| windows | `build` | `mingw32-make USE_FLEX_BISON=0`, 0 warnings |
| windows | `cminor_check`, `capabilities`, `cminor_native_run` | `factorial.cm`: `--check`, then cminorcc → `.s` → clang assemble/link → exit 0 |
| windows | `c17_native_run` | `scanf("%d %d")` / `printf` program fed `3 4` must print `Sum = 7` (SKIPPED without C17) |
| unit | `backend_npm_test`, `frontend_tsc`, `frontend_vitest`, `frontend_build` | Backend and frontend test, type-check and build |
| api | `server`, `feature_test`, `stress`, `no_leftover_containers` | Temporary backend on `-Port`. `scripts/api_feature_test.mjs`: every endpoint, all examples with expected exits, error stage attribution and positions, artifacts, timeout, crash, validation, cancel, concurrency. `scripts/api_stress.mjs`: 4 × 8 parallel runs each return their own result. Finally, no `cminor-job-*` containers remain. The server it started is stopped by PID. |

## C Minor golden baseline

`tests/golden/cminor/` was generated on 2026-12-15. It comes from the working tree's C Minor sources, with today's Milestone-1 location and recovery fixes, built with HEAD's `Makefile`/`driver.c`/`driver.h` before the C17 front end was linked in.

Commit HEAD itself predates those fixes, so goldens from it would encode the old line-1 positions. The golden check therefore proves that integrating Extended C mode changed nothing in default C Minor output.

To regenerate after an intentional, reviewed C Minor change, rebuild and rerun the dumps into `tests/golden/cminor/`. A refresh is a compulsory-behaviour change (CM-CHG-001/003) and needs a regression case.

## Rate limiting

The backend allows 120 requests per minute per client. The script waits 61 s between the feature test and the stress burst. A `RATE_LIMITED` response means a test sent too many requests too quickly; it is not a compiler failure.
