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

Optimizer (--opt): every positive program (tests/c17/*.c and tests/c17/opt/*.c)
is compiled a second time with `--opt` and must produce the same stdout and
exit code. tests/c17/opt/<name>.check lists checks on `--dump-opt-ir`:
    contains <text>          the optimized IR contains <text>
    absent <text>            the optimized IR does not contain <text>
    count <text> <N>         <text> occurs exactly N times
    max-instructions <N>     at most N instructions remain
    stat <pass> >= <N>       pass statistic from the header is at least N
Every opt check also requires the optimized IR to be no larger than the
unoptimized IR.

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
OPT_CASES = os.path.join(CASES, "opt")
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


def positive(compiler, work, name, verbose, cases=CASES, opt=False):
    src = os.path.join(cases, name + ".c")
    tag = ("opt-" if cases == OPT_CASES else "") + name + (".O1" if opt else "")
    asm = os.path.join(work, tag + ".s")
    exe = os.path.join(work, tag + (".exe" if IS_WIN else ""))
    flags = ["--opt"] if opt else []
    r = run([compiler, "--lang=c17"] + flags + [src, "-o", asm])
    if r.returncode != 0:
        return "compile failed rc=%d: %s" % (r.returncode, norm(r.stdout + r.stderr).strip()[:400])
    r = run(linker_cmd(asm, exe))
    if r.returncode != 0:
        return "link failed: %s" % norm(r.stdout + r.stderr).strip()[:400]
    stdin_path = os.path.join(cases, name + ".in")
    stdin_data = read(stdin_path) if os.path.exists(stdin_path) else b""
    r = run([exe], stdin_data=stdin_data)
    want_out = norm(read(os.path.join(cases, name + ".out")))
    exit_path = os.path.join(cases, name + ".exit")
    want_rc = int(read(exit_path, "r").strip()) if os.path.exists(exit_path) else 0
    got = norm(r.stdout)
    problems = []
    if got != want_out:
        problems.append("stdout mismatch\n--- expected\n%s--- got\n%s" % (want_out, got))
    if r.returncode != want_rc:
        problems.append("exit %d, expected %d" % (r.returncode, want_rc))
    return "; ".join(problems) or None


def ir_instructions(text):
    n = 0
    for line in text.splitlines():
        if not line.startswith("  ") or line.startswith("  locals:"):
            continue
        n += 1
    return n


def opt_checks(compiler, name):
    src = os.path.join(OPT_CASES, name + ".c")
    plain = run([compiler, "--lang=c17", "--dump-ir", src])
    r = run([compiler, "--lang=c17", "--dump-opt-ir", src])
    if plain.returncode != 0 or r.returncode != 0:
        return "dump failed: %s" % norm(plain.stderr + r.stderr).strip()[:300]
    text = norm(r.stdout)
    header = [l for l in text.splitlines() if l.startswith("# ")]
    body = "\n".join(l for l in text.splitlines() if not l.startswith("#"))
    stats = {}
    for l in header:
        if l.startswith("# pass "):
            k, v = l[len("# pass "):].rsplit(":", 1)
            stats[k.strip()] = int(v)
    before, after = ir_instructions(norm(plain.stdout)), ir_instructions(body)
    problems = []
    if after > before:
        problems.append("optimized IR grew: %d -> %d instructions" % (before, after))
    check_path = os.path.join(OPT_CASES, name + ".check")
    lines = read(check_path, "r").splitlines() if os.path.exists(check_path) else []
    for line in lines:
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        kind, _, arg = line.partition(" ")
        if kind == "contains" and arg not in body:
            problems.append("missing '%s'" % arg)
        elif kind == "absent" and arg in body:
            problems.append("unexpected '%s'" % arg)
        elif kind == "count":
            text_, _, n = arg.rpartition(" ")
            if body.count(text_) != int(n):
                problems.append("'%s' occurs %d times, expected %s" % (text_, body.count(text_), n))
        elif kind == "max-instructions" and after > int(arg):
            problems.append("%d instructions remain, expected <= %s" % (after, arg))
        elif kind == "stat":
            pname, _, n = arg.partition(" >= ")
            if stats.get(pname.strip(), -1) < int(n):
                problems.append("stat %s = %s, expected >= %s" % (pname, stats.get(pname.strip()), n))
        elif kind not in ("contains", "absent", "count", "max-instructions", "stat"):
            problems.append("bad check line: %s" % line)
    if problems:
        problems.append("optimized IR:\n" + text)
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
    optc = sorted(f[:-2] for f in os.listdir(OPT_CASES) if f.endswith(".c")) \
        if os.path.isdir(OPT_CASES) else []
    passed = failed = 0
    groups = (("run", pos), ("neg", neg), ("run-O1", pos), ("opt-run", optc),
              ("opt-run-O1", optc), ("opt-ir", optc))
    for kind, names in groups:
        for name in names:
            try:
                if kind == "run":
                    err = positive(args.compiler, work, name, args.verbose)
                elif kind == "run-O1":
                    err = positive(args.compiler, work, name, args.verbose, opt=True)
                elif kind == "opt-run":
                    err = positive(args.compiler, work, name, args.verbose, cases=OPT_CASES)
                elif kind == "opt-run-O1":
                    err = positive(args.compiler, work, name, args.verbose, cases=OPT_CASES, opt=True)
                elif kind == "opt-ir":
                    err = opt_checks(args.compiler, name)
                else:
                    err = negative(args.compiler, name)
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
