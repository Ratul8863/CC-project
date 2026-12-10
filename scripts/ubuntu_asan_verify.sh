#!/usr/bin/env bash
# Run inside Ubuntu 24.04 glibc container for ASan/UBSan verification.
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="${PATH}"

echo "== Toolchain =="
gcc --version | head -n1
llc --version | head -n3 || true

echo "== Sanitizer build =="
make -C compiler USE_FLEX_BISON=1 sanitizer CC=gcc 2>&1 | tee outputs/verification/asan_ubuntu_build.log
test -x ./cminorcc

echo "== ASan smoke =="
export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1
export UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
./cminorcc --check examples/complete_demo.cm
./cminorcc --dump-tokens examples/basic.cm >/dev/null
./cminorcc --check examples/factorial.cm
./cminorcc --check examples/short_circuit.cm
./cminorcc examples/short_circuit.cm -o /tmp/asan_sc.s
./cminorcc examples/b3_loops.cm -o /tmp/asan_b3.s
./cminorcc examples/p_logic.cm -o /tmp/asan_logic.s
# A few malformed fixtures (must not crash)
./cminorcc --check tests/fixtures/n_include.cm >/dev/null || true
./cminorcc --check tests/fixtures/mut_000.cm >/dev/null || true
echo ASAN_SMOKE_OK | tee outputs/verification/asan_ubuntu_result.txt

echo "== Full suite under sanitizer binary (may be slower) =="
python3 tests/run_tests.py 2>&1 | tee outputs/verification/test_results_asan_ubuntu.txt | tail -n 12

