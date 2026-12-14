# Known limitations (final release)

1. **Docker Hub DNS** may block `ubuntu:24.04` pulls from some hosts; primary non-sanitizer verification uses Alpine (`cminor-verify:alpine`, musl ELF). Ubuntu images are reachable via `public.ecr.aws/docker/library/ubuntu:24.04` for local ASan runs.
2. **ASan/UBSan on Alpine musl** cannot link (unresolved `__asan_*` / `__ubsan_*`). This is an **environment limitation**, not a failing compulsory SRS gate. **Ubuntu 24.04 glibc** ASan/UBSan build + full suite **PASS=232** observed locally via `scripts/ubuntu_asan_verify.sh` (2026-12-10, before the Milestone 1 suite grew to 275; not re-run since).
3. **Windows MinGW** builds use the handwritten lexer/parser fallback (`USE_FLEX_BISON=0`). Acceptance assembly + ELF execution require Linux + `llc`.
4. **QBE** backend not implemented (optional; LLVM path is the compulsory native backend).
5. **Optional optimizations** not implemented. Studio (backend) stage attribution labels some lexer `UNSUPPORTED_FEATURE` diagnostics (e.g. `x++`) as the semantic stage.
6. **GitHub Actions** workflow exists at repo root (`.github/workflows/cminor-linux.yml`). A remote Actions run PASS is **not claimed** in this report; equivalent Ubuntu 24.04 container verification was observed locally.
7. **EXT-004 LLVM version**: SRS cites 23.1.3; observed Alpine **20.1.8** (previously 19.1.7) and Ubuntu **18.1.3**. Same approved `llc` backend family; 36 native e2e PASS on Alpine.
8. **Windows fallback frontend** (handwritten lexer/RD parser) is not the acceptance build; the automated SRS regression set (`reg_*`) runs only on the Flex/Bison reference build. Spot checks on Windows (locations, recovery, directives, literals, `int *p`, call-before-declaration) match.
9. **CM-VER-006** live acceptance walkthrough and **CM-CHG-001** instructor-approved change control are team/course process items and cannot be verified by automated tests.
