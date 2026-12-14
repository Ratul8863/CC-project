# Known limitations (final release)

1. **Docker Hub DNS** may block `ubuntu:24.04` pulls from some hosts; primary non-sanitizer verification uses Alpine (`cminor-verify:alpine`, musl ELF). Ubuntu images are reachable via `public.ecr.aws/docker/library/ubuntu:24.04` for local ASan runs.
2. **ASan/UBSan on Alpine musl** cannot link (unresolved `__asan_*` / `__ubsan_*`). This is an **environment limitation**, not a failing compulsory SRS gate. **Ubuntu 24.04 glibc** ASan/UBSan build + full suite **PASS=232** observed locally via `scripts/ubuntu_asan_verify.sh`.
3. **Windows MinGW** builds use the handwritten lexer/parser fallback (`USE_FLEX_BISON=0`). Acceptance assembly + ELF execution require Linux + `llc`.
4. **QBE** backend not implemented (optional; LLVM path is the compulsory native backend).
5. **Optional optimizations** not implemented.
6. **GitHub Actions** workflow exists at repo root (`.github/workflows/cminor-linux.yml`). A remote Actions run PASS is **not claimed** in this report; equivalent Ubuntu 24.04 container verification was observed locally.
7. **EXT-004 LLVM version**: SRS cites 23.1.3; observed Alpine **20.1.8** (previously 19.1.7) and Ubuntu **18.1.3**. Same approved `llc` backend family; 36 native e2e PASS on Alpine.
8. Line/column precision on some Flex tokens may differ slightly from the handwritten fallback (kinds/lexemes remain the acceptance criterion; see `flex_bison_integration.md`).
