# Developer report

CM-DEL-003 deliverable: how the C Minor compiler (`cminorcc`, default `--lang=cminor`) is built, with
code pointers. Every `file:function` pointer below is resolved against the source tree by
`scripts/srs_conformance_checks.py`, and every C/Flex/Bison file in `compiler/src/` must be mentioned,
so the report fails the check if it drifts from the code. Pipeline:

```text
source.c (load) -> lexer.l (tokens) -> parser.y (AST, ast.c) -> semantic.c + scope.c + symbol_table.c
  -> ir_builder.c (student TAC IR, ir.c, ir_printer.c) -> llvm_lowering.c (.ll) -> backend.c + process.c (llc -> .s)
```

`main.c` calls `driver.c:driver_main`, which parses flags (`driver.c:driver_parse_args`) and runs
`driver.c:driver_run`; the staged pipeline itself is `compiler.c:compile_source`, which stops at the stage
selected by the flag (`STAGE_LEX` ... `STAGE_ASM`) so each `--dump-*` shows one stage's output.

## Lexer / token model

- **Flex** `lexer.l` is the canonical scanner (`USE_FLEX_BISON=1`, Linux reference build).
  `flex_tokenize.c:flex_lexer_tokenize_all` drives the same `yylex` for `--dump-tokens`, so the dump
  and the parser see identical tokens. `token.c:token_kind_name` gives the printable kind names.
- A token carries kind, lexeme, path and 1-based line/column of its first character (CRLF counts as
  one newline). Integer literals are range-checked to `int` while lexing.
- Longest match with "one bad token, not many": `4u`, `1.0`, `0x10`, `12abc` are each a single
  `UNSUPPORTED_FEATURE` token; `++`, `<<`, `&` etc. are lexed whole and rejected, never split.
- Reserved C23 keywords are recognised by `lexer.l:cm_is_reserved_c23` and rejected as identifiers.
- Directives: `lexer.l:cm_keep_line_start` tracks whether only blanks/comments precede the current
  token on its line; a `#`/`%:` there is `UNSUPPORTED_PREPROCESSING_DIRECTIVE`, a mid-line `#` is a
  plain lexical error. Backslash-newline is `UNSUPPORTED_LINE_SPLICING`.
- `lexer_support.c:lexer_handwritten_tokenize` is the handwritten fallback used by the Windows MinGW
  build (`USE_FLEX_BISON=0`); it implements the same rules.

## Grammar / AST

- **Bison** `parser.y` implements SRS Appendix A with one nonterminal per precedence level
  (`assignment_expr` right-recursive, the binary levels left-recursive), so no `%prec` tricks are
  needed. `%locations` gives every AST node a source span. `parse_fb.c:parse_file_flex_bison` binds the
  scanner to the source buffer and returns the program.
- Declarations are only `block_item`s or a `for` initializer, so `if (x) int y;` is a syntax error
  (CM-SYN-004). Dangling `else` binds to the nearest `if` (the standard shift preference, no conflicts).
- The AST (`compiler/include/ast.h`) has `Program` -> externals (prototype or definition) -> `Block` of
  `BlockItem`s (local declaration or statement) -> `Expr` nodes. `ast.c:ast_print_program` prints it for
  `--dump-ast`; `ast.c:ast_free_program` releases it.
- `parser_rd.c:parse_file` is the recursive-descent fallback for the Windows build;
  `parser_bison_stubs.c` provides empty Flex/Bison symbols so that build links.

## Scopes and semantic checks

- `semantic.c:semantic_analyze` runs two passes. `semantic.c:pass_collect_externals` records every
  function signature (prototypes and definitions, with compatibility checks and "called before its
  declaration" ordering). `semantic.c:analyze_function` then checks each body.
- Scopes: `scope.c:scope_push` / `scope.c:scope_pop` keep a stack of block scopes; parameters live in the
  function scope, each block and `for` initializer opens a new one, so shadowing works and
  `scope.c:scope_lookup_current` detects same-scope redefinition (`NAME_ERROR` with a note pointing at
  the earlier declaration). Symbols are created by `symbol_table.c:symbol_create`.
- Checks: declare-before-use, lvalues (`semantic.c:is_modifiable_lvalue`), `int`/`void` typing of every
  expression (`semantic.c:require_int`), call arity and category, `break`/`continue` only inside loops,
  return form, the bounded final-return rule (`semantic.c:has_final_return`, CM-STM-006) and the limits
  (block nesting 16, expression nesting 16, 64 locals per block) as `LIMIT_ERROR`.
- No definite-initialization, termination or UB proofs are attempted (CM-SEM-007).
- `semantic.c:semantic_dump_symbols` prints `--dump-symbols` (name, kind, scope, location, signature).

## Student IR design

- Three-address code with explicit basic blocks, documented in [`ir_specification.md`](ir_specification.md)
  and declared in `compiler/include/ir.h`. Values are constants, temporaries or named local slots;
  instructions are copy, unary/binary operations, call, label/jump/conditional branch and return.
- `ir_builder.c:generate_ir` walks the annotated AST. `ir_builder.c:gen_expr` emits operands strictly
  left to right (CM-EXP-006); `ir_builder.c:gen_short_circuit` turns `&&`/`||` into branches so the
  right operand is skipped (CM-EXP-005); `ir_builder.c:push_loop` records the `continue`/`break` targets
  of the innermost loop.
- Each local gets a unique slot name from `ir_builder.c:new_local` (name plus a numeric id), so
  shadowed variables never collide.
- `ir.c:ir_validate` checks the result (label destinations exist, terminators only at block ends, known operators) before lowering;
  `ir_printer.c:ir_dump` prints `--dump-ir`, which is deliberately not LLVM syntax.

## Conversion to backend IL (LLVM lowering)

- `llvm_lowering.c:lower_ir_to_llvm` emits textual LLVM IR; `llvm_lowering.c:lower_function` lowers one
  function. Every C Minor value is `i32`; each local slot becomes an `alloca i32` with explicit
  `load`/`store`; comparisons are `icmp` followed by `zext i1 to i32` (results 0/1); conditions are
  `icmp ne i32 %v, 0` feeding `br i1`; `/` and `%` are `sdiv`/`srem` (truncation toward zero).
- Names are mangled by `llvm_lowering.c:mangle_dup` at their exact length, so identifiers of any length
  keep distinct identities. `source_filename` is a fixed string, which keeps the output deterministic.
- The emitted IR is checked by `opt -passes=verify` for every positive test
  (`run_tests.py:test_codegen`), but `opt` is never used by the product.

## Native backend integration

- `backend.c:backend_llc_emit_asm` writes the `.ll` to a unique temporary file and runs
  `llc -O0 -mtriple=x86_64-pc-linux-gnu -march=x86-64 -filetype=asm in.ll -o tmp.s`. The `llc` path comes
  from `CMINOR_LLC` or `backend.c:backend_find_tool` (PATH lookup of `llc`/`llc19`).
- `process.c:process_run` starts the tool from an argument vector (`posix_spawnp` on Linux,
  `CreateProcessA` with quoted arguments on Windows), so no shell ever interprets paths (CM-NFR-005).
- The `.s` is written to `<out>.s.tmp` and renamed over the output only after `llc` succeeded; on any
  failure the previous output is restored and `BACKEND_ERROR` is reported (CM-CG-007).
- `llc` does instruction selection, register allocation, frame layout and emission only. The
  conformance check (EXT-005) proves the IR handed to `llc` is byte-identical to `--emit-backend-ir` and
  that the `.s` is unmodified `llc -O0` output. GCC is only used afterwards to assemble/link the `.s`.

## Error strategy

- All stages report into a `DiagnosticBag` (`diagnostics.c:diag_error`, `diagnostics.c:diag_error_related`
  for "previous declaration" notes); `diagnostics.c:diag_print_all` prints
  `path:line:col: error [CATEGORY]: message`. Categories (`diagnostics.c:diag_category_name`) include
  `LEXICAL_ERROR`, `SYNTAX_ERROR`, `NAME_ERROR`, `TYPE_ERROR`, `CALL_ERROR`, `RETURN_ERROR`,
  `CONTROL_FLOW_ERROR`, `UNSUPPORTED_*`, `LIMIT_ERROR`, `IO_ERROR`, `BACKEND_ERROR`, `COMMAND_ERROR`.
- Syntax recovery: the Bison rule `error TOK_SEMI` with `yyerrok` resynchronises at the next `;`, so
  independent later errors are still reported (CM-SYN-005) while cascades stay bounded (CM-DIA-004).
  Deep nesting is capped before it can exhaust the stack.
- Stage gating: `compiler.c:compile_source` stops before IR/LLVM/backend when any error exists, so
  invalid source never produces a `.s` (CM-SEM-005). Exit codes: 0 ok, 1 source/IO/backend error,
  2 command-line error (`compiler/include/driver.h`).
- `source.c:source_load` reports unreadable files as `IO_ERROR`; `driver.c:driver_run` enforces the
  32 KiB input limit and the 4000-token limit.

## Major implementation decisions

| Decision | Why | Code pointer |
|----------|-----|--------------|
| C11, Flex + Bison as the reference front end; handwritten fallback for Windows | SRS EXT-001/002; build on hosts without flex/bison | `parse_fb.c:parse_file_flex_bison`, `parser_rd.c:parse_file` |
| Student TAC IR between AST and LLVM | SRS CM-IR-*: semantics lowered by us, not by LLVM | `ir_builder.c:generate_ir` |
| `alloca`/`load`/`store` per local instead of SSA construction | Simple and verifiably correct; `llc -O0` keeps it literal | `llvm_lowering.c:lower_function` |
| Unique per-local slot names | Shadowing without renaming tables in later stages | `ir_builder.c:new_local` |
| Final-return rule checked syntactically | SRS CM-STM-006 bounded rule; no path proofs | `semantic.c:has_final_return` |
| Structured process spawning, temp file + rename | No shell injection; no partial `.s` | `process.c:process_run`, `backend.c:backend_llc_emit_asm` |
| Exact-length name mangling | No fixed buffers; long identifiers stay distinct | `llvm_lowering.c:mangle_dup` |
| Limits enforced where they are measured | Clear `LIMIT_ERROR` locations | `semantic.c:analyze_local`, `semantic.c:analyze_stmt`, `driver.c:driver_run` |
| `--capabilities` generated from the same constants that enforce limits | Cannot drift | `driver.c:driver_capabilities_text` |

## Tests

- `tests/run_tests.py` drives the real binary: CLI and exit codes, 36 positive programs
  (`tests/cases_data.py`), 36 negative programs with expected categories, boundary cases, 100 seeded
  malformed inputs with a 5 s timeout, native end-to-end runs (`run_tests.py:native_compile_run`:
  `.cm` -> `.s` -> gcc assemble/link -> exit status), backend-failure preservation, IR validation
  (`tests/unit/ir_validate_test.c`), LLVM verifier, determinism and the `reg_*` SRS regressions
  (`run_tests.py:test_srs_regressions`).
- `scripts/srs_probe.py` is an independent SRS probe; `tests/golden/cminor` holds byte-exact dumps.
- `scripts/srs_conformance_checks.py` covers the document/process IDs (EXT-005, EXT-009, CM-SEM-007,
  CM-VER-001, CM-VER-005, CM-DEL-001/002/003/005) with checks that fail on drift.
- One command runs everything on a clean Linux build: `scripts/full_verify.ps1` (Windows host, Docker)
  or `scripts/full_verify_linux.sh` inside `cminor-verify:alpine`. Results: [`test_results.md`](test_results.md).

## Lab mapping

| Lab | Reuse |
|-----|-------|
| Lab 02 | File reading / token mindset |
| Lab 03 | Flex `%option`, rule/action style |
| Lab 04 | Bison `%union`/actions, Python `subprocess` testing pattern |

Labs were not copied as the C Minor grammar; SRS wins on conflicts.
