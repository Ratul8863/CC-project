#!/usr/bin/env bash
# Demonstrate source → .s → executable on Linux/WSL.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
export PYTHONPATH="$ROOT"
SRC="${1:-$ROOT/examples/b2_recursion.cm}"
BASE="$(basename "$SRC" .cm)"
OUTDIR="${TMPDIR:-/tmp}/cminor_demo"
mkdir -p "$OUTDIR"

python3 -m cminorcc --dump-tokens "$SRC" > "$OUTDIR/$BASE.tokens"
python3 -m cminorcc --dump-ast "$SRC" > "$OUTDIR/$BASE.ast"
python3 -m cminorcc --dump-symbols "$SRC" > "$OUTDIR/$BASE.symbols"
python3 -m cminorcc --dump-ir "$SRC" > "$OUTDIR/$BASE.ir"
python3 -m cminorcc --emit-backend-ir "$SRC" -o "$OUTDIR/$BASE.ll"
python3 -m cminorcc "$SRC" -o "$OUTDIR/$BASE.s"
gcc "$OUTDIR/$BASE.s" -o "$OUTDIR/$BASE"
set +e
"$OUTDIR/$BASE"
ec=$?
set -e
echo "executable exit status: $ec"
echo "artifacts in $OUTDIR"
exit "$ec"
