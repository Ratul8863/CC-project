# Architecture overview

`cminorcc` has two language modes behind one driver. **C Minor** (SRS v1.0 baseline) is the default. **Extended C** (`--lang=c17`) is opt-in and uses a separate front end. The C Minor stages never run in Extended C mode, so baseline output stays byte-identical.

```mermaid
flowchart TB
  subgraph UI["React frontend (frontend/)"]
    ED[Monaco editor + language selector] --> API
    IN[stdin panel] --> API
    OUT[Output console / stage tabs]
  end

  subgraph BE["Studio backend (backend/, Express :3001)"]
    API[REST /api/compiler/*] --> SVC[compilerService.js]
    SVC --> SBX{executor}
    SBX -->|docker| JOB["per-job container cminor-runner:local<br/>--network none, memory/CPU/PID limits,<br/>read-only root, non-root, cmrun supervisor"]
    SBX -->|remote| AGENT["runner sidecar (docker compose service runner)<br/>job agent: per-step fresh dir + pool uid,<br/>cmrun limits, internal network, read-only root"]
    SBX -->|local| HOST[host toolchain<br/>user programs only with ALLOW_UNSANDBOXED_RUN=1]
    SVC --> PARSE[stage-dump parsers<br/>tokens / AST / symbols / IR+CFG /<br/>optimized IR (c17) / diagnostics]
    PARSE --> OUT
  end

  JOB --> DRV
  AGENT --> DRV
  HOST --> DRV

  subgraph CC["cminorcc (compiler/)"]
    DRV["driver.c<br/>--lang=cminor (default) | c17"]
    subgraph CM["C Minor SRS pipeline"]
      L1["lexer.l + parser.y (Flex/Bison)<br/>or lexer_support.c + parser_rd.c (Windows fallback)"] --> S1[semantic.c]
      S1 --> I1["ir_builder.c: i32 student TAC IR<br/>ir.c: ir_validate"]
      I1 --> LL1[llvm_lowering.c]
    end
    subgraph C17["Extended C17 pipeline (src/c17/)"]
      L2[c17_lex.c lexer] --> P2["c17_pp.c preprocessor<br/>+ c17_headers.c bundled headers"]
      P2 --> PA2[c17_parse.c parser]
      PA2 --> S2[c17_sema.c types / conversions / checks]
      S2 --> I2["c17_ir.c typed student IR + validate"]
      I2 --> LL2[c17_llvm.c]
      I2 -->|"optional: --opt / -O1"| OPT2["c17_opt.c optimizer<br/>(--dump-opt-ir shows its output)"]
      OPT2 --> LL2
    end
    DRV --> L1
    DRV --> L2
    LL1 --> BK
    LL2 --> BK
    BK["backend.c: llc -O0 -filetype=asm → .s<br/>(process.c: argv-based spawn, no shell)"]
    DIAG[diagnostics.c / source.c — shared]
  end

  BK --> LINK["gcc / clang: assemble + link .s only<br/>(-lm for c17) → executable"]
  LINK --> RUN[program run with stdin → stdout/stderr/exit]
```

## Shared and separate parts

| Component | C Minor | Extended C17 |
|-----------|---------|--------------|
| Driver, diagnostics, source loading, `llc` backend, process spawning | shared | shared |
| Lexer | Flex `lexer.l` (Linux) / `lexer_support.c` (Windows) | `c17_lex.c` |
| Preprocessor | rejected (CM-LEX-005) | `c17_pp.c` + bundled headers |
| Parser | Bison `parser.y` / `parser_rd.c` | `c17_parse.c` (handwritten recursive descent) |
| Semantic analysis | `semantic.c` | `c17_sema.c` |
| Student IR | `ir.h` i32 TAC | `c17_ir.c` typed TAC (i8…i64, float, double, ptr) |
| Optimizer | none (not part of the SRS baseline; `--opt`/`--dump-opt-ir` exit 2) | `c17_opt.c`, only with `--opt` / `-O1` |
| LLVM lowering | `llvm_lowering.c` | `c17_llvm.c` |
| Runtime library | none (EXT-010) | real system libc (musl in the runner image; UCRT on native Windows) |

GCC/Clang only assemble and link the `.s` that `llc` produces from student-generated LLVM IR. They never compile the user's `.c`/`.cm` source.

## Stage dumps (both modes)

`--dump-tokens`, `--dump-ast`, `--dump-symbols`, `--dump-ir` and `--emit-backend-ir` print the same line formats in both modes, so the Studio's parsers and tabs work for both. Extended C adds symbol kinds `global`, `typedef` and `enumconst`.

Extended C also has `--dump-opt-ir`, which prints the optimized student IR with a pass-statistics header (`# pass <name>: N`, `# instructions: A -> B`, `# iterations: N`).

## Optimizer (Extended C only)

C17 pipeline: lexer → preprocessor → parser → sema → student IR → [optional optimizer, `--opt` / `-O1`] → LLVM IR → `llc` → asm → link. The optimizer (`compiler/src/c17/c17_opt.c`) rewrites the typed student IR before LLVM lowering: constant folding, constant/copy propagation, local CSE, strength reduction, integer algebraic simplification, dead-code/dead-store/dead-alloca elimination, branch folding and unreachable-block elimination. See [c17_mode.md](c17_mode.md).

C Minor has no optimizer: optimization is not part of the SRS v1.0 baseline, and `--opt`, `-O1` and `--dump-opt-ir` are rejected with exit 2 in C Minor mode.

In the Studio, C17 jobs run `cminorcc --lang=c17 --dump-opt-ir` and show the result in the **Optimized IR** tab (`optimizedIr` in the job result, see [api_reference.md](api_reference.md)). The program that the Studio compiles and runs is still built **without** `--opt`.

## Executors

`compilerService.js` sends every toolchain step and the program run through one executor, chosen by `CMINOR_EXECUTOR` (`backend/src/config/index.js`, `backend/src/compiler/sandbox.js`):

| Executor | Where the step runs |
|----------|---------------------|
| `docker` | A throwaway per-job container from `cminor-runner:local` (`--network none`, memory/CPU/PID limits, read-only root, non-root, `cmrun` supervisor). |
| `remote` | The runner sidecar used by `docker-compose.yml`: each step is POSTed to the job agent (`scripts/sandbox/runner_agent.mjs`, default `CMINOR_RUNNER_URL=http://runner:8080`) with the job's files. The agent runs it in a fresh directory under a per-request uid with `cmrun` limits. The runner has no network egress and a read-only root. The Studio container needs no Docker socket. |
| `local` | The host toolchain. User programs run only when `ALLOW_UNSANDBOXED_RUN=1`. |

`auto` (the default) picks `docker` when the Docker daemon answers at startup, else `local`; `remote` is only used when set explicitly. See [deployment.md](deployment.md) and [security_model.md](security_model.md).
