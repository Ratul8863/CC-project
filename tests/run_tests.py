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


def test_codegen() -> None:
    """IR validation, LLVM IR verification, long identifiers, deterministic .s (CM-IR-003, CM-CG-001, CM-NFR-004)."""
    if sys.platform == "win32":
        return
    import shutil

    # ir_validate() rejects malformed student IR (unit cases built by hand).
    exe = ROOT / "outputs" / "e2e" / "ir_validate_test"
    exe.parent.mkdir(parents=True, exist_ok=True)
    b = subprocess.run(
        ["gcc", "-std=c11", "-Wall", "-I", str(ROOT / "compiler" / "include"),
         str(ROOT / "tests" / "unit" / "ir_validate_test.c"), str(ROOT / "compiler" / "src" / "ir.c"),
         "-o", str(exe)],
        capture_output=True, text=True,
    )
    if b.returncode != 0:
        record(False, "ir_validate_unit", b.stderr[:200], category="codegen")
    else:
        u = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
        record(u.returncode == 0, "ir_validate_unit", u.stdout.strip().splitlines()[-1] if u.stdout else u.stderr[:200],
               category="codegen")

    # Emitted LLVM IR passes LLVM's own verifier for every positive program.
    opt = shutil.which("opt")
    if opt:
        bad = []
        for tid, rel, _rc, _native in POSITIVE:
            r = run_cc(["--emit-backend-ir", str(ROOT / rel)])
            v = subprocess.run([opt, "-passes=verify", "-disable-output"], input=r.stdout,
                               capture_output=True, text=True)
            if r.returncode != 0 or v.returncode != 0:
                bad.append(f"{tid}: {(r.stderr or v.stderr)[:80]}")
        record(not bad, "llvm_ir_verifier_all_positive", "; ".join(bad[:3]), category="codegen",
               observed=f"{len(POSITIVE) - len(bad)}/{len(POSITIVE)} verified")
    else:
        print("  (opt not found; skipping llvm_ir_verifier_all_positive)")

    # Identifiers longer than any fixed buffer keep distinct identities through IR and LLVM IR.
    a, w = "v" * 60, "w" * 130
    src = (
        f"int {w}f(int {w}a, int {w}b) {{ return {w}a - {w}b; }}\n"
        f"int main(void) {{ int {a}1 = 5; int {a}2 = 7;\n"
        f"  if ({a}1 + {a}2 != 12) return 1;\n"
        f"  if ({w}f({a}2, {a}1) != 2) return 2;\n"
        f"  return 0; }}\n"
    )
    p = write_tmp("cg_long_identifiers.cm", src)
    native_compile_run(str(p.relative_to(ROOT)), 0, "e2e_cg_long_identifiers")

    # Same input, same toolchain -> byte-identical assembly (no temp names leak into .s).
    s1 = ROOT / "outputs" / "e2e" / "det_a.s"
    s2 = ROOT / "outputs" / "e2e" / "det_b.s"
    run_cc(["examples/complete_demo.cm", "-o", str(s1)], timeout=30)
    run_cc(["examples/complete_demo.cm", "-o", str(s2)], timeout=30)
    same = s1.exists() and s2.exists() and s1.read_bytes() == s2.read_bytes()
    record(same, "asm_deterministic", category="codegen")


def test_srs_regressions() -> None:
    """One regression case per corrected compulsory defect (CM-CHG-003)."""
    if sys.platform == "win32":
        return  # reference frontend is Flex/Bison on Linux

    def check(name: str, src: str, want_rc: int, *needles: str, absent: tuple = ()) -> None:
        p = write_tmp(f"reg_{name}.cm", src)
        r = run_cc(["--check", str(p)])
        ok = r.returncode == want_rc and all(n in r.stderr for n in needles) and not any(a in r.stderr for a in absent)
        record(ok, f"reg_{name}", r.stderr.strip()[:200], category="regression", src=src,
               expected=f"rc={want_rc} {' & '.join(needles)}", observed=f"rc={r.returncode} {r.stderr.strip()[:120]}")

    # CM-DIA-001 / CM-LEX-001: real 1-based line:col (was always line 1 / col 1).
    check("loc_name", "int main(void) {\n  int a = 1;\n  int a = 2;\n  return 0;\n}\n", 1,
          "reg_loc_name.cm:3:7: error [NAME_ERROR]", "reg_loc_name.cm:2:7: note: previous declaration")
    check("loc_undeclared", "int main(void) {\n\n\n  return q;\n}\n", 1, ":4:10: error [NAME_ERROR]")
    check("loc_lexer_token_start", "int main(void) {\n  int x = 1;\n  x++;\n  return 0;\n}\n", 1,
          ":3:4: error [UNSUPPORTED_FEATURE]")
    check("loc_crlf", "int main(void) {\r\n  int x = 1;\r\n  int x = 2;\r\n  return 0;\r\n}\r\n", 1,
          ":3:7: error [NAME_ERROR]")
    check("loc_func_redef_note", "int main(void) { return 0; }\nint f(void) { return 1; }\nint f(void) { return 2; }\n", 1,
          ":3:1: error [NAME_ERROR]", ":2:1: note: previous definition")
    # CM-LEX-005: directive position ignores leading whitespace / comments.
    check("pp_after_spaces", "   #define X 1\nint main(void) { return 0; }\n", 1, "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
    check("pp_after_comment", "/* c */ #pragma once\nint main(void) { return 0; }\n", 1, "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
    check("pp_tab_digraph", "\t%:include <x>\nint main(void) { return 0; }\n", 1, "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
    check("hash_midline_still_lexical", "int main(void) { int x = 1 # 2; return 0; }\n", 1, "LEXICAL_ERROR",
          absent=("UNSUPPORTED_PREPROCESSING_DIRECTIVE",))
    # CM-LEX-002: malformed literals are one unsupported token, not split.
    for nm, lit in (("lit_4u", "4u"), ("lit_1_0", "1.0"), ("lit_1e5", "1e5"), ("lit_12abc", "12abc")):
        check(nm, f"int main(void) {{ int x = {lit}; return 0; }}\n", 1, "UNSUPPORTED_FEATURE", absent=("SYNTAX_ERROR",))
    # CM-LEX-001: C23 keywords are not identifiers.
    for kw in ("_Bool", "constexpr", "alignas", "typeof", "thread_local", "static_assert", "_Generic"):
        check(f"kw_{kw}", f"int main(void) {{ int {kw} = 1; return 0; }}\n", 1, "UNSUPPORTED_FEATURE")
    # SRS B.5: pointer declarations -> UNSUPPORTED_FEATURE.
    check("ptr_decl", "int main(void) {\n  int *p;\n  return 0;\n}\n", 1, ":2:7: error [UNSUPPORTED_FEATURE]")
    # CM-LANG-003 / CM-SEM-002: declared before call.
    check("call_before_decl", "int main(void) { return g(); }\nint g(void) { return 0; }\n", 1, "NAME_ERROR",
          "called before its declaration")
    check("call_after_proto_ok", "int g(void);\nint main(void) { return g(); }\nint g(void) { return 0; }\n", 0)
    check("self_recursion_ok", "int f(int n) { if (n < 1) return 0; return f(n - 1); }\nint main(void) { return f(3); }\n", 0)
    # CM-NFR-002: nesting counts ( ) and calls, not flat operator chains.
    flat = " + ".join(["1"] * 40)
    check("flat_chain_40_terms", f"int main(void) {{ return {flat} - 40; }}\n", 0)
    e16 = "1"
    for _ in range(16):
        e16 = f"({e16} + 1)"
    check("nested16_with_ops", f"int main(void) {{ return {e16} - 17; }}\n", 0)
    e17 = "(" * 17 + "1" + ")" * 17
    check("nested17_rejected", f"int main(void) {{ return {e17}; }}\n", 1, "LIMIT_ERROR")
    deep = "- " * 400 + "1"  # spaced: "--" is a (rejected) decrement token
    check("unary_400_bounded", f"int main(void) {{ return {deep}; }}\n", 1, "LIMIT_ERROR")
    # CM-SYN-005: independent syntax errors are all reported.
    p = write_tmp("reg_recovery.cm", "int main(void) {\n  int x = ;\n  x = 1;\n  int y = ;\n  return 0;\n}\n")
    r = run_cc(["--check", str(p)])
    n_err = r.stderr.count("error [SYNTAX_ERROR]")
    record(r.returncode == 1 and n_err >= 2 and ":2:" in r.stderr and ":4:" in r.stderr, "reg_syntax_recovery",
           f"{n_err} syntax errors", category="regression")
    # CM-CLI-005: unknown backend name is a command-line error (2); qbe stays BACKEND_ERROR (1).
    r = run_cc(["--backend=foo", "examples/basic.cm"])
    record(r.returncode == 2, "reg_backend_unknown_exit2", f"rc={r.returncode}", category="regression")
    # CM-LANG-006: capabilities list exclusions.
    r = run_cc(["--capabilities"])
    record(r.returncode == 0 and "excluded:" in r.stdout and "pointers" in r.stdout, "reg_capabilities_exclusions",
           category="regression")
    # CM-CLI-003: dumps carry no stray newlines (Flex default ECHO).
    for flag in ("--dump-tokens", "--dump-ir", "--emit-backend-ir"):
        r = run_cc([flag, "examples/basic.cm"])
        record(r.returncode == 0 and r.stdout[:1] not in ("\n", ""), f"reg_clean_stdout_{flag}", repr(r.stdout[:20]),
               category="regression")
    # CM-SYN-004: a declaration is not a bare unbraced statement body.
    check("syn004_if_bare_decl", "int main(void) {\n  if (1) int y = 2;\n  return 0;\n}\n", 1, "error [")
    check("syn004_while_bare_decl", "int main(void) {\n  while (0) int y = 2;\n  return 0;\n}\n", 1, "error [")
    # CM-SEM-005: no .s file is produced for invalid source.
    bad = write_tmp("reg_sem005.cm", "int main(void) { return x; }\n")
    out_s = ROOT / "tests" / "fixtures" / "reg_sem005_out.s"
    out_s.unlink(missing_ok=True)
    r = run_cc([str(bad), "-o", str(out_s)])
    record(r.returncode == 1 and not out_s.exists(), "reg_sem005_no_asm_on_error", f"rc={r.returncode}", category="regression")
    # CM-IR-004 / CM-CLI-003 / CM-NFR-004: every stage dump is byte-identical across runs.
    flags = ("--dump-tokens", "--dump-ast", "--dump-symbols", "--dump-ir", "--emit-backend-ir")
    first = [run_cc([f, "examples/complete_demo.cm"]).stdout for f in flags]
    second = [run_cc([f, "examples/complete_demo.cm"]).stdout for f in flags]
    record(all(first) and first == second, "reg_dumps_deterministic", category="regression")
    # CM-IR-004: student IR is not the LLVM IL renamed.
    ir, ll = first[3], first[4]
    record(ir.strip() != ll.strip() and "define " not in ir and "define " in ll, "reg_student_ir_distinct", category="regression")


def test_c17() -> None:
    """Extended C mode (--lang=c17): student compiler emits .s; gcc only assembles/links it."""
    global BLOCK
    import tempfile
    import run_c17_tests as c17

    cases = ROOT / "tests" / "c17"
    pos = sorted(p.stem for p in cases.glob("*.c"))
    neg = sorted(p.stem for p in (cases / "neg").glob("*.c"))
    if sys.platform == "win32":
        BLOCK += len(pos)
        print(f"  BLOCK c17 native run tests ({len(pos)}); use tests/run_c17_tests.py on Windows")
    else:
        with tempfile.TemporaryDirectory(prefix="c17-") as work:
            for name in pos:
                src = (cases / f"{name}.c").read_text(encoding="utf-8")
                try:
                    err = c17.positive(str(CM), work, name, False)
                except subprocess.TimeoutExpired:
                    err = "timeout"
                record(err is None, f"c17_run_{name}", err or "", category="c17", src=src,
                       expected="stdout+exit match", observed=err or "match")
    for name in neg:
        src = (cases / "neg" / f"{name}.c").read_text(encoding="utf-8")
        err = c17.negative(str(CM), name)
        record(err is None, f"c17_neg_{name}", err or "", category="c17", src=src,
               expected=(cases / "neg" / f"{name}.err").read_text().strip(), observed=err or "match")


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
    print("== Codegen (IR validation / LLVM verify / determinism) ==")
    test_codegen()
    print("== SRS regressions ==")
    test_srs_regressions()
    print("== Extended C (--lang=c17) ==")
    test_c17()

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
