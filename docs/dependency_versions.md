# Dependency versions (observed)

## Linux verification image (`cminor-verify:alpine`)

Built from local Alpine base (Docker Hub Ubuntu pull often blocked by DNS).

| Tool | Version |
|------|---------|
| Kernel/container | Linux x86_64 (Docker Desktop / WSL2 backend) |
| Base | Alpine Linux 3.23 |
| gcc | 15.2.0 |
| flex | 2.6.4 |
| bison | 3.8.2 |
| llvm/llc | 20.1.8 (`/usr/lib/llvm20/bin/llc`; Alpine no longer ships `llvm19`) |
| binutils | 2.45.1 |
| python3 | 3.12.16 |
| make | 4.4.1 |

## Ubuntu 24.04 ASan host (observed 2026-12-10)

Container: `public.ecr.aws/docker/library/ubuntu:24.04`

| Tool | Version |
|------|---------|
| gcc | 13.3.0 |
| flex | 2.6.4 |
| bison | 3.8.2 |
| llvm/llc | 18.1.3 |
| python3 | 3.12.3 |
| make | 4.3 |
| sanitizers | `-fsanitize=address,undefined` (glibc) |

## Host Windows (frontend fallback only)

| Tool | Version |
|------|---------|
| MinGW gcc | 6.3.0 |
| flex/bison/llc | not installed on host PATH |

## EXT-004 note

SRS reference LLVM **23.1.3** was unavailable in-image. **LLVM 20.1.8** (Alpine; 19.1.7 before the base image moved on) and **18.1.3** (Ubuntu) from the same approved backend family successfully lower Student IR → `.ll` → `.s` → ELF. Alpine native suite: 36/36 PASS.

## Reproduce

```bash
# Non-sanitizer (Alpine)
docker build -t cminor-verify:alpine project/
docker run --rm --entrypoint sh \
  -v /path/to/project:/work -w /work \
  -e PATH="/usr/lib/llvm20/bin:/usr/bin:/bin" \
  cminor-verify:alpine -lc "make -C compiler USE_FLEX_BISON=1 && python3 tests/run_tests.py && bash scripts/run_demo.sh"

# ASan/UBSan (Ubuntu glibc)
docker run --rm --entrypoint bash \
  -v /path/to/project:/work -w /work \
  public.ecr.aws/docker/library/ubuntu:24.04 \
  -lc "apt-get update && apt-get install -y build-essential flex bison llvm make python3 file && bash scripts/ubuntu_asan_verify.sh"
```
