#!/usr/bin/env python3
"""Robustness check for Extended C (C17) mode.

Every tests/c17/robust/<name>.c is a malformed or pathological program
(truncated sources, token mutations, unterminated literals, garbage bytes,
thousands of nested parentheses/blocks/calls, ...). For each one,
    cminorcc --lang=c17 <name>.c -o <tmp>.s
must, within 5 seconds:
  * exit with status 1 (a normal "diagnostics reported" exit, never a crash
    or a signal), and
  * print at least one categorised diagnostic ("error [CATEGORY]").

The corpus is generated deterministically; see tests/c17/README.md.

Usage: python tests/c17/run_robust.py [--compiler PATH] [-v]
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
CASES = os.path.join(HERE, "robust")
TIMEOUT = 5
DIAG = re.compile(r"error \[[A-Z_]+\]")


def default_compiler():
    exe = "cminorcc.exe" if os.name == "nt" else "cminorcc"
    for cand in (os.path.join(ROOT, exe), os.path.join(ROOT, "compiler", exe)):
        if os.path.exists(cand):
            return cand
    return os.path.join(ROOT, exe)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compiler", default=default_compiler())
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()
    names = sorted(f[:-2] for f in os.listdir(CASES) if f.endswith(".c"))
    passed = failed = 0
    with tempfile.TemporaryDirectory() as work:
        for name in names:
            src = os.path.join(CASES, name + ".c")
            asm = os.path.join(work, name + ".s")
            why = None
            try:
                p = subprocess.run([args.compiler, "--lang=c17", src, "-o", asm],
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=TIMEOUT)
                out = (p.stdout + p.stderr).decode("utf-8", "replace")
                if p.returncode != 1:
                    why = "exit status %d (expected 1)" % p.returncode
                elif not DIAG.search(out):
                    why = "no categorised diagnostic printed"
            except subprocess.TimeoutExpired:
                why = "timed out after %ds" % TIMEOUT
            if why:
                failed += 1
                print("FAIL robust/%s: %s" % (name, why))
            else:
                passed += 1
                if args.verbose:
                    print("PASS robust/%s" % name)
    print("C17 ROBUST PASS=%d FAIL=%d" % (passed, failed))
    return 0 if failed == 0 and passed > 0 else 1


if __name__ == "__main__":
    sys.exit(main())
