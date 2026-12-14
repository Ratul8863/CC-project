# Security model

## Threat model

The Studio compiles and runs source code typed by its user. That code is untrusted: it
can loop forever, allocate without bound, fork, write files, open sockets, crash, or try
to read the server's files and secrets. The compiler itself (`cminorcc`, `llc`, `gcc`)
is trusted but processes untrusted input, so it runs under the same isolation.

Goal: no user program, and no compiler step, ever runs as a process of the application
server or with access to the host filesystem, network or secrets.

## Execution sandbox (default: `CMINOR_EXECUTOR=auto` → docker)

Every check/analyze/compile/run request gets its **own throwaway container** from the
runner image `cminor-runner:local` (`Dockerfile.runner`; build with
`scripts/build_runner.ps1` or `scripts/build_runner.sh`, or `docker compose build runner`).
The container is created with:

| Control | Flag | Effect |
|---------|------|--------|
| No network | `--network none` | no sockets to the host, LAN or internet |
| Memory | `--memory 256m --memory-swap 256m` | OOM-killed past 256 MiB (incl. tmpfs) |
| CPU | `--cpus 1` | at most one CPU |
| Processes | `--pids-limit 64` | fork bombs fail |
| Filesystem | `--read-only`, `--tmpfs /tmp:rw,exec,nosuid,size=64m` | image is immutable; only `/tmp` and the job directory are writable |
| Mounts | `--mount type=bind,src=<jobDir>,dst=/job` | the only host path visible is this job's own directory (source + artifacts) |
| Privileges | `--cap-drop ALL`, `--security-opt no-new-privileges`, `--user 10001:10001` | non-root, no capabilities, no setuid escalation |
| Lifetime | `--rm` + `sleep 180` | the container deletes itself even if the backend dies |

Every step (`cminorcc`, `gcc -c`, link, the program) runs inside it via `docker exec`.
The user program runs under the `cmrun` supervisor (`scripts/sandbox/cmrun.c`), which
puts it in its own process group, sets `RLIMIT_CPU`, `RLIMIT_FSIZE` (16 MiB) and no core
dumps, kills the whole group with `SIGKILL` at the wall-clock timeout (`RUN_TIMEOUT_MS`,
default 5 s), and records `exit N` / `signal N` / `timeout` so crashes are never confused
with exit codes. The backend adds its own timeout on top and removes the container
(`docker rm -f`) when the job finishes, times out, fails or is cancelled (Stop / client
disconnect).

Other controls:

- Commands are spawned with argument arrays (`shell: false`); file arguments are fixed
  job-relative names (`input.c`, `output.s`, ...). Source text never reaches a command line.
- Job ids are server-generated UUIDs, validated before use in a container name or path.
- Request limits: source ≤ 32 KiB, stdin ≤ 64 KiB, captured stdout/stderr ≤ 64 KiB each
  (truncation is reported), rate limiting, at most 4 concurrent jobs + bounded queue.
- Artifacts are served only by type from the job directory (path traversal rejected) and
  expire with the job (TTL cleanup).
- No secrets are passed into job containers (no environment is forwarded).

## Local executor (`CMINOR_EXECUTOR=local`, or Docker unavailable)

The toolchain runs on the host. **Running user programs is refused** (`403 RUN_DISABLED`)
unless `ALLOW_UNSANDBOXED_RUN=1` is set explicitly. `/api/health` reports the active
executor (`executor.kind`, `executor.runEnabled`, `executor.note`).

The bundled `docker-compose.yml` Studio container sets `CMINOR_EXECUTOR=local` and
`ALLOW_UNSANDBOXED_RUN=true`: it has no Docker CLI or socket, so programs run inside the
Studio container itself (isolated from the host, but not from the API server). Use it only
as a localhost demo. For sandboxed execution run the backend on the host with Docker
(`npm start` in `backend/`), which picks the docker executor automatically.

Do not mount the Docker socket into an internet-facing API container: socket access is
equivalent to root on the host.

## Residual risks / non-goals

- Containers share the host kernel; a kernel exploit could escape. Use gVisor/Kata or a
  VM per job for hostile multi-tenant hosting.
- A program can write into its own job directory (it is the container's working
  directory) — e.g. overwrite its own artifacts. It cannot see other jobs' directories.
- No authentication or per-user quotas; the API is intended for `127.0.0.1`.
