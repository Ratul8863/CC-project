# Architecture

## Stages

1. **Source load** (`source.c`) — entire file ≤ 32 KiB.
2. **Lexical analysis** (`lexer_support.c` / `lexer.l`) — tokens with locations.
3. **Syntax analysis** (`parser_rd.c` / `parser.y`) — AST (`ast.h`).
4. **Semantic analysis** (`semantic.c` + `scope.c` + `symbol_table.c`).
5. **Student IR** (`ir_builder.c`) — three-address code, explicit CFG.
6. **LLVM lowering** (`llvm_lowering.c`) — textual `.ll`.
7. **Backend** (`backend.c`) — `llc` → `.s` (Linux).
8. **Driver** (`driver.c`) — CLI orchestration.

## Module rules

- Diagnostics centralized in `diagnostics.c`.
- No circular dependencies: AST ← semantic ← IR ← LLVM ← backend; driver sits on top.
- Generated Flex/Bison outputs go under `compiler/generated/`.
- Default link uses handwritten lexer + RD parser so the project builds without Flex/Bison installed; Flex/Bison sources remain compulsory artifacts for Linux builds (`make -C compiler flex-bison`).
