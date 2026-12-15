# User guide

`cminorcc` compiles one C Minor source file (SRS v1.0) to x86-64 GNU assembly. This guide is the
CM-DEL-002 deliverable; `scripts/srs_conformance_checks.py` checks it against the live `--help`,
`--capabilities`, the driver's exit-code enum and SRS Appendix A, so it cannot drift from the binary.

## Accepted grammar (SRS Appendix A)

The default mode (`--lang=cminor`) accepts exactly the normative compulsory grammar of SRS Appendix A.
EBNF: quoted text = literal token; `{X}` = zero or more; `[X]` = optional; `|` = alternatives.

```ebnf
program            = { external } ;
external           = function_decl | function_def ;
return_type        = "int" | "void" ;
function_decl      = return_type identifier "(" prototype_params ")" ";" ;
function_def       = return_type identifier "(" definition_params ")" block ;
prototype_params   = "void" | prototype_param { "," prototype_param } ;
prototype_param    = "int" [ identifier ] ;
definition_params  = "void" | definition_param { "," definition_param } ;
definition_param   = "int" identifier ;
local_decl         = "int" identifier [ "=" assignment_expr ] ";" ;
block              = "{" { block_item } "}" ;
block_item         = local_decl | statement ;
statement          = block | expr_stmt | if_stmt | while_stmt | for_stmt
                   | "break" ";" | "continue" ";" | "return" [ assignment_expr ] ";" ;
expr_stmt          = [ assignment_expr ] ";" ;
if_stmt            = "if" "(" assignment_expr ")" statement [ "else" statement ] ;
while_stmt         = "while" "(" assignment_expr ")" statement ;
for_stmt           = "for" "(" for_init [ assignment_expr ] ";" [ assignment_expr ] ")" statement ;
for_init           = local_decl | [ assignment_expr ] ";" ;

assignment_expr    = logical_or [ "=" assignment_expr ] ;
logical_or         = logical_and { "||" logical_and } ;
logical_and        = equality { "&&" equality } ;
equality           = relational { ( "==" | "!=" ) relational } ;
relational         = additive { ( "<" | "<=" | ">" | ">=" ) additive } ;
additive           = multiplicative { ( "+" | "-" ) multiplicative } ;
multiplicative     = unary { ( "*" | "/" | "%" ) unary } ;
unary              = ( "+" | "-" | "!" ) unary | primary ;
primary            = integer_literal | identifier [ "(" [ arg_list ] ")" ]
                   | "(" assignment_expr ")" ;
arg_list           = assignment_expr { "," assignment_expr } ;
identifier         = ( ASCII letter | "_" ) { ASCII letter | digit | "_" } ;
integer_literal    = "0" | ( "1" ... "9" ) { "0" ... "9" } ;
```

Precedence (lowest to highest): `=` (right-assoc), `||`, `&&`, `==` `!=`, `<` `<=` `>` `>=`, `+` `-`,
`*` `/` `%`, unary `+` `-` `!`. Binary operators are left-associative. Dangling `else` binds to the
nearest `if`. Zero-parameter functions are declared/defined with `(void)` and called as `f()`.

### Lexical rules

- Whitespace (space, tab, CR, LF, VT, FF), `// ...` and `/* ... */` comments separate tokens.
- Keywords: `int void if else while for return break continue`; reserved C23 words (`_Bool`, `constexpr`,
  `typeof`, ...) are not identifiers and are rejected as `UNSUPPORTED_FEATURE`.
- Integer literals are decimal and must fit in a signed 32-bit `int` (`2147483647` max; write
  `-2147483647 - 1` for `INT_MIN`).
- A `#` or `%:` at the first non-blank, non-comment position of a line is a rejected preprocessing
  directive (`UNSUPPORTED_PREPROCESSING_DIRECTIVE`); backslash-newline splicing is rejected
  (`UNSUPPORTED_LINE_SPLICING`).

### Semantic rules

- Exactly one `int main(void)`; functions have 0-6 `int` parameters and must be declared before they are
  called; every declared function must be defined in the same file.
- Names are declared before use and are unique per scope; inner blocks and `for` initializers open new
  scopes that may shadow outer names. The left side of `=` must be a variable (optionally parenthesized).
- `break`/`continue` only inside loops. `return expr;` in `int` functions, `return;` in `void` functions.
- **Bounded final-return rule (CM-STM-006):** every `int` function, including `main`, must have an explicit
  `return <int-expression>;` as its last top-level block item. Earlier returns are allowed. This is a
  syntactic rule: an `if`/`else` that returns on both paths still needs the final `return`.
- **No proofs (CM-SEM-007):** the compiler does not prove definite initialization, termination or the
  absence of undefined behaviour. Reading an uninitialized local, an infinite loop or a runtime division
  by zero are accepted; the behaviour of such programs at run time is undefined. All execution tests in
  this repository are checked to stay inside the defined-behaviour contract (CM-VER-005).

## Exclusions

Everything outside the grammar above is rejected with a diagnostic. `cminorcc --capabilities` prints
the authoritative list:

```text
excluded: char bool unsigned float double pointers arrays structs unions enums globals typedef;
hex/octal/binary/float/suffixed/string/char literals; ++ -- compound-assignment bitwise shifts ?: casts
comma; do-while switch case goto labels; variadics function-pointers external-library-calls
separate-translation-units; preprocessing line-splicing
```

In words: the only type is 32-bit signed `int` (plus `void` returns); there are no global variables,
`typedef`s or aggregate/pointer types; no non-decimal, floating, suffixed, string or character literals;
no increment/decrement, compound assignment, bitwise, shift, conditional, cast or comma operators; no
`do`/`while`, `switch`/`case`, `goto` or labels; no variadic functions, function pointers, calls to
functions outside the file (external library calls) or separate translation units; no preprocessing
and no line splicing.

## Driver flags

```text
cminorcc [options] <source.cm|.c>
```

| Flag | Effect |
|------|--------|
| `-h`, `--help` | Print usage and exit 0 |
| `--version` | Print `cminorcc <version>` |
| `--capabilities` | Print language version, target, backend, `llc` version, limits, exclusions and optional extensions |
| *(no stage flag)* | Full compile: write assembly to `-o <path>` or `<source>.s` |
| `--check` | Lex, parse and semantic analysis only; no output file |
| `--dump-tokens` | Print the token stream to stdout |
| `--dump-ast` | Print the AST with source spans to stdout |
| `--dump-symbols` | Print the symbol table (names, kinds, scopes, locations, signatures) |
| `--dump-ir` | Print the student three-address-code IR |
| `--emit-backend-ir` | Print the LLVM IR handed to `llc` (or write it to `-o <path>`) |
| `-o <path>`, `--output <path>` | Output file for a full compile or `--emit-backend-ir` |
| `--backend=llvm` | Select the backend (default; `--backend=qbe` is recognised but reports `BACKEND_ERROR`) |
| `--lang=cminor`, `--lang=c17` | Source language: C Minor baseline (default) or the optional Extended C mode (`.c` sources only) |
| `--opt`, `-O1` | **C17 only.** Optimise the student IR; only with `--lang=c17` (otherwise exit 2) |
| `--dump-opt-ir` | **C17 only.** Print the optimised student IR with pass statistics; only with `--lang=c17` (otherwise exit 2) |

At most one stage flag (`--check`, `--dump-*`, `--emit-backend-ir`, `--dump-opt-ir`) may be given. Dumps
go to stdout and write no files. Examples:

```bash
cminorcc input.cm -o out.s
cminorcc --check input.cm
cminorcc --dump-tokens input.cm        # also --dump-ast / --dump-symbols / --dump-ir
cminorcc --emit-backend-ir input.cm -o out.ll
gcc -c out.s -o out.o && gcc out.o -o prog && ./prog; echo $?   # assemble/link the generated .s only
```

## Exit codes

| Code | Meaning |
|------|---------|
| 0 | Success (`DRIVER_EXIT_OK`) |
| 1 | Source, I/O or backend error: lexical/syntax/name/type/limit/... diagnostics, missing file, `llc` failure (`DRIVER_EXIT_ERROR`) |
| 2 | Invalid command line: unknown flag, two stage flags, missing source, wrong suffix, unknown `--backend`/`--lang`, C17-only flags without `--lang=c17`, `--lang=c17` with a `.cm` source (`DRIVER_EXIT_USAGE`) |

Diagnostics are printed to stderr as `path:line:col: error [CATEGORY]: message`.

## Reference environment

The acceptance environment is Linux x86-64 (System V AMD64 ABI, ELF), target triple
`x86_64-pc-linux-gnu`, built with Flex + Bison (`USE_FLEX_BISON=1`). The reproducible reference is the
Docker image `cminor-verify:alpine` (Alpine Linux, gcc, flex, bison, LLVM 20 `llc`); exact versions and
download sources are in [`dependency_versions.md`](dependency_versions.md). A Windows MSYS2 UCRT64 build
(handwritten lexer/parser fallback, target `x86_64-w64-windows-gnu`) is available for local use but is
not the acceptance build.

## Selected backend

The baseline uses LLVM `llc` (`--backend=llvm`, the only implemented backend). `cminorcc` writes its own
LLVM IR to a temporary file and runs

```text
llc -O0 -mtriple=x86_64-pc-linux-gnu -march=x86-64 -filetype=asm <tmp.ll> -o <tmp.s>
```

through an argument vector (no shell), then atomically replaces the output `.s`. `llc` only performs
instruction selection, register allocation, frame layout and assembly emission. If `llc` is missing or
fails, the result is `BACKEND_ERROR`, exit 1, and an existing output file is left unchanged.
Override the `llc` executable with the environment variable `CMINOR_LLC`.

## Limits

The values below are enforced (`LIMIT_ERROR` when exceeded) and reported by `--capabilities`:

| Limit | Value |
|-------|------:|
| `max_params` (parameters per function) | 6 |
| `max_input_bytes` (source size) | 32768 |
| `max_tokens` | 4000 |
| `max_block_nesting` | 16 |
| `max_expr_nesting` (parentheses/calls) | 16 |
| `max_locals_per_block` | 64 |
| `max_line_chars` | 2048 |
| `max_functions` | 32 |

## Optional extensions

`--capabilities` reports

```text
optional_extensions: c17 (--lang=c17; Extended C mode, off by default); c17-optimizer (--opt/-O1/--dump-opt-ir, --lang=c17 only)
languages: cminor c17
```

- **c17** (`--lang=c17`): a separate student-written front end for a C17 subset with a preprocessor,
  bundled headers and libc I/O; see [`c17_mode.md`](c17_mode.md). It accepts `.c` sources only:
  `--lang=c17` with a `.cm` file is a `COMMAND_ERROR` (exit 2), so C Minor input is never preprocessed
  (SRS OPT-EXT-005).
- **c17-optimizer** (`--opt`, `-O1`, `--dump-opt-ir`): student IR optimisation passes, available only
  together with `--lang=c17`. In C Minor mode these flags are rejected with exit 2, also when combined
  with `--help`, `--version` or `--capabilities`.

The default language is `cminor`; nothing changes for C Minor sources unless `--lang=c17` is passed.
QBE is not implemented.

## Troubleshooting

- `llc not found` → install LLVM (or set `CMINOR_LLC`); `--check` and the dumps still work.
- Never compile `.cm` sources with `gcc`/`clang` as C; only assemble/link the generated `.s`/`.o`.
- For the acceptance demonstration use the Linux reference build (`scripts/full_verify.ps1` or
  `scripts/docker_verify.sh`).
