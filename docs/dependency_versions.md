# Dependency versions (observed)

`scripts/srs_conformance_checks.py` (CM-DEL-001) checks this file: every tool below must list a
version and a download source. When the script runs inside the reference image it also compares the
"Linux verification image" table with the versions actually installed, so a stale row fails the check.

## Linux verification image (`cminor-verify:alpine`)

Built from [`Dockerfile`](../Dockerfile) (base `postgres:16-alpine`, a locally available Alpine image,
because Docker Hub Ubuntu pulls are often blocked by DNS here). Versions observed with
`apk info -v` and `<tool> --version` inside the image on 2026-12-15.

| Tool | Version |
|------|---------|
| Kernel/container | Linux x86_64 (Docker Desktop / WSL2 backend) |
| Base | Alpine Linux 3.25 (3.25.0) |
| gcc | 15.2.0 (apk `gcc-15.2.0-r9`, part of `build-base`) |
| flex | 2.6.4 (apk `flex-2.6.4-r8`) |
| bison | 3.8.2 (apk `bison-3.8.2-r3`) |
| llvm/llc | 20.1.8 (apk `llvm20-20.1.8-r1`; `/usr/lib/llvm20/bin/llc`) |
| binutils | 2.45.1 (apk `binutils-2.45.1-r1`) |
| python3 | 3.14.11 (apk `python3-3.14.11-r0`) |
| make | 4.4.1 (apk `make-4.4.1-r4`) |
| clang | 23.1.6 (apk `clang`; used only by the CM-VER-005 verification oracle, never by `cminorcc`) |
| musl | 1.2.6 (apk `musl-1.2.6-r7`; libc and startup files of the generated executables) |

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

## Host Windows (MSYS2 UCRT64; optional native build)

Observed 2026-12-15 in `C:\msys64\ucrt64\bin`. This build uses the handwritten lexer/parser fallback
(`USE_FLEX_BISON=0`) and targets `x86_64-w64-windows-gnu`; it is not the SRS reference build.

| Tool | Version |
|------|---------|
| gcc | 16.2.0 (MSYS2 `mingw-w64-ucrt-x86_64-gcc`) |
| clang | 22.1.8 (MSYS2 `mingw-w64-ucrt-x86_64-clang`) |
| llvm/llc | 22.1.8 (MSYS2 `mingw-w64-ucrt-x86_64-llvm`) |
| make | 4.4.1 (`mingw32-make`, MSYS2 `mingw-w64-ucrt-x86_64-make`) |
| python | 3.12.10 (python.org Windows installer) |
| flex/bison | not installed on the Windows host (the Flex/Bison build runs in Docker) |

## Download sources

| Tool | Where to get it |
|------|-----------------|
| Docker | Docker Desktop, https://www.docker.com/products/docker-desktop/ (runs the reference image) |
| Alpine base | Docker image `postgres:16-alpine` (https://hub.docker.com/_/postgres); packages from the Alpine repositories https://pkgs.alpinelinux.org/ via `apk add` in [`Dockerfile`](../Dockerfile) |
| gcc / binutils / make | Alpine `build-base`, `binutils`, `make`; upstream https://gcc.gnu.org/, https://www.gnu.org/software/binutils/, https://www.gnu.org/software/make/ |
| flex | Alpine `flex`; upstream https://github.com/westes/flex |
| bison | Alpine `bison`; upstream https://www.gnu.org/software/bison/ |
| llvm (`llc`) / clang | Alpine `llvm20`, `clang`; upstream https://releases.llvm.org/ and https://github.com/llvm/llvm-project/releases |
| python | Alpine `python3`; Windows: https://www.python.org/downloads/ |
| msys2 (Windows gcc/clang/llvm/make) | https://www.msys2.org/, then `pacman -S mingw-w64-ucrt-x86_64-{gcc,clang,llvm,make}` |
| Ubuntu ASan host | `public.ecr.aws/docker/library/ubuntu:24.04`, `apt-get install build-essential flex bison llvm make python3 file` |
| Node.js (optional Studio only) | https://nodejs.org/; npm packages pinned in `backend/package-lock.json` and `frontend/package-lock.json` |

## EXT-004 note

SRS reference LLVM **23.1.3** was unavailable in-image. **LLVM 20.1.8** (Alpine; 19.1.7 before the base image moved on) and **18.1.3** (Ubuntu) from the same approved backend family successfully lower Student IR → `.ll` → `.s` → ELF. Alpine native suite: 36/36 PASS.

## Reproduce

```bash
# One command (Windows host with Docker Desktop): clean Linux build + suite + probe + demo + goldens + SRS checks
powershell -ExecutionPolicy Bypass -File scripts/full_verify.ps1 -Skip unit,api

# Non-sanitizer (Alpine)
docker build -t cminor-verify:alpine .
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
