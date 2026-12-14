#!/usr/bin/env python3
"""Independent SRS probe for cminorcc (read-only audit; runs on a copy)."""
import os, subprocess, sys, tempfile, glob, stat, hashlib

CM = os.path.abspath("./cminorcc")
T = tempfile.mkdtemp(prefix="probe_")
results = []

def rec(rid, ok, note=""):
    results.append((rid, "PASS" if ok else "FAIL", note))
    print(f"{'PASS' if ok else 'FAIL'} {rid} {note}")

def wr(name, src, mode="w", newline="\n"):
    p = os.path.join(T, name)
    if isinstance(src, bytes):
        open(p, "wb").write(src)
    else:
        with open(p, "w", newline=newline) as f:
            f.write(src)
    return p

def cc(args, timeout=10, env=None):
    r = subprocess.run([CM] + args, capture_output=True, text=True, timeout=timeout, env=env, errors="replace")
    return r.returncode, r.stdout, r.stderr

n = [0]
def chk(src, name=None):
    n[0] += 1
    p = wr(name or f"c{n[0]}.cm", src)
    return cc(["--check", p])

def run(src, name=None):
    n[0] += 1
    base = os.path.join(T, name or f"r{n[0]}")
    p = wr(os.path.basename(base) + ".cm", src)
    rc, o, e = cc([p, "-o", base + ".s"], timeout=30)
    if rc != 0:
        return ("compile", rc, e.strip()[:200])
    a = subprocess.run(["gcc", "-c", base + ".s", "-o", base + ".o"], capture_output=True, text=True)
    b = subprocess.run(["gcc", "-no-pie", base + ".o", "-o", base], capture_output=True, text=True)
    if a.returncode or b.returncode:
        return ("link", 1, (a.stderr + b.stderr)[:200])
    c = subprocess.run([base], capture_output=True, timeout=10)
    return ("run", c.returncode, "")

def neg(rid, src, cat):
    rc, o, e = chk(src)
    hit = ("error [" in e) if cat == "ERROR" else (cat in e)
    rec(rid, rc == 1 and hit, f"expect {cat}; rc={rc} :: {e.strip().splitlines()[0][:150] if e.strip() else '(no diag)'}")

def pos(rid, src, expect_exit=0):
    # Optional: record each execution case for the CM-VER-005 UB check (scripts/srs_conformance_checks.py).
    manifest = os.environ.get("CM_EXEC_MANIFEST")
    if manifest:
        import json
        with open(manifest, "a", encoding="utf-8") as mf:
            mf.write(json.dumps({"rid": rid, "src": src, "expect": expect_exit}) + "\n")
    k, rc, msg = run(src)
    rec(rid, k == "run" and rc == expect_exit, f"stage={k} rc={rc} {msg}")

M = lambda body: "int main(void) {\n" + body + "\n return 0;\n}\n"

# ---------------- Appendix B.1-B.4 ----------------
B1 = """int main(void) {
 // A directive-looking #include is just a comment.
 int a = 10; /* a non-nested block comment */
 int/**/b = 2;
 int total = a + b * 3;
 if (total != 16) return 1;
 return 0;
}
"""
B2 = """int fact(int n);
int main(void) {
 if (fact(5) != 120) return 1;
 return 0;
}
int fact(int n) {
 if (n <= 1) return 1;
 return n * fact(n - 1);
}
"""
B3 = """int main(void) {
 int sum = 0;
 int touched = 0;
 for (int i = 1; i <= 5; i = i + 1) {
 if (i == 3) continue;
 { int sum = 9; sum = sum + 1; }
 sum = sum + i;
 }
 if (0 && (touched = 1)) return 1;
 if (1 || (touched = 2)) { ; }
 if (sum != 12) return 1;
 if (touched != 0) return 1;
 return 0;
}
"""
B4 = """void noop(void) { return; }
int add(int a, int b) { return a + b; }
int main(void) {
 noop();
 if (add(19, 23) != 42) return 1;
 return 0;
}
"""
for rid, s in (("B.1", B1), ("B.2", B2), ("B.3", B3), ("B.4", B4)):
    pos(rid, s)

# ---------------- B.5 negatives ----------------
neg("B.5 #include", "#include <stdio.h>\n" + M(""), "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
neg("B.5 %:define", "%:define X 5\n" + M(""), "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
rc, o, e = chk("// #include <stdio.h>\n" + M("")); rec("B.5 // #include comment ok", rc == 0, e[:100])
rc, o, e = chk(M("int/**/name = 1;")); rec("B.5 int/**/name", rc == 0, e[:100])
neg("B.5 unterminated /*", "int main(void) { int x /* unterminated\n", "LEXICAL_ERROR")
neg("B.5 0x10", M("int x = 0x10;"), "UNSUPPORTED_FEATURE")
neg("B.5 2147483648", M("int x = 2147483648;"), "UNSUPPORTED_FEATURE")
neg("B.5 012", M("int x = 012;"), "UNSUPPORTED_FEATURE")
neg("B.5 dup x", M("int x = 5; int x = 6;"), "NAME_ERROR")
neg("B.5 int x[2]", M("int x[2];"), "UNSUPPORTED_FEATURE")
neg("B.5 float x", M("float x;"), "UNSUPPORTED_FEATURE")
neg("B.5 int *p", M("int *p;"), "UNSUPPORTED_FEATURE")
neg("B.5 proto no def", "int f(void);\n" + M(""), "NAME_ERROR")
neg("B.5 break outside", M("break;"), "CONTROL_FLOW_ERROR")
neg("B.5 missing final return", "int main(void) { if (1) return 0; }\n", "RETURN_ERROR")
neg("B.5 x++", "int main(void) { int x = 2; x++; return 0; }\n", "UNSUPPORTED_FEATURE")
neg("B.5 return; in main", "int main(void) { return; }\n", "RETURN_ERROR")
neg("B.5 void returns 1", "void f(void) { return 1; }\n" + M(""), "RETURN_ERROR")

# backend missing -> BACKEND_ERROR + preserve
keep = wr("keep.s", "/* keep */\n")
src = wr("bk.cm", M(""))
env = dict(os.environ); env["CMINOR_LLC"] = "/no/such/llc"
rc, o, e = cc([src, "-o", keep], env=env)
rec("B.5 missing backend", rc == 1 and "BACKEND_ERROR" in e and open(keep).read() == "/* keep */\n", e.strip()[:160])
env2 = dict(os.environ); env2["PATH"] = "/nonexistent"
rc, o, e = cc([src, "-o", keep], env=env2)
rec("B.5 llc absent from PATH", rc == 1 and "BACKEND_ERROR" in e and open(keep).read() == "/* keep */\n", e.strip()[:160])
# unwritable dir
ro = os.path.join(T, "ro"); os.mkdir(ro)
pre = os.path.join(ro, "out.s"); open(pre, "w").write("/* pre */\n")
os.chmod(ro, 0o555)
rc, o, e = cc([src, "-o", pre])
is_root = os.geteuid() == 0
rec("B.5 unwritable dir", (rc == 1 and "IO_ERROR" in e and open(pre).read() == "/* pre */\n") or is_root,
    ("(running as root; chmod not enforced) " if is_root else "") + f"rc={rc} {e.strip()[:140]}")
os.chmod(ro, 0o755)
# unwritable file (works even as root? no) - try nonexistent dir
rc, o, e = cc([src, "-o", "/nonexistent_dir/x.s"])
rec("IO: output dir missing", rc == 1 and "IO_ERROR" in e, e.strip()[:150])

# ---------------- Lexical ----------------
neg("LEX-002 00", M("int x = 00;"), "UNSUPPORTED_FEATURE")
neg("LEX-002 0b10", M("int x = 0b10;"), "UNSUPPORTED_FEATURE")
neg("LEX-002 4u", M("int x = 4u;"), "UNSUPPORTED_FEATURE")
neg("LEX-002 1.0", M("int x = 1.0;"), "UNSUPPORTED_FEATURE")
rc, o, e = chk(M("int x = 2147483647; if (x != 2147483647) return 1;")); rec("LEX-002 2147483647 ok", rc == 0, e[:100])
pos("LEX-002 -2147483647-1 runtime", M("int x = -2147483647 - 1; if (x + 1 != -2147483647) return 1;"))
for op in ["++", "--", "+=", "-=", "<<", ">>", "?", "&", "|", "^", "~", "->", "..."]:
    rc, o, e = chk(M(f"int x = 1; int y = 2; x {op} y;"))
    rec(f"LEX-004 op {op!r}", rc == 1 and ("UNSUPPORTED" in e or "LEXICAL" in e), e.strip().splitlines()[0][:140] if e.strip() else "(no diag)")
neg("LEX-005 # mid-line", M("int x = 1 # 2;"), "LEXICAL_ERROR")
neg("LEX-005 directive after ws", "   #define X 1\n" + M(""), "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
neg("LEX-005 directive after comment", "/* c */ #pragma once\n" + M(""), "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
for d in ["#if 1", "#ifdef X", "#embed \"x\"", "#pragma x", "%:include <a>"]:
    neg(f"DIA-003 {d}", d + "\n" + M(""), "UNSUPPORTED_PREPROCESSING_DIRECTIVE")
rc, o, e = chk("/* #define X %: */\n" + M("// %:include")); rec("LEX-003 #/%: in comments ok", rc == 0, e[:100])
neg("LEX-006 splice LF", "int main(void) { int x = 1; \\\n return 0; }\n", "UNSUPPORTED_LINE_SPLICING")
neg("LEX-006 splice CRLF", "int main(void) { int x = 1; \\\r\n return 0; }\r\n", "UNSUPPORTED_LINE_SPLICING")
rc, o, e = chk("int main(void) {\r\n  int x = 1;\r\n  int x = 2;\r\n  return 0;\r\n}\r\n")
rec("LEX-006 CRLF location", rc == 1 and ":3:" in e, e.strip()[:150])
rc, o, e = chk("int main(void) {\n\tint x = 1;\n\tint x = 2;\n\treturn 0;\n}\n")
rec("DIA-001 location line:col", rc == 1 and ":3:" in e and "NAME_ERROR" in e, e.strip()[:150])
neg("LEX-006 non-ASCII", M("int x = 1; int \xe9 = 2;"), "ERROR")
rc, o, e = chk(M("/* caf\xe9 */ int x = 1;")); rec("LEX-006 non-ASCII inside comment (info)", True, f"rc={rc} {e.strip()[:120]}")
neg("LEX-007 string", M('int x = "abc";'), "ERROR")
neg("LEX-007 char lit", M("int x = 'a';"), "ERROR")
neg("LEX-007 unknown char @", M("int x = 1 @ 2;"), "LEXICAL_ERROR")
neg("LEX-007 unknown char $", M("int $x = 1;"), "ERROR")
rc, o, e = chk(M("int a = 1;\v\f int b = 2; // tail") )
rec("LEX-003 VT/FF whitespace", rc == 0, e[:120])
rc, o, e = chk("int main(void) { return 0; } // no newline at EOF")
rec("LEX-003 // comment to EOF", rc == 0, e[:120])
rc, o, e = cc(["--dump-tokens", wr("ab.cm", M("int a = 1; int b = 2; a/**/b;"))])
rec("LEX-003 a/**/b two tokens", rc == 1 or ("IDENT" in o), f"rc={rc} (a b adjacent is a syntax error, tokens must still split)")
for kw in ["char", "auto", "static", "bool", "true", "nullptr", "sizeof", "typedef", "const", "unsigned", "do", "switch", "goto", "_Bool", "constexpr", "alignas", "typeof", "register", "extern", "restrict", "inline"]:
    rc, o, e = chk(M(f"int {kw} = 1;"))
    rec(f"LEX-001 reserved '{kw}' not identifier", rc == 1, e.strip().splitlines()[0][:120] if e.strip() else "ACCEPTED")
rc, o, e = cc(["--dump-tokens", wr("tk.cm", M("int x = 1;"))])
rec("LEX-001 tokens have path/line/col", rc == 0 and ":" in o, o.splitlines()[0][:120] if o else e[:120])

# ---------------- Syntax ----------------
neg("SYN f() prototype (C23 spelling)", "int f();\nint f(void) { return 0; }\n" + M(""), "ERROR")
neg("SYN f() definition", "int f() { return 0; }\n" + M(""), "ERROR")
rc, o, e = chk("int f(int);\nint f(int a) { return a; }\n" + M("if (f(2) != 2) return 1;")); rec("SYN unnamed prototype param ok", rc == 0, e[:120])
neg("SYN unnamed definition param", "int f(int) { return 0; }\n" + M(""), "ERROR")
neg("SYN-004 bare decl in if", M("if (1) int y = 2;"), "ERROR")
neg("SYN-004 bare decl in while", M("while (0) int y = 2;"), "ERROR")
neg("LANG-004 multi-declarator", M("int a, b;"), "ERROR")
neg("SYN comma operator", M("int a = 1; a = (1, 2);"), "ERROR")
neg("SYN do-while", M("int a = 0; do { a = 1; } while (0);"), "ERROR")
neg("SYN switch", M("int a = 0; switch (a) { }"), "ERROR")
neg("SYN goto", M("goto L;"), "ERROR")
neg("LANG-002 global int", "int g;\n" + M(""), "ERROR")
neg("LANG-002 global init", "int g = 1;\n" + M(""), "ERROR")
neg("SYN void param named", "int f(void x) { return 0; }\n" + M(""), "ERROR")
neg("SYN missing semicolon", "int main(void) { int x = 1 return 0; }\n", "SYNTAX_ERROR")
neg("SYN unbalanced brace", "int main(void) { return 0;\n", "SYNTAX_ERROR")
neg("SYN cast", M("int a = (int) 1;"), "ERROR")
neg("SYN empty file", "", "ERROR")
pos("SYN dangling else", """int main(void) { int r = 0;
 if (1) if (0) r = 1; else r = 2;
 if (r != 2) return 1; return 0; }""")
pos("SYN null statements", M("; ; { ; } for (;;) { break; } while (0) ;"))
rc, o, e = cc(["--dump-ast", wr("ast.cm", M("int x = (1 + 2) * 3; int y = 1 + 2 * 3;"))])
rec("SYN-003 AST shows precedence", rc == 0 and len(o) > 0, f"{len(o.splitlines())} lines")
# recovery
rc, o, e = chk("int main(void) {\n int x = ;\n int y = ;\n return 0;\n}\n")
lines = [l for l in e.splitlines() if "error" in l]
rec("SYN-005 reports multiple independent errors", rc == 1 and len(lines) >= 2 and len(lines) < 20, f"{len(lines)} errors")
rc, o, e = chk("int main(void) { " + "x = ; " * 200 + " return 0; }\n")
lines = [l for l in e.splitlines() if "error" in l]
rec("DIA-004 bounded cascade", rc == 1 and len(lines) < 300, f"{len(lines)} error lines")

# ---------------- Semantic ----------------
neg("SEM undeclared var", M("x = 1;"), "NAME_ERROR")
neg("SEM use before decl", M("int a = b; int b = 1;"), "NAME_ERROR")
neg("SEM call undeclared fn", M("int a = g(1);"), "NAME_ERROR")
neg("SEM call before decl (def later)", "int main(void) { return g(); }\nint g(void) { return 0; }\n", "NAME_ERROR")
neg("SEM assign to function", "int f(void) { return 0; }\n" + M("f = 1;"), "TYPE_ERROR")
neg("SEM assign to non-lvalue", M("int x = 0; (x + 1) = 2;"), "ERROR")
neg("SEM assign to literal", M("1 = 2;"), "ERROR")
pos("SEM (x) = 1 parenthesized lvalue", M("int x = 0; (x) = 5; if (x != 5) return 1;"))
pos("EXP-002 a = b = 3", M("int a = 0; int b = 0; a = b = 3; if (a != 3 || b != 3) return 1;"))
neg("SEM void as value", "void v(void) { }\n" + M("int x = v();"), "TYPE_ERROR")
neg("SEM return void call in int fn", "void v(void) { }\nint f(void) { return v(); }\n" + M(""), "ERROR")
neg("SEM fn name as value", "int f(void) { return 0; }\n" + M("int y = f;"), "ERROR")
neg("SEM call a variable", M("int x = 1; x();"), "ERROR")
neg("SEM too many args", "int f(int a) { return a; }\n" + M("f(1, 2);"), "CALL_ERROR")
neg("SEM too few args", "int f(int a, int b) { return a; }\n" + M("f(1);"), "CALL_ERROR")
neg("SEM 7 params", "int f(int a,int b,int c,int d,int e,int g,int h) { return a; }\n" + M(""), "ERROR")
neg("SEM 7 args", "int f(int a) { return a; }\n" + M("f(1,2,3,4,5,6,7);"), "CALL_ERROR")
neg("SEM proto/def param mismatch", "int f(int a);\nint f(int a, int b) { return a; }\n" + M(""), "ERROR")
neg("SEM proto/def return mismatch", "void f(void);\nint f(void) { return 0; }\n" + M(""), "ERROR")
neg("SEM duplicate definition", "int f(void) { return 0; }\nint f(void) { return 1; }\n" + M(""), "NAME_ERROR")
neg("SEM no main", "int f(void) { return 0; }\n", "ERROR")
neg("SEM two mains", M("") + M(""), "ERROR")
neg("SEM main() C23 spelling", "int main() { return 0; }\n", "ERROR")
neg("SEM void main", "void main(void) { }\n", "ERROR")
neg("SEM main(int)", "int main(int a) { return 0; }\n", "ERROR")
neg("SEM main prototype only", "int main(void);\n", "ERROR")
neg("SEM dup param", "int f(int a, int a) { return a; }\n" + M(""), "NAME_ERROR")
rc, o, e = chk("int f(int a) { int a = 1; return a; }\n" + M(""))
rec("SEM param redeclared in body top block (info)", True, f"rc={rc} {e.strip()[:120] or 'accepted'}")
neg("SEM for-var invisible after loop", M("for (int i = 0; i < 1; i = i + 1) { } i = 2;"), "NAME_ERROR")
pos("SEM for-var shadows outer", M("int i = 7; for (int i = 0; i < 3; i = i + 1) { } if (i != 7) return 1;"))
neg("SEM continue outside loop", M("continue;"), "CONTROL_FLOW_ERROR")
pos("SEM break inside if inside loop", M("int i = 0; while (1) { if (i == 3) break; i = i + 1; } if (i != 3) return 1;"))
neg("STM-006 final item is block", "int main(void) { { return 0; } }\n", "RETURN_ERROR")
neg("STM-006 final item ; after return", "int main(void) { return 0; ; }\n", "RETURN_ERROR")
neg("STM-006 int fn w/o final return", "int f(void) { while (1) { return 1; } }\n" + M(""), "RETURN_ERROR")
pos("STM-005 void fn falls off end", "void f(void) { int a = 1; }\n" + M("f();"))
neg("STM-005 int return; ", "int f(void) { return; return 1; }\n" + M(""), "RETURN_ERROR")
pos("SEM local shadows function name", "int f(void) { return 0; }\n" + M("int f = 0; if (f != 0) return 1;"))
rc, o, e = cc(["--dump-symbols", wr("sym.cm", B3)])
rec("SEM-006 dump-symbols", rc == 0 and len(o) > 0, f"{len(o.splitlines())} lines; head: {o.splitlines()[0][:90] if o else e[:90]}")

# ---------------- Expressions / runtime ----------------
pos("EXP-004 div trunc", M("if (-7 / 2 != -3) return 1; if (7 / -2 != -3) return 2; if (-7 % 2 != -1) return 3; if (7 % -2 != 1) return 4;"))
pos("EXP-004 a==(a/b)*b+a%b", M("int a = -17; int b = 5; if (a != (a / b) * b + a % b) return 1;"))
pos("EXP-003 bool 0/1", M("if ((3 < 5) + (5 < 3) != 1) return 1; if ((2 && 3) != 1) return 2; if ((0 || 7) != 1) return 3; if (!5 != 0) return 4; if (!0 != 1) return 5; if ((4 == 4) != 1) return 6; if ((4 != 4) != 0) return 7;"))
pos("EXP-001 unary chains", M("int a = 5; if (- -a != 5) return 1; if (+a != 5) return 2; if (!!a != 1) return 3; if (-(-(-a)) != -5) return 4;"))
pos("EXP-005 short-circuit fn call", "int c = 0;\n".replace("int c = 0;\n", "") + """int bump(int x) { return x + 100; }
int main(void) { int t = 0;
 if (0 && bump(t = 5)) return 1;
 if (t != 0) return 2;
 if (1 || bump(t = 6)) { }
 if (t != 0) return 3;
 if (1 && (t = 9)) { }
 if (t != 9) return 4;
 return 0; }""")
pos("EXP-006 left-to-right args", """int f(int a, int b, int c) { return a * 100 + b * 10 + c; }
int main(void) { int x = 0;
 if (f(x = 1, x = x + 1, x = x + 1) != 123) return 1;
 return 0; }""")
pos("EXP-006 left-to-right binary", """int g(int v) { return v; }
int main(void) { int x = 1;
 int r = (x = 2) * 10 + (x = x + 3);
 if (r != 25) return 1; if (x != 5) return 2; return 0; }""")
pos("EXP-006 assignment value", M("int x = 0; if ((x = 5) + 1 != 6) return 1; if (x != 5) return 2;"))
pos("EXP-002 left assoc", M("if (10 - 3 - 2 != 5) return 1; if (100 / 10 / 5 != 2) return 2; if (20 % 7 % 4 != 2) return 3; if ((1 < 2 < 3) != 1) return 4; if ((3 > 2 > 1) != 0) return 5;"))
pos("EXP-002 precedence", M("if (1 + 2 * 3 != 7) return 1; if ((1 + 2) * 3 != 9) return 2; if (!0 + 1 != 2) return 3; if (1 || 0 && 0) { } else return 4; if (-2 * -3 != 6) return 5;"))
pos("EXP-008 i32 wrap-free large", M("int a = 2147483647; int b = a - 2147483647; if (b != 0) return 1; int c = 46340 * 46340; if (c != 2147395600) return 2;"))
pos("STM-003 while continue rechecks", M("int i = 0; int s = 0; while (i < 5) { i = i + 1; if (i == 2) continue; s = s + i; } if (s != 13) return 1;"))
pos("STM-003 for continue runs update", M("int s = 0; for (int i = 0; i < 5; i = i + 1) { if (i == 2) continue; s = s + i; } if (s != 8) return 1;"))
pos("STM-003 nested break inner only", M("int c = 0; for (int i = 0; i < 3; i = i + 1) { for (int j = 0; j < 10; j = j + 1) { if (j == 2) break; c = c + 1; } } if (c != 6) return 1;"))
pos("STM-002 for no cond + expr init", M("int i; int n = 0; for (i = 0; ; i = i + 1) { if (i >= 4) break; n = n + 1; } if (n != 4) return 1;"))
pos("STM-002 for all empty", M("int n = 0; for (;;) { n = n + 1; if (n == 3) break; } if (n != 3) return 1;"))
pos("STM-004 multiple early returns", """int cls(int x) { if (x < 0) return -1; if (x == 0) return 0; return 1; }
int main(void) { if (cls(-5) != -1) return 1; if (cls(0) != 0) return 2; if (cls(9) != 1) return 3; return 0; }""")
pos("STM-004 mutual recursion", """int is_even(int n);
int is_odd(int n) { if (n == 0) return 0; return is_even(n - 1); }
int is_even(int n) { if (n == 0) return 1; return is_odd(n - 1); }
int main(void) { if (is_even(10) != 1) return 1; if (is_odd(7) != 1) return 2; return 0; }""")
pos("STM-004 deep recursion fib(20)", """int fib(int n) { if (n < 2) return n; return fib(n - 1) + fib(n - 2); }
int main(void) { if (fib(20) != 6765) return 1; return 0; }""")
pos("STM-004 six args runtime", """int s6(int a,int b,int c,int d,int e,int f){ return a*1+b*2+c*3+d*4+e*5+f*6; }
int main(void){ if (s6(1,2,3,4,5,6) != 91) return 1; return 0; }""")
pos("STM-004 zero-arg call f()", "int seven(void) { return 7; }\n" + M("if (seven() != 7) return 1;"))
pos("LANG-005 nonzero exit propagates", "int main(void) { return 42; }\n", 42)
pos("STM-001 expression statements", "int f(int a) { return a; }\n" + M("int x = 1; x + 1; f(3); 5;"))

# ---------------- Limits (NFR-002) runtime ----------------
nest = "".join("{ int x%d = %d; " % (i, i) for i in range(16)) + "if (x15 != 15) return 1; " + "}" * 16
pos("NFR 16 nested blocks (run)", M(nest))
e16 = "1"
for i in range(16):
    e16 = f"({e16} + 1)"
pos("NFR 16 expr nesting (run)", M(f"if ({e16} != 17) return 1;"))
u16 = "x"
for i in range(16):
    u16 = f"-({u16} * 1)"
pos("NFR 16 mixed expr nesting (run)", M(f"int x = 3; if ({u16} != 3) return 1;"))
funcs = "\n".join(f"int f{i}(void) {{ return {i}; }}" for i in range(31))
calls = " + ".join(f"f{i}()" for i in range(31))
pos("NFR 32 functions (run)", funcs + "\n" + M(f"if ({calls} != 465) return 1;"))
decls = " ".join(f"int v{i} = {i};" for i in range(64))
summ = " + ".join(f"v{i}" for i in range(64))
pos("NFR 64 locals (run)", M(decls + f" if ({summ} != 2016) return 1;"))
# 2048-char line of real code
stmt = "x = x + 1; "
line = "int x = 0; " + stmt * ((2048 - 60) // len(stmt))
src = "int main(void) {\n" + line + "\nreturn 0;\n}\n"
L = max(len(l) for l in src.splitlines())
pos(f"NFR long line ({L} chars code, run)", src)
# tokens near 4000
stmts = "x = x + 1;\n" * 660   # 6 tokens each = 3960
src = "int main(void) {\nint x = 0;\n" + stmts + "if (x != 660) return 1;\nreturn 0;\n}\n"
pos("NFR ~3990 tokens (run)", src)
stmts = "x = x + 1;\n" * 900
src = "int main(void) {\nint x = 0;\n" + stmts + "return 0;\n}\n"
rc, o, e = chk(src)
rec("NFR >4000 tokens controlled reject", rc == 1 and e.strip() != "", e.strip().splitlines()[0][:120] if e.strip() else "accepted")
big = "int main(void) {\n" + ("/*" + "x" * 76 + "*/\n") * 400 + "return 0;\n}\n"
big = big[:0] + big
while len(big) > 32768:
    big = big.replace(("/*" + "x" * 76 + "*/\n"), "", 1)
pos(f"NFR 32KiB valid ({len(big)} B, run)", big)
rc, o, e = chk("int main(void) {\n" + ("/*" + "x" * 76 + "*/\n") * 450 + "return 0;\n}\n")
rec("NFR >32KiB controlled reject", rc == 1 and e.strip() != "", e.strip().splitlines()[0][:120] if e.strip() else "accepted")
deep = "int main(void) { int x = 1; if (" + "(" * 300 + "x" + ")" * 300 + " != 1) return 1; return 0; }\n"
try:
    rc, o, e = chk(deep); rec("NFR-003 300-deep parens no crash", rc in (0, 1), f"rc={rc} {e.strip()[:100]}")
except subprocess.TimeoutExpired:
    rec("NFR-003 300-deep parens no crash", False, "TIMEOUT")
deepb = "int main(void) { " + "{" * 500 + "}" * 500 + " return 0; }\n"
try:
    rc, o, e = chk(deepb); rec("NFR-003 500-deep blocks no crash", rc in (0, 1), f"rc={rc} {e.strip()[:100]}")
except subprocess.TimeoutExpired:
    rec("NFR-003 500-deep blocks no crash", False, "TIMEOUT")

# ---------------- CLI ----------------
p = wr("dflt.cm", M(""))
rc, o, e = cc([p]); rec("CLI-001 default output input.s", rc == 0 and os.path.exists(os.path.join(T, "dflt.s")), e[:100])
pc = wr("cext.c", M("")); rc, o, e = cc(["--check", pc]); rec("CLI-001 .c accepted", rc == 0, e[:100])
pt = wr("bad.txt", M("")); rc, o, e = cc(["--check", pt]); rec("CLI-001 .txt rejected", rc != 0, f"rc={rc} {e.strip()[:100]}")
rc, o, e = cc(["--check", p, p]); rec("CLI-001 two sources -> 2", rc == 2, f"rc={rc} {e.strip()[:100]}")
rc, o, e = cc(["--bogus", p]); rec("CLI-005 unknown flag -> 2", rc == 2, f"rc={rc}")
rc, o, e = cc(["--dump-ast", "--dump-ir", p]); rec("CLI-003 dumps mutually exclusive -> 2", rc == 2, f"rc={rc}")
rc, o, e = cc(["--backend=foo", p]); rec("CLI-005 --backend=foo -> 2", rc == 2, f"rc={rc} {e.strip()[:100]}")
rc, o, e = cc(["--backend=llvm", p, "-o", os.path.join(T, "bl.s")]); rec("CLI-002 --backend=llvm", rc == 0, e[:100])
rc, o, e = cc(["--backend=qbe", p, "-o", os.path.join(T, "bq.s")]); rec("CG-005 --backend=qbe refused (not supported)", rc != 0, f"rc={rc} {e.strip()[:120]}")
rc, o, e = cc(["--emit-backend-ir", p]); rec("CLI-003 emit-backend-ir stdout", rc == 0 and "define" in o, "")
rc, o, e = cc(["--emit-backend-ir", p, "-o", os.path.join(T, "e.ll")]); rec("CLI-003 emit-backend-ir -o", rc == 0 and os.path.exists(os.path.join(T, "e.ll")), "")
before = set(glob.glob(os.path.join(T, "*.s")))
q = wr("dumps.cm", B3)
for f in ["--dump-tokens", "--dump-ast", "--dump-symbols", "--dump-ir", "--check"]:
    rc, o, e = cc([f, q, "-o", os.path.join(T, "dumpout.s")])
    rec(f"CLI-003 {f} creates no .s", not os.path.exists(os.path.join(T, "dumps.s")) and not os.path.exists(os.path.join(T, "dumpout.s")), f"rc={rc}")
rc, o, e = cc(["--check", "/no/such.cm"]); rec("CLI-005 missing file -> 1 IO_ERROR", rc == 1 and "IO_ERROR" in e, e.strip()[:100])
rc, o, e = cc(["--help"]); rec("CLI-002 --help", rc == 0, "")
rc, o, e = cc(["--version"]); rec("CLI-002 --version", rc == 0, o.strip()[:80])
rc, o, e = cc(["--capabilities"]); cap = o
lc = cap.lower()
rec("CLI-004 caps: language version", "c minor" in lc, "")
rec("CLI-004 caps: target", "x86_64" in lc, "")
rec("CLI-004 caps: backend + installed version", "llvm" in lc and any(ch.isdigit() for ch in cap), [l for l in cap.splitlines() if "llc" in l.lower() or "llvm" in l.lower()][:2].__repr__()[:160])
rec("CLI-004 caps: qbe not listed as supported", not ("qbe" in lc and "supported" in lc and "not" not in lc), "")
rec("CLI-004 caps: limits", "32768" in cap or "32 kib" in lc, "")
rec("CLI-004 caps: preprocessing disabled", "preprocess" in lc, "")
rec("CLI-004 caps: optional extensions", "optional" in lc or "extension" in lc, "")
rec("CLI-004 caps: accepted forms (.cm/.c)", ".cm" in lc, "")
rec("LANG-006 caps: exclusions", "exclu" in lc or "unsupported" in lc or "not supported" in lc, "")

# Diagnostics format
rc, o, e = chk("int f(void) { return 0; }\nint f(void) { return 1; }\n" + M(""))
rec("DIA-001 related decl location shown", rc == 1 and e.count(":") >= 4 and ("previous" in e.lower() or "declared" in e.lower() or "note" in e.lower()), e.strip()[:200])
rc, o, e = chk(M("int x = y;"))
rec("DIA-001 has severity+category+path:line:col", "error" in e and "NAME_ERROR" in e and ".cm:" in e, e.strip()[:150])
rc, o, e = cc([src_ := wr("tool.cm", M("")), "-o", os.path.join(T, "tool.s")], env=env)
rec("DIA-001 backend error names tool/args/exit", "llc" in e.lower() and ("exit" in e.lower() or "status" in e.lower()), e.strip()[:200])

# Determinism
outs = []
for i in range(2):
    h = []
    for f in ["--dump-tokens", "--dump-ast", "--dump-symbols", "--dump-ir", "--emit-backend-ir"]:
        rc, o, e = cc([f, q]); h.append(hashlib.sha256(o.encode()).hexdigest())
    rc, o, e = cc([q, "-o", os.path.join(T, f"det{i}.s")]); h.append(hashlib.sha256(open(os.path.join(T, f"det{i}.s"), "rb").read()).hexdigest())
    outs.append(h)
rec("NFR-004 deterministic dumps/IR/.ll/.s", outs[0] == outs[1], "")

# IR checks
rc, ir, e = cc(["--dump-ir", q]); rc2, ll, e2 = cc(["--emit-backend-ir", q])
# Student IR legitimately uses the word "alloca"; what must be absent is LLVM syntax.
llvm_markers = ("define ", "alloca i32", "target triple", "icmp ", "%brcond")
rec("IR-004 student IR differs from LLVM IL", ir.strip() != ll.strip() and not any(m in ir for m in llvm_markers), f"ir head: {ir.splitlines()[0][:80] if ir else ''}")
rec("CG-003 i32 + i1 branches + normalization", "i32" in ll and "i1" in ll and ("zext" in ll or "select" in ll), "")
rec("CG-006 target triple linux", 'x86_64-pc-linux-gnu' in ll, "")

# shell safety
weird = wr("a b;$(touch PWNED).cm", M(""))
rc, o, e = cc([weird, "-o", os.path.join(T, "w.s")])
rec("NFR-005 no shell interpolation", not os.path.exists("PWNED") and not os.path.exists(os.path.join(T, "PWNED")) and rc == 0, f"rc={rc} {e[:100]}")

# temp cleanup
tmpbefore = set(os.listdir("/tmp"))
for i in range(3):
    cc([q, "-o", os.path.join(T, "tc.s")])
cc([q, "-o", os.path.join(T, "tc2.s")], env=env)
leaked = [x for x in set(os.listdir("/tmp")) - tmpbefore if "cminor" in x]
rec("CG-007 temp artifacts cleaned", not leaked, str(leaked[:5]))
leftover = glob.glob(os.path.join(T, "*.tmp"))
rec("CG-007 no .s.tmp left behind", not leftover, str(leftover[:3]))

# failed source must not produce .s
bad = wr("badsrc.cm", "int main(void) { return x; }\n")
outp = os.path.join(T, "badsrc_out.s")
rc, o, e = cc([bad, "-o", outp]); rec("SEM-005 no .s from invalid source", rc == 1 and not os.path.exists(outp), f"rc={rc}")

# EXT-006 / VER-003: no C compiler receives source
import shutil
rc, o, e = subprocess.run(["sh", "-c", "grep -rnE '\"(gcc|cc|clang)\"' compiler/src | grep -v '^\\s*//' | head"], capture_output=True, text=True).returncode, None, None
out = subprocess.run(["sh", "-c", "grep -rnE '\"(gcc|clang|cc)\"' compiler/src || true"], capture_output=True, text=True).stdout
rec("EXT-006 compiler never invokes gcc/clang on source", out.strip() == "", out.strip()[:200] or "no gcc/clang invocation in compiler sources")

print("\nSUMMARY", sum(1 for r in results if r[1] == "PASS"), "pass /", sum(1 for r in results if r[1] == "FAIL"), "fail")
sys.exit(1 if any(r[1] == "FAIL" for r in results) else 0)
