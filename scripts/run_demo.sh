#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
export PATH="$ROOT:$PATH"
CM="${ROOT}/cminorcc"
if [[ ! -x "$CM" ]]; then
  make -C compiler
fi
OUT="$ROOT/outputs/demo"
mkdir -p "$OUT"
SRC=examples/complete_demo.cm

LOG="$OUT/commands.log"
: > "$LOG"
log() { echo "$*" | tee -a "$LOG"; }

log "cminorcc --dump-tokens $SRC"
"$CM" --dump-tokens "$SRC" > "$OUT/tokens.txt"
log "cminorcc --dump-ast $SRC"
"$CM" --dump-ast "$SRC" > "$OUT/ast.txt"
log "cminorcc --dump-symbols $SRC"
"$CM" --dump-symbols "$SRC" > "$OUT/symbols.txt"
log "cminorcc --dump-ir $SRC"
"$CM" --dump-ir "$SRC" > "$OUT/student_ir.txt"
log "cminorcc --emit-backend-ir $SRC -o $OUT/complete_demo.ll"
"$CM" --emit-backend-ir "$SRC" -o "$OUT/complete_demo.ll"
log "cminorcc $SRC -o $OUT/complete_demo.s"
"$CM" "$SRC" -o "$OUT/complete_demo.s"
log "gcc -c $OUT/complete_demo.s -o $OUT/complete_demo.o"
gcc -c "$OUT/complete_demo.s" -o "$OUT/complete_demo.o"
log "gcc -no-pie $OUT/complete_demo.o -o $OUT/complete_demo"
gcc -no-pie "$OUT/complete_demo.o" -o "$OUT/complete_demo"
set +e
"$OUT/complete_demo"
ec=$?
set -e
log "./outputs/demo/complete_demo ; echo exit=$ec"
echo "executable exit status: $ec" | tee "$OUT/execution_result.txt"
exit "$ec"
