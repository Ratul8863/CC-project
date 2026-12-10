#!/usr/bin/env sh
# Build and verify inside the local Alpine Linux image.
# Ubuntu Hub pulls may fail on some networks; Alpine image is the verified path.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
IMAGE="cminor-verify:alpine"

echo "== Building Docker image =="
docker build -t "$IMAGE" "$ROOT"

echo "== Recording toolchain versions =="
docker run --rm --entrypoint sh "$IMAGE" -lc '
  echo "=== versions ==="
  uname -a
  uname -m
  gcc --version | head -n1
  flex --version | head -n1
  bison --version | head -n1
  make --version | head -n1
  python3 --version
  /usr/lib/llvm19/bin/llc --version | head -n5
  as --version | head -n1
  ld --version | head -n1
'

echo "== Build Flex/Bison + tests + demo =="
docker run --rm --entrypoint sh \
  -v "$ROOT:/work" -w /work \
  -e PATH="/usr/lib/llvm19/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin" \
  "$IMAGE" -lc '
    set -eu
    make -C compiler USE_FLEX_BISON=1 clean
    make -C compiler USE_FLEX_BISON=1 -j"$(nproc 2>/dev/null || echo 4)"
    ./cminorcc --capabilities
    ./cminorcc --version
    nm ./cminorcc | grep -E " T yyparse$| T yylex$"
    python3 tests/run_tests.py | tee outputs/verification/test_results_linux.txt
    bash scripts/run_demo.sh
    file outputs/demo/complete_demo
    echo "DEMO_EXIT=$(cat outputs/demo/execution_result.txt)"
  '

echo "== Docker verification finished =="
echo "Note: ASan is BLOCKED on Alpine musl; use GitHub Actions ubuntu-24.04 for sanitizer."
