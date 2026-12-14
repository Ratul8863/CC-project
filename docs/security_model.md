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
`scripts/build_runner.ps1` or `scripts/build_runner.sh`, or `docker compose build runner-image`).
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

### Program write restriction (Landlock)

The user program is started by `cmrun` with `CMRUN_WRITABLE=/tmp` and `CMRUN_WRITE_DEVS=1`
(docker and remote executors). Before `exec`, `cmrun` applies a Linux Landlock ruleset (an
unprivileged LSM; works with `--cap-drop ALL` and `no-new-privileges`): the program may create,
modify or delete files only beneath `/tmp` (size-capped tmpfs) and may write existing files under
`/dev` (`/dev/null`, ...). The job directory `/job`, which is host-mounted and holds the source and
generated artifacts, is read-only for the program, so it can neither tamper with the artifacts the
Studio serves nor fill the host disk. Reading is unaffected. If Landlock cannot be applied the run
is refused with `error landlock ...` instead of starting unrestricted.

## Local executor (`CMINOR_EXECUTOR=local`, or Docker unavailable)

The toolchain runs on the host. **Running user programs is refused** (`403 RUN_DISABLED`)
unless `ALLOW_UNSANDBOXED_RUN=1` is set explicitly. `/api/health` reports the active
executor (`executor.kind`, `executor.runEnabled`, `executor.note`).

## Runner sidecar (`CMINOR_EXECUTOR=remote`, used by `docker-compose.yml`)

The Studio container has no Docker CLI or socket, and the host Docker socket is not
mounted anywhere. Instead the compose stack has a second container, `runner`
(`Dockerfile.runner` target `agent`), holding the toolchain and a small job agent
(`scripts/sandbox/runner_agent.mjs`). The backend POSTs every step (cminorcc, gcc,
program run) to `http://runner:8080/exec` together with the job's files; new or changed
files come back into the job directory (names restricted to `[A-Za-z0-9._-]`, path
escapes dropped on both sides).

Container-level controls (compose service `runner`):

| Control | Setting | Effect |
|---------|---------|--------|
| Network | only on `sandbox`, an `internal: true` network; no published port | no route to the internet, LAN or host |
| Filesystem | `read_only: true`, tmpfs `/work` (256 MiB, mode 0711) and `/tmp` (noexec) | image immutable; job space is RAM-backed and bounded |
| Privileges | `cap_drop: ALL` + `cap_add: SETUID, SETGID`, `no-new-privileges` | the agent can only switch to pool uids; no other root powers |
| Resources | `mem_limit 1g` (no swap), `cpus 2`, `pids_limit 256` | the sidecar as a whole cannot exhaust the host |
| Init | `init: true` | orphaned user processes are reaped |

Per-job controls (agent + `cmrun`):

- each step runs in a fresh random directory under `/work`, deleted afterwards; `/work`
  itself is not listable by job uids;
- each in-flight request gets its own uid/gid from a pool (`20000..20003`), so concurrent
  jobs cannot read each other's files, signal or ptrace each other's processes;
- `cmrun` applies wall-clock timeout (process-group kill), `RLIMIT_CPU`, `RLIMIT_FSIZE`
  16 MiB, no core dumps, `RLIMIT_AS` (programs 256 MiB, toolchain 1 GiB) and
  `RLIMIT_NPROC` 32 per uid;
- when a step ends, every remaining process of that uid is killed (`kill -1` run as that
  uid), so detached/background children cannot survive into the next job;
- children get a minimal environment (`PATH`, `LANG`, `HOME`, `TMPDIR`): no secrets;
- requests to the agent from inside the runner (loopback or its own addresses) are
  refused with 403, so user programs cannot submit jobs to it directly.

**Isolation difference vs. the docker executor.** The `docker` executor gives every job its
own container (own PID/mount/network namespaces, `--network none`, 256 MiB cgroup). In the
sidecar, all jobs share **one** container: one kernel namespace set, one cgroup budget,
one `/tmp`. Separation between jobs is by uid, directory permissions and rlimits rather
than by namespaces. Consequences:

- a job can see other jobs' process list (`ps`) though not their files or memory;
- memory is bounded per process by `RLIMIT_AS`, not by a per-job cgroup; four maximal
  jobs together stay inside the sidecar's 1 GiB;
- user programs are on the internal `sandbox` network and **can reach the Studio
  container's HTTP ports** (API 3001 / UI 5173) there, i.e. they can submit further jobs
  exactly like a local user (subject to the API rate limit and job concurrency). They
  cannot reach the internet, the host or other compose networks;
- the agent process runs as uid 0 of the container (with only SETUID/SETGID); a kernel
  exploit from a job would land in that container, not on the host.

Use the per-job `docker` executor (backend on the host) where those differences matter.

Measured on this stack (Docker Desktop, Windows 11): infinite loop → `run_timeout` at
5.0 s (SIGKILL); `malloc` loop → `malloc` fails after 254 MiB; 500× `fork` → 30
succeed, 470 refused; 64 MiB file write → `SIGXFSZ` at 16 MiB; `connect` to the
internet → `Network unreachable`; `/etc` write → read-only FS; `/work` listing and
`/proc/1/environ` → permission denied; detached grandchild → killed when the step ends.

Do not mount the Docker socket into an internet-facing API container: socket access is
equivalent to root on the host.

## Residual risks / non-goals

- Containers share the host kernel; a kernel exploit could escape. Use gVisor/Kata or a
  VM per job for hostile multi-tenant hosting.
- A program can write into its own job directory (it is the container's working
  directory) — e.g. overwrite its own artifacts. It cannot see other jobs' directories.
- No authentication or per-user quotas; the API is intended for `127.0.0.1`.
- Program stdin is passed through unchanged except that a leading UTF-8 byte-order mark
  is removed (editors and .NET pipes add one; C `scanf` would otherwise fail on it).
