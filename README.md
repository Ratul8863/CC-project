# C Minor Compiler (`cminorcc`)

Student-owned compiler for the course-defined **C Minor** language, per [`C_Minor_Compiler_SRS_v1_0.pdf`](C_Minor_Compiler_SRS_v1_0.pdf).

> **Clone / agent entrypoint:** start from the **repo root** [`../README.md`](../README.md). If an agent is told **start setup**, that root playbook is authoritative.

## Technology stack (compulsory)

| Stage | Technology |
|-------|------------|
| Implementation | **C11** |
| Lexer | GNU Flex (`compiler/src/lexer.l`) + handwritten support (`lexer_support.c`) |
| Parser | GNU Bison (`compiler/src/parser.y`) + recursive-descent fallback (`parser_rd.c`) |
| AST / semantics / IR / lowering | C |
| Student IR | Three-Address Code (TAC) |
| Native backend | LLVM `llc` |
| Assemble / link | GCC (on generated `.s` / `.o` only) |
| Build | GNU Make |
| Tests | Python 3 (invokes real `cminorcc`) |
| Target | Linux x86-64, System V AMD64, ELF |

An earlier Python prototype is under [`_archive_python_cminorcc/`](_archive_python_cminorcc/) and is **not** the submission compiler.

## Pipeline

```mermaid
flowchart LR
  A[".cm/.c"] --> B["tokens"]
  B --> C["AST"]
  C --> D["semantic + symbols"]
  D --> E["student TAC IR"]
  E --> F["LLVM .ll"]
  F --> G["llc → .s"]
  G --> H["gcc → .o → exe"]
```

```text
.cm/.c → tokens → AST → semantic + symbols → student TAC IR → LLVM .ll → llc → .s → gcc → .o → exe
```

## For agents — setup from this directory

Prefer the root playbook. Condensed form when already inside `project/`:

```bash
# Primary (Windows host or any machine with Docker Desktop)
sh scripts/docker_verify.sh

# Or native Linux
make -C compiler USE_FLEX_BISON=1 -j"$(nproc)"
python3 tests/run_tests.py
bash scripts/run_demo.sh
```

Do **not**: rebuild from scratch, wrap/transpile around a C compiler, invent test evidence, modify `../labs/` or `../sec_59_*`, or install WSL without user approval.

## Build

### Docker (recommended; works from Windows)

```bash
sh scripts/docker_verify.sh
```

Builds image `cminor-verify:alpine`, compiles with Flex+Bison, runs tests + demo. See [`docs/docker_setup.md`](docs/docker_setup.md) and [`docs/dependency_versions.md`](docs/dependency_versions.md).

### Linux / CI host

```bash
sudo apt-get install -y build-essential flex bison llvm clang binutils make python3 file
make -C compiler USE_FLEX_BISON=1
./cminorcc --version
./cminorcc --capabilities
```

Top-level shortcuts (Linux):

```bash
make          # → compiler all
make test     # build + python3 tests/run_tests.py
make demo     # build + scripts/run_demo.sh
make verify   # alias of test
```

### Windows (frontend only; MinGW)

Default Makefile sets `USE_FLEX_BISON=0` (handwritten lexer/RD). Useful for `--check` / dumps / `.ll` emission if MinGW is available. **Producing `.s` and running the executable requires Linux + `llc` (use Docker).**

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

| Exit | Meaning |
|------|---------|
| 0 | Success |
| 1 | Compile / IO / backend error |
| 2 | Invalid CLI |

## Tests

```bash
python3 tests/run_tests.py
# or
make test
```

Latest observed (2026-12-10): **PASS=232 FAIL=0** on Alpine (clean) and Ubuntu 24.04 (ASan/UBSan).

| Evidence | Path |
|----------|------|
| Linux test log | `outputs/verification/test_results_linux.txt` |
| Demo ELF + exit | `outputs/demo/` |
| Status summary | [`docs/implementation_status.md`](docs/implementation_status.md) |
| Test breakdown | [`docs/test_results.md`](docs/test_results.md) |

Optional sanitizer (Ubuntu glibc; blocked on Alpine musl):

```bash
bash scripts/ubuntu_asan_verify.sh
```

## Module map

```mermaid
flowchart TB
  driver["driver.c / main.c"] --> frontend["lexer + parser"]
  frontend --> ast["ast.c"]
  ast --> sem["semantic.c + scope + symbols"]
  sem --> ir["ir_builder.c / ir.c"]
  ir --> llvm["llvm_lowering.c"]
  llvm --> backend["backend.c → llc"]
  diag["diagnostics.c"] -.-> driver
  diag -.-> frontend
  diag -.-> sem
```

Generated Flex/Bison outputs: `compiler/generated/`. Details: [`docs/architecture.md`](docs/architecture.md), [`docs/flex_bison_integration.md`](docs/flex_bison_integration.md).

## Documentation

| Doc | Topic |
|-----|-------|
| [`docs/architecture.md`](docs/architecture.md) | Stages & modules |
| [`docs/USER_GUIDE.md`](docs/USER_GUIDE.md) | Language & CLI |
| [`docs/DEVELOPER_REPORT.md`](docs/DEVELOPER_REPORT.md) | Developer report |
| [`docs/ir_specification.md`](docs/ir_specification.md) | TAC IR |
| [`docs/TRACEABILITY.md`](docs/TRACEABILITY.md) | SRS mapping |
| [`docs/viva_guide.md`](docs/viva_guide.md) | Viva |
| [`docs/known_limitations.md`](docs/known_limitations.md) | Limits |
| [`docs/ai_assistance_disclosure.md`](docs/ai_assistance_disclosure.md) | AI disclosure |
| [`docs/final_delivery_report.md`](docs/final_delivery_report.md) | Delivery summary |

## Labs

Prior labs under `../labs/` and `../sec_59_*` were **not** modified for the compiler. They informed Flex/Bison/AST style only; C Minor grammar follows the **SRS**, not lab_04’s smaller subset.

## Two language modes

- **C Minor (default, `--lang=cminor`)**: the SRS v1.0 baseline described above. It is unchanged by the extension.
- **Extended C (`--lang=c17`, opt-in)**: a separate student-written front end in `compiler/src/c17/` for a broader C17 subset. It has a preprocessor, bundled standard headers and real libc I/O (`printf`/`scanf`/…). It shares the driver, diagnostics and `llc` backend. This mode is not a claim of ISO C17 conformance.

Docs: [`docs/c17_mode.md`](docs/c17_mode.md), [`docs/feature_matrix.md`](docs/feature_matrix.md), [`docs/architecture_overview.md`](docs/architecture_overview.md), [`docs/deployment.md`](docs/deployment.md).

## C Minor Compiler Studio (optional)

Local academic IDE around the existing CLI. Does **not** replace `cminorcc`.

```powershell
docker compose build
docker compose up
```

- UI: http://127.0.0.1:5173  
- API: http://127.0.0.1:3001/api/health  

Docs: [`docs/docker_setup.md`](docs/docker_setup.md), [`docs/api_reference.md`](docs/api_reference.md), [`docs/web_architecture.md`](docs/web_architecture.md), [`docs/security_model.md`](docs/security_model.md).

Trusted localhost demo only — not a public sandbox.
