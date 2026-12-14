# C Minor Compiler (`cminorcc`)

Student-owned compiler for the course-defined **C Minor** language, per [`C_Minor_Compiler_SRS_v1_0.pdf`](C_Minor_Compiler_SRS_v1_0.pdf).

It has two language modes (see [Two language modes](#two-language-modes)):

- **C Minor** (default): the strict SRS v1.0 baseline. No optimizer, by design.
- **Extended C** (`--lang=c17`, opt-in): a broader C17 subset with a preprocessor, bundled headers, real libc I/O and an optional student IR optimizer (`--opt` / `-O1`).

The optional **Compiler Studio** (web IDE) runs every job through an executor: `docker` (per-job container), `remote` (runner sidecar, used by `docker compose`) or `local`. See [`docs/deployment.md`](docs/deployment.md).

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

Extended C (`--lang=c17`) adds a preprocessor before parsing and an optional optimizer between the student IR and LLVM lowering:

```text
.c → lexer → preprocessor → parser → sema → typed student IR → [optimizer, --opt only] → LLVM .ll → llc → .s → link (-lm)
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

# Extended C (opt-in)
./cminorcc --lang=c17 prog.c -o prog.s          # then: gcc -no-pie prog.s -o prog -lm
./cminorcc --lang=c17 --opt prog.c -o prog.s    # same, with the optimizer (-O1 is an alias)
./cminorcc --lang=c17 --dump-opt-ir prog.c      # optimized student IR + pass statistics
```

`--opt`, `-O1` and `--dump-opt-ir` require `--lang=c17`; in C Minor mode they exit 2.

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

One-command clean build + full verification (Linux reference build in Docker, suite, SRS probe, demo,
C Minor golden outputs, SRS conformance checks):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\full_verify.ps1 -Skip unit,api   # Windows host with Docker
```

```bash
python3 scripts/srs_conformance_checks.py   # EXT-005, EXT-009, CM-SEM-007, CM-VER-001/005, CM-DEL-001/002/003/005
```

Latest observed (2026-12-10): **PASS=232 FAIL=0** on Alpine (clean) and Ubuntu 24.04 (ASan/UBSan).

> **Update (2026-12-15):** the 232 figure above is historical (before the suite grew). Current numbers: C Minor suite **275/275** (303 total in `tests/run_tests.py` including the C17 cases), C17 runner `tests/run_c17_tests.py` **65/65** (including the `--opt` reruns), SRS probe `scripts/srs_probe.py` **226/226**, C Minor goldens **180/180** byte-identical. The final figures and their provenance are in [`docs/final_report.md`](docs/final_report.md) and [`docs/test_results.md`](docs/test_results.md). The Ubuntu ASan/UBSan run has not been repeated since 2026-12-10.

```bash
python3 tests/run_c17_tests.py      # Extended C programs, negatives, --opt reruns, optimizer IR checks
python3 scripts/srs_probe.py        # independent SRS probe
```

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
| [`docs/final_delivery_report.md`](docs/final_delivery_report.md) | Delivery summary (2026-12-10) |
| [`docs/final_report.md`](docs/final_report.md) | Final report and current verification numbers |
| [`docs/c17_mode.md`](docs/c17_mode.md) | Extended C mode and optimizer |
| [`docs/deployment.md`](docs/deployment.md) | Studio deployment, executors, environment variables |

## Labs

Prior labs under `../labs/` and `../sec_59_*` were **not** modified for the compiler. They informed Flex/Bison/AST style only; C Minor grammar follows the **SRS**, not lab_04’s smaller subset.

## Two language modes

- **C Minor (default, `--lang=cminor`)**: the SRS v1.0 baseline described above. It is unchanged by the extension.
- **Extended C (`--lang=c17`, opt-in)**: a separate student-written front end in `compiler/src/c17/` for a broader C17 subset. It has a preprocessor, bundled standard headers and real libc I/O (`printf`/`scanf`/…). It shares the driver, diagnostics and `llc` backend. This mode is not a claim of ISO C17 conformance.
- **Optimizer (Extended C only)**: `--opt` / `-O1` runs `compiler/src/c17/c17_opt.c` on the typed student IR (constant folding and propagation, copy propagation, local CSE, strength reduction, integer algebraic simplification, dead-code/dead-store elimination, branch folding, unreachable-block elimination). `--dump-opt-ir` prints the result with pass statistics. C Minor has no optimizer because optimization is not in the SRS baseline.

Docs: [`docs/c17_mode.md`](docs/c17_mode.md), [`docs/feature_matrix.md`](docs/feature_matrix.md), [`docs/architecture_overview.md`](docs/architecture_overview.md), [`docs/deployment.md`](docs/deployment.md).

## C Minor Compiler Studio (optional)

Local academic IDE around the existing CLI. Does **not** replace `cminorcc`.

```powershell
docker compose build
docker compose up
```

- UI: http://127.0.0.1:5173  
- API: http://127.0.0.1:3001/api/health  

The Studio has a language selector (C Minor / Extended C), a stdin panel and stage tabs (tokens, AST, symbols, student IR, CFG, LLVM IR, assembly). For Extended C it adds an **Optimized IR** tab (from `--dump-opt-ir`); the program itself is built without `--opt`.

Executors (`CMINOR_EXECUTOR`):

| Value | Behaviour |
|-------|-----------|
| `remote` | Used by `docker compose`: the `studio` container sends every step to the `runner` sidecar (per-step uid, `cmrun` limits, no network egress, read-only root). No Docker socket in the web container. |
| `docker` | Backend on the host: each job runs in a throwaway `cminor-runner:local` container (`--network none`, memory/CPU/PID limits, read-only root, non-root). |
| `local` | Host toolchain; user programs run only with `ALLOW_UNSANDBOXED_RUN=1`. |
| `auto` (default) | `docker` if the Docker daemon answers, else `local`. |

Docs: [`docs/deployment.md`](docs/deployment.md), [`docs/docker_setup.md`](docs/docker_setup.md), [`docs/api_reference.md`](docs/api_reference.md), [`docs/web_architecture.md`](docs/web_architecture.md), [`docs/security_model.md`](docs/security_model.md).

Trusted localhost demo only — not a public sandbox.
