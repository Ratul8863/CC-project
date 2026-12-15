# Viva guide: live acceptance walkthrough (CM-VER-006)

CM-VER-006 requires a clean build, all compulsory requirements and tests passing, assembly/object/
executable and source-to-output evidence, documentation, and a **student-owned implementation
walkthrough**. The automated part is one command (step 1). The walkthrough itself is a human activity:
CM-VER-006 stays `TEAM_PENDING` in the ledger until the team has held it with the instructor.

Plan about 45 minutes. Each step names the requirement area it demonstrates (SRS ID families) and the
file the presenter opens. `scripts/srs_conformance_checks.py` (CM-DEL-005) fails if this guide stops
covering a requirement family or stops referencing the one-command verification.

## 0. Preparation (before the session)

- Windows host with Docker Desktop and the image `cminor-verify:alpine` (`docker build -t cminor-verify:alpine .`),
  or a Linux host with the tools in [`dependency_versions.md`](dependency_versions.md).
- Fresh clone of the repository; no build outputs (`git status` clean, no `cminorcc` binary).
- Open: the SRS PDF, [`requirement_traceability.csv`](requirement_traceability.csv), this guide.

## 1. Clean build + full suite in one command (CM-VER-006, CM-NFR-001, EXT-008, CM-DEL-001)

```powershell
powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1 -Skip unit,api
```

This runs `scripts/full_verify_linux.sh` in `docker run --network none` on a copy of the tree: clean
Flex+Bison build with 0 warnings, `tests/run_tests.py`, `scripts/srs_probe.py`, the demo trace, 180
byte-identical C Minor golden dumps, and `scripts/srs_conformance_checks.py`. Show the summary table:
every row `PASS`. On a Linux host the equivalent is
`make -C compiler USE_FLEX_BISON=1 clean all && python3 tests/run_tests.py && python3 scripts/srs_conformance_checks.py`.

## 2. Scope and toolchain boundaries (CM-SCP, EXT)

1. `./cminorcc --capabilities`: language C Minor 1.0, target `x86_64-pc-linux-gnu`, backend `llvm`
   with the `llc` version, frontend `flex+bison`, limits, exclusions (CM-SCP-005, CM-CLI-004, CM-CG-005).
2. Open `compiler/src/backend.c` at `backend_llc_emit_asm`: the only external tool is `llc -O0`
   (EXT-004/005, CM-CG-006). Show the conformance line `PASS EXT-005`: the IR handed to `llc` is
   byte-identical to `--emit-backend-ir` and the `.s` is unmodified `llc` output.
3. Explain that GCC only assembles/links the generated `.s`/`.o` and never sees `.cm` (EXT-006/007);
   no runtime library is linked (EXT-010). Disclosure: `third_party_licenses.md`,
   `ai_assistance_disclosure.md` (EXT-009); each team member names the parts they own.

## 3. Source to executable trace (CM-SCP-006, CM-DEL-004)

On Linux (or inside the container) run `bash scripts/run_demo.sh` and open each file in `outputs/demo/`
while explaining the stage that produced it, using `examples/complete_demo.cm` (a loop and a call):

| Output | Stage | Presenter opens |
|--------|-------|-----------------|
| `tokens.txt` | lexer | `compiler/src/lexer.l` |
| `ast.txt` | parser / AST | `compiler/src/parser.y`, `compiler/src/ast.c` |
| `symbols.txt` | semantic analysis | `compiler/src/semantic.c`, `scope.c` |
| `student_ir.txt` | student IR | `compiler/src/ir_builder.c` |
| `complete_demo.ll` | LLVM lowering | `compiler/src/llvm_lowering.c` |
| `complete_demo.s`, `.o`, executable | backend + gcc assemble/link | `compiler/src/backend.c`, `process.c` |

`commands.log` lists the exact commands (CM-VER-004); `execution_result.txt` shows exit status 0.

## 4. Language, lexer and grammar (CM-LANG, CM-LEX, CM-SYN)

Live edits of a scratch file `t.cm`, each followed by `./cminorcc --check t.cm; echo $?`:

1. `int main(void) { int x = 0x10; return 0; }` → `UNSUPPORTED_FEATURE` at the literal (CM-LEX-002).
2. `   #include <stdio.h>` on the first line → `UNSUPPORTED_PREPROCESSING_DIRECTIVE` (CM-LEX-005, CM-DIA-003).
3. `int *p;` → `UNSUPPORTED_FEATURE`; `int f(int a,int b,int c,int d,int e,int f,int g)` → seven
   parameters rejected (CM-LANG-001/003).
4. `if (1) int y = 2;` → syntax error (CM-SYN-004); two independent syntax errors are both reported
   (CM-SYN-005). Explain precedence levels in `parser.y` (CM-SYN-001, CM-EXP-002).
5. `./cminorcc --dump-ast examples/b1_precedence.cm`: spans and tree shape (CM-SYN-002/003).

## 5. Semantics, expressions and statements (CM-SEM, CM-EXP, CM-STM)

1. Redeclare a local in the same block → `NAME_ERROR` with a note at the first declaration;
   shadow it in an inner block → accepted (CM-SEM-001/002).
2. `int main(void) { if (1) return 0; }` → `RETURN_ERROR`: the bounded final-return rule, no path proof
   (CM-STM-006, CM-SEM-007). `int x; return x;` is accepted: no definite-initialization proof.
3. `break;` outside a loop → `CONTROL_FLOW_ERROR` (CM-STM-003); `void` value used → `TYPE_ERROR` (CM-SEM-003).
4. Run `examples/short_circuit.cm` and `examples/p_sidefx.cm` natively: `&&`/`||` skip the right side and
   operands evaluate left to right (CM-EXP-005/006); `p_divrem.cm`: truncation toward zero (CM-EXP-004).
5. `examples/mutual_recursion.cm`, `p_sixparams.cm`: recursion and six arguments (CM-STM-004).

## 6. Student IR and code generation (CM-IR, CM-CG)

1. `./cminorcc --dump-ir examples/while_loop.cm`: labels, conditional branches, loop exits (CM-IR-001/003).
   Contrast with `--emit-backend-ir` (CM-IR-004: not renamed LLVM).
2. In `llvm_lowering.c` show `alloca i32`, `icmp` + `zext`, `br i1` (CM-CG-001/002/003).
3. Backend failure: `CMINOR_LLC=/no/such/llc ./cminorcc examples/basic.cm -o keep.s` → `BACKEND_ERROR`,
   exit 1, existing `keep.s` unchanged (CM-CG-007).

## 7. CLI and diagnostics (CM-CLI, CM-DIA)

1. `./cminorcc --check --dump-ast x.cm` → exit 2 `COMMAND_ERROR`; missing file → exit 1; success → 0
   (CM-CLI-005). All flags and exit codes: [`USER_GUIDE.md`](USER_GUIDE.md) (CM-DEL-002).
2. Point at the `path:line:col: error [CATEGORY]` format and the categories in `diagnostics.c`
   (CM-DIA-001/002); bounded recovery (CM-DIA-004).

## 8. Non-functional and verification (CM-NFR, CM-VER)

1. Limits: 16 nested blocks accepted, 17 nested parentheses rejected with `LIMIT_ERROR` (CM-NFR-002).
2. Robustness: the 100 seeded malformed inputs in the suite, no crash or hang (CM-NFR-003);
   determinism: `asm_deterministic`, `reg_dumps_deterministic` (CM-NFR-004); argv-only process spawning
   in `process.c` (CM-NFR-005).
3. Traceability: open `requirement_traceability.csv`; `PASS CM-VER-001` proves all 98 IDs are present
   with resolvable tests and evidence. `PASS CM-VER-005` proves the execution tests are free of signed
   overflow, division by zero, `INT_MIN/-1` and uninitialized reads (CM-VER-002/003/005).

## 9. Deliverables and change control (CM-DEL, CM-CHG)

1. Show `docs/DEVELOPER_REPORT.md` (CM-DEL-003), `docs/test_results.md` and the ledger (CM-DEL-005),
   repository self-contained build (CM-DEL-006).
2. Optional extension: `--lang=c17` is off by default and listed in `--capabilities`; the C Minor golden
   outputs stay byte-identical (CM-CHG-002). Every corrected defect has a `reg_*` case (CM-CHG-003).
   No compulsory requirement was changed without instructor approval (CM-CHG-001, course process).

## 10. Component ownership questions

Each member explains one component without notes: lexer (`lexer.l`), parser and AST (`parser.y`,
`ast.c`), semantic analysis (`semantic.c`, `scope.c`), student IR (`ir_builder.c`), LLVM lowering
(`llvm_lowering.c`), backend (`backend.c`, `process.c`), diagnostics (`diagnostics.c`), driver
(`driver.c`) and the tests (`tests/run_tests.py`). Typical questions:

1. Why a student IR between the AST and LLVM? (semantics are lowered by us; `--dump-ir`).
2. How do `&&`/`||` skip their right operand? (`gen_short_circuit` emits branches.)
3. Why may GCC touch only `.s`/`.o`? (EXT-006; it would otherwise replace our front end.)
4. Why `-O0`? (CM-CG-006; `llc` must not be presented as student optimization.)

After the session record the date and outcome in the CM-VER-006 row of the ledger.
