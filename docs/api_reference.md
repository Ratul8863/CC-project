# API reference

Base URL (local): `http://127.0.0.1:3001`

All JSON errors: `{ "ok": false, "error": { "code", "message" } }`.

| Method | Path | Body | Success |
|--------|------|------|---------|
| GET | `/api/health` | — | Toolchain readiness (`503` if cminorcc missing), `executor`, `languages` |
| GET | `/api/compiler/capabilities?lang=cminor\|c17` | — | Parsed `--capabilities`, `languages`, `executor` |
| GET | `/api/compiler/examples` | — | Example catalog (each item has `lang`; some C17 items have a sample `stdin`) |
| GET | `/api/compiler/examples/:id` | — | Example source |
| POST | `/api/compiler/check` | `{ "source", "lang"? }` | Validation job |
| POST | `/api/compiler/analyze` | `{ "source", "lang"? }` | Tokens/AST/symbols/IR/CFG |
| POST | `/api/compiler/compile` | `{ "source", "lang"? }` | + LLVM IR, assembly, object, exe |
| POST | `/api/compiler/run` | `{ "source", "lang"?, "stdin"? }` | + sandboxed execution |

### Request fields

| Field | Values | Notes |
|-------|--------|-------|
| `source` | string, 1 B – 32 KiB | `413 SOURCE_TOO_LARGE` above the limit |
| `lang` | `"cminor"` (default) \| `"c17"` | anything else → `400 INVALID_LANG`. `c17` passes `--lang=c17` to every `cminorcc` call, stores the source as `input.c` and links with `-lm` |
| `stdin` | string ≤ 64 KiB (`/run` only) | fed to the program's standard input; non-string → `400`, larger → `400 STDIN_TOO_LARGE` |
| GET | `/api/compiler/artifacts/:jobId/:type` | — | `llvm_ir` \| `assembly` \| `object` \| `executable` \| `source` |
| GET | `/api/compiler/tests/summary` | — | Recorded CLI verification JSON |

## Result object (selected fields)

`jobId`, `lang`, `sandbox` (`docker` | `remote` | `local`), `sourceHash`, `status`, `durationMs`, `compilerExit`, `runtimeExit`, `timings`, `stages`, `tokens`, `ast`, `symbols`, `studentIr`, `cfg`, `optimizedIr`, `llvmIr`, `assembly`, `diagnostics`, `artifacts`, `execution`, `languageNotes`.

### `optimizedIr` (Extended C only)

For `lang: "c17"` jobs that reach the student IR stage (`analyze`, `compile`, `run`), the backend also runs `cminorcc --lang=c17 --dump-opt-ir` and stores the result here. The program that is compiled and run is still built **without** `--opt`; this field is for display (Studio "Optimized IR" tab).

| Case | Value |
|------|-------|
| `lang: "cminor"` (or the IR stage was not reached) | `null` — C Minor has no optimizer |
| C17, dump succeeded | `{ text, functions, instructions, stats }` |
| C17, dump failed | `{ error }` — the compiler's stderr (or `"optimizer failed"`) |

- `text`: raw `--dump-opt-ir` output, including the `#` statistics header.
- `functions`, `instructions`: the same shapes as `studentIr.functions` / `studentIr.instructions` (parsed by `parseStudentIr`): functions carry `name`, `returnType`, `params`, `locals`, `text`; instructions carry the parsed fields plus `function` and `block`.
- `stats`: `{ passes: [{ name, count }], instructionsBefore, instructionsAfter, iterations }`, parsed from the `# pass <name>: N`, `# instructions: A -> B` and `# iterations: N` header lines (`parseOptStats`). Missing lines leave `null` / an empty list.

Stage status values: `pending` | `running` | `passed` | `failed` | `skipped`.

### `timings` (run pipeline)

Measured wall times in ms when the stage actually ran: `frontendMs`, `llvmMs`, `assemblyMs`, `objectMs`, `linkMs`, `runMs`, `totalMs`. Unrun stages remain `null` (never fabricated).

### `execution`

| Field | Meaning |
|-------|---------|
| `exitCode` | Program exit status 0–255 (`null` if signaled/timed out/cancelled) |
| `nativeExitCode` | Raw code reported by the platform (docker exec status, or 32-bit Windows code) |
| `signal` | Termination signal when available (`SIGKILL` on cancel/timeout kill) |
| `timedOut` | Runtime exceeded `RUN_TIMEOUT_MS` |
| `cancelled` | Request-scoped cancellation (client disconnect / Stop) |
| `truncated` | stdout/stderr hit `maxOutputBytes` |
| `durationMs` | Native run duration only |
| `stdout` / `stderr` | Captured program streams, ≤ 64 KiB each (C Minor has no I/O builtins; usually empty) |
| `stdinBytes` | Bytes of `stdin` supplied |
| `sandbox` | `docker` (per-job container), `remote` (runner sidecar) or `local` |
| `limits` | `{ timeoutMs, memoryMb, pids, cpus, network, readOnlyRoot, user }` applied to the run (`remote` has no `cpus`; `network: "internal (no egress)"`, `user: "per-job uid"`) |
| `outcome` | `finished` \| `timeout` \| `cancelled` \| `spawn_error` \| `signaled` |

### Semantics

- HTTP `ok: true` on `/run` means the compile→link→run **pipeline** completed (`status: "ok"`). A non-zero **program** exit code is still `ok: true` with `execution.outcome: "finished"`.
- `status: "compile_error"` / `"link_error"` → run stage is `skipped`; `execution` is `null`.
- `status: "run_timeout"` / `"cancelled"` / `"run_error"` → pipeline did not succeed; `ok: false`.
- HTTP `503` → infrastructure failure (missing binary, spawn error, `SANDBOX_UNAVAILABLE` when the job container cannot start — e.g. runner image not built).
- HTTP `403 RUN_DISABLED` on `/run` → Docker unavailable and `ALLOW_UNSANDBOXED_RUN` not set.

### Executor

`CMINOR_EXECUTOR` selects `docker` (per-job container), `remote` (runner sidecar job agent at
`CMINOR_RUNNER_URL`, default `http://runner:8080`; used by `docker-compose.yml`) or `local`.
`auto` (default) uses the docker sandbox when the Docker daemon answers at startup, else `local`.
See [security_model.md](security_model.md) for the limits and [deployment.md](deployment.md) for setup.

`/api/health` and `/api/compiler/capabilities` report the executor as
`executor: { kind, setting, image, runEnabled, limits, note }`: `kind` is `docker` | `remote` | `local`,
`setting` is the raw `CMINOR_EXECUTOR` value (e.g. `auto`), `image` is the runner image for `docker`
and `null` otherwise, `runEnabled` says whether `/run` may execute programs (requires `ALLOW_NATIVE_RUN`, default on;
then always for `docker`/`remote`, and for `local` only with `ALLOW_UNSANDBOXED_RUN=1`), and `note` is a one-line description of the isolation.
Related settings: `CMINOR_RUNNER_URL`, `RUNNER_MAX_JOB_BYTES`, `RUNNER_SLACK_MS`,
`CMINOR_RUNNER_IMAGE`, `SANDBOX_MEMORY_MB`, `SANDBOX_CPUS`,
`SANDBOX_PIDS`, `SANDBOX_TMPFS_MB`, `RUN_TIMEOUT_MS`, `MAX_STDIN_BYTES`,
`RUN_MAX_OUTPUT_BYTES`, `ALLOW_UNSANDBOXED_RUN`.

### Cancellation

Closing the HTTP request for `/api/compiler/run` (browser `AbortController`) cancels **only** that request’s registered child processes via a request-scoped process tracker, and in docker mode removes that job's container (`docker rm -f`), which kills everything running in it. Unrelated concurrent jobs are not affected.
