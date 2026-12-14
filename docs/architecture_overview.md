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
    SBX -->|local| HOST[host toolchain<br/>user programs only with ALLOW_UNSANDBOXED_RUN=1]
    SVC --> PARSE[stage-dump parsers<br/>tokens / AST / symbols / IR+CFG / diagnostics]
    PARSE --> OUT
  end

  JOB --> DRV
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
| LLVM lowering | `llvm_lowering.c` | `c17_llvm.c` |
| Runtime library | none (EXT-010) | real system libc (musl in the runner image; UCRT on native Windows) |

GCC/Clang only assemble and link the `.s` that `llc` produces from student-generated LLVM IR. They never compile the user's `.c`/`.cm` source.

## Stage dumps (both modes)

`--dump-tokens`, `--dump-ast`, `--dump-symbols`, `--dump-ir` and `--emit-backend-ir` print the same line formats in both modes, so the Studio's parsers and tabs work for both. Extended C adds symbol kinds `global`, `typedef` and `enumconst`.

Code optimization (the fifth conceptual phase) is **not implemented yet**: there is no optimized-IR stage.
