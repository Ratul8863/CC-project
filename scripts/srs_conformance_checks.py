#!/usr/bin/env python3
"""srs_conformance_checks.py - automated checks for SRS IDs that used to be "inspection only".

Covers: EXT-005, EXT-009, CM-SEM-007, CM-VER-001, CM-VER-005, CM-DEL-001, CM-DEL-002, CM-DEL-003,
CM-DEL-005.  Standard library only; runs on Linux (reference image cminor-verify:alpine) and on
Windows (MSYS2 UCRT64 tools on PATH or at C:\\msys64\\ucrt64\\bin).

Usage:
  python3 scripts/srs_conformance_checks.py [--ledger outputs/verification/test_ledger.json]
                                            [--probe-manifest FILE] [--only ID,ID] [--out FILE]
  python3 scripts/srs_conformance_checks.py --regen-srs-ids <pdftotext -layout output>

Prints one line per requirement ID:  PASS <ID> <summary>  /  FAIL <ID> <reason>
followed by indented detail lines. Exit status 0 only if every selected check passed.

Every check derives its expectations from the SRS wording (quoted in each function's docstring)
and from the product itself (driver usage text, --capabilities, driver.h exit codes, package.json
files, Makefile), so the documentation cannot silently drift from the binary.

NOTE (CM-VER-005): the C compiler used by check_ver_005 is a *verification oracle only*. It
compiles each execution test program as C (C Minor is a C subset) with UB sanitizers in trap mode.
It is never used by cminorcc, never sees the product's output, and nothing it produces is shipped
or compared against the product's assembly.
"""

from __future__ import annotations

import argparse
import csv
import fnmatch
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
IS_WIN = sys.platform == "win32"
EXTRA_TOOL_DIRS = (
    [r"C:\msys64\ucrt64\bin"]
    if IS_WIN
    else ["/usr/lib/llvm20/bin", "/usr/lib/llvm19/bin", "/usr/lib/llvm-20/bin", "/usr/lib/llvm-19/bin",
          "/usr/lib/llvm-18/bin"]
)
CHECK_IDS = ["EXT-005", "EXT-009", "CM-SEM-007", "CM-VER-005", "CM-DEL-001", "CM-DEL-002", "CM-DEL-003",
             "CM-DEL-005", "CM-VER-001"]
RESULTS: dict[str, tuple[str, str]] = {}


# ----------------------------------------------------------------------------- helpers
class Check:
    def __init__(self, rid: str):
        self.rid = rid
        self.fail: list[str] = []
        self.info: list[str] = []

    def req(self, ok: bool, msg: str) -> bool:
        if not ok:
            self.fail.append(msg)
        return ok

    def note(self, msg: str) -> None:
        self.info.append(msg)


def tool_env() -> dict:
    env = os.environ.copy()
    extra = [d for d in EXTRA_TOOL_DIRS if os.path.isdir(d)]
    if extra:
        env["PATH"] = os.pathsep.join(extra + [env.get("PATH", "")])
    return env


ENV = tool_env()


def which(*names: str) -> str | None:
    for n in names:
        p = shutil.which(n, path=ENV["PATH"])
        if p:
            return p
    return None


def find_cminorcc() -> Path | None:
    for n in ("cminorcc", "cminorcc.exe"):
        p = ROOT / n
        if p.exists():
            return p
    return None


CM = find_cminorcc()


def run(args: list, timeout: float = 60, env: dict | None = None, cwd: Path | None = None) -> subprocess.CompletedProcess:
    return subprocess.run([str(a) for a in args], capture_output=True, text=True, errors="replace",
                          timeout=timeout, env=env or ENV, cwd=str(cwd or ROOT))


def cc(*args, **kw) -> subprocess.CompletedProcess:
    return run([CM, *args], **kw)


def read(p: Path) -> str:
    return p.read_text(encoding="utf-8", errors="replace")


def strip_c_comments_and_strings(src: str, keep_strings: bool = False) -> str:
    out, i, n = [], 0, len(src)
    while i < n:
        c = src[i]
        if src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
            out.append(" ")
        elif src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif c in "\"'":
            j = i + 1
            while j < n and src[j] != c:
                j += 2 if src[j] == "\\" else 1
            out.append(src[i:j + 1] if keep_strings else c + c)
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def md_sections(text: str) -> dict[str, str]:
    """Map lower-cased heading text -> body (until the next heading of the same or higher level)."""
    lines = text.splitlines()
    heads = [(i, len(m.group(1)), m.group(2).strip()) for i, l in enumerate(lines)
             for m in [re.match(r"^(#{1,6})\s+(.*)$", l)] if m]
    secs = {}
    for k, (i, lvl, title) in enumerate(heads):
        end = len(lines)
        for j, lvl2, _ in heads[k + 1:]:
            if lvl2 <= lvl:
                end = j
                break
        secs[title.lower()] = "\n".join(lines[i + 1:end])
    return secs


def find_section(secs: dict[str, str], pattern: str) -> str | None:
    for title, body in secs.items():
        if re.search(pattern, title, re.I):
            return body
    return None


def capabilities() -> dict[str, str]:
    r = cc("--capabilities")
    caps = {}
    for line in r.stdout.splitlines():
        if ":" in line:
            k, v = line.split(":", 1)
            caps[k.strip()] = v.strip()
    return caps


def help_flags() -> list[str]:
    """Every flag in the live --help text plus every flag literal driver_parse_args() accepts."""
    r = cc("--help")
    flags = []
    toks = re.findall(r"(?<![\w-])(--?[A-Za-z][\w-]*)", r.stdout)
    drv = strip_c_comments_and_strings(read(ROOT / "compiler" / "src" / "driver.c"), keep_strings=True)
    m = re.search(r"int driver_parse_args\(.*?\n\}", drv, re.S)
    if m:
        toks += [re.sub(r"=$", "", t) for t in re.findall(r"\"(--?[A-Za-z][\w=-]*)\"", m.group(0))]
    for tok in toks:
        if tok not in flags:
            flags.append(tok)
    return flags


def exit_codes() -> dict[str, int]:
    text = read(ROOT / "compiler" / "include" / "driver.h")
    return {m.group(1): int(m.group(2)) for m in re.finditer(r"\b(DRIVER_EXIT_\w+)\s*=\s*(\d+)", text)}


def load_cases():
    sys.path.insert(0, str(ROOT / "tests"))
    import cases_data  # noqa: E402

    return cases_data.POSITIVE, cases_data.NEGATIVE


# ----------------------------------------------------------------------------- EXT-005
SPY_C = r"""
/* Test-only stand-in for llc: records argv and the IR file it is handed, then runs the real llc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif
static int copy_file(const char *src, const char *dst) {
  FILE *in = fopen(src, "rb"), *out = fopen(dst, "wb");
  char buf[8192]; size_t n;
  if (!in || !out) { if (in) fclose(in); if (out) fclose(out); return -1; }
  while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
  fclose(in); fclose(out); return 0;
}
int main(int argc, char **argv) {
  const char *dir = getenv("CMINOR_SPY_DIR"), *real = getenv("CMINOR_SPY_REAL");
  char p[4096]; const char *input = NULL; int i;
  if (!dir || !real) return 97;
  snprintf(p, sizeof p, "%s/argv.txt", dir);
  FILE *f = fopen(p, "wb"); if (!f) return 98;
  for (i = 0; i < argc; i++) fprintf(f, "%s\n", argv[i]);
  fclose(f);
  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-o") == 0) { i++; continue; }
    if (argv[i][0] != '-') input = argv[i];
  }
  if (input) { snprintf(p, sizeof p, "%s/handed.ll", dir); if (copy_file(input, p)) return 99; }
#ifdef _WIN32
  {
    char **nv = calloc((size_t)argc + 1, sizeof(char *));
    for (i = 0; i < argc; i++) {
      const char *a = i == 0 ? real : argv[i];
      nv[i] = malloc(strlen(a) + 3);
      if (strchr(a, ' ')) sprintf(nv[i], "\"%s\"", a); else strcpy(nv[i], a);
    }
    return (int)_spawnv(_P_WAIT, real, (const char *const *)nv);
  }
#else
  {
    pid_t pid = fork(); int st = 0;
    if (pid == 0) { argv[0] = (char *)real; execv(real, argv); _exit(127); }
    if (pid < 0 || waitpid(pid, &st, 0) < 0) return 96;
    return WIFEXITED(st) ? WEXITSTATUS(st) : 95;
  }
#endif
}
"""

PROC_APIS = r"\b(system|popen|_popen|execv|execvp|execve|execl|execlp|execle|posix_spawnp?|CreateProcess[AW]?|ShellExecute\w*|_spawn\w*|fork|vfork)\s*\("


def check_ext_005() -> Check:
    """EXT-005: LLVM/QBE may perform native instruction selection, register allocation, machine stack-frame
    layout, ABI handling, assembly emission and internal optimizations ... An existing tool shall not
    substitute for student-developed source-language branch, call, return, scope or variable semantics."""
    c = Check("EXT-005")
    src_dir = ROOT / "compiler" / "src"
    files = sorted(p for p in src_dir.rglob("*") if p.suffix in (".c", ".h", ".l", ".y"))
    files += sorted((ROOT / "compiler" / "include").rglob("*.h"))
    # 1. Only process.c may create processes; only backend.c may call process_run.
    callers = []
    for p in files:
        code = strip_c_comments_and_strings(read(p))
        rel = p.relative_to(ROOT).as_posix()
        if p.name != "process.c":
            for m in re.finditer(PROC_APIS, code):
                c.req(False, f"{rel}: process-creation API {m.group(1)}() outside process.c")
        if p.name not in ("process.c", "process.h") and re.search(r"\bprocess_run\s*\(", code):
            callers.append(rel)
    c.req(callers == ["compiler/src/backend.c"], f"process_run() callers must be backend.c only, got {callers}")
    # 2. The only tool the product looks up/spawns is llc; no opt/clang/gcc/cc tool names anywhere.
    for p in files:
        code = strip_c_comments_and_strings(read(p), keep_strings=True)
        rel = p.relative_to(ROOT).as_posix()
        for m in re.finditer(r"backend_find_tool\(\s*\"([^\"]*)\"", code):
            c.req(m.group(1) in ("llc", "llc19"), f"{rel}: looks up tool {m.group(1)!r} (only llc allowed)")
        for m in re.finditer(r"\"([^\"\n]*)\"", code):
            lit = m.group(1)
            base = re.split(r"[\\/]", lit)[-1]
            if re.fullmatch(r"(opt|llvm-opt|clang|clang\+\+|gcc|g\+\+|cc|c\+\+)(-\d+)?(\.exe)?", base):
                c.req(False, f"{rel}: tool-name literal {lit!r}")
    # 3. llc argv in backend.c: -O0, asm output, target selection only.
    bsrc = strip_c_comments_and_strings(read(src_dir / "backend.c"), keep_strings=True)
    arrays = re.findall(r"char\s*\*\s*argv\s*\[\s*\]\s*=\s*\{(.*?)\};", bsrc, re.S)
    c.req(len(arrays) == 2, f"expected 2 llc argv arrays in backend.c (--version, emit), found {len(arrays)}")
    allowed = {"--version", "-O0", "-mtriple=", "-march=x86-64", "-filetype=asm", "-o"}
    emit = None
    for body in arrays:
        lits = re.findall(r"\"([^\"]*)\"", body)
        for lit in lits:
            c.req(lit in allowed, f"backend.c llc argv contains non-allowed flag {lit!r}")
        if "-filetype=asm" in lits:
            emit = lits
    c.req(emit is not None and "-O0" in emit, "llc emit argv must contain -O0 and -filetype=asm")
    c.note(f"static: llc argv literals {emit}; process creation only in process.c; process_run only from backend.c")

    # 4. Dynamic: the .ll handed to llc is byte-identical to the student --emit-backend-ir output,
    #    llc runs with exactly the static flags, and the .s is llc's unmodified output.
    if CM is None:
        c.req(False, "cminorcc binary not built")
        return c
    llc = which("llc", "llc20", "llc19")
    ccomp = which("cc", "gcc", "clang")
    if not c.req(llc is not None, "llc not found (needed for the dynamic check)") or not c.req(
            ccomp is not None, "no C compiler found to build the test-only llc spy"):
        return c
    target = capabilities().get("target", "")
    with tempfile.TemporaryDirectory(prefix="ext005-") as td:
        td = Path(td)
        (td / "spy.c").write_text(SPY_C, encoding="utf-8")
        spy = td / ("llc_spy.exe" if IS_WIN else "llc_spy")
        b = run([ccomp, "-O0", "-o", spy, td / "spy.c"])
        if not c.req(b.returncode == 0, f"spy build failed: {b.stderr[:200]}"):
            return c
        samples = sorted((ROOT / "examples").glob("*.cm"))
        ok_n = 0
        for src in samples:
            work = td / src.stem
            work.mkdir()
            ref = work / "ref.ll"
            r1 = cc("--emit-backend-ir", src, "-o", ref)
            env = dict(ENV, CMINOR_LLC=str(spy), CMINOR_SPY_DIR=str(work), CMINOR_SPY_REAL=llc)
            out_s = work / "out.s"
            r2 = cc(src, "-o", out_s, env=env, timeout=120)
            if not c.req(r1.returncode == 0 and r2.returncode == 0,
                         f"{src.name}: compile failed ({r1.stderr.strip()[:120]} {r2.stderr.strip()[:120]})"):
                continue
            argv = (work / "argv.txt").read_text(encoding="utf-8").splitlines() if (work / "argv.txt").exists() else []
            handed = work / "handed.ll"
            good = c.req(handed.exists() and handed.read_bytes() == ref.read_bytes(),
                         f"{src.name}: IR handed to llc differs from --emit-backend-ir output")
            flags = argv[1:5]
            want = ["-O0", f"-mtriple={target}", "-march=x86-64", "-filetype=asm"]
            good &= c.req(flags == want and len(argv) == 8 and argv[6] == "-o",
                          f"{src.name}: llc argv {argv[1:]} != {want} <in.ll> -o <out.s>")
            mine = work / "mine.s"
            r3 = run([llc, *want, ref, "-o", mine])
            good &= c.req(r3.returncode == 0 and mine.read_bytes() == out_s.read_bytes(),
                          f"{src.name}: .s is not llc's unmodified output for the student IR")
            # Source-language semantics are already explicit in the student IL handed to llc.
            ll = ref.read_text(encoding="utf-8")
            code = strip_c_comments_and_strings(read(src))
            ndef = len(re.findall(r"^define ", ll, re.M))
            nfun = len(re.findall(r"^\s*(?:int|void)\s+\w+\s*\([^;{]*\)\s*\{", code, re.M))
            good &= c.req(ndef == nfun, f"{src.name}: {ndef} LLVM functions for {nfun} source definitions")
            good &= c.req(ll.count("ret ") >= ndef, f"{src.name}: missing explicit ret in student IL")
            if re.search(r"\b(if|while|for)\b|&&|\|\|", code):
                good &= c.req("br i1" in ll, f"{src.name}: branches not lowered by student (no 'br i1')")
            calls = [m for m in re.findall(r"\b([A-Za-z_]\w*)\s*\(", code) if m not in ("if", "while", "for", "return", "int", "void")]
            if any(not re.search(rf"^\s*(?:int|void)\s+{re.escape(f)}\s*\(", code, re.M) or code.count(f + "(") > 1 for f in calls):
                good &= c.req(re.search(r"\bcall i32|\bcall void", ll) is not None, f"{src.name}: calls not lowered by student")
            if re.search(r"\bint\s+\w+\s*[=;,)]", code):
                good &= c.req(re.search(r"\balloca i32\b", ll) is not None, f"{src.name}: variables not given student storage (no alloca i32)")
            ok_n += bool(good)
        c.note(f"dynamic: {ok_n}/{len(samples)} examples/*.cm -> llc spy: handed IR == --emit-backend-ir, "
               f"argv == {want}, .s == real llc output, branches/calls/returns already explicit in student IL")
    return c


# ----------------------------------------------------------------------------- EXT-009
def git_ai_tools() -> list[str] | None:
    git = which("git")
    if not git or not (ROOT / ".git").exists():
        return None
    r = run([git, "log", "--format=%(trailers:key=Co-authored-by,valueonly)"])
    if r.returncode != 0:
        return None
    names = set()
    for line in r.stdout.splitlines():
        line = line.strip()
        if line:
            names.add(re.sub(r"\s*<[^>]*>\s*$", "", line).strip())
    return sorted(names)


TOOLCHAIN = {  # component -> evidence that the project actually uses it
    "Flex": ("compiler/Makefile", r"\bflex\b"),
    "Bison": ("compiler/Makefile", r"\bbison\b"),
    "LLVM": ("compiler/src/backend.c", r"\"llc\""),
    "GCC": ("tests/run_tests.py", r"\"gcc\""),
    "Binutils": ("scripts/run_demo.sh", r"\bgcc -c\b|\bas\b"),
    "Make": ("compiler/Makefile", r"\$\(CC\)"),
    "Python": ("tests/run_tests.py", r"python"),
    "musl": ("Dockerfile", r"alpine"),
    "Clang": ("scripts/srs_conformance_checks.py", r"clang"),
}


def table_rows(text: str) -> list[list[str]]:
    rows = []
    for line in text.splitlines():
        if line.strip().startswith("|") and not re.match(r"^\s*\|[\s\-:|]+\|\s*$", line):
            rows.append([x.strip() for x in line.strip().strip("|").split("|")])
    return rows


def check_ext_009() -> Check:
    """EXT-009: Teams shall disclose third-party libraries, generated code, copied material and AI assistance
    according to the institution/course academic-integrity rules, and demonstrate ownership of all
    compulsory compiler logic during review."""
    c = Check("EXT-009")
    lic = DOCS / "third_party_licenses.md"
    ai = DOCS / "ai_assistance_disclosure.md"
    if not c.req(lic.exists() and ai.exists(), "third_party_licenses.md / ai_assistance_disclosure.md missing"):
        return c
    lt = read(lic)
    rows = table_rows(lt)
    # Third-party libraries: every direct npm dependency, with a license.
    n_pkgs = 0
    for pj in ("backend/package.json", "frontend/package.json"):
        p = ROOT / pj
        if not p.exists():
            continue
        d = json.loads(read(p))
        for name in list(d.get("dependencies", {})) + list(d.get("devDependencies", {})):
            n_pkgs += 1
            hit = [r for r in rows if re.search(rf"(^|[\s,]){re.escape(name)}($|[\s,])", r[0])]
            c.req(bool(hit), f"{pj}: dependency {name} not listed in third_party_licenses.md")
            if hit:
                c.req(any(re.search(r"MIT|Apache|BSD|ISC|GPL|PSF|MPL", " ".join(h)) for h in hit),
                      f"{name}: no license stated")
    # Toolchain components the project really uses.
    for comp, (path, pat) in TOOLCHAIN.items():
        used = (ROOT / path).exists() and re.search(pat, read(ROOT / path), re.I)
        if used:
            hit = [r for r in rows if comp.lower() in r[0].lower()]
            c.req(bool(hit) and any(re.search(r"MIT|Apache|BSD|GPL|PSF", " ".join(h)) for h in hit),
                  f"toolchain component {comp} (used in {path}) not listed with a license")
    # Generated code: every generated file the Makefile writes is disclosed.
    mk = read(ROOT / "compiler" / "Makefile")
    gen = sorted(set(os.path.basename(x) for x in re.findall(r"\$\(GEN_DIR\)/([\w.]+)", mk)))
    for g in gen:
        c.req(g.split(".")[0] in lt, f"generated file {g} not disclosed")
    c.req(re.search(r"^#+ .*generated", lt, re.I | re.M) is not None, "no 'generated code' section")
    # Copied material and AI assistance.
    at = read(ai)
    secs = md_sections(at)
    for pat, what in ((r"what ai helped", "what AI helped with"), (r"review|validate", "student review/ownership"),
                      (r"reused|copied", "reused/copied material"), (r"statement", "integrity statement")):
        c.req(find_section(secs, pat) is not None, f"ai_assistance_disclosure.md lacks a section on {what}")
    c.req(re.search(r"ownership", at, re.I) is not None, "disclosure does not address ownership demonstration")
    tools = git_ai_tools()
    if tools is None:
        c.note("git history unavailable here: AI co-author trailer cross-check skipped")
    else:
        ai_names = [t for t in tools if t]
        for t in ai_names:
            key = t.split()[0]
            c.req(key.lower() in at.lower(), f"git Co-authored-by trailer names {t!r}; not in ai_assistance_disclosure.md")
        c.note(f"git Co-authored-by tools checked against disclosure: {ai_names}")
    c.note(f"{n_pkgs} npm direct deps + {len(TOOLCHAIN)} toolchain components licensed; generated files {gen} disclosed")
    return c


# ----------------------------------------------------------------------------- CM-SEM-007
SEM7_ACCEPT = {
    "uninitialized read": "int main(void) { int x; return x; }\n",
    "conditional initialization": "int f(int c) { int x; if (c) x = 1; return x; }\nint main(void) { return f(1) - 1; }\n",
    "non-terminating loop": "int spin(void) { while (1) { } return 0; }\nint main(void) { return 0; }\n",
    "unbounded recursion": "int r(int n) { return r(n + 1); }\nint main(void) { return 0; }\n",
    "runtime divide by zero": "int main(void) { int z = 0; return 1 / z; }\n",
    "runtime signed overflow": "int main(void) { int a = 2147483647; return a + 1; }\n",
    "early returns before final return": "int s(int x) { if (x < 0) return -1; if (x == 0) return 0; return 1; }\nint main(void) { return s(0); }\n",
    "void function without return": "void f(void) { int a = 1; }\nint main(void) { f(); return 0; }\n",
}
SEM7_REJECT = {
    "neg_n_nofinal (no final return)": "int main(void) { if (1) return 0; }\n",
    "if/else both return, no final return": "int f(int x) { if (x) return 1; else return 0; }\nint main(void) { return f(1) - 1; }\n",
    "return only inside loop": "int f(void) { while (1) { return 1; } }\nint main(void) { return f() - 1; }\n",
    "return inside nested block": "int main(void) { { return 0; } }\n",
}


def check_sem_007() -> Check:
    """CM-SEM-007: A compiler is not required to prove definite initialization, termination or absence of every
    undefined-behavior case. Compulsory runtime tests use programs within the defined behavior contract.
    (Bounded rule used instead, CM-STM-006: every int function has as its last top-level block item an
    explicit return <int-expression>; statement.)"""
    c = Check("CM-SEM-007")
    if not c.req(CM is not None, "cminorcc binary not built"):
        return c
    _, neg = load_cases()
    c.req(any(n == "n_nofinal" and s == SEM7_REJECT["neg_n_nofinal (no final return)"] for n, s, _ in neg),
          "neg_n_nofinal case in tests/cases_data.py changed; update SEM7_REJECT")
    with tempfile.TemporaryDirectory(prefix="sem007-") as td:
        for i, (what, src) in enumerate(SEM7_ACCEPT.items()):
            p = Path(td) / f"a{i}.cm"
            p.write_text(src, encoding="utf-8", newline="\n")
            r = cc("--check", p)
            c.req(r.returncode == 0, f"accept '{what}': rc={r.returncode} {r.stderr.strip()[:120]} "
                                     "(compiler must not demand an init/termination/UB proof)")
        for i, (what, src) in enumerate(SEM7_REJECT.items()):
            p = Path(td) / f"r{i}.cm"
            p.write_text(src, encoding="utf-8", newline="\n")
            r = cc("--check", p)
            c.req(r.returncode == 1 and "RETURN_ERROR" in r.stderr,
                  f"reject '{what}': rc={r.returncode} {r.stderr.strip()[:120]} (bounded final-return rule)")
    ug = read(DOCS / "USER_GUIDE.md") if (DOCS / "USER_GUIDE.md").exists() else ""
    c.req(re.search(r"definite[- ]initiali[sz]ation", ug, re.I) and re.search(r"terminat", ug, re.I),
          "USER_GUIDE.md does not state that definite-initialization/termination are not proved")
    v5 = RESULTS.get("CM-VER-005")
    c.req(v5 is not None and v5[0] == "PASS", "runtime tests within the defined-behavior contract: CM-VER-005 must PASS")
    c.note(f"{len(SEM7_ACCEPT)} no-proof-needed programs accepted; {len(SEM7_REJECT)} bounded-rule violations "
           "rejected with RETURN_ERROR; runtime-test UB freedom delegated to CM-VER-005")
    return c


# ----------------------------------------------------------------------------- CM-VER-005
UB_PLANTED = {
    "signed overflow": ("int add(int a, int b) { return a + b; }\nint main(void) { return add(2147483647, 1); }\n", 0),
    "divide by zero": ("int dv(int a, int b) { return a / b; }\nint main(void) { return dv(1, 0); }\n", 0),
    "remainder by zero": ("int md(int a, int b) { return a % b; }\nint main(void) { return md(1, 0); }\n", 0),
    "INT_MIN / -1": ("int dv(int a, int b) { return a / b; }\nint main(void) { return dv(-2147483647 - 1, -1); }\n", 0),
    "uninitialized read": ("int main(void) { int x; return x; }\n", 0),
    "conditionally uninitialized read": ("int f(int c) { int x; if (c) x = 0; return x; }\nint main(void) { return f(0); }\n", 0),
}


def oracle_cmds(comp: str, src: Path, exe: Path, init: str) -> list:
    """Verification-oracle compile command (test-only; never used by cminorcc)."""
    is_clang = "clang" in os.path.basename(comp).lower()
    flags = ["-x", "c", "-std=c11", "-O0", "-fsanitize=signed-integer-overflow,integer-divide-by-zero",
             f"-ftrivial-auto-var-init={init}", "-Werror=uninitialized",
             "-Wno-parentheses"]  # C Minor allows chained comparisons such as (1 < 2 < 3)
    if is_clang:
        flags += ["-fsanitize-trap=signed-integer-overflow,integer-divide-by-zero", "-Werror=sometimes-uninitialized"]
    else:
        flags += ["-fsanitize-undefined-trap-on-error", "-Werror=maybe-uninitialized"]
    return [comp, *flags, src, "-o", exe]


def is_trap(rc: int) -> bool:
    return rc < 0 or rc >= 0xC0000000 or rc in (132, 134, 136, 139)


def oracle(comp: str, src_text: str, work: Path, name: str, expected: int) -> tuple[str, str]:
    """Returns (verdict, detail). verdict in OK, UB, DIVERGED, NOT_C."""
    src = work / f"{name}.c"
    src.write_text(src_text, encoding="utf-8", newline="\n")
    rcs = {}
    for init in ("pattern", "zero"):
        exe = work / f"{name}_{init}{'.exe' if IS_WIN else ''}"
        b = run(oracle_cmds(comp, src, exe, init), timeout=120)
        if b.returncode != 0:
            if "uninitialized" in b.stderr:
                return "UB", "uninitialized read (static): " + b.stderr.strip().splitlines()[0][:160]
            return "NOT_C", b.stderr.strip()[:160]
        try:
            rcs[init] = run([exe], timeout=30).returncode
        except subprocess.TimeoutExpired:
            return "DIVERGED", "timeout"
        if is_trap(rcs[init]):
            return "UB", f"sanitizer trap (rc={rcs[init]:#x}) signed overflow / division"
    if rcs["pattern"] != rcs["zero"]:
        return "UB", f"uninitialized read (exit differs: pattern={rcs['pattern']} zero={rcs['zero']})"
    if (rcs["zero"] & 0xFF) != (expected & 0xFF):
        return "DIVERGED", f"exit {rcs['zero'] & 0xFF} != expected {expected}"
    return "OK", ""


def execution_cases(probe_manifest: str | None) -> tuple[list[tuple[str, str, int]], list[str]]:
    pos, _ = load_cases()
    cases, notes = [], []
    for tid, rel, _rc, native in pos:
        if native is not None:
            cases.append((f"e2e_{tid}", read(ROOT / rel), native))
    cg = ROOT / "tests" / "fixtures" / "cg_long_identifiers.cm"
    if cg.exists():
        cases.append(("e2e_cg_long_identifiers", read(cg), 0))
    else:
        notes.append("e2e_cg_long_identifiers not generated yet (run tests/run_tests.py on Linux first); not checked")
    if probe_manifest:
        mp = Path(probe_manifest)
        if mp.exists():
            n = 0
            for line in read(mp).splitlines():
                if line.strip():
                    d = json.loads(line)
                    cases.append((f"probe:{d['rid']}", d["src"], int(d["expect"])))
                    n += 1
            notes.append(f"{n} scripts/srs_probe.py execution cases from {mp.name}")
        else:
            notes.append(f"probe manifest {probe_manifest} missing")
            cases.append(("probe-manifest", "", -1))
    else:
        notes.append("srs_probe.py execution cases not included (pass --probe-manifest; full_verify_linux.sh does)")
    return cases, notes


def check_ver_005(probe_manifest: str | None) -> Check:
    """CM-VER-005: Compulsory execution cases shall avoid undefined operations (signed overflow, divide by
    zero, INT_MIN/-1, uninitialized reads). Negative source tests shall verify nonzero failure statuses and
    meaningful error locations."""
    c = Check("CM-VER-005")
    comp = which("clang", "gcc", "cc")
    if not c.req(comp is not None, "no C compiler for the UB oracle (clang or gcc)"):
        return c
    c.note(f"oracle: {os.path.basename(comp)} -fsanitize=signed-integer-overflow,integer-divide-by-zero (trap), "
           "-Werror=uninitialized, -ftrivial-auto-var-init=pattern vs zero (exit must agree)")
    with tempfile.TemporaryDirectory(prefix="ver005-") as td:
        work = Path(td)
        # Self-test: the oracle must flag every planted UB class, otherwise it proves nothing.
        for i, (what, (src, exp)) in enumerate(UB_PLANTED.items()):
            v, d = oracle(comp, src, work, f"planted{i}", exp)
            c.req(v == "UB", f"oracle self-test: planted {what} not detected ({v} {d})")
        cases, notes = execution_cases(probe_manifest)
        for n in notes:
            c.note(n)
        counts = {"OK": 0, "UB": 0, "DIVERGED": 0, "NOT_C": 0}
        for i, (name, src, exp) in enumerate(cases):
            if exp < 0:
                c.req(False, "probe manifest requested but missing")
                continue
            v, d = oracle(comp, src, work, f"case{i}", exp)
            counts[v] += 1
            if v == "UB":
                c.req(False, f"{name}: undefined behaviour: {d}")
            elif v == "DIVERGED":
                c.req(False, f"{name}: oracle run diverged from expected exit ({d})")
            elif v == "NOT_C":
                c.note(f"SKIPPED {name}: not valid C for the oracle ({d})")
        c.note(f"execution cases checked: {len(cases)} -> {counts}")
    # Negative tests: nonzero status and a meaningful path:line:col location.
    if c.req(CM is not None, "cminorcc binary not built"):
        _, neg = load_cases()
        with tempfile.TemporaryDirectory(prefix="ver005n-") as td:
            bad = 0
            for name, src, _cat in neg:
                p = Path(td) / f"{name}.cm"
                p.write_text(src, encoding="utf-8", newline="\n")
                r = cc("--check", p)
                m = re.search(re.escape(p.name) + r":(\d+):(\d+): error \[", r.stderr)
                nl = src.count("\n") + 1
                ok = r.returncode != 0 and m is not None and 1 <= int(m.group(1)) <= nl and int(m.group(2)) >= 1
                bad += not ok
                c.req(ok, f"neg_{name}: rc={r.returncode} location missing/invalid: {r.stderr.strip()[:100]}")
            c.note(f"negative cases: {len(neg) - bad}/{len(neg)} nonzero exit with in-range path:line:col")
    return c


# ----------------------------------------------------------------------------- CM-DEL-001
DEP_TOOLS = {  # name in dependency table -> (command, version regex)
    "gcc": (["gcc", "--version"], r"(\d+\.\d+\.\d+)"),
    "flex": (["flex", "--version"], r"(\d+\.\d+\.\d+)"),
    "bison": (["bison", "--version"], r"(\d+\.\d+(?:\.\d+)?)"),
    "llvm/llc": (["llc", "--version"], r"LLVM version (\d+\.\d+\.\d+)"),
    "binutils": (["ld", "--version"], r"(\d+\.\d+(?:\.\d+)?)\s*$"),
    "python3": (["python3", "--version"], r"(\d+\.\d+\.\d+)"),
    "make": (["make", "--version"], r"(\d+\.\d+(?:\.\d+)?)"),
    "clang": (["clang", "--version"], r"version (\d+\.\d+\.\d+)"),
}


def check_del_001() -> Check:
    """CM-DEL-001: Submit all student compiler source, runnable cminorcc command, dependency list (versions and
    download sources), build steps, test suite and commands, representative input programs, full
    reproducibility instructions and results."""
    c = Check("CM-DEL-001")
    srcs = list((ROOT / "compiler" / "src").glob("*.c"))
    c.req(len(srcs) >= 10 and (ROOT / "compiler" / "src" / "lexer.l").exists() and (ROOT / "compiler" / "src" / "parser.y").exists(),
          "compiler source (compiler/src/*.c, lexer.l, parser.y) incomplete")
    c.req((ROOT / "compiler" / "Makefile").exists(), "compiler/Makefile missing")
    if c.req(CM is not None, "runnable cminorcc not built"):
        r = cc("--version")
        c.req(r.returncode == 0 and "cminorcc" in r.stdout, f"cminorcc --version failed: rc={r.returncode}")
    dv = DOCS / "dependency_versions.md"
    if c.req(dv.exists(), "docs/dependency_versions.md missing"):
        t = read(dv)
        secs = md_sections(t)
        img = find_section(secs, r"linux verification image")
        c.req(img is not None, "dependency_versions.md: no 'Linux verification image' section")
        rows = {r[0].strip("`").lower(): r for r in table_rows(img or "") if len(r) >= 2}
        for name in DEP_TOOLS:
            if name == "clang":
                continue
            row = rows.get(name)
            c.req(row is not None and re.search(r"\d+\.\d+", row[1]) is not None, f"dependency {name}: no version listed")
        srcsec = find_section(secs, r"download sources")
        c.req(srcsec is not None, "dependency_versions.md: no 'Download sources' section")
        if srcsec:
            for name in ("gcc", "flex", "bison", "llvm", "binutils", "python", "make", "docker", "msys2"):
                c.req(name in srcsec.lower(), f"download source for {name} missing")
            c.req(re.search(r"https?://", srcsec) is not None, "download sources contain no URL")
        # In the reference image, the documented versions must be the ones actually installed.
        if Path("/etc/alpine-release").exists():
            rel = Path("/etc/alpine-release").read_text().strip()
            base = rows.get("base")
            c.req(base is not None and rel.rsplit(".", 1)[0] in base[1], f"Alpine {rel} != documented {base[1] if base else '?'}")
            for name, (cmd, rx) in DEP_TOOLS.items():
                if name == "clang" and name not in rows:
                    continue
                exe = which(cmd[0], "llc20" if cmd[0] == "llc" else cmd[0])
                if not exe:
                    continue
                out = run([exe, *cmd[1:]]).stdout.splitlines()
                line = next((l for l in out if re.search(rx, l)), "")
                m = re.search(rx, line)
                row = rows.get(name)
                if m and row:
                    c.req(m.group(1) in row[1], f"{name}: installed {m.group(1)} but documented {row[1]}")
            c.note(f"documented versions match the installed reference image (Alpine {rel})")
        else:
            c.note("not in the Alpine reference image: installed-version cross-check skipped")
    rd = read(ROOT / "README.md")
    c.req("make -C compiler" in rd, "README: no build step (make -C compiler)")
    c.req("tests/run_tests.py" in rd, "README: no test-suite command")
    c.req("full_verify" in rd, "README: no one-command reproducibility instruction (scripts/full_verify*)")
    for s in ("scripts/full_verify.ps1", "scripts/full_verify_linux.sh", "scripts/docker_verify.sh", "tests/run_tests.py"):
        c.req((ROOT / s).exists(), f"{s} missing")
    n_ex = len(list((ROOT / "examples").glob("*.cm")))
    c.req(n_ex >= 10, f"only {n_ex} representative programs in examples/")
    ts = ROOT / "outputs" / "verification" / "test_summary.json"
    c.req((DOCS / "test_results.md").exists() and ts.exists(), "results (docs/test_results.md, test_summary.json) missing")
    if ts.exists():
        s = json.loads(read(ts))
        c.req(s.get("FAIL") == 0 and s.get("PASS", 0) > 0, f"recorded results not passing: {s}")
    c.note(f"{len(srcs)} C sources, {n_ex} example programs, dependency versions + download sources, README build/test/full_verify")
    return c


# ----------------------------------------------------------------------------- CM-DEL-002
GRAMMAR_NT = ["program", "external", "return_type", "function_decl", "function_def", "prototype_params",
              "prototype_param", "definition_params", "definition_param", "local_decl", "block", "block_item",
              "statement", "expr_stmt", "if_stmt", "while_stmt", "for_stmt", "for_init", "assignment_expr",
              "logical_or", "logical_and", "equality", "relational", "additive", "multiplicative", "unary",
              "primary", "arg_list", "identifier", "integer_literal"]  # SRS Appendix A
GRAMMAR_TOKENS = ['"int"', '"void"', '"if"', '"else"', '"while"', '"for"', '"return"', '"break"', '"continue"',
                  '"||"', '"&&"', '"=="', '"!="', '"<"', '"<="', '">"', '">="', '"+"', '"-"', '"*"', '"/"', '"%"',
                  '"!"', '"="', '"("', '")"', '"{"', '"}"', '";"', '","']


def check_del_002() -> Check:
    """CM-DEL-002: Submit a user guide defining accepted grammar and exclusions, driver flags, expected exit
    codes, reference environment, selected backend, limits and any optional extensions."""
    c = Check("CM-DEL-002")
    p = DOCS / "USER_GUIDE.md"
    if not c.req(p.exists(), "docs/USER_GUIDE.md missing") or not c.req(CM is not None, "cminorcc not built"):
        return c
    secs = md_sections(read(p))
    need = {"grammar": r"grammar", "exclusions": r"exclu", "flags": r"flag|option", "exit": r"exit code",
            "env": r"reference environment", "backend": r"backend", "limits": r"limit", "ext": r"optional extension"}
    body = {k: find_section(secs, pat) for k, pat in need.items()}
    for k, v in body.items():
        c.req(v is not None, f"USER_GUIDE.md: no section matching /{need[k]}/")
    if body["grammar"]:
        for nt in GRAMMAR_NT:
            c.req(re.search(rf"^\s*{nt}\s*=", body["grammar"], re.M) is not None, f"grammar: production {nt} missing")
        for t in GRAMMAR_TOKENS:
            c.req(t in body["grammar"], f"grammar: terminal {t} missing")
    caps = capabilities()
    if body["exclusions"]:
        items = [x for x in re.split(r"[;\s]+", caps.get("excluded", "")) if x]
        for it in items:
            c.req(it.lower() in body["exclusions"].lower(), f"exclusion '{it}' (from --capabilities) not in guide")
    if body["flags"]:
        for f in help_flags():
            c.req(re.search(rf"`[^`]*{re.escape(f)}(?![\w-])[^`]*`", body["flags"]) is not None,
                  f"driver flag {f} (from --help) not documented")
    if body["exit"]:
        for name, val in exit_codes().items():
            c.req(re.search(rf"^\|\s*{val}\s*\|", body["exit"], re.M) is not None, f"exit code {val} ({name}) not in table")
    if body["env"]:
        c.req("x86_64-pc-linux-gnu" in body["env"] and "Linux" in body["env"], "reference environment lacks Linux x86_64-pc-linux-gnu")
    if body["backend"]:
        for t in ("llc", "-O0", "-mtriple=x86_64-pc-linux-gnu", "-filetype=asm", "--backend=llvm"):
            c.req(t in body["backend"], f"selected backend section lacks {t}")
    if body["limits"]:
        for k, v in caps.items():
            if k.startswith("max_"):
                c.req(re.search(rf"{k}\b.*\b{v}\b", body["limits"]) is not None, f"limit {k}={v} (from --capabilities) not documented")
    if body["ext"]:
        opt = caps.get("optional_extensions", "")
        names = [x.split("(")[0].strip() for x in opt.split(";") if x.strip() and x.strip() != "none"]
        for tok in names + re.findall(r"--?[A-Za-z][\w=-]*", opt) + caps.get("languages", "").split():
            c.req(tok in body["ext"], f"optional extension '{tok}' (from --capabilities) not documented")
    c.note(f"guide checked against live --help ({len(help_flags())} flags), --capabilities, driver.h exit codes "
           f"{sorted(exit_codes().values())}, SRS Appendix A ({len(GRAMMAR_NT)} productions)")
    return c


# ----------------------------------------------------------------------------- CM-DEL-003
def check_del_003() -> Check:
    """CM-DEL-003: Submit a developer report explaining lexer/token model, grammar/AST, scopes and semantic
    checks, student IR design, conversion to backend IL, native backend integration, error strategy, and
    major implementation decisions with code pointers."""
    c = Check("CM-DEL-003")
    p = DOCS / "DEVELOPER_REPORT.md"
    if not c.req(p.exists(), "docs/DEVELOPER_REPORT.md missing"):
        return c
    text = read(p)
    secs = md_sections(text)
    topics = {"lexer/token model": r"lexer|token", "grammar/AST": r"grammar|ast", "scopes and semantic checks": r"scope|semantic",
              "student IR design": r"student ir|\bir\b", "conversion to backend IL": r"lowering|backend il",
              "native backend integration": r"native backend|backend integration", "error strategy": r"error",
              "major implementation decisions": r"decision", "tests": r"test"}
    for what, pat in topics.items():
        b = find_section(secs, pat)
        c.req(b is not None and len(b.strip()) >= 80, f"developer report: no substantive section on {what}")
    src_dir = ROOT / "compiler" / "src"
    core = sorted(p.name for p in src_dir.iterdir() if p.is_file() and p.suffix in (".c", ".l", ".y"))
    for f in core:
        c.req(f in text, f"source file {f} never referenced (code pointer)")
    # Every file:function pointer must exist.
    ptrs = re.findall(r"`([\w/.-]+\.(?:c|h|l|y|py|sh)):([A-Za-z_]\w*)(?:\(\))?`", text)
    c.req(len(ptrs) >= 15, f"only {len(ptrs)} file:function code pointers (need >= 15)")
    for f, fn in ptrs:
        cands = [ROOT / f] if "/" in f else list(ROOT.glob(f"compiler/**/{f}")) + list(ROOT.glob(f"tests/{f}")) + list(ROOT.glob(f"scripts/{f}"))
        cands = [x for x in cands if x.exists()]
        if not c.req(bool(cands), f"code pointer {f}:{fn}: file not found"):
            continue
        c.req(any(re.search(rf"\b{re.escape(fn)}\b", read(x)) for x in cands), f"code pointer {f}:{fn}: symbol not found")
    for f in set(re.findall(r"`((?:compiler|tests|scripts|docs)/[\w/.-]+)`", text)):
        c.req((ROOT / f).exists(), f"referenced path {f} does not exist")
    c.note(f"{len(topics)} required topics, {len(core)} source files referenced, {len(ptrs)} file:function pointers resolve")
    return c


# ----------------------------------------------------------------------------- CM-DEL-005
def check_del_005() -> Check:
    """CM-DEL-005: Submit test results and requirement traceability ledger; list reused packages, licenses, and
    assistance under the applicable academic-integrity policy. Every student team must be able to explain
    its compulsory components."""
    c = Check("CM-DEL-005")
    tr = DOCS / "test_results.md"
    c.req(tr.exists() and re.search(r"PASS\s*=\s*\d+", read(tr)) and re.search(r"FAIL\s*=\s*0", read(tr)),
          "docs/test_results.md missing or does not report PASS=n FAIL=0")
    led = ROOT / "outputs" / "verification" / "test_ledger.json"
    if c.req(led.exists(), "outputs/verification/test_ledger.json (per-test results) missing"):
        L = json.loads(read(led))
        c.req(len(L) > 0 and all(x.get("status") == "PASS" for x in L), "per-test ledger has non-PASS entries")
    c.req((DOCS / "requirement_traceability.csv").exists() and (DOCS / "TRACEABILITY.md").exists(), "traceability ledger missing")
    for dep, label in (("EXT-009", "reused packages, licenses and assistance (EXT-009 check)"),):
        r = RESULTS.get(dep)
        c.req(r is not None and r[0] == "PASS", f"{label} must PASS")
    vg = DOCS / "viva_guide.md"
    if c.req(vg.exists(), "docs/viva_guide.md (component walkthrough) missing"):
        t = read(vg)
        for comp in ("lexer", "parser", "semantic", "ir_builder", "llvm_lowering", "backend", "diagnostics", "driver"):
            c.req(comp in t.lower(), f"viva guide does not cover component '{comp}'")
        # CM-VER-006 walkthrough script: every SRS requirement family and the one-command verification.
        ids = [l.strip() for l in read(ROOT / "tests" / "srs_ids.txt").splitlines() if l.strip() and not l.startswith("#")]
        fams = sorted({re.sub(r"-\d{3}$", "", i) for i in ids})
        for fam in fams:
            c.req(re.search(rf"\b{re.escape(fam)}\b", t) is not None, f"viva walkthrough does not cover requirement family {fam}")
        c.req("full_verify" in t and "srs_conformance_checks.py" in t,
              "viva walkthrough does not reference the one-command clean build + suite (scripts/full_verify*)")
    c.note("test_results.md + test_ledger.json + traceability ledger + licenses/assistance + component walkthrough present")
    return c


# ----------------------------------------------------------------------------- CM-VER-001
PIPELINE_STEPS = {  # descriptive test_id tokens -> the automated step that runs them
    "demo": ("scripts/full_verify_linux.sh", "step demo"),
    "build": ("scripts/full_verify_linux.sh", "step build"),
    "cminor_golden": ("scripts/full_verify_linux.sh", "step cminor_golden"),
    "suite": ("scripts/full_verify_linux.sh", "step suite_cminor"),
    "build (docker_verify.sh)": ("scripts/docker_verify.sh", "make"),
    "clean build + suite": ("scripts/full_verify_linux.sh", "step suite_cminor"),
    "clean checkout build": ("scripts/full_verify_linux.sh", "step build"),
    "docker run --network none: make + run_tests.py": ("scripts/full_verify.ps1", "--network"),
    "ubuntu_asan_verify.sh": ("scripts/ubuntu_asan_verify.sh", "run_tests.py"),
}
NON_AUTOMATED = {"code inspection", "document review", "process", "doc"}
SPECIAL_PATHS = {"all", "repository"}


def resolve_paths(field: str) -> list[str]:
    missing, prev = [], None
    for part in [x.strip() for x in field.split(";") if x.strip()]:
        if part in SPECIAL_PATHS:
            continue
        cands = [ROOT / part]
        if prev is not None:
            d = prev
            while True:
                cands.append(d / part)
                if d == ROOT:
                    break
                d = d.parent
        hit = next((x for x in cands if glob.glob(str(x))), None)
        if hit is None:
            missing.append(part)
        else:
            prev = Path(glob.glob(str(hit))[0])
            prev = prev if prev.is_dir() else prev.parent
    return missing


def ledger_match(token: str, names: dict[str, str]) -> list[str]:
    m = re.fullmatch(r"(\w+?)_(\d+)-(\d+)", token)
    if m:
        w = len(m.group(2))
        return [f"{m.group(1)}_{i:0{w}d}" for i in range(int(m.group(2)), int(m.group(3)) + 1)]
    if any(ch in token for ch in "*?["):
        return [n for n in names if fnmatch.fnmatchcase(n, token)]
    return [token] if token in names else []


def check_ver_001(ledger_path: str) -> Check:
    """CM-VER-001: Each compulsory requirement ID shall have a traceability record with one or more
    tests/inspection checks, expected result, observed result and evidence. No untested compulsory
    requirement can be marked complete."""
    c = Check("CM-VER-001")
    ids_file = ROOT / "tests" / "srs_ids.txt"
    lines = read(ids_file).splitlines()
    want = [l.strip() for l in lines if l.strip() and not l.startswith("#")]
    sha = next((l.split(":", 1)[1].strip() for l in lines if l.startswith("# srs_sha256:")), "")
    pdf = ROOT / "C_Minor_Compiler_SRS_v1_0.pdf"
    if pdf.exists():
        c.req(hashlib.sha256(pdf.read_bytes()).hexdigest() == sha,
              "SRS PDF changed since tests/srs_ids.txt was generated: run --regen-srs-ids")
    c.req(len(want) == 98 and len(set(want)) == 98, f"tests/srs_ids.txt has {len(want)} IDs (SRS v1.0 has 98)")
    rows = list(csv.DictReader((ROOT / "docs" / "requirement_traceability.csv").open(encoding="utf-8", newline="")))
    by_id: dict[str, list[dict]] = {}
    for r in rows:
        by_id.setdefault(r["requirement_id"], []).append(r)
    for rid in want:
        c.req(rid in by_id, f"{rid}: no traceability record")
        c.req(len(by_id.get(rid, [])) <= 1, f"{rid}: duplicate records")
    for rid in by_id:
        if rid not in want:
            c.req(not re.fullmatch(r"[A-Z-]+-\d{3}", rid), f"{rid}: row looks like an SRS ID but is not compulsory in SRS v1.0")
    names: dict[str, str] = {}
    lp = Path(ledger_path)
    if c.req(lp.exists(), f"test ledger {lp} missing (run tests/run_tests.py)"):
        names = {x["id"]: x["status"] for x in json.loads(read(lp))}
    corpus = []
    for base in ("compiler", "scripts", "tests"):
        for f in (ROOT / base).rglob("*"):
            if f.is_file() and f.suffix in (".c", ".h", ".l", ".y", ".py", ".sh", ".ps1", ""):
                corpus.append(read(f))
    corpus.extend(read(ROOT / f) for f in ("Makefile", "Dockerfile") if (ROOT / f).exists())
    corpus_text = "\n".join(corpus)
    counts: dict[str, int] = {}
    for rid in want:
        r = (by_id.get(rid) or [None])[0]
        if r is None:
            continue
        st = r["status"]
        counts[st] = counts.get(st, 0) + 1
        for col in ("implementation_file", "implementation_reference", "test_id", "expected_result", "actual_result", "evidence_path"):
            c.req(bool(r[col].strip()), f"{rid}: empty {col}")
        for m in resolve_paths(r["implementation_file"]):
            c.req(False, f"{rid}: implementation_file {m} does not exist")
        # Name-level references (functions, macros, variables) must exist in the code base.
        for name in re.findall(r"(?<![\w*])([A-Za-z_][A-Za-z0-9]*_[A-Za-z0-9_]*)(?![\w*])", r["implementation_reference"]):
            c.req(re.search(rf"\b{re.escape(name)}\b", corpus_text) is not None,
                  f"{rid}: implementation_reference names '{name}', which does not exist in compiler/, scripts/ or tests/")
        for m in resolve_paths(r["evidence_path"]):
            c.req(False, f"{rid}: evidence_path {m} does not exist")
        c.req(st in ("VERIFIED", "TEAM_PENDING"), f"{rid}: status {st} (compulsory rows must be VERIFIED or TEAM_PENDING)")
        automated = 0
        for tok in [t.strip() for t in r["test_id"].split(";") if t.strip()]:
            if tok.startswith("srs_conformance:"):
                ref = tok.split(":", 1)[1]
                c.req(ref in CHECK_IDS, f"{rid}: unknown conformance check {tok}")
                res = RESULTS.get(ref)
                if ref != "CM-VER-001":
                    c.req(res is None or res[0] == "PASS", f"{rid}: {tok} did not PASS in this run")
                automated += 1
            elif tok in PIPELINE_STEPS:
                f, needle = PIPELINE_STEPS[tok]
                c.req((ROOT / f).exists() and needle in read(ROOT / f), f"{rid}: pipeline step '{tok}' not found in {f}")
                automated += 1
            elif tok in NON_AUTOMATED:
                continue
            else:
                hits = ledger_match(tok, names)
                if c.req(bool(hits), f"{rid}: test_id '{tok}' matches no test in {lp.name}"):
                    bad = [h for h in hits if names.get(h) != "PASS"]
                    c.req(not bad, f"{rid}: {tok} has non-PASS/missing tests {bad[:3]}")
                    automated += 1
        if st == "VERIFIED":
            c.req(automated > 0, f"{rid}: VERIFIED without any automated test (untested requirement marked complete)")
            c.req(r["actual_result"].startswith("PASS"), f"{rid}: VERIFIED but actual_result is '{r['actual_result']}'")
    c.note(f"{len(want)} SRS IDs (sha256-pinned to the PDF) == ledger compulsory rows; statuses {counts}; "
           f"test_ids resolved against {lp.name} ({len(names)} tests)")
    return c


# ----------------------------------------------------------------------------- main
def regen_ids(txt: str) -> int:
    t = Path(txt).read_text(encoding="utf-8", errors="replace")
    ids = re.findall(r"^([A-Z][A-Z-]*-\d{3}) COMPULSORY", t, re.M)
    pdf = ROOT / "C_Minor_Compiler_SRS_v1_0.pdf"
    sha = hashlib.sha256(pdf.read_bytes()).hexdigest()
    out = ROOT / "tests" / "srs_ids.txt"
    hdr = ("# Compulsory requirement IDs of C_Minor_Compiler_SRS_v1_0.pdf (one per line, document order).\n"
           "# Generated from the PDF text (pdftotext -layout) by matching lines '<ID> COMPULSORY'.\n"
           f"# srs_sha256: {sha}\n"
           "# Checked by scripts/srs_conformance_checks.py (CM-VER-001); regenerate with --regen-srs-ids <pdftotext output>.\n")
    out.write_text(hdr + "\n".join(ids) + "\n", encoding="utf-8", newline="\n")
    print(f"wrote {len(ids)} IDs to {out}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--ledger", default=str(ROOT / "outputs" / "verification" / "test_ledger.json"))
    ap.add_argument("--probe-manifest", default=None)
    ap.add_argument("--only", default="")
    ap.add_argument("--out", default=None, help="also write the report to this file")
    ap.add_argument("--regen-srs-ids", default=None, metavar="SRS_TXT")
    a = ap.parse_args()
    if a.regen_srs_ids:
        return regen_ids(a.regen_srs_ids)
    only = [x.strip() for x in a.only.split(",") if x.strip()] or CHECK_IDS
    runners = {
        "EXT-005": check_ext_005, "EXT-009": check_ext_009, "CM-VER-005": lambda: check_ver_005(a.probe_manifest),
        "CM-SEM-007": check_sem_007, "CM-DEL-001": check_del_001, "CM-DEL-002": check_del_002,
        "CM-DEL-003": check_del_003, "CM-DEL-005": check_del_005, "CM-VER-001": lambda: check_ver_001(a.ledger),
    }
    order = ["EXT-005", "EXT-009", "CM-VER-005", "CM-SEM-007", "CM-DEL-001", "CM-DEL-002", "CM-DEL-003", "CM-DEL-005", "CM-VER-001"]
    report = [f"srs_conformance_checks: cminorcc={CM} platform={sys.platform}"]
    for rid in order:
        if rid not in only:
            continue
        try:
            ch = runners[rid]()
        except Exception as e:  # a crashing check is a failing check
            ch = Check(rid)
            ch.req(False, f"check crashed: {type(e).__name__}: {e}")
        status = "FAIL" if ch.fail else "PASS"
        summary = ch.fail[0] if ch.fail else (ch.info[-1] if ch.info else "")
        RESULTS[rid] = (status, summary)
        report.append(f"{status} {rid} {summary}")
        for x in ch.fail[1:25]:
            report.append(f"    fail: {x}")
        if len(ch.fail) > 25:
            report.append(f"    ... {len(ch.fail) - 25} more failures")
        for x in ch.info:
            report.append(f"    info: {x}")
    nf = sum(1 for v in RESULTS.values() if v[0] == "FAIL")
    report.append(f"SUMMARY srs_conformance PASS={len(RESULTS) - nf} FAIL={nf}")
    text = "\n".join(report) + "\n"
    sys.stdout.write(text)
    if a.out:
        Path(a.out).parent.mkdir(parents=True, exist_ok=True)
        Path(a.out).write_text(text, encoding="utf-8", newline="\n")
    return 1 if nf else 0


if __name__ == "__main__":
    raise SystemExit(main())
