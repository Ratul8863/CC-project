# Dependency versions (observed)

## Linux verification image (`cminor-verify:alpine`)

Built from local `postgres:16-alpine` (Docker Hub Ubuntu pull blocked by DNS).

| Tool | Version |
|------|---------|
| Kernel/container | Linux x86_64 (Docker Desktop / WSL2 backend) |
| Base | Alpine Linux 3.23 |
| gcc | 15.2.0 |
| flex | 2.6.4 |
| bison | 3.8.2 |
| llvm/llc | 19.1.7 (`/usr/lib/llvm19/bin/llc`, also `llc19`) |
| binutils | 2.45.1 |
| python3 | 3.12.16 |
| make | 4.4.1 |

SRS reference release LLVM 23.1.3 was unavailable; **LLVM 19.1.7** from the same approved backend family was used with successful `.ll` → `.s` → `.o` → ELF execution tests (EXT-004).

## Host Windows (frontend fallback only)

| Tool | Version |
|------|---------|
| MinGW gcc | 6.3.0 |
| flex/bison/llc | not installed on host PATH |

## Reproduce

```bash
docker build -t cminor-verify:alpine project/
docker run --rm --entrypoint sh \
  -v /path/to/project:/work -w /work \
  -e PATH="/usr/lib/llvm19/bin:/usr/bin:/bin" \
  cminor-verify:alpine -lc "make -C compiler USE_FLEX_BISON=1 && python3 tests/run_tests.py && bash scripts/run_demo.sh"
```
