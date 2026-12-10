#!/usr/bin/env python3
"""Automated tests for cminorcc — functional, robustness, boundary, native e2e."""

from __future__ import annotations

import hashlib
import json
import os
import subprocess
import sys
import time
from pathlib import Path

from cases_data import NEGATIVE, POSITIVE

ROOT = Path(__file__).resolve().parents[1]
TIMEOUT = 5.0
LEDGER: list[dict] = []


def find_cminorcc() -> Path:
    for name in ("cminorcc", "cminorcc.exe"):
        p = ROOT / name
        if p.exists():
            return p
    raise SystemExit("cminorcc binary not found; build with: make -C compiler")


CM = find_cminorcc()
PASS = FAIL = BLOCK = 0


def run_cc(args: list[str], timeout: float = TIMEOUT) -> subprocess.CompletedProcess:
    return subprocess.run([str(CM), *args], cwd=str(ROOT), capture_output=True, text=True, timeout=timeout)


def write_tmp(name: str, src: str) -> Path:
    d = ROOT / "tests" / "fixtures"
    d.mkdir(parents=True, exist_ok=True)
    p = d / name
    p.write_text(src, encoding="utf-8", newline="\n")
    return p


def input_hash(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()[:16]


def record(ok: bool, name: str, detail: str = "", *, category: str = "", src: str = "", expected: str = "", observed: str = "") -> None:
    global PASS, FAIL
    if ok:
        PASS += 1
        print(f"  PASS {name}")
        status = "PASS"
    else:
        FAIL += 1
        print(f"  FAIL {name}: {detail}")
        status = "FAIL"
    LEDGER.append(
        {
            "id": name,
            "category": category,
            "input_hash": input_hash(src) if src else "",
            "expected": expected or detail,
            "observed": observed or ("ok" if ok else detail),
            "status": status,
        }
    )


def test_cli() -> None:
    r = run_cc(["--help"])
    record(r.returncode == 0 and "cminorcc" in (r.stdout + r.stderr).lower(), "cli_help", category="cli")
    r = run_cc(["--version"])
    record(r.returncode == 0 and "cminorcc" in r.stdout, "cli_version", category="cli")
    r = run_cc(["--capabilities"])
    record(r.returncode == 0 and "llvm" in r.stdout and "flex" in r.stdout.lower(), "cli_capabilities", category="cli")
    r = run_cc(["--check", "--dump-ast", "examples/basic.cm"])
    record(r.returncode == 2, "cli_mutex", category="cli")
    r = run_cc([])
    record(r.returncode == 2, "cli_missing_src", category="cli")
    r = run_cc(["--check", "examples/no_such_file.cm"])
    record(r.returncode == 1, "cli_missing_file", category="cli")
    r = run_cc(["--backend=qbe", "examples/basic.cm", "-o", "outputs/demo/_qbe.s"], timeout=10)
    record(r.returncode == 1, "cli_bad_backend", category="cli", observed=r.stderr[:120])


def test_positive_check() -> None:
    for tid, rel, exp_rc, _native in POSITIVE:
        path = ROOT / rel
        src = path.read_text(encoding="utf-8") if path.exists() else ""
        r = run_cc(["--check", str(path)])
        record(r.returncode == exp_rc, tid, r.stderr[:200], category="positive", src=src, expected=f"rc={exp_rc}", observed=f"rc={r.returncode}")


def test_dumps() -> None:
    src_path = "examples/complete_demo.cm"
    src = (ROOT / src_path).read_text(encoding="utf-8")
    for flag in ("--dump-tokens", "--dump-ast", "--dump-symbols", "--dump-ir", "--emit-backend-ir"):
        r = run_cc([flag, src_path])
        record(r.returncode == 0 and len(r.stdout) > 0, f"dump_{flag}", r.stderr, category="dump", src=src)
    # Flex token dump must mention TOK_INT for basic.cm
    r = run_cc(["--dump-tokens", "examples/basic.cm"])
    record(r.returncode == 0 and "TOK_INT" in r.stdout and "IDENT" in r.stdout, "dump_tokens_flex_kinds", category="dump")


def test_negatives() -> None:
    for name, src, cat in NEGATIVE:
        p = write_tmp(name + ".cm", src)
        r = run_cc(["--check", str(p)])
        ok = r.returncode == 1 and cat in r.stderr
        record(ok, f"neg_{name}", r.stderr[:200], category="negative", src=src, expected=cat, observed=r.stderr[:120])


def test_robustness_mutations() -> None:
    base = "int main(void) { return 0; }\n"
    alphabet = list("{}();,+-*/%<>=!&|#@$[]\\\"'\n\t 0123456789abcdefXYZ_")
    seed = 0xC0FFEE
    for i in range(100):
        seed = (1103515245 * seed + 12345) & 0x7FFFFFFF
        buf = list(base)
        for _ in range(1 + (seed % 5)):
            seed = (1103515245 * seed + 12345) & 0x7FFFFFFF
            pos = seed % max(1, len(buf))
            seed = (1103515245 * seed + 12345) & 0x7FFFFFFF
            ch = alphabet[seed % len(alphabet)]
            if seed & 1:
                buf.insert(pos, ch)
            else:
                buf[pos] = ch
        src = "".join(buf)
        p = write_tmp(f"mut_{i:03d}.cm", src)
        try:
            t0 = time.time()
            r = run_cc(["--check", str(p)], timeout=TIMEOUT)
            dt = time.time() - t0
            ok = r.returncode in (0, 1, 2) and dt < TIMEOUT
            record(ok, f"robust_{i:03d}", f"rc={r.returncode}", category="malformed", src=src)
        except subprocess.TimeoutExpired:
            record(False, f"robust_{i:03d}", "TIMEOUT", category="malformed", src=src)


def test_boundaries() -> None:
    # 16 nested blocks
    nest = "".join(["{ int x%d = 1; " % i for i in range(16)])
    nest += "return x15; " + ("}" * 16)
    src = f"int main(void) {{ {nest} return 0; }}\n"
    p = write_tmp("bound_nest16.cm", src)
    r = run_cc(["--check", str(p)])
    record(r.returncode == 0, "bound_nest16", r.stderr[:200], category="boundary", src=src)

    # 16-deep parenthesized expression nesting
    expr = "1"
    for _ in range(16):
        expr = f"({expr})"
    src = f"int main(void) {{ return {expr}; }}\n"
    p = write_tmp("bound_expr16.cm", src)
    r = run_cc(["--check", str(p)])
    record(r.returncode == 0, "bound_expr16", r.stderr[:200], category="boundary", src=src)

    # 32 functions
    funcs = "\n".join([f"int f{i}(void) {{ return {i}; }}" for i in range(31)])
    src = funcs + "\nint main(void) { return f0() + f30(); }\n"
    p = write_tmp("bound_fn32.cm", src)
    r = run_cc(["--check", str(p)])
    record(r.returncode == 0, "bound_fn32", r.stderr[:200], category="boundary", src=src)

    # six params
    src = "int s(int a,int b,int c,int d,int e,int f){return a+b+c+d+e+f;} int main(void){return s(1,1,1,1,1,1)-6;}\n"
    p = write_tmp("bound_params6.cm", src)
    r = run_cc(["--check", str(p)])
    record(r.returncode == 0, "bound_params6", r.stderr[:200], category="boundary", src=src)

    # 64 locals in one block
    decls = " ".join([f"int v{i}={i};" for i in range(64)])
    src = f"int main(void) {{ {decls} return v0+v63-63; }}\n"
    p = write_tmp("bound_locals64.cm", src)
    r = run_cc(["--check", str(p)])
    record(r.returncode == 0, "bound_locals64", r.stderr[:200], category="boundary", src=src)

    # Many tokens but under 4000, split across lines (avoid 2048-char line)
    stmts = "".join(["x = x + 1;\n" for _ in range(600)])
    src = f"int main(void) {{\nint x = 0;\n{stmts}return 0;\n}}\n"
    p = write_tmp("bound_tokens.cm", src)
    r = run_cc(["--check", str(p)], timeout=15)
    record(r.returncode == 0, "bound_tokens_ok", r.stderr[:200], category="boundary", src=src)

    # Line of exactly ~2000 pad characters (still valid)
    pad = " " * 2000
    src = f"int main(void) {{{pad}return 0;}}\n"
    assert any(len(line) >= 2000 for line in src.splitlines())
    p = write_tmp("bound_longline.cm", src)
    r = run_cc(["--check", str(p)], timeout=15)
    record(r.returncode == 0, "bound_longline", r.stderr[:200], category="boundary", src=src[:80])

    # Near 32 KiB with few tokens (whitespace padding) so token cap is not hit
    pad_lines = ("/* pad */\n" + (" " * 80) + "\n") * 350
    src = f"int main(void) {{\n{pad_lines}return 0;\n}}\n"
    while len(src.encode("utf-8")) > 32768:
        pad_lines = pad_lines[: len(pad_lines) // 2]
        src = f"int main(void) {{\n{pad_lines}return 0;\n}}\n"
    p = write_tmp("bound_32kib.cm", src)
    r = run_cc(["--check", str(p)], timeout=30)
    record(r.returncode == 0, "bound_32kib", f"bytes={len(src)} {r.stderr[:120]}", category="boundary", src=src[:200])


def native_compile_run(rel: str, expected_exit: int, tid: str) -> None:
    global BLOCK
    if sys.platform == "win32":
        BLOCK += 1
        print(f"  BLOCK {tid}")
        return
    src_path = ROOT / rel
    out_dir = ROOT / "outputs" / "e2e"
    out_dir.mkdir(parents=True, exist_ok=True)
    stem = tid
    s_path = out_dir / f"{stem}.s"
    o_path = out_dir / f"{stem}.o"
    exe_path = out_dir / stem
    src = src_path.read_text(encoding="utf-8") if src_path.exists() else ""
    r = run_cc([str(src_path), "-o", str(s_path)], timeout=30)
    if r.returncode != 0:
        record(False, tid, r.stderr[:200], category="native", src=src, expected=f"exe_exit={expected_exit}")
        return
    a = subprocess.run(["gcc", "-c", str(s_path), "-o", str(o_path)], capture_output=True, text=True)
    b = subprocess.run(["gcc", "-no-pie", str(o_path), "-o", str(exe_path)], capture_output=True, text=True)
    if a.returncode or b.returncode:
        record(False, tid, (a.stderr or "") + (b.stderr or ""), category="native", src=src)
        return
    c = subprocess.run([str(exe_path)], capture_output=True, text=True)
    record(
        c.returncode == expected_exit,
        tid,
        f"exit={c.returncode}",
        category="native",
        src=src,
        expected=f"exe_exit={expected_exit}",
        observed=f"exe_exit={c.returncode}",
    )


def test_native() -> None:
    for tid, rel, _rc, native_exit in POSITIVE:
        if native_exit is None:
            continue
        native_compile_run(rel, native_exit, f"e2e_{tid}")


def test_backend_preserve() -> None:
    if sys.platform == "win32":
        return
    out = ROOT / "outputs" / "e2e" / "preserve.s"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("/* sentinel-preserve */\n", encoding="utf-8")
    # Directory as -o should fail; unrelated sentinel file untouched.
    r = run_cc(["examples/basic.cm", "-o", str(ROOT / "outputs" / "e2e")], timeout=20)
    ok = r.returncode != 0 and out.read_text(encoding="utf-8").startswith("/* sentinel")
    record(ok, "backend_bad_outdir", r.stderr[:120], category="backend")

    # Existing .s must survive a failed llc (CMINOR_LLC points at a missing tool).
    keep = ROOT / "outputs" / "e2e" / "keep_on_fail.s"
    keep.write_text("/* keep-me */\n", encoding="utf-8")
    env = os.environ.copy()
    env["CMINOR_LLC"] = "/no/such/llc-binary"
    r2 = subprocess.run(
        [str(CM), "examples/basic.cm", "-o", str(keep)],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        timeout=20,
        env=env,
    )
    ok2 = r2.returncode == 1 and keep.read_text(encoding="utf-8").startswith("/* keep-me */")
    record(ok2, "backend_preserve_on_llc_fail", r2.stderr[:160], category="backend")

    r3 = run_cc(["--check", "--dump-ast", "examples/basic.cm"])
    record(r3.returncode == 2 and "COMMAND_ERROR" in r3.stderr, "cli_diag_category", category="cli")


def main() -> int:
    # Ensure positive examples exist
    gen = ROOT / "tests" / "write_pos_examples.py"
    if gen.exists():
        subprocess.run([sys.executable, str(gen)], check=False)

    print(f"Using {CM}")
    print("== CLI ==")
    test_cli()
    print(f"== Positive --check ({len(POSITIVE)}) ==")
    test_positive_check()
    print("== Dumps ==")
    test_dumps()
    print(f"== Negatives ({len(NEGATIVE)}) ==")
    test_negatives()
    print("== Boundaries ==")
    test_boundaries()
    print("== Robustness (100) ==")
    test_robustness_mutations()
    print("== Native e2e ==")
    test_native()
    print("== Backend ==")
    test_backend_preserve()

    out_dir = ROOT / "outputs" / "verification"
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "test_ledger.json").write_text(json.dumps(LEDGER, indent=2), encoding="utf-8")
    summary = {
        "PASS": PASS,
        "FAIL": FAIL,
        "BLOCKED": BLOCK,
        "positive": len(POSITIVE),
        "negative": len(NEGATIVE),
        "malformed": 100,
        "native": sum(1 for x in LEDGER if x["category"] == "native"),
        "boundary": sum(1 for x in LEDGER if x["category"] == "boundary"),
    }
    (out_dir / "test_summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(f"\nResults: PASS={PASS} FAIL={FAIL} BLOCKED={BLOCK} total_executed={PASS+FAIL}")
    print(f"Ledger: {out_dir / 'test_ledger.json'}")
    return 1 if FAIL else 0


if __name__ == "__main__":
    raise SystemExit(main())
