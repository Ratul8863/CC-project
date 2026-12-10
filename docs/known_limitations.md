# Known limitations (Phase 2)

1. **Docker Hub DNS** on the authoring network blocked `ubuntu:24.04` pulls. Verification uses a local Alpine-based image (`cminor-verify:alpine`). Target remains Linux x86-64 ELF; dynamic linker is musl in that image.
2. **ASan/UBSan** link fails on Alpine musl (`libasan` missing `__sanitizer::struct_sock_fprog_sz`). Re-run `make -C compiler sanitizer` on glibc Ubuntu (GitHub Actions workflow provided).
3. **`--dump-tokens`** uses the handwritten lexer for stable dumps; **parse/compile** uses Flex+Bison when `USE_FLEX_BISON=1`.
4. **QBE** not implemented (LLVM only).
5. **Optional optimizations** not implemented.
6. GitHub Actions workflow is prepared but **not claimed PASS** until a remote run is observed.
