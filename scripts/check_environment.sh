#!/usr/bin/env bash
set -u
echo "=== C Minor environment check ==="
uname -a || true
uname -m || true
for t in gcc flex bison make python3 llc as ld; do
  if command -v "$t" >/dev/null 2>&1; then
    echo -n "$t: "
    "$t" --version 2>&1 | head -n 1
  else
    echo "$t: MISSING"
  fi
done
