#!/usr/bin/env python3
"""Automated tests for the C cminorcc compiler (invokes the real binary)."""

from __future__ import annotations

import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def find_cminorcc() -> Path:
    for name in ("cminorcc", "cminorcc.exe"):
        p = ROOT / name
        if p.exists():
            return p
    p = ROOT / "compiler" / "build" / "cminorcc"
    if p.exists():
        return p
    raise SystemExit("cminorcc binary not found; build with: make -C compiler")


CM = find_cminorcc()
TIMEOUT = 5.0


def run_cc(args: list[str], timeout: float = TIMEOUT) -> subprocess.CompletedProcess:
    return subprocess.run(
        [str(CM), *args],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        timeout=timeout,
    )


def write_tmp(name: str, src: str) -> Path:
    d = ROOT / "tests" / "fixtures"
    d.mkdir(parents=True, exist_ok=True)
    p = d / name
    p.write_text(src, encoding="utf-8", newline="\n")
    return p


PASS = 0
FAIL = 0
BLOCK = 0


def record(ok: bool, name: str, detail: str = "") -> None:
    global PASS, FAIL
    if ok:
        PASS += 1
        print(f"  PASS {name}")
    else:
        FAIL += 1
        print(f"  FAIL {name}: {detail}")


POSITIVE = [
    ("basic.cm", 0),
    ("arithmetic.cm", 0),
    ("conditional.cm", 0),
    ("while_loop.cm", 0),
    ("for_loop.cm", 0),
    ("functions.cm", 0),
    ("factorial.cm", 0),
    ("mutual_recursion.cm", 0),
    ("short_circuit.cm", 0),
    ("complete_demo.cm", 0),
    ("b1_precedence.cm", 0),
    ("b2_recursion.cm", 0),
    ("b3_loops.cm", 0),
    ("b4_functions.cm", 0),
]

NEGATIVE = [
    ("n_include", "#include <stdio.h>\nint main(void) { return 0; }\n", "UNSUPPORTED_PREPROCESSING_DIRECTIVE"),
    ("n_pct", "%:define X 5\nint main(void) { return 0; }\n", "UNSUPPORTED_PREPROCESSING_DIRECTIVE"),
    ("n_splice", "int main(void) { int x =\\\n1; return 0; }\n", "UNSUPPORTED_LINE_SPLICING"),
    ("n_hex", "int main(void) { int x = 0x10; return 0; }\n", "UNSUPPORTED_FEATURE"),
    ("n_oct", "int main(void) { int x = 012; return 0; }\n", "UNSUPPORTED_FEATURE"),
    ("n_big", "int main(void) { int x = 2147483648; return 0; }\n", "UNSUPPORTED_FEATURE"),
    ("n_pp", "int main(void) { int x = 0; x++; return 0; }\n", "UNSUPPORTED_FEATURE"),
    ("n_str", "int main(void) { return \"x\"; }\n", "UNSUPPORTED_FEATURE"),
    ("n_redef", "int main(void) { int x = 1; int x = 2; return 0; }\n", "NAME_ERROR"),
    ("n_und", "int main(void) { return y; }\n", "NAME_ERROR"),
    ("n_undefn", "int f(void); int main(void) { return 0; }\n", "NAME_ERROR"),
    ("n_break", "int main(void) { break; return 0; }\n", "CONTROL_FLOW_ERROR"),
    ("n_cont", "int main(void) { continue; return 0; }\n", "CONTROL_FLOW_ERROR"),
    ("n_nofinal", "int main(void) { if (1) return 0; }\n", "RETURN_ERROR"),
    ("n_voidret", "void f(void) { return 1; } int main(void) { f(); return 0; }\n", "RETURN_ERROR"),
    ("n_intvoid", "int main(void) { return; }\n", "RETURN_ERROR"),
    ("n_badmain", "void main(void) { return; }\n", "TYPE_ERROR"),
    ("n_mainargs", "int main(int x) { return 0; }\n", "TYPE_ERROR"),
    ("n_argc", "int f(int x) { return x; } int main(void) { return f(); }\n", "CALL_ERROR"),
    ("n_nomain", "int f(void) { return 1; }\n", "NAME_ERROR"),
    ("n_emptypar", "int f() { return 1; } int main(void) { return f(); }\n", "SYNTAX_ERROR"),
    ("n_float", "int main(void) { float x; return 0; }\n", "UNSUPPORTED_FEATURE"),
    ("n_arr", "int main(void) { int x[2]; return 0; }\n", "LEXICAL_ERROR"),
    ("n_untermin", "int main(void) { int x /* bad\n", "LEXICAL_ERROR"),
]


def test_cli() -> None:
    r = run_cc(["--help"])
    record(r.returncode == 0 and "cminorcc" in (r.stdout + r.stderr).lower(), "cli_help")
    r = run_cc(["--version"])
    record(r.returncode == 0 and "cminorcc" in r.stdout, "cli_version")
    r = run_cc(["--capabilities"])
    record(r.returncode == 0 and "llvm" in r.stdout, "cli_capabilities")
    r = run_cc(["--check", "--dump-ast", "examples/basic.cm"])
    record(r.returncode == 2, "cli_mutex")
    r = run_cc([])
    record(r.returncode == 2, "cli_missing_src")


def test_positive_check() -> None:
    for name, _ in POSITIVE:
        path = ROOT / "examples" / name
        r = run_cc(["--check", str(path)])
        record(r.returncode == 0, f"check_{name}", r.stderr)


def test_dumps() -> None:
    src = "examples/complete_demo.cm"
    for flag in ("--dump-tokens", "--dump-ast", "--dump-symbols", "--dump-ir", "--emit-backend-ir"):
        r = run_cc([flag, src])
        record(r.returncode == 0 and len(r.stdout) > 0, f"dump_{flag}", r.stderr)


def test_negatives() -> None:
    for name, src, cat in NEGATIVE:
        p = write_tmp(name + ".cm", src)
        r = run_cc(["--check", str(p)])
        ok = r.returncode == 1 and cat in r.stderr
        record(ok, f"neg_{name}", r.stderr[:200])


def test_robustness_mutations() -> None:
    global BLOCK
    base = "int main(void) { return 0; }\n"
    mutations = []
    # 100 distinct malformed/mutated inputs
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
        mutations.append("".join(buf))

    for i, src in enumerate(mutations):
        p = write_tmp(f"mut_{i:03d}.cm", src)
        try:
            t0 = time.time()
            r = run_cc(["--check", str(p)], timeout=TIMEOUT)
            dt = time.time() - t0
            # Must not hang; crash = fail; any exit 0/1/2 OK if finished
            ok = r.returncode in (0, 1, 2) and dt < TIMEOUT
            # Successful compile of random junk is rare but allowed if still valid CM
            record(ok, f"robust_{i:03d}", f"rc={r.returncode}")
        except subprocess.TimeoutExpired:
            FAIL  # noqa — use record
            record(False, f"robust_{i:03d}", "TIMEOUT")


def test_e2e_linux() -> None:
    global BLOCK
    if sys.platform == "win32":
        BLOCK += 1
        print("  BLOCK e2e_native (requires Linux x86-64 + llc + gcc)")
        return
    # Full pipeline for complete_demo
    out_s = ROOT / "outputs" / "demo" / "complete_demo.s"
    out_s.parent.mkdir(parents=True, exist_ok=True)
    r = run_cc(["examples/complete_demo.cm", "-o", str(out_s)], timeout=30)
    if r.returncode != 0:
        record(False, "e2e_asm", r.stderr)
        return
    obj = out_s.with_suffix(".o")
    exe = out_s.with_suffix("")
    a = subprocess.run(["gcc", "-c", str(out_s), "-o", str(obj)], capture_output=True, text=True)
    b = subprocess.run(["gcc", "-no-pie", str(obj), "-o", str(exe)], capture_output=True, text=True)
    if a.returncode or b.returncode:
        record(False, "e2e_link", (a.stderr or "") + (b.stderr or ""))
        return
    c = subprocess.run([str(exe)], capture_output=True, text=True)
    record(c.returncode == 0, "e2e_run", f"exit={c.returncode}")


def main() -> int:
    print(f"Using {CM}")
    print("== CLI ==")
    test_cli()
    print("== Positive --check ==")
    test_positive_check()
    print("== Dumps ==")
    test_dumps()
    print("== Negatives ==")
    test_negatives()
    print("== Robustness (100 mutations) ==")
    test_robustness_mutations()
    print("== E2E ==")
    test_e2e_linux()
    total = PASS + FAIL
    print(f"\nResults: PASS={PASS} FAIL={FAIL} BLOCKED={BLOCK} total_executed={total}")
    return 1 if FAIL else 0


if __name__ == "__main__":
    raise SystemExit(main())
