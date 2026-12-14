# Deployment

Local, trusted use only. The API binds to `127.0.0.1` by default. See [security_model.md](security_model.md) for the threat model.

## 1. Local development on Windows (MSYS2 + npm)

Prerequisites:
- MSYS2 with the UCRT64 `llvm`, `clang`, `gcc` and `make` packages in `C:\msys64\ucrt64\bin`. The backend adds this to `PATH` automatically; override it with `MSYS2_BIN`.
- Node.js and Docker Desktop (for the sandbox).

```powershell
# compiler (handwritten fallback front end on Windows)
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
mingw32-make -C compiler USE_FLEX_BISON=0      # -> .\cminorcc.exe

# sandbox image used for every compile/run job (Linux x86-64 target)
.\scripts\build_runner.ps1                      # or: docker build -f Dockerfile.runner -t cminor-runner:local .

cd backend;  npm install; npm start             # API  http://127.0.0.1:3001
cd frontend; npm install; npm run dev           # UI   http://127.0.0.1:5173 (proxies /api -> :3001)
```

Rebuild `cminor-runner:local` after compiler changes. The image builds `cminorcc` from `compiler/` with Flex/Bison.

## 2. Docker Studio

```powershell
docker compose build
docker compose up        # UI 127.0.0.1:5173, API 127.0.0.1:3001
```

Running the backend inside the Studio container together with per-job sandbox containers is **in progress**: it needs either a Docker socket or a separate runner service. `CMINOR_JOBS_VOLUME` exists for this setup. Until it's finished, the recommended setup is section 1: native backend plus Docker sandbox.

## 3. Linux verification (SRS evidence)

```sh
bash scripts/docker_verify.sh     # Alpine Flex/Bison build + tests/run_tests.py + demo
```

## Backend environment variables (`backend/src/config/index.js`)

| Variable | Default | Meaning |
|----------|---------|---------|
| `HOST`, `PORT` | `127.0.0.1`, `3001` | API bind address |
| `CMINOR_EXECUTOR` | `auto` | `docker` (per-job container), `local` (host toolchain), or `auto` (docker if the daemon answers) |
| `ALLOW_UNSANDBOXED_RUN` | `false` | In `local` mode, user programs run only when this is set |
| `ALLOW_NATIVE_RUN` | `true` | Master switch for the Run endpoint |
| `CMINOR_RUNNER_IMAGE` | `cminor-runner:local` | Sandbox image |
| `CMINOR_JOBS_VOLUME` | empty | Named volume for jobs when the backend itself is containerized |
| `DOCKER_PATH` | `docker` | Docker CLI |
| `SANDBOX_MEMORY_MB`, `SANDBOX_CPUS`, `SANDBOX_PIDS`, `SANDBOX_TMPFS_MB` | 256, 1, 64, 64 | Per-container limits |
| `SANDBOX_CONTAINER_TTL_SEC`, `SANDBOX_START_TIMEOUT_MS` | 180, 30000 | Container lifetime / start timeout |
| `COMPILE_TIMEOUT_MS`, `RUN_TIMEOUT_MS` | 15000, 5000 | Per-step timeouts |
| `MAX_SOURCE_BYTES` | 32768 | Request source limit |
| `MAX_STDIN_BYTES`, `RUN_MAX_OUTPUT_BYTES` | 65536, 65536 | stdin limit, captured stdout/stderr cap |
| `MAX_CONCURRENT_JOBS`, `MAX_QUEUE` | 4, 16 | Job concurrency |
| `RATE_LIMIT_WINDOW_MS`, `RATE_LIMIT_MAX` | 60000, 120 | API rate limit |
| `JOB_RETENTION_MS`, `ARTIFACT_TTL_MS` | 300000 | Job/artifact cleanup |
| `CMINORCC_PATH`, `LLC_PATH`, `GCC_PATH` | repo `cminorcc`, `llc`, `gcc` (`clang` on Windows) | Local toolchain |
| `MSYS2_BIN` | `C:\msys64\ucrt64\bin` | Windows toolchain directory |
| `CORS_ORIGIN` | `http://127.0.0.1:5173,http://localhost:5173` | Allowed origins |
| `TRUSTED_LOCAL_ONLY` | `true` | Reported in `/api/health` |

`MAX_SOURCE_BYTES` (32 KiB) is lower than the compiler's 256 KiB limit for `--lang=c17`.

## Ports

| Port | Service |
|------|---------|
| 5173 | Vite dev server / Studio UI |
| 3001 | Backend API |
