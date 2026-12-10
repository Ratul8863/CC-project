# C Minor Compiler (`cminorcc`)

University **Compiler Construction** course project implementing a student-owned compiler for the course-defined **C Minor** language, per `C_Minor_Compiler_SRS_v1_0.pdf`.

## Technology stack (compulsory)

| Stage | Technology |
|-------|------------|
| Implementation | **C11** |
| Lexer | GNU Flex (`compiler/src/lexer.l`) + handwritten SRS lexer (`lexer_support.c`) |
| Parser | GNU Bison (`compiler/src/parser.y`) + recursive-descent default (`parser_rd.c`) |
| AST / semantics / IR / lowering | C |
| Student IR | Three-Address Code |
| Native backend | LLVM `llc` |
| Assemble / link | GCC (on generated `.s` / `.o` only) |
| Build | GNU Make |
| Tests | Python 3 (invokes real `cminorcc`) |
| Target | Linux x86-64, System V AMD64, ELF |

> An earlier Python prototype is preserved under `_archive_python_cminorcc/` and is **not** the submission compiler.

## Pipeline

```text
.cm/.c → tokens → AST → semantic + symbols → student TAC IR → LLVM .ll → llc → .s → gcc → .o → exe
```

## Build

**Linux / WSL2 (required for acceptance assembly + execution):**

```bash
sudo apt install -y build-essential flex bison llvm gcc python3 make
cd project
make
./cminorcc --version
```

**Windows (frontend only; MinGW):**

```bat
cd project\compiler
gcc -std=c11 -Iinclude -c src\*.c -o ...   REM or use existing cminorcc.exe
```

A prebuilt `cminorcc.exe` may exist after a MinGW link for `--check` / dumps / `.ll` emission. Producing `.s` and running the executable requires Linux + `llc`.

## CLI

```bash
./cminorcc examples/complete_demo.cm -o out.s
./cminorcc --check examples/basic.cm
./cminorcc --dump-tokens|--dump-ast|--dump-symbols|--dump-ir examples/basic.cm
./cminorcc --emit-backend-ir examples/basic.cm -o out.ll
./cminorcc --capabilities
./cminorcc --help
./cminorcc --version
```

Exit codes: `0` success, `1` compile/backend error, `2` bad CLI.

## Tests

```bash
make test
# or
python3 tests/run_tests.py
```

Latest observed (2026-12-10): **PASS=232 FAIL=0** on Alpine (clean) and Ubuntu 24.04 (ASan/UBSan). See `docs/test_results.md` and `docs/implementation_status.md`.

## Documentation

See `docs/` for architecture, user guide, developer report, IR spec, traceability, viva guide, web integration contract, and AI-assistance disclosure.

## Labs

Prior labs under `labs/` and `sec_59_*` were **not** modified. They informed Flex/Bison/AST style only; C Minor grammar follows the SRS, not lab_04’s smaller subset.

## C Minor Compiler Studio (optional web layer)

Local academic IDE around the existing CLI. Does **not** replace `cminorcc`.

```powershell
cd project
docker compose build
docker compose up
```

- UI: http://127.0.0.1:5173  
- API: http://127.0.0.1:3001/api/health  

Docs: `docs/docker_setup.md`, `docs/api_reference.md`, `docs/web_architecture.md`, `docs/security_model.md`.

Trusted localhost demo only — not a public sandbox.
