# API reference

Base URL (local): `http://127.0.0.1:3001`

All JSON errors: `{ "ok": false, "error": { "code", "message" } }`.

| Method | Path | Body | Success |
|--------|------|------|---------|
| GET | `/api/health` | — | Toolchain readiness (`503` if cminorcc missing) |
| GET | `/api/compiler/capabilities` | — | Parsed `--capabilities` |
| GET | `/api/compiler/examples` | — | Example catalog |
| GET | `/api/compiler/examples/:id` | — | Example source |
| POST | `/api/compiler/check` | `{ "source": "..." }` | Validation job |
| POST | `/api/compiler/analyze` | `{ "source": "..." }` | Tokens/AST/symbols/IR/CFG |
| POST | `/api/compiler/compile` | `{ "source": "..." }` | + LLVM IR, assembly, object, exe |
| POST | `/api/compiler/run` | `{ "source": "..." }` | + native execution |
| GET | `/api/compiler/artifacts/:jobId/:type` | — | `llvm_ir` \| `assembly` \| `object` \| `executable` \| `source` |
| GET | `/api/compiler/tests/summary` | — | Recorded CLI verification JSON |

## Result object (selected fields)

`jobId`, `sourceHash`, `status`, `durationMs`, `compilerExit`, `runtimeExit`, `timings`, `stages`, `tokens`, `ast`, `symbols`, `studentIr`, `cfg`, `llvmIr`, `assembly`, `diagnostics`, `artifacts`, `execution`, `languageNotes`.

Stage status values: `pending` | `running` | `passed` | `failed` | `skipped`.

### `timings` (run pipeline)

Measured wall times in ms when the stage actually ran: `frontendMs`, `llvmMs`, `assemblyMs`, `objectMs`, `linkMs`, `runMs`, `totalMs`. Unrun stages remain `null` (never fabricated).

### `execution`

| Field | Meaning |
|-------|---------|
| `exitCode` | Native process exit code (`null` if signaled/cancelled before exit) |
| `signal` | Termination signal when available (`SIGKILL` on cancel/timeout kill) |
| `timedOut` | Runtime exceeded `RUN_TIMEOUT_MS` |
| `cancelled` | Request-scoped cancellation (client disconnect / Stop) |
| `truncated` | stdout/stderr hit `maxOutputBytes` |
| `durationMs` | Native run duration only |
| `stdout` / `stderr` | Captured process streams (C Minor has no I/O builtins; usually empty) |
| `outcome` | `finished` \| `timeout` \| `cancelled` \| `spawn_error` \| `signaled` |

### Semantics

- HTTP `ok: true` on `/run` means the compile→link→run **pipeline** completed (`status: "ok"`). A non-zero **program** exit code is still `ok: true` with `execution.outcome: "finished"`.
- `status: "compile_error"` / `"link_error"` → run stage is `skipped`; `execution` is `null`.
- `status: "run_timeout"` / `"cancelled"` / `"run_error"` → pipeline did not succeed; `ok: false`.
- HTTP `503` → infrastructure failure (missing binary, spawn error).

### Cancellation

Closing the HTTP request for `/api/compiler/run` (browser `AbortController`) cancels **only** that request’s registered child processes via a request-scoped process tracker. Unrelated concurrent jobs are not killed.
