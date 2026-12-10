# Reproducible Linux x86-64 verification image.
# Base uses a locally-available Alpine image to avoid Docker Hub pull failures.
FROM postgres:16-alpine

USER root
RUN apk add --no-cache \
    build-base \
    flex \
    bison \
    llvm19 \
    llvm19-linker-tools \
    python3 \
    make \
    binutils \
    file \
    clang \
    bash \
    coreutils

# Ensure llc is on PATH (Alpine packages llvm19 tools under /usr/lib/llvm19/bin)
ENV PATH="/usr/lib/llvm19/bin:${PATH}"

WORKDIR /work
CMD ["bash", "-lc", "make -C compiler USE_FLEX_BISON=1 versions && make -C compiler USE_FLEX_BISON=1 && python3 tests/run_tests.py && bash scripts/run_demo.sh"]
