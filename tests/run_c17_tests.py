#!/usr/bin/env python3
"""Extended C (C17) mode test runner.

Every program is compiled by the student compiler only:
    cminorcc --lang=c17 prog.c -o prog.s
The system toolchain (gcc on Linux, clang on Windows) is used ONLY to
assemble and link the generated .s file -- the .c source is never handed
to gcc/clang.

Positive tests: tests/c17/<name>.c with <name>.out (expected stdout),
optional <name>.in (stdin) and <name>.exit (expected exit code, default 0).
Negative tests: tests/c17/neg/<name>.c with <name>.err holding the expected
diagnostic category; the compiler must exit non-zero and print it.

Usage: python tests/run_c17_tests.py [--compiler PATH] [--work DIR] [-v]
Exit code 0 when every test passes.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CASES = os.path.join(ROOT, "tests", "c17")
IS_WIN = os.name == "nt"


def default_compiler():
    exe = "cminorcc.exe" if IS_WIN else "cminorcc"
    for cand in (os.path.join(ROOT, exe), os.path.join(ROOT, "compiler", exe)):
        if os.path.exists(cand):
            return cand
    return os.path.join(ROOT, exe)


def linker_cmd(asm, exe):
    if IS_WIN:
        return ["clang", asm, "-o", exe]
    return ["gcc", "-no-pie", asm, "-o", exe, "-lm"]


def run(cmd, stdin_data=None, timeout=20, env=None):
    return subprocess.run(cmd, input=stdin_data, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, timeout=timeout, env=env)


def norm(b):
    return b.decode("utf-8", "replace").replace("\r\n", "\n")


def read(path, mode="rb"):
    with open(path, mode) as f:
        return f.read()


def positive(compiler, work, name, verbose):
    src = os.path.join(CASES, name + ".c")
    asm = os.path.join(work, name + ".s")
    exe = os.path.join(work, name + (".exe" if IS_WIN else ""))
    r = run([compiler, "--lang=c17", src, "-o", asm])
    if r.returncode != 0:
        return "compile failed rc=%d: %s" % (r.returncode, norm(r.stdout + r.stderr).strip()[:400])
    r = run(linker_cmd(asm, exe))
    if r.returncode != 0:
        return "link failed: %s" % norm(r.stdout + r.stderr).strip()[:400]
    stdin_path = os.path.join(CASES, name + ".in")
    stdin_data = read(stdin_path) if os.path.exists(stdin_path) else b""
    r = run([exe], stdin_data=stdin_data)
    want_out = norm(read(os.path.join(CASES, name + ".out")))
    exit_path = os.path.join(CASES, name + ".exit")
    want_rc = int(read(exit_path, "r").strip()) if os.path.exists(exit_path) else 0
    got = norm(r.stdout)
    problems = []
    if got != want_out:
        problems.append("stdout mismatch\n--- expected\n%s--- got\n%s" % (want_out, got))
    if r.returncode != want_rc:
        problems.append("exit %d, expected %d" % (r.returncode, want_rc))
    return "; ".join(problems) or None


def negative(compiler, name):
    src = os.path.join(CASES, "neg", name + ".c")
    want = read(os.path.join(CASES, "neg", name + ".err"), "r").strip()
    r = run([compiler, "--lang=c17", "--check", src])
    text = norm(r.stdout + r.stderr)
    if r.returncode == 0:
        return "expected failure, compiler accepted it"
    if want not in text:
        return "expected %s, got: %s" % (want, text.strip()[:300])
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--compiler", default=default_compiler())
    ap.add_argument("--work", default=None)
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()
    work = args.work or tempfile.mkdtemp(prefix="c17tests-")
    os.makedirs(work, exist_ok=True)

    pos = sorted(f[:-2] for f in os.listdir(CASES) if f.endswith(".c"))
    neg = sorted(f[:-2] for f in os.listdir(os.path.join(CASES, "neg")) if f.endswith(".c"))
    passed = failed = 0
    for kind, names in (("run", pos), ("neg", neg)):
        for name in names:
            try:
                err = positive(args.compiler, work, name, args.verbose) if kind == "run" \
                    else negative(args.compiler, name)
            except subprocess.TimeoutExpired:
                err = "timeout"
            if err:
                failed += 1
                print("FAIL c17/%s/%s: %s" % (kind, name, err))
            else:
                passed += 1
                if args.verbose:
                    print("PASS c17/%s/%s" % (kind, name))
    print("C17 PASS=%d FAIL=%d" % (passed, failed))
    if not args.work:
        shutil.rmtree(work, ignore_errors=True)
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
