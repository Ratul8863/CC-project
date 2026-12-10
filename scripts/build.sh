#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
make -C "$ROOT/compiler" clean
make -C "$ROOT/compiler" build
"$ROOT/cminorcc" --version
