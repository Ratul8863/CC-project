# Developer report

## Lexer

- **Flex** `lexer.l` is the canonical Linux scanner (`USE_FLEX_BISON=1`); `--dump-tokens` uses the same `yylex` path via `flex_tokenize.c`.
- **Handwritten** `lexer_support.c` remains the Windows/MinGW fallback (`USE_FLEX_BISON=0`).
- Tokens retain path, lexeme, line/column; unsupported operators are not split.

## Parser / AST

- **Bison** `parser.y` is the canonical Linux parser; semantic actions build the typed AST (`ast.h`).
- **Recursive descent** `parser_rd.c` is the Windows/MinGW fallback.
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

On the authoring Windows machine without Linux/`llc`, local native assembly remains unavailable. **Docker Alpine** and **Ubuntu 24.04** verification hosts run the full Flex+Bison+`llc` pipeline; final release: **PASS=232** (clean + ASan).
