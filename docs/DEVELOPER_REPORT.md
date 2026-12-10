# Developer report

## Lexer

- **Handwritten** `lexer_support.c` implements full SRS lexical policy (used by default driver).
- **Flex** `lexer.l` mirrors the same rules for Linux Flex builds.
- Tokens retain path, lexeme, line/column; unsupported operators are not split.

## Parser / AST

- **Recursive descent** `parser_rd.c` builds typed AST (`ast.h`).
- **Bison** `parser.y` encodes the same Appendix A grammar with semantic actions.
- Dangling-else binds to nearest `if`. `(void)` required for empty parameter lists.

## Semantic analysis

`semantic.c` performs two passes: collect function signatures; analyze bodies with nested scopes (`scope.c`). Enforces `main`, returns, calls, break/continue, shadowing, and lvalues.

## Student IR

`ir_builder.c` lowers the annotated AST to TAC with explicit labels/branches, including short-circuit and loop continue/break targets. Format documented in `ir_specification.md`.

## LLVM lowering / backend

`llvm_lowering.c` emits textual LLVM IR (`i32`, `i1` branches). `backend.c` invokes `llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm` via structured `process_run` (no shell interpolation of paths).

## Lab mapping

| Lab | Reuse |
|-----|-------|
| Lab 02 | File reading / token mindset |
| Lab 03 | Flex `%option`, rule/action style |
| Lab 04 | Bison `%union`/actions, Python `subprocess` testing pattern |

Labs were not copied as the C Minor grammar; SRS wins on conflicts.

## Known host limitation

On the authoring Windows machine without Ubuntu WSL/`llc`, assembly generation and native execution remain **BLOCKED**; LLVM text and all frontend stages are verified.
