# Security model

## Trusted local demonstration

C Minor Compiler Studio is intended for academic demos on a developer machine:

- Listen address defaults / compose binds to `127.0.0.1`
- CORS allowlist limited to local Vite origins
- Rate limiting, source size caps, timeouts, concurrency limits
- Job IDs constrained; artifact paths reject traversal
- Process spawning never uses a shell
- Temporary job directories with TTL cleanup
- Request-scoped process tracker on `/api/compiler/run`: client disconnect / Stop aborts only that job’s registered children (`SIGKILL`), not unrelated concurrent jobs

## Explicit non-goals

- No authentication/authorization multi-user model
- No claim that Docker is a complete sandbox for hostile tenants
- Public internet exposure of `/api/compiler/run` is **disabled by policy** until isolated workers, network/filesystem/memory/CPU/process limits, and non-root execution are verified

Do not mount the Docker socket into a public API container.
