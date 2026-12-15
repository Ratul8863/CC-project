# C Minor Compiler Studio — SRS Requirements Traceability

| | |
|---|---|
| Governing specification | `C_Minor_Compiler_SRS_v1_0.pdf` (SRS 1.0, 9 October 2026; SHA-256 `a22750414d542eec8365606258e6ee8481a98e822e0c9ece1305f6f3a385a699`) |
| Repository state reviewed | branch `feature/srs-c17-online-compiler`, commit `c4a0650` |
| Evidence date | 2026-12-15 (fresh runs; see Section 9) |
| Method | Independent review: every requirement was read in the SRS, traced to code, and checked against the fresh test ledger. Statuses were **not** copied from `docs/requirement_traceability.csv`. |
| Code changes made for this document | None. |

**How to read this document.** Section 3 lists every requirement, Section 4 is the one-page matrix, Section 5 explains each requirement in detail, Sections 6–9 explain the compiler phases, architecture, integration and tests, Section 10 gives the counts, Section 11 the remaining work, and Section 12 the conclusion.

## 1. Project Overview

**Project name.** C Minor Compiler Studio.

**Objective.** Implement, as a course project, a compiler for the course-defined C Minor language specified by the SRS — with the lexical, syntax, semantic, intermediate-representation and lowering stages written by the students — and present the internal pipeline in an interactive web Studio where users can write a program, inspect every compiler phase, and compile and run it in an isolated sandbox.

**Compiler architecture.** `cminorcc` is a single C11 executable (`compiler/`). Source → lexer (`compiler/src/lexer.l`, Flex, on the Linux reference build) → parser and AST (`compiler/src/parser.y`, GNU Bison) → semantic analysis (`compiler/src/semantic.c`) → student IR (`compiler/src/ir_builder.c`, `ir.c`) → LLVM IR text (`compiler/src/llvm_lowering.c`) → `llc -O0` (`compiler/src/backend.c`) → x86-64 assembly. The Studio backend then assembles and links the student assembly with GCC (Linux sandbox) or Clang (native Windows) and runs it. Windows builds use a handwritten lexer/parser (`compiler/src/lexer_support.c`, `compiler/src/parser_rd.c`) that implements the same grammar; the Flex/Bison build is the reference for SRS evidence. An optional **Extended C17 mode** (`--lang=c17`, `compiler/src/c17/`) adds a larger C subset, real `printf`/`scanf` I/O and a student optimizer; it is off by default and does not change C Minor behaviour.

**Technology stack (verified in the repository).**

| Layer | Technology |
|---|---|
| Compiler | C11, GNU Make (`compiler/Makefile`), Flex and GNU Bison (Linux reference build), LLVM `llc` (LLVM 20.1.8 in the Alpine images), GCC/Clang only to assemble and link student `.s` |
| Backend | Node.js, Express 4 (`express ^4.22.3`), `helmet`, `cors`, `express-rate-limit`, `morgan`, `uuid` |
| Frontend | React 18, Vite 6, TypeScript 5, Tailwind CSS 3, Monaco editor (`@monaco-editor/react`), React Router 7, TanStack Query 5, React Flow (`@xyflow/react`) |
| Execution | Docker (`Dockerfile.runner`: Alpine, `llvm20`, `gcc`), `scripts/sandbox/cmrun.c` supervisor, `docker-compose.yml` |
| Testing | Python (`tests/run_tests.py`, `tests/run_c17_tests.py`, `tests/c17/run_robust.py`, `scripts/srs_probe.py`, `scripts/srs_conformance_checks.py`), `node --test` (backend), Vitest (frontend), Node API scripts, PowerShell/sh full verification |

**Supported language scope.** C Minor exactly as profiled in SRS Section 3 and Appendix A: `int` and `void` functions, `int` locals, integer literals, arithmetic/relational/logical operators, `if`/`else`, `while`, `for`, `break`, `continue`, `return`, one source file, no preprocessor and no I/O library calls. Extended C17 mode is a separate opt-in mode and makes no ISO C17 conformance claim.

## 2. SRS Overview

**Document.** *C Minor Compiler — Software Requirements Specification*, Version 1.0, 9 October 2026, 13 pages; cover line "COMPILER CONSTRUCTION • COURSE PROJECT"; no authors stated. Source language: C Minor, "not complete ISO C23"; "No full-C23 conformance claim is implied" (p.1–2). Reference target: Linux x86-64, System V AMD64 ABI, ELF.

**Labels.** COMPULSORY requirements are "mandatory for acceptance"; OPTIONAL requirements are "nonessential extensions". Acceptance basis: "All COMPULSORY requirements, normative grammar, and verification criteria" (p.1). Interpretation (p.2): "The requirements in Sections 1–15 and the normative appendices jointly define the compulsory baseline. Where interpretation is required, apply the explicit requirement, the normative grammar, the stated semantic rules, and the acceptance contract in that order." Appendix A (grammar) and Appendix B (acceptance examples) are labelled normative.

**Requirement families.**

| Prefix | SRS section | First page | COMPULSORY | OPTIONAL |
|---|---|---:|---:|---:|
| CM-SCP | 1 Scope and ownership | 3 | 7 | 0 |
| EXT | 2 Approved external tools and prohibited substitutions | 3 | 10 | 0 |
| CM-LANG | 3 Compulsory C Minor language profile | 4 | 6 | 0 |
| CM-LEX | 4 Lexical analysis | 5 | 7 | 0 |
| CM-SYN | 5 Syntax analysis and AST | 5 | 5 | 0 |
| CM-SEM | 6 Semantic analysis and declarations | 5 | 7 | 0 |
| CM-EXP | 7 Expressions and evaluation semantics | 6 | 8 | 0 |
| CM-STM | 8 Statements and functions | 6 | 6 | 0 |
| CM-IR / OPT-IR | 9 Student IR and optional optimization | 7 | 4 | 1 |
| CM-CG | 10 Student lowering, approved backends and executable | 7 | 9 | 0 |
| CM-CLI | 11 Compiler driver and diagnostics (driver) | 7 | 5 | 0 |
| CM-DIA | 11 Compiler driver and diagnostics (diagnostics) | 8 | 4 | 0 |
| CM-NFR | 12 Quality minima and verification (non-functional) | 8 | 5 | 0 |
| CM-VER | 12 Quality minima and verification (verification) | 9 | 6 | 0 |
| CM-DEL | 13 Deliverables and milestones | 9 | 6 | 0 |
| OPT-EXT | 14 Optional extensions | 10 | 0 | 5 |
| CM-CHG | 15 Change and conflict control | 10 | 3 | 0 |
| **Total** | | | **98** | **6** |

**Totals.** 104 numbered requirement IDs: **98 COMPULSORY** (88 `CM-*` + 10 `EXT-*`; note that `EXT-*` are compulsory tool rules, not extensions) and **6 OPTIONAL** (`OPT-IR-001`, `OPT-EXT-001`…`005`). The compulsory list matches `tests/srs_ids.txt`, which is pinned to the PDF's SHA-256. The review also identified **21 unnumbered normative obligations** (tables, quality minima, milestones, Appendix A grammar and guards, Appendix B/C content); they are listed as `UNNUMBERED-A01…A05`, `B01…B03`, `C01…C13`, which are documentation-only labels and never SRS IDs.

## 3. Complete Requirement Inventory

All 104 numbered requirements, in SRS order, followed by the unnumbered normative obligations identified during the review. Descriptions are one-sentence summaries faithful to the SRS text; the full wording is quoted in Section 5.

| # | Requirement ID | Title | Category | Classification | SRS Page | Description |
|---:|---|---|---|---|---:|---|
| 1 | CM-SCP-001 | Accept compulsory programs; reject invalid with useful diagnostics | Scope | COMPULSORY | 3 | The compiler shall accept every compulsory C Minor program, reject invalid/unsupported source with useful diagnostics, and preserve specified behavior. |
| 2 | CM-SCP-002 | Student-implemented compiler stages | Scope | COMPULSORY | 3 | Students shall personally implement lexing, parsing/AST, semantic analysis/symbol tables, an inspectable student IR and IR-to-backend-IL translation (optimization optional). |
| 3 | CM-SCP-003 | Single self-contained source; no preprocessing | Scope | COMPULSORY | 3 | Input shall be exactly one self-contained .cm or .c file with no preprocessor; directives and line splicing are rejected. |
| 4 | CM-SCP-004 | Normal compile emits backend-generated x86-64 .s | Scope | COMPULSORY | 3 | The normal command shall produce backend-generated x86-64 GNU assembly; the team demonstrates .o, linking and execution with approved tools. |
| 5 | CM-SCP-005 | C Minor teaching profile, not ISO C23 | Scope | COMPULSORY | 3 | The language is C Minor, not ISO C23; unsupported C23 constructs must not be presented as inherently invalid C23. |
| 6 | CM-SCP-006 | Source-to-executable trace with loop and call | Scope | COMPULSORY | 3 | The submission shall show a source->tokens->AST->symbols/diagnostics->IR->backend IL->asm->object->executable trace including a loop and a function call. |
| 7 | CM-SCP-007 | Approved public dependencies; reproducible build/test | Scope | COMPULSORY | 3 | The compiler shall be buildable with approved public dependencies, with reproducible build and test procedures and no project-specific runtime. |
| 8 | EXT-001 | Default implementation languages | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 3 | Compiler in C11; harness Python/Bash; Studio JS/TS and PowerShell outside compiler. |
| 9 | EXT-002 | Permitted scanner/parser mechanisms; student-authored lexer/grammar | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 3 | Team Flex lexer.l + Bison parser.y (Linux canonical); handwritten parser_rd.c fallback on Windows. |
| 10 | EXT-003 | Student semantics/IR/lowering; prohibited substitutes | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 3 | semantic.c, ir_builder.c, llvm_lowering.c are team code; no LLVM/Clang libraries linked. |
| 11 | EXT-004 | Approved backend family; one selected; version documented | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | LLVM llc only (20.1.8 instead of reference 23.1.3, documented with target and compatibility tests); QBE refused with BACKEND_ERROR. |
| 12 | EXT-005 | Backend limited to machine-level work | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | llc -O0 receives only student .ll; argv and output verified by llc spy. |
| 13 | EXT-006 | GCC only assembles/links; GCC/Clang never compile C Minor source | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | Pipeline compliant (gcc only on .s/.o), but test-only UB oracle in srs_conformance_checks.py compiles C Minor test programs with clang -x c, conflicting with the literal NEVER. |
| 14 | EXT-007 | No preprocessing in C Minor source pipeline | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | Directives rejected by lexer; no -E; C17 preprocessor reachable only for .c with --lang=c17 (.cm refused, exit 2). |
| 15 | EXT-008 | Team reproducible build/test procedures with recorded results | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | Makefile, run_tests.py (ledger with expected/observed), full_verify_linux.sh STEP log, run_demo.sh commands.log, dependency_versions.md. |
| 16 | EXT-009 | Disclosure of third-party/generated/AI material; ownership | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | Licenses, generated files and AI tools (Cursor, Grok Build, Claude Opus 5.5) disclosed and checked; ownership demonstration pending at walkthrough. |
| 17 | EXT-010 | No project-specific runtime; same-file calls only | Approved external tools and prohibited substitutions (Section 2) | COMPULSORY | 4 | Plain gcc -no-pie link, no -l flags; undefined functions rejected (NAME_ERROR). |
| 18 | CM-LANG-001 | int is the only value type; restricted void | Language | COMPULSORY | 4 | The only value/object/parameter type is signed 32-bit int; void is allowed only as a return type or the sole (void) parameter marker. |
| 19 | CM-LANG-002 | Compilation unit structure and int main(void) | Language | COMPULSORY | 4 | A unit has one or more functions and exactly one int main(void), no globals, and every declared function has exactly one compatible definition. |
| 20 | CM-LANG-003 | 0-6 int params, declare before call, recursion | Language | COMPULSORY | 4 | Functions take 0-6 int parameters, are declared before calls, support recursion and mutual recursion, with no external/built-in functions. |
| 21 | CM-LANG-004 | Scalar int locals, single declarator, shadowing, for-scope | Language | COMPULSORY | 4 | Each local is one scalar int with optional initializer; inner-block shadowing allowed, same-scope redeclaration rejected; for-init declarations scoped to the loop. |
| 22 | CM-LANG-005 | Exit status is the only compulsory output | Language | COMPULSORY | 4 | Only main's exit status is compulsory output; printf/cm_print_int/cm_print_char are neither predefined nor reserved. |
| 23 | CM-LANG-006 | --capabilities documents exclusions/limits; extensions don't change baseline | Language | COMPULSORY | 5 | --capabilities shall document exclusions and limits, and optional extensions never change the compulsory grammar. |
| 24 | CM-LEX-001 | Identifiers, token locations, keywords and reserved words | Lexical | COMPULSORY | 5 | ASCII identifiers; tokens track path and 1-based line/column; only the 9 C Minor keywords, other C23 reserved words unusable as identifiers. |
| 25 | CM-LEX-002 | Decimal integer literal forms and range | Lexical | COMPULSORY | 5 | Only 0 or [1-9][0-9]* up to 2147483647 is accepted; 00, 012, 0x10, 0b10, 4u, 1.0, 2147483648 are single unsupported/malformed literals. |
| 26 | CM-LEX-003 | Whitespace, comments and token boundaries | Lexical | COMPULSORY | 5 | Ignore ASCII whitespace incl. VT/FF/CRLF, recognise // and non-nested /* */ comments preserving token boundaries; unterminated block comments are errors. |
| 27 | CM-LEX-004 | Required operators; unsupported operators diagnosed | Lexical | COMPULSORY | 5 | Recognise required punctuators/operators with longest match; unsupported multi-character operators (++, --, +=, <<, ?) are reported, not split. |
| 28 | CM-LEX-005 | Preprocessing directive position | Lexical | COMPULSORY | 5 | # or %: at directive position raises UNSUPPORTED_PREPROCESSING_DIRECTIVE; elsewhere outside comments it is a lexical error. |
| 29 | CM-LEX-006 | Line splicing, CRLF locations, non-ASCII | Lexical | COMPULSORY | 5 | Backslash-newline (LF/CRLF) outside comments gets UNSUPPORTED_LINE_SPLICING with no joining; LF/CRLF give correct locations; non-ASCII is diagnosed. |
| 30 | CM-LEX-007 | Controlled lexical errors; full Appendix A token coverage | Lexical | COMPULSORY | 5 | Unknown chars, quoted tokens, invalid literals and unterminated tokens yield controlled errors; no silent deletion; lexer supports all Appendix A syntax. |
| 31 | CM-SYN-001 | All Appendix A productions with precedence | Syntax | COMPULSORY | 5 | Implement every compulsory Appendix A production with listed precedence/associativity; reject unsupported forms. |
| 32 | CM-SYN-002 | Inspectable AST | Syntax | COMPULSORY | 5 | Construct an inspectable AST covering prototypes, bodies, params, locals, blocks, expressions, calls, conditionals, loops and jumps/returns. |
| 33 | CM-SYN-003 | AST source spans; stable precedence-revealing --dump-ast | Syntax | COMPULSORY | 5 | Retain source spans in the AST; --dump-ast is stable and distinguishes parenthesization and precedence. |
| 34 | CM-SYN-004 | Declaration placement and dangling else | Syntax | COMPULSORY | 5 | Declarations only as block items or for-initializers; else binds to the closest unmatched if. |
| 35 | CM-SYN-005 | Syntax recovery; never accept invalid input | Syntax | COMPULSORY | 5 | Report independent later syntax errors where possible, never accept invalid input or produce .s, and distinguish grammar rejection from unsupported extensions. |
| 36 | CM-SEM-001 | Scopes and name resolution | Semantic analysis | COMPULSORY | 5 | Implement file-level function signature lookup, function parameter scope, nested block scopes and for-initializer declaration scopes. Resolve each variable or function use to the correct declaration. |
| 37 | CM-SEM-002 | Declaration rules and prototype compatibility | Semantic analysis | COMPULSORY | 5 | Enforce declaration-before-use, unique local/parameter declaration within a scope, legal inner shadowing, function prototype/definition compatibility and no undefined user function. |
| 38 | CM-SEM-003 | Expression typing, lvalues and void misuse | Semantic analysis | COMPULSORY | 5 | Annotate every AST expression with int or void result category and whether it is a modifiable int identifier lvalue. Reject undeclared variables, assignment to functions, assigning to a non-lvalue and using void results as values. |
| 39 | CM-SEM-004 | Call, loop-jump, return-form and main checks | Semantic analysis | COMPULSORY | 6 | Check call argument counts and function categories; direct calls only, with 0..6 int arguments. Check loop-only break/continue; function return forms; the exact main signature; and the final-return course restriction in Section 8. |
| 40 | CM-SEM-005 | No .s from invalid source | Semantic analysis | COMPULSORY | 6 | Report semantic errors before final backend emission. No complete .s file shall be produced from a source that fails syntax or semantic analysis. |
| 41 | CM-SEM-006 | --dump-symbols content | Semantic analysis | COMPULSORY | 6 | Implement --dump-symbols with names, kinds, lexical scopes, source locations, function signatures and name-resolution relationships; outputs shall be reproducible for fixed input. |
| 42 | CM-SEM-007 | No proof obligations beyond the bounded rule | Semantic analysis | COMPULSORY | 6 | A compiler is not required to prove definite initialization, termination or absence of every undefined-behavior case. Compulsory runtime tests use programs within the defined behavior contract. |
| 43 | CM-EXP-001 | Supported expression forms | Expressions | COMPULSORY | 6 | Support int literals, identifiers, parentheses, direct calls, unary + - !, binary arithmetic, relational, equality, logical and assignment. |
| 44 | CM-EXP-002 | Precedence, associativity and assignment lvalues | Expressions | COMPULSORY | 6 | Follow Appendix A precedence, left-to-right binary associativity, right-to-left assignment, with only (parenthesized) local/param identifiers as assignment targets. |
| 45 | CM-EXP-003 | int results and 0/1 truth values | Expressions | COMPULSORY | 6 | Non-void expressions are int; comparisons/equality/logical yield 0 or 1; conditions test zero; !x is 1 iff x is 0. |
| 46 | CM-EXP-004 | Truncating signed division and remainder | Expressions | COMPULSORY | 6 | Signed division truncates toward zero and a == (a/b)*b + a%b; UB cases are avoided by tests. |
| 47 | CM-EXP-005 | Short-circuit && and \|\| | Expressions | COMPULSORY | 6 | && and \|\| short-circuit so the right operand (including calls/assignments) is not evaluated when the left decides. |
| 48 | CM-EXP-006 | Left-to-right operand/argument evaluation | Expressions | COMPULSORY | 6 | Binary operands and call arguments evaluate left to right, each completing first; assignment evaluates its right operand before storing. |
| 49 | CM-EXP-007 | Sequencing preserved through IR and backend IL | Expressions | COMPULSORY | 6 | Nested calls, assignments and expression statements preserve the sequencing order through student IR and backend IL. |
| 50 | CM-EXP-008 | Signed 32-bit results; i1 normalised to i32 0/1 | Expressions | COMPULSORY | 6 | Lowered integer operations preserve signed 32-bit results (LLVM i32); boolean tests use i1 and exposed results are normalised to i32 0/1. |
| 51 | CM-STM-001 | Supported statement forms | Statements | COMPULSORY | 6 | Support blocks, mixed declarations/statements, expression and empty statements, if/else, while, for, break, continue and return. |
| 52 | CM-STM-002 | for-loop forms and for-declaration scope | Statements | COMPULSORY | 6 | for init may be empty, an expression or one int declaration; condition/update optional (missing condition = true); for-declared variable invisible after the loop. |
| 53 | CM-STM-003 | break/continue semantics | Statements | COMPULSORY | 6 | break exits the innermost loop; continue goes to condition (while) or update then condition (for); both invalid outside loops. |
| 54 | CM-STM-004 | int/void functions, six args, early returns, recursion, exact main | Statements | COMPULSORY | 6 | Support int and void functions, up to six int arguments, early returns, prototypes and direct/mutual recursion; main is exactly int main(void). |
| 55 | CM-STM-005 | Return forms match function type | Statements | COMPULSORY | 6 | int functions return an int expression; void functions use return; or fall off the end; mismatches are errors. |
| 56 | CM-STM-006 | Final top-level return in every int function | Statements | COMPULSORY | 6 | Every int function including main must end with an explicit top-level return <int-expression>; statement. |
| 57 | CM-IR-001 | Documented, distinct student IR | Student IR | COMPULSORY | 7 | Define a documented, inspectable student intermediate representation (e.g., three-address code or control-flow graph) distinct from both source AST and selected backend IL. Generating backend IL directly from AST without an independent student IR does not satisfy this stage. |
| 58 | CM-IR-002 | IR content coverage | Student IR | COMPULSORY | 7 | The IR shall represent constants, unique local/parameter identities, assignment, signed arithmetic, comparison, boolean normalization, branches, labels, direct calls, call arguments, return values and function boundaries. |
| 59 | CM-IR-003 | Explicit, consistent IR control flow | Student IR | COMPULSORY | 7 | Explicit IR control flow shall preserve if/else, loops, break/continue, early returns, recursion and short-circuit semantics; label destinations and temporary definitions shall be consistent. |
| 60 | CM-IR-004 | Deterministic --dump-ir, not renamed backend IL | Student IR | COMPULSORY | 7 | Provide a deterministic --dump-ir output. The student IR dump shall not be a renamed or verbatim copy of LLVM/QBE IL; reviewers must be able to identify the meaningful student-developed intermediate form and the translation to backend IL. |
| 61 | CM-CG-001 | Student-written IR→LLVM lowering, valid IL | Lowering and backend | COMPULSORY | 7 | Students shall write the transformation from student IR to textual LLVM IR (.ll) or QBE IL (.ssa); generated backend IL shall be syntactically and semantically valid for the selected released backend. The backend may handle machine instruction selection, register allocation and ABI encoding. |
| 62 | CM-CG-002 | Lowering of identities, reads/writes, branches, calls, entry/exit | Lowering and backend | COMPULSORY | 7 | Students shall translate variable identity, reads/writes, branch conditions, expression temporaries, calls, function entry/exit and returns. Backend IL may use abstract storage operations (LLVM alloca/load/store or QBE alloc4/loadw/storew) or correctly formed SSA/phi values. Students are NOT required to compute physical addresses, stack-frame offsets, processor register assignments, or write assembly by hand. |
| 63 | CM-CG-003 | LLVM typing and C Minor semantics in IL | Lowering and backend | COMPULSORY | 7 | LLVM mode shall use signed i32 arithmetic, i32 parameter/return values, i1 branch tests, and explicit int-valued normalization for comparison/logical results. QBE mode shall use w (32-bit word) values, signed arithmetic where required, and valid QBE control-flow instructions. All selected IL must respect C Minor semantics. |
| 64 | CM-CG-004 | .s from backend, assembled and linked with GNU tools | Lowering and backend | COMPULSORY | 7 | The selected backend must output .s from student-generated backend IL. The students must use existing GNU-compatible assembler and linker facilities on this .s to generate .o and an executable that runs correctly. Direct backend object output without the .s artifact does not satisfy the baseline. |
| 65 | CM-CG-005 | Selected backend identified; --backend restricted | Lowering and backend | COMPULSORY | 7 | The team must identify its selected backend in --capabilities and may implement both only as an optional extension. The default CLI uses the team-selected backend; --backend=<name> may select only a backend that the implementation actually supports. |
| 66 | CM-CG-006 | Baseline llc flags | Lowering and backend | COMPULSORY | 7 | The default baseline flags are LLVM llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm or QBE qbe -t amd64_sysv. QBE has no required matching "optimization off" switch; QBE internal optimization remains permitted and is not student optimization. |
| 67 | CM-CG-007 | Backend failure propagation and atomic .s replacement | Lowering and backend | COMPULSORY | 7 | Any backend error (including unavailable backend executable, invalid backend IL, failure to emit assembly) shall propagate as failure. New final .s shall be replaced atomically only after successful backend completion. Existing destination .s must survive a failed replacement; temporary artifacts must be cleaned. |
| 68 | CM-CG-008 | Ordinary Linux startup/linking; main ABI | Lowering and backend | COMPULSORY | 7 | Executable construction shall use ordinary Linux executable startup and linking facilities available with the selected system toolchain (for example, the GCC linker driver). The function main shall be exported with the specified int main(void) interface and ABI. No additional project-specific runtime interface is required. |
| 69 | CM-CG-009 | No third-party semantic/lowering substitutes | Lowering and backend | COMPULSORY | 7 | The compiler shall implement any helper code needed for its student-owned IR-to-backend lowering. Ordinary formatting and data-structure utilities may be reused, but third-party packages performing source-language semantic translation or complete student IR-to-LLVM/QBE lowering are prohibited substitutes. |
| 70 | CM-CLI-001 | cminorcc command, one source, -o / default .s | Driver and CLI | COMPULSORY | 7 | Ship a runnable command named cminorcc (binary or executable wrapper). It accepts exactly one .cm or .c source file in default mode. On success, cminorcc input.cm -o out.s generates GNU-compatible assembly; without -o the default path is input.s. |
| 71 | CM-CLI-002 | Required options | Driver and CLI | COMPULSORY | 8 | Implement --check, --dump-tokens, --dump-ast, --dump-symbols, --dump-ir, --emit-backend-ir, --capabilities, --help, --version, and --backend=llvm\|qbe (subject to actual supported choice). --check runs through semantic analysis and does not invoke the native backend. |
| 72 | CM-CLI-003 | Dump semantics and mutual exclusion | Driver and CLI | COMPULSORY | 8 | Each --dump-* action prints a deterministic human-readable stage dump to stdout and does not create final .s; --emit-backend-ir writes textual .ll or .ssa to -o PATH when supplied, or to stdout otherwise. Options --check and stage dumps are mutually exclusive with each other for simplicity; incompatible combinations cause command-misuse status. |
| 73 | CM-CLI-004 | --capabilities content | Driver and CLI | COMPULSORY | 8 | --capabilities reports language version, target, supported backend(s) and exact installed version(s), accepted source forms, resource limits, disabled preprocessing, and optional extensions. A selectable but unimplemented backend shall not be listed as supported. |
| 74 | CM-CLI-005 | Exit codes and stream discipline | Driver and CLI | COMPULSORY | 8 | Exit codes: 0 on successful requested action; 1 on source, file, unsupported-feature, compiler or external-backend error; 2 on invalid command line. Diagnostics go to stderr; stdout holds dumps or requested textual backend IL. A failed compilation must never be reported as success. |
| 75 | CM-DIA-001 | Diagnostic content and external-tool errors | Diagnostics | COMPULSORY | 8 | Source errors contain a stable category/code, severity, file path, 1-based line and column, and a concise explanation. Show related declaration location where helpful. External-tool errors identify the tool, command/arguments and its exit status; a source location is required only when available. |
| 76 | CM-DIA-002 | Required diagnostic categories | Diagnostics | COMPULSORY | 8 | The compiler shall distinguish at least LEXICAL_ERROR, SYNTAX_ERROR, NAME_ERROR, TYPE_ERROR, CALL_ERROR, RETURN_ERROR, CONTROL_FLOW_ERROR, UNSUPPORTED_FEATURE, UNSUPPORTED_PREPROCESSING_DIRECTIVE, UNSUPPORTED_LINE_SPLICING, IO_ERROR, BACKEND_ERROR and COMMAND_ERROR (or documented equivalents). |
| 77 | CM-DIA-003 | No preprocessing; C23 features reported as outside C Minor | Diagnostics | COMPULSORY | 8 | The scanner shall not preprocess #include, #define, #if, #ifdef, #pragma, #embed or %: directive forms. Comments containing these spellings remain valid. Unsupported C23 features shall be reported as outside C Minor when recognizable. |
| 78 | CM-DIA-004 | Bounded recovery and controlled failure responses | Diagnostics | COMPULSORY | 8 | Parser recovery may report independent errors but must not cause repeated or unbounded cascades, a crash, a hang, or successful assembly from invalid source. The compiler shall have a controlled response to missing input, permission failures, resource exhaustion and backend failure. |
| 79 | CM-NFR-001 | Offline Linux x86-64 build and test | Non-functional | COMPULSORY | 8 | The compiler source and test workflow shall build/run offline after installation of documented public dependencies in Linux x86-64. Students may develop elsewhere (including WSL2), but must demonstrate the required Linux target. |
| 80 | CM-NFR-002 | Quality minima and controlled LIMIT_ERROR | Non-functional | COMPULSORY | 8 | All minima in the preceding table are compulsory. Source exceeding a documented declared implementation limit may be rejected with a controlled LIMIT_ERROR; every program inside the minimum supported limits must work. |
| 81 | CM-NFR-003 | No crash/hang/memory corruption; 100 malformed inputs with 5 s timeout | Non-functional | COMPULSORY | 8 | Students shall ensure no unexplained crash, hang or compiler memory corruption on required tests. Every one of at least 100 distinct malformed/mutated inputs has a five-second compiler timeout; unknown outcomes are not passes. |
| 82 | CM-NFR-004 | Reproducible dumps, IR, backend IL and .s | Non-functional | COMPULSORY | 9 | For identical source, source-relative paths, compiler version, backend version, target and options, the stage dumps, student IR and emitted backend IL shall be reproducible. Deterministic .s is expected for the same complete installed toolchain and configuration. |
| 83 | CM-NFR-005 | Structured process arguments; no shell | Non-functional | COMPULSORY | 9 | When the driver launches external programs, it must use structured process arguments or equivalently safe quoting, not source-derived shell command interpolation. Source file names must never be evaluated as shell commands. |
| 84 | CM-VER-001 | Traceability record for every compulsory ID | Quality minima and verification (Section 12) | COMPULSORY | 9 | CSV ledger rows for all 98 compulsory IDs, validated against SHA-256-pinned srs_ids.txt and test_ledger.json. |
| 85 | CM-VER-002 | >=50 positive/negative cases covering all constructs | Quality minima and verification (Section 12) | COMPULSORY | 9 | 72 functional (36 pos + 36 neg) plus 39 reg, 8 bound, 100 robust, 37 e2e; srs_probe 226; goldens 180. |
| 86 | CM-VER-003 | Execution tests through student pipeline; no C compiled by GCC/Clang | Quality minima and verification (Section 12) | COMPULSORY | 9 | test_native: cminorcc -> llc -> gcc -c .s -> gcc -no-pie .o -> run, exit compared; llc spy proves only student IL reaches llc. |
| 87 | CM-VER-004 | Reproducible commands with tool versions and exit statuses | Quality minima and verification (Section 12) | COMPULSORY | 9 | run_demo.sh (set -e) logs commands; full_verify STEP log; versions in dependency_versions.md and --capabilities. |
| 88 | CM-VER-005 | Execution cases avoid UB; negatives nonzero with locations | Quality minima and verification (Section 12) | COMPULSORY | 9 | Self-tested UB oracle over 81 execution cases (0 UB); 36/36 negatives nonzero with path:line:col. |
| 89 | CM-VER-006 | Baseline acceptance incl. student-owned walkthrough | Quality minima and verification (Section 12) | COMPULSORY | 9 | Clean build, all suites, evidence and docs done; walkthrough prepared (viva_guide.md) but not held. |
| 90 | CM-DEL-001 | Source, runnable cminorcc, dependency list, build/test, examples, results | Deliverables and milestones (Section 13) | COMPULSORY | 9 | All present; checked automatically. |
| 91 | CM-DEL-002 | User guide | Deliverables and milestones (Section 13) | COMPULSORY | 9 | USER_GUIDE.md covers grammar, exclusions, flags, exit codes, environment, backend, limits, optional extensions. |
| 92 | CM-DEL-003 | Developer report | Deliverables and milestones (Section 13) | COMPULSORY | 9 | DEVELOPER_REPORT.md covers all 9 topics with resolving code pointers. |
| 93 | CM-DEL-004 | Output evidence for every stage plus failure diagnostics | Deliverables and milestones (Section 13) | COMPULSORY | 9 | Stage outputs for complete_demo.cm (loop + call) committed and regenerated; failure-diagnostic evidence is one UTF-16 PowerShell-polluted file (break_outside_loop.txt, 2026-12-10). |
| 94 | CM-DEL-005 | Test results, ledger, packages/licenses, assistance | Deliverables and milestones (Section 13) | COMPULSORY | 9 | test_results.md, test_ledger.json, traceability CSV, licenses, AI disclosure, viva guide. |
| 95 | CM-DEL-006 | Self-contained submission | Deliverables and milestones (Section 13) | COMPULSORY | 9 | Repository plus public apk/npm packages only; Linux run from repository copy. |
| 96 | CM-CHG-001 | Change control via documented course-wide amendment | Change and conflict control (Section 15) | COMPULSORY | 10 | Course-administration process; project builds on SRS v1.0 unchanged (IDs SHA-256 pinned). |
| 97 | CM-CHG-002 | Optional features preserve baseline; identified in capabilities/reports | Change and conflict control (Section 15) | COMPULSORY | 10 | cminor default; C17-only flags exit 2; .cm refused under c17; capabilities list optional_extensions; reports give scope/dependencies/test status. Stale doc lines remain. |
| 98 | CM-CHG-003 | Automated regression case per corrected compulsory defect | Change and conflict control (Section 15) | COMPULSORY | 10 | 39 reg_* regressions plus 180 goldens; 972e128 leak fix covered only by the opt-in ASan script (not routine). |
| 99 | OPT-IR-001 | Optional student IR optimization with before/after and regression evidence | Student IR and optional optimization (Section 9) | OPTIONAL | 7 | Optimizer (folding, propagation, CSE, strength reduction, DCE, branch folding) exists only for the C17 typed IR with --dump-ir/--dump-opt-ir and --opt reruns; C Minor IR has none (flags exit 2); no archived before/after artifact. |
| 100 | OPT-EXT-001 | Optional extra types, arrays, globals, pointers, aggregates | Optional extensions (Section 14) | OPTIONAL | 10 | Implemented in --lang=c17 with student semantics and lowering, documented libc/-lm dependencies, and tests (some sub-features marked untested in feature_matrix.md). |
| 101 | OPT-EXT-002 | Optional extra operators/literals/statements | Optional extensions (Section 14) | OPTIONAL | 10 | Implemented in --lang=c17 and identified in feature_matrix; C Minor baseline and exclusions unchanged. |
| 102 | OPT-EXT-003 | Optional second approved backend | Optional extensions (Section 14) | OPTIONAL | 10 | QBE not implemented; --backend=qbe gives BACKEND_ERROR; not listed in capabilities. |
| 103 | OPT-EXT-004 | Optional student optimization and output/reporting mechanisms | Optional extensions (Section 14) | OPTIONAL | 10 | C17 optimizer with behavior-preservation reruns; Studio web UI (optional reporting); llc -O0 only. |
| 104 | OPT-EXT-005 | Optional own toolchain/runtime or external library calls | Optional extensions (Section 14) | OPTIONAL | 10 | libc calls only in documented --lang=c17; no own assembler/linker/runtime; C Minor input never preprocessed (.cm refused under c17). The refusal has no automated test. |
| 105 | UNNUMBERED-A01 | Section 3 compulsory/excluded profile table (documentation-only) | Language | COMPULSORY | 4 | The Section 3 table defines the compulsory profile and the constructs excluded from the baseline (types, literal forms, operators, statements, function features, preprocessing). |
| 106 | UNNUMBERED-A02 | Appendix A framing: token separation, f(void) vs f() call, no comma operator (documentation-only) | Syntax | COMPULSORY | 10 | Whitespace/comments separate but never change tokens; zero-parameter functions are declared f(void) and called f(); no comma operator. |
| 107 | UNNUMBERED-A03 | Appendix A.2 semantic guards (documentation-only) | Syntax | COMPULSORY | 11 | Grammar permits shaped-but-invalid assignments for semantic rejection; guards require identifier lvalues, visible compatible functions, no globals, one int main(void), 0-6 params and final returns. |
| 108 | UNNUMBERED-A04 | Appendix B.1-B.4 positive acceptance examples (documentation-only) | Statements | COMPULSORY | 11 | The B.1-B.4 example programs must compile and exit with status 0. |
| 109 | UNNUMBERED-A05 | Appendix B.5 language-level negative cases (documentation-only) | Lexical | COMPULSORY | 12 | B.5 negative cases must yield the listed diagnostic categories with locations identifying the real offending input. |
| 110 | UNNUMBERED-B01 | Quality minima table: at least 50 distinct positive/negative test cases | Quality minima (Section 12 table) | UNNUMBERED (documentation-only reference; made compulsory by CM-NFR-002) | 8 | Section 12 table, row "Test cases": At least 50 distinct positive/negative cases, with production and boundary coverage. (SRS p.8) |
| 111 | UNNUMBERED-B02 | Quality minima table: 100 malformed inputs, 5 s per-case timeout | Quality minima (Section 12 table) | UNNUMBERED (documentation-only reference; restated by CM-NFR-003) | 8 | Section 12 table, row "Robustness": 100 mutated or malformed inputs; per-case compiler timeout 5 s. (SRS p.8) |
| 112 | UNNUMBERED-B03 | Quality minima table: Linux x86-64 / System V AMD64 ABI environment | Quality minima (Section 12 table) | UNNUMBERED (documentation-only reference; restated by CM-NFR-001) | 8 | Section 12 table, row "Environment": Linux x86-64, System V AMD64 ABI; offline after dependencies installed. (SRS p.8) |
| 113 | UNNUMBERED-C01 | Acceptance basis | Front matter | UNNUMBERED (normative; documentation-only reference) | 1 | All compulsory requirements, grammar and verification criteria; walkthrough pending, EXT-006/CM-DEL-004 gaps. |
| 114 | UNNUMBERED-C02 | Reference target Linux x86-64 SysV ELF | Front matter | UNNUMBERED (normative; documentation-only reference) | 1 | Triple x86_64-pc-linux-gnu; ELF64 x86-64 SYSV executable. |
| 115 | UNNUMBERED-C03 | Compulsory student stages; optional optimization stage; permitted backends | Front matter | UNNUMBERED (normative; documentation-only reference) | 1 | Five stages are team code; llc backend; optimization only in optional C17 mode. |
| 116 | UNNUMBERED-C04 | Requirement classification and stable identifiers | Front matter | UNNUMBERED (normative; documentation-only reference) | 1 | IDs used verbatim in ledger/tests; 98 compulsory pinned; OPTIONAL IDs not in ledger. |
| 117 | UNNUMBERED-C05 | Interpretation rules; no full-C23 conformance claim | Front matter | UNNUMBERED (normative; documentation-only reference) | 2 | No C23/C17 conformance claim in docs; language C Minor 1.0. |
| 118 | UNNUMBERED-C06 | Section 2 approved-tool table boundaries | Approved external tools (Section 2) | UNNUMBERED (normative; documentation-only reference) | 3 | Compulsory workflow uses approved tools; clang oracle crosses the 'not user C Minor source' boundary; PowerShell/Node/Docker only for optional/Windows layers. |
| 119 | UNNUMBERED-C07 | Section 3 compulsory/excluded language profile table | Compulsory C Minor language profile (Section 3) | UNNUMBERED (normative; documentation-only reference) | 3 | Compulsory features implemented; excluded ones rejected and listed in --capabilities excluded. |
| 120 | UNNUMBERED-C08 | Section 12 quality-minima table | Quality minima and verification (Section 12) | UNNUMBERED (normative; documentation-only reference) | 8 | Limits defined and reported; bound_* and 100 robust inputs with 5 s timeout. |
| 121 | UNNUMBERED-C09 | Milestones M1-M6 exit evidence | Deliverables and milestones (Section 13) | UNNUMBERED (normative; documentation-only reference) | 9 | M2-M5 evidenced; M1 Appendix C tiny-IL smoke compile not evidenced; M6 walkthrough pending. |
| 122 | UNNUMBERED-C10 | Appendix A normative compulsory grammar implemented completely | Appendix A | UNNUMBERED (normative; documentation-only reference) | 10 | Every Appendix A production maps to parser.y (and parser_rd.c); extras are diagnostic/recovery only. |
| 123 | UNNUMBERED-C11 | Appendix A semantic guards, f(void)/f(), no comma operator | Appendix A | UNNUMBERED (normative; documentation-only reference) | 11 | Guards enforced in semantic.c and parser actions. |
| 124 | UNNUMBERED-C12 | Appendix B acceptance examples B.1-B.5 | Appendix B | UNNUMBERED (normative; documentation-only reference) | 11 | B.1-B.4 run natively; every B.5 row probed incl. backend/IO .s preservation. |
| 125 | UNNUMBERED-C13 | Appendix C tool recipes and driver examples | Appendix C | UNNUMBERED (normative; documentation-only reference) | 12 | One-command LLVM path and all C.5 flags work; QBE recipes N/A. |

## 4. Complete Requirement Traceability Matrix

Status was determined independently from the source code and the fresh 2026-12-15 test evidence, not copied from `docs/requirement_traceability.csv`. Where the two disagree, Section 10.3 lists the differences.

| Requirement ID | Requirement Name | SRS Page | Requirement Description | Implementation Status | Implementation Files | Test Evidence |
|---|---|---:|---|---|---|---|
| CM-SCP-001 | Accept compulsory programs; reject invalid with useful diagnostics | 3 | The compiler shall accept every compulsory C Minor program, reject invalid/unsupported source with useful diagnostics, and preserve specified behavior. | **FULLY IMPLEMENTED** | compiler/src/driver.c; compiler/src/compiler.c; lexer.l; parser.y; semantic.c | pos_* 36/36, e2e_pos_* 36/36, neg_n_* 36/36, robust_000-099 100/100, srs_probe 226/226 - PASS |
| CM-SCP-002 | Student-implemented compiler stages | 3 | Students shall personally implement lexing, parsing/AST, semantic analysis/symbol tables, an inspectable student IR and IR-to-backend-IL translation (optimization optional). | **IMPLEMENTED BUT NOT VERIFIED** | lexer.l; parser.y; ast.c; semantic.c; ir_builder.c; ir.c; llvm_lowering.c | dump_* 5/5, reg_student_ir_distinct, ir_validate_unit, goldens 180/180 - PASS; personal authorship not automatable (17/23 commits AI co-authored, disclosed) |
| CM-SCP-003 | Single self-contained source; no preprocessing | 3 | Input shall be exactly one self-contained .cm or .c file with no preprocessor; directives and line splicing are rejected. | **FULLY IMPLEMENTED** | compiler/src/driver.c (driver_parse_args, valid_source_suffix); lexer.l (#, %:, splice rules) | probe CLI-001 two sources/.txt/.c, neg_n_include, neg_n_pct, neg_n_splice, probe EXT-006 - PASS |
| CM-SCP-004 | Normal compile emits backend-generated x86-64 .s | 3 | The normal command shall produce backend-generated x86-64 GNU assembly; the team demonstrates .o, linking and execution with approved tools. | **FULLY IMPLEMENTED** | compiler/src/backend.c (backend_llc_emit_asm); process.c; driver.c; scripts/run_demo.sh | e2e_pos_* + e2e_cg_long_identifiers 37/37, asm_deterministic, srs_conformance EXT-005 36/36, demo exit 0 - PASS |
| CM-SCP-005 | C Minor teaching profile, not ISO C23 | 3 | The language is C Minor, not ISO C23; unsupported C23 constructs must not be presented as inherently invalid C23. | **FULLY IMPLEMENTED** | lexer.l (cm_is_reserved_c23, unsupported rules); parser.y | reg_kw_* 7/7, probe LEX-001 reserved x21, neg_n_float/arr/char, reg_ptr_decl - PASS (wording verified by inspection) |
| CM-SCP-006 | Source-to-executable trace with loop and call | 3 | The submission shall show a source->tokens->AST->symbols/diagnostics->IR->backend IL->asm->object->executable trace including a loop and a function call. | **FULLY IMPLEMENTED** | scripts/run_demo.sh; examples/complete_demo.cm; outputs/demo/ | full_verify demo step exit 0, reg_dumps_deterministic - PASS |
| CM-SCP-007 | Approved public dependencies; reproducible build/test | 3 | The compiler shall be buildable with approved public dependencies, with reproducible build and test procedures and no project-specific runtime. | **FULLY IMPLEMENTED** | compiler/Makefile; Dockerfile; scripts/full_verify_linux.sh; docs/dependency_versions.md | build PASS 0 warnings, srs_conformance CM-DEL-001 PASS, native e2e without runtime - PASS (llc 20.1.8 vs 23.1.3 documented under EXT-004) |
| EXT-001 | Default implementation languages | 3 | Compiler in C11; harness Python/Bash; Studio JS/TS and PowerShell outside compiler. | **FULLY IMPLEMENTED** | compiler/src/*.c; compiler/Makefile; tests/run_tests.py | build (Linux, 0 warnings); include grep (std/OS headers only) |
| EXT-002 | Permitted scanner/parser mechanisms; student-authored lexer/grammar | 3 | Team Flex lexer.l + Bison parser.y (Linux canonical); handwritten parser_rd.c fallback on Windows. | **FULLY IMPLEMENTED** | compiler/src/lexer.l; compiler/src/parser.y; compiler/src/parser_rd.c; compiler/Makefile | Linux suite 275/275; goldens 180/180; capabilities_linux.txt frontend: flex+bison |
| EXT-003 | Student semantics/IR/lowering; prohibited substitutes | 3 | semantic.c, ir_builder.c, llvm_lowering.c are team code; no LLVM/Clang libraries linked. | **FULLY IMPLEMENTED** | compiler/src/semantic.c; compiler/src/ir_builder.c; compiler/src/llvm_lowering.c | ir_validate_unit; llvm_ir_verifier_all_positive; reg_student_ir_distinct; srs_conformance:EXT-005 static |
| EXT-004 | Approved backend family; one selected; version documented | 4 | LLVM llc only (20.1.8 instead of reference 23.1.3, documented with target and compatibility tests); QBE refused with BACKEND_ERROR. | **FULLY IMPLEMENTED** | compiler/src/backend.c; compiler/src/driver.c; docs/dependency_versions.md; docs/known_limitations.md | e2e_* (37); reg_backend_unknown_exit2; capabilities_linux.txt |
| EXT-005 | Backend limited to machine-level work | 4 | llc -O0 receives only student .ll; argv and output verified by llc spy. | **FULLY IMPLEMENTED** | compiler/src/backend.c; compiler/src/process.c; scripts/srs_conformance_checks.py | srs_conformance:EXT-005 PASS (36/36) |
| EXT-006 | GCC only assembles/links; GCC/Clang never compile C Minor source | 4 | Pipeline compliant (gcc only on .s/.o), but test-only UB oracle in srs_conformance_checks.py compiles C Minor test programs with clang -x c, conflicting with the literal NEVER. | **PARTIALLY IMPLEMENTED** | compiler/src/backend.c; tests/run_tests.py; scripts/run_demo.sh; scripts/srs_conformance_checks.py | e2e_* (37); demo; srs_conformance:EXT-005; srs_conformance:CM-VER-005 (oracle use) |
| EXT-007 | No preprocessing in C Minor source pipeline | 4 | Directives rejected by lexer; no -E; C17 preprocessor reachable only for .c with --lang=c17 (.cm refused, exit 2). | **FULLY IMPLEMENTED** | compiler/src/lexer.l; compiler/src/lexer_support.c; compiler/src/driver.c | neg_n_include; neg_n_pct; reg_pp_*; srs_probe B.5; manual: --lang=c17 x.cm exit 2 |
| EXT-008 | Team reproducible build/test procedures with recorded results | 4 | Makefile, run_tests.py (ledger with expected/observed), full_verify_linux.sh STEP log, run_demo.sh commands.log, dependency_versions.md. | **FULLY IMPLEMENTED** | compiler/Makefile; tests/run_tests.py; scripts/full_verify_linux.sh; scripts/full_verify.ps1; docs/dependency_versions.md | full_verify_linux 9/9; test_ledger.json 472 PASS; full_verify.ps1 PASS=23 |
| EXT-009 | Disclosure of third-party/generated/AI material; ownership | 4 | Licenses, generated files and AI tools (Cursor, Grok Build, Claude Opus 5.5) disclosed and checked; ownership demonstration pending at walkthrough. | **FULLY IMPLEMENTED** | docs/ai_assistance_disclosure.md; docs/third_party_licenses.md; docs/viva_guide.md | srs_conformance:EXT-009 PASS; manual trailer cross-check |
| EXT-010 | No project-specific runtime; same-file calls only | 4 | Plain gcc -no-pie link, no -l flags; undefined functions rejected (NAME_ERROR). | **FULLY IMPLEMENTED** | compiler/src/semantic.c; tests/run_tests.py; scripts/run_demo.sh | e2e_* (37); demo; srs_probe B.5 proto no def |
| CM-LANG-001 | int is the only value type; restricted void | 4 | The only value/object/parameter type is signed 32-bit int; void is allowed only as a return type or the sole (void) parameter marker. | **FULLY IMPLEMENTED** | parser.y (type_spec, param_list_opt, param, local_decl); semantic.c (require_int) | neg_n_float, neg_n_typeassign, neg_n_voidarg, reg_ptr_decl, probe SYN void param named, SEM void as value - PASS |
| CM-LANG-002 | Compilation unit structure and int main(void) | 4 | A unit has one or more functions and exactly one int main(void), no globals, and every declared function has exactly one compatible definition. | **FULLY IMPLEMENTED** | parser.y (program, external); semantic.c (declare_function, pass_collect_externals) | neg_n_nomain/badmain/mainargs/undefn/dupfn, probe LANG-002 global x2, SEM two mains, proto/def mismatch, SYN empty file - PASS |
| CM-LANG-003 | 0-6 int params, declare before call, recursion | 4 | Functions take 0-6 int parameters, are declared before calls, support recursion and mutual recursion, with no external/built-in functions. | **FULLY IMPLEMENTED** | parser.y (param_list, arg_list); semantic.c (register_function, analyze_expr EXPR_CALL) | bound_params6, neg_n_7params, neg_n_call7, reg_call_before_decl, reg_call_after_proto_ok, reg_self_recursion_ok, e2e_pos_mutual, probe STM-004 mutual recursion - PASS |
| CM-LANG-004 | Scalar int locals, single declarator, shadowing, for-scope | 4 | Each local is one scalar int with optional initializer; inner-block shadowing allowed, same-scope redeclaration rejected; for-init declarations scoped to the loop. | **FULLY IMPLEMENTED** | parser.y (local_decl); semantic.c (analyze_local, analyze_block, analyze_stmt STMT_FOR); scope.c | neg_n_redef, reg_loc_name, e2e_pos_shadow, probe LANG-004 multi-declarator, SEM for-var invisible after loop - PASS |
| CM-LANG-005 | Exit status is the only compulsory output | 4 | Only main's exit status is compulsory output; printf/cm_print_int/cm_print_char are neither predefined nor reserved. | **FULLY IMPLEMENTED** | llvm_lowering.c (lower_function); semantic.c | probe LANG-005 nonzero exit propagates (42), e2e_pos_* - PASS; non-reservation of print names manually verified (Windows build), no automated test |
| CM-LANG-006 | --capabilities documents exclusions/limits; extensions don't change baseline | 5 | --capabilities shall document exclusions and limits, and optional extensions never change the compulsory grammar. | **FULLY IMPLEMENTED** | driver.c (driver_capabilities_text); compiler.h (CMINOR_MAX_*) | cli_capabilities, reg_capabilities_exclusions, probe CLI-004 caps x8, LANG-006 caps: exclusions, cminor_golden 180/180 - PASS |
| CM-LEX-001 | Identifiers, token locations, keywords and reserved words | 5 | ASCII identifiers; tokens track path and 1-based line/column; only the 9 C Minor keywords, other C23 reserved words unusable as identifiers. | **FULLY IMPLEMENTED** | lexer.l (cm_is_reserved_c23, cm_user_action, IDENT rule); lexer_support.c (is_reserved_c23, dump_tokens); token.h | reg_kw_* 7/7, probe reserved x21, reg_loc_name/undeclared/lexer_token_start (exact line:col), dump_tokens_flex_kinds, token goldens 36 - PASS |
| CM-LEX-002 | Decimal integer literal forms and range | 5 | Only 0 or [1-9][0-9]* up to 2147483647 is accepted; 00, 012, 0x10, 0b10, 4u, 1.0, 2147483648 are single unsupported/malformed literals. | **FULLY IMPLEMENTED** | lexer.l (literal rules 230-266); lexer_support.c | neg_n_hex/oct/big, reg_lit_4u/1_0/1e5/12abc, probe LEX-002 x6, B.5 literal rows - PASS |
| CM-LEX-003 | Whitespace, comments and token boundaries | 5 | Ignore ASCII whitespace incl. VT/FF/CRLF, recognise // and non-nested /* */ comments preserving token boundaries; unterminated block comments are errors. | **FULLY IMPLEMENTED** | lexer.l (WS, LINE_COMMENT, BLOCK_COMMENT, unterminated rule); lexer_support.c (skip_ws_comments) | probe LEX-003 VT/FF, // to EOF, #/%: in comments, B.5 int/**/name, pos_b1/e2e_pos_b1, neg_n_untermin - PASS |
| CM-LEX-004 | Required operators; unsupported operators diagnosed | 5 | Recognise required punctuators/operators with longest match; unsupported multi-character operators (++, --, +=, <<, ?) are reported, not split. | **FULLY IMPLEMENTED** | lexer.l (UNSUPPORTED2/3, ?, bitwise, operator rules) | neg_n_pp/shift/ternary/bitand, reg_loc_lexer_token_start, probe LEX-004 ops x13 - PASS (edge: <% %> digraphs rejected as SYNTAX_ERROR) |
| CM-LEX-005 | Preprocessing directive position | 5 | # or %: at directive position raises UNSUPPORTED_PREPROCESSING_DIRECTIVE; elsewhere outside comments it is a lexical error. | **FULLY IMPLEMENTED** | lexer.l (cm_user_action, cm_keep_line_start, # and %: rules); lexer_support.c | neg_n_include, neg_n_pct, reg_pp_after_spaces/after_comment/tab_digraph, reg_hash_midline_still_lexical, probe DIA-003 x5 - PASS |
| CM-LEX-006 | Line splicing, CRLF locations, non-ASCII | 5 | Backslash-newline (LF/CRLF) outside comments gets UNSUPPORTED_LINE_SPLICING with no joining; LF/CRLF give correct locations; non-ASCII is diagnosed. | **FULLY IMPLEMENTED** | lexer.l (splice rule, cm_user_action, default rule); lexer_support.c | neg_n_splice, probe LEX-006 splice LF/CRLF, reg_loc_crlf (exact 3:7), probe LEX-006 non-ASCII - PASS |
| CM-LEX-007 | Controlled lexical errors; full Appendix A token coverage | 5 | Unknown chars, quoted tokens, invalid literals and unterminated tokens yield controlled errors; no silent deletion; lexer supports all Appendix A syntax. | **FULLY IMPLEMENTED** | lexer.l (string/char rules, default rule); lexer_support.c (lexer_handwritten_tokenize) | neg_n_str/char/untermin, probe LEX-007 x4, robust_000-099 100/100, token goldens - PASS (no dedicated unterminated-quote test) |
| CM-SYN-001 | All Appendix A productions with precedence | 5 | Implement every compulsory Appendix A production with listed precedence/associativity; reject unsupported forms. | **FULLY IMPLEMENTED** | parser.y (rules 262-899, %expect 0, %precedence); parser_rd.c | pos_*/e2e_pos_* 36+36, probe SYN x14, EXP-002 precedence/left assoc, neg_n_else/missing_semi/emptypar - PASS |
| CM-SYN-002 | Inspectable AST | 5 | Construct an inspectable AST covering prototypes, bodies, params, locals, blocks, expressions, calls, conditionals, loops and jumps/returns. | **FULLY IMPLEMENTED** | compiler/include/ast.h; ast.c (ast_print_program etc.); parser.y actions | dump_--dump-ast, AST goldens 36 byte-identical (all node kinds) - PASS |
| CM-SYN-003 | AST source spans; stable precedence-revealing --dump-ast | 5 | Retain source spans in the AST; --dump-ast is stable and distinguishes parenthesization and precedence. | **FULLY IMPLEMENTED** | parser.y (%locations, LOC_SPAN); ast.h (Span); ast.c (print_span_suffix) | reg_dumps_deterministic, probe NFR-004, cminor_golden 180/180 (Group nodes), probe SYN-003 - PASS |
| CM-SYN-004 | Declaration placement and dangling else | 5 | Declarations only as block items or for-initializers; else binds to the closest unmatched if. | **FULLY IMPLEMENTED** | parser.y (block_item, stmt, if_stmt %prec, for_init); parser_rd.c (parse_statement) | reg_syn004_if_bare_decl, reg_syn004_while_bare_decl, probe SYN-004 x2, probe SYN dangling else (run) - PASS |
| CM-SYN-005 | Syntax recovery; never accept invalid input | 5 | Report independent later syntax errors where possible, never accept invalid input or produce .s, and distinguish grammar rejection from unsupported extensions. | **FULLY IMPLEMENTED** | parser.y (error TOK_SEMI, %destructor, yyerror); parser_rd.c (synchronize_*); compiler.c (compile_source gate) | reg_syntax_recovery, probe SYN-005, DIA-004 bounded cascade, reg_sem005_no_asm_on_error, robust_* - PASS (no .s test for syntax-error input; casts/comma/globals reported as SYNTAX_ERROR) |
| CM-SEM-001 | Scopes and name resolution | 5 | Implement file-level function signature lookup, function parameter scope, nested block scopes and for-initializer declaration scopes. Resolve each variable or function use to the correct declaration. | **FULLY IMPLEMENTED** | `compiler/src/semantic.c` — `pass_collect_externals` (527), `analyze_function` (489), `analyze_block` (448), `analyze_stmt` STMT_FOR (391-415), `analyze_expr` EXPR_VAR (201) / EXPR_CALL (256-300); `compiler/src/scope.c` — `scope_push` (35), `scope_lookup` (72), `scope_lookup_current` (85), `scope_declare` (92); `compiler/src/symbol_table.c` — `symbol_create` (28); `compiler/src/ir_builder.c` — `slot_for_key` (149), `new_local` (142): unique local identities | run_tests.py `pos_shadow` / `e2e_pos_shadow`: inner block shadows outer → --check rc=0, native exit 0 (PASS); srs_probe.py `SEM for-var invisible after loop`: expect NAME_ERROR → `undeclared identifier 'i'` rc=1 (PASS); `SEM for-var shadows outer` → runs, exit 0 (PASS); `SEM local shadows function name` → exit 0 (PASS); run_tests.py `pos_proto`, `pos_mutual` / `e2e_pos_mutual`: prototype lookup and mutual recursion (PASS); Windows (handwritten frontend) spot check: `--dump-ir` on a program with a shadowed `x` gives distinct slots `x.1` / `x.2`, and the inner assignment updates only `x.2` |
| CM-SEM-002 | Declaration rules and prototype compatibility | 5 | Enforce declaration-before-use, unique local/parameter declaration within a scope, legal inner shadowing, function prototype/definition compatibility and no undefined user function. | **FULLY IMPLEMENTED** | `compiler/src/semantic.c` — `declare_function` (85-135), `register_function` (75), `analyze_local` (328-360), `analyze_function` param loop (493-512), `pass_collect_externals` undefined check (551-558), EXPR_CALL ordering check (268-280) | run_tests.py negatives (--check, expect rc=1 + category): `neg_n_redef` NAME_ERROR, `neg_n_und` NAME_ERROR, `neg_n_undefn` NAME_ERROR (`function 'f' declared but not defined`), `neg_n_dupfn` NAME_ERROR, all PASS; run_tests.py `reg_call_before_decl` (expect NAME_ERROR) and `reg_call_after_proto_ok` (rc=0), both PASS; srs_probe.py: `SEM use before decl`, `SEM call before decl (def later)`, `SEM proto/def param mismatch` (TYPE_ERROR), `SEM proto/def return mismatch` (TYPE_ERROR), `SEM duplicate definition`, `SEM dup param`, `SEM param redeclared in body top block`, all PASS; Legal shadowing: `pos_shadow`, `SEM for-var shadows outer`, both PASS |
| CM-SEM-003 | Expression typing, lvalues and void misuse | 5 | Annotate every AST expression with int or void result category and whether it is a modifiable int identifier lvalue. Reject undeclared variables, assignment to functions, assigning to a non-lvalue and using void results as values. | **FULLY IMPLEMENTED** | `compiler/include/ast.h` — Expr fields `inferred_type`, `is_lvalue`, `resolved_symbol` (191-193); `compiler/src/semantic.c` — `require_int` (137), `is_modifiable_lvalue` (152), `analyze_expr` (162-302), `analyze_local` void-initializer check (336-340) | srs_probe.py (all PASS, rc=1 with the expected category): `SEM undeclared var` NAME_ERROR, `SEM assign to function` TYPE_ERROR, `SEM assign to non-lvalue` TYPE_ERROR, `SEM assign to literal` TYPE_ERROR, `SEM void as value` TYPE_ERROR, `SEM return void call in int fn`, `SEM fn name as value`; positive `SEM (x) = 1 parenthesized lvalue` → exit 0; run_tests.py `neg_n_voidarg` (`return f();` where f is void → TYPE_ERROR `return value has void type`), PASS; Caveat: the CSV cites `neg_n_typeassign` and `neg_n_intvoid` for this ID, but those fixtures produce SYNTAX_ERROR (`int x = void;`) and RETURN_ERROR (`return;` in an int function). Neither exercises SEM-003 annotation. |
| CM-SEM-004 | Call, loop-jump, return-form and main checks | 6 | Check call argument counts and function categories; direct calls only, with 0..6 int arguments. Check loop-only break/continue; function return forms; the exact main signature; and the final-return course restriction in Section 8. | **FULLY IMPLEMENTED** | `compiler/src/semantic.c` — EXPR_CALL (256-300), `analyze_return` (304-326), STMT_BREAK/CONTINUE (421-433), `has_final_return` (477), `analyze_function` final-return check (517-521), `pass_collect_externals` main check (542-549), `declare_function` 6-param check (88-93); `compiler/src/parser_rd.c` (Windows) / `compiler/src/parser.y` (Linux reference) — 6-parameter/6-argument caps (parser_rd.c 313-321, 655; parser.y 377, 892) | run_tests.py (all PASS): `neg_n_argc` CALL_ERROR, `neg_n_call7` CALL_ERROR, `neg_n_7params` UNSUPPORTED_FEATURE, `neg_n_break`/`neg_n_cont` CONTROL_FLOW_ERROR, `neg_n_voidret`/`neg_n_intvoid`/`neg_n_nofinal` RETURN_ERROR, `neg_n_badmain`/`neg_n_mainargs` TYPE_ERROR, `neg_n_nomain` NAME_ERROR, `neg_n_voidarg` TYPE_ERROR; `pos_six`/`e2e_pos_six` 6-argument call runs; srs_probe.py (all PASS): `SEM too many args`, `SEM too few args`, `SEM 7 params`, `SEM 7 args`, `SEM call a variable`, `SEM no main`, `SEM two mains`, `SEM void main`, `SEM main(int)`, `SEM main() C23 spelling`, `SEM main prototype only`, `SEM continue outside loop`, `STM-006 final item is block`, `STM-006 final item ; after return`, `STM-006 int fn w/o final return`, `STM-005 int return;`; srs_conformance_checks.py `CM-SEM-007`: 4 final-return violations rejected with RETURN_ERROR (PASS) |
| CM-SEM-005 | No .s from invalid source | 6 | Report semantic errors before final backend emission. No complete .s file shall be produced from a source that fails syntax or semantic analysis. | **FULLY IMPLEMENTED** | `compiler/src/compiler.c` — `compile_source` (34-116); `compiler/src/driver.c` — `driver_run` (333-339 gating; backend call 417) | run_tests.py `reg_sem005_no_asm_on_error`: `return x;` with `-o reg_sem005_out.s` → rc=1 and the file is absent (PASS); srs_probe.py `SEM-005 no .s from invalid source` (PASS); srs_conformance_checks.py `CM-VER-005`: 36/36 negative cases give a nonzero exit (PASS) |
| CM-SEM-006 | --dump-symbols content | 6 | Implement --dump-symbols with names, kinds, lexical scopes, source locations, function signatures and name-resolution relationships; outputs shall be reproducible for fixed input. | **PARTIALLY IMPLEMENTED** | `compiler/src/semantic.c` — `semantic_dump_symbols` (578-605), `track_symbol` (40); `compiler/src/driver.c` — `driver_run` dump_symbols branch (349-355) | run_tests.py `dump_--dump-symbols`: complete_demo.cm → rc=0, non-empty stdout (PASS). This checks presence only, not content.; srs_probe.py `SEM-006 dump-symbols` (PASS; checks for a `# Symbols` header and line count); run_tests.py `reg_dumps_deterministic` and the golden comparison (180/180 byte-identical, includes `*.symbols.txt`) cover reproducibility (PASS); Windows spot check, 2026-12-15: a program that uses a shadowed `x` and a for-variable `i` gives lines like `local int x scope=3 @5:9`, with no use→declaration mapping and no scope parent chain |
| CM-SEM-007 | No proof obligations beyond the bounded rule | 6 | A compiler is not required to prove definite initialization, termination or absence of every undefined-behavior case. Compulsory runtime tests use programs within the defined behavior contract. | **FULLY IMPLEMENTED** | `compiler/src/semantic.c` — `has_final_return` (477), `analyze_function` (516-521); `scripts/srs_conformance_checks.py` — CM-SEM-007 check and CM-VER-005 oracle | srs_conformance_checks.py `CM-SEM-007`: 8 no-proof-needed programs accepted; 4 bounded-rule violations rejected with RETURN_ERROR (PASS, Linux 2026-12-15); srs_conformance_checks.py `CM-VER-005`: 81 execution cases → {OK: 81, UB: 0} (PASS); run_tests.py `neg_n_nofinal` (PASS) |
| CM-EXP-001 | Supported expression forms | 6 | Support int literals, identifiers, parentheses, direct calls, unary + - !, binary arithmetic, relational, equality, logical and assignment. | **FULLY IMPLEMENTED** | parser.y (expression levels); ir_builder.c (gen_expr, binop_ir_name); llvm_lowering.c | pos_unary/parens/assign/call_chain/arith/relops/logic + e2e, probe EXP-001 unary chains - PASS |
| CM-EXP-002 | Precedence, associativity and assignment lvalues | 6 | Follow Appendix A precedence, left-to-right binary associativity, right-to-left assignment, with only (parenthesized) local/param identifiers as assignment targets. | **FULLY IMPLEMENTED** | parser.y (assignment_expr..multiplicative_expr); semantic.c (is_modifiable_lvalue) | probe EXP-002 left assoc/precedence/a=b=3, SEM (x)=1, SEM assign to non-lvalue/literal/function, e2e_pos_b1 - PASS |
| CM-EXP-003 | int results and 0/1 truth values | 6 | Non-void expressions are int; comparisons/equality/logical yield 0 or 1; conditions test zero; !x is 1 iff x is 0. | **FULLY IMPLEMENTED** | llvm_lowering.c (icmp+zext, br); ir_builder.c (gen_short_circuit); semantic.c | probe EXP-003 bool 0/1, CG-003, pos_relops/logic, llvm_ir_verifier_all_positive 36/36 - PASS |
| CM-EXP-004 | Truncating signed division and remainder | 6 | Signed division truncates toward zero and a == (a/b)*b + a%b; UB cases are avoided by tests. | **FULLY IMPLEMENTED** | ir_builder.c (binop_ir_name sdiv/srem); llvm_lowering.c | probe EXP-004 x2, pos_divrem/e2e_pos_divrem, srs_conformance CM-VER-005 81 OK/0 UB - PASS |
| CM-EXP-005 | Short-circuit && and \|\| | 6 | && and \|\| short-circuit so the right operand (including calls/assignments) is not evaluated when the left decides. | **FULLY IMPLEMENTED** | ir_builder.c (gen_short_circuit) | pos_sc/e2e_pos_sc, pos_b3/e2e_pos_b3, probe B.3, EXP-005 short-circuit fn call - PASS |
| CM-EXP-006 | Left-to-right operand/argument evaluation | 6 | Binary operands and call arguments evaluate left to right, each completing first; assignment evaluates its right operand before storing. | **FULLY IMPLEMENTED** | ir_builder.c (gen_expr EXPR_BINARY/ASSIGN/CALL) | probe EXP-006 left-to-right args/binary/assignment value, pos_sidefx/e2e_pos_sidefx - PASS |
| CM-EXP-007 | Sequencing preserved through IR and backend IL | 6 | Nested calls, assignments and expression statements preserve the sequencing order through student IR and backend IL. | **FULLY IMPLEMENTED** | ir_builder.c (gen_expr, gen_stmt); llvm_lowering.c (lower_function) | pos_call_chain/assign/sidefx + e2e, probe STM-001 expression statements, IR/LL goldens, srs_conformance EXT-005 & CM-VER-005 - PASS |
| CM-EXP-008 | Signed 32-bit results; i1 normalised to i32 0/1 | 6 | Lowered integer operations preserve signed 32-bit results (LLVM i32); boolean tests use i1 and exposed results are normalised to i32 0/1. | **FULLY IMPLEMENTED** | llvm_lowering.c (lower_function) | probe CG-003, EXP-008 i32 wrap-free large, llvm_ir_verifier_all_positive 36/36, LL goldens - PASS |
| CM-STM-001 | Supported statement forms | 6 | Support blocks, mixed declarations/statements, expression and empty statements, if/else, while, for, break, continue and return. | **FULLY IMPLEMENTED** | parser.y (stmt, block_items); semantic.c (analyze_stmt); ir_builder.c (gen_stmt, gen_block) | pos_ifelse/while/for/nested_if/nested_loop/break/continue + e2e, probe SYN null statements, STM-001 - PASS |
| CM-STM-002 | for-loop forms and for-declaration scope | 6 | for init may be empty, an expression or one int declaration; condition/update optional (missing condition = true); for-declared variable invisible after the loop. | **FULLY IMPLEMENTED** | parser.y (for_init, for_cond_opt, for_update_opt, for_stmt); semantic.c; ir_builder.c (gen_stmt STMT_FOR) | pos_for/for_empty/for_cont + e2e, probe STM-002 x2, SEM for-var invisible after loop - PASS |
| CM-STM-003 | break/continue semantics | 6 | break exits the innermost loop; continue goes to condition (while) or update then condition (for); both invalid outside loops. | **FULLY IMPLEMENTED** | ir_builder.c (push_loop, pop_loop, gen_stmt); semantic.c (loop_depth checks) | probe STM-003 x3, neg_n_break, neg_n_cont, B.5 break outside, pos_break/continue/while_break/for_cont + e2e - PASS |
| CM-STM-004 | int/void functions, six args, early returns, recursion, exact main | 6 | Support int and void functions, up to six int arguments, early returns, prototypes and direct/mutual recursion; main is exactly int main(void). | **FULLY IMPLEMENTED** | parser.y (type_spec, func_proto, func_def); semantic.c; ir_builder.c (gen_function); llvm_lowering.c | pos_six/early/fact/mutual/void/proto/b2/b4 + e2e, probe STM-004 x5, neg_n_badmain/mainargs, SEM main() - PASS |
| CM-STM-005 | Return forms match function type | 6 | int functions return an int expression; void functions use return; or fall off the end; mismatches are errors. | **FULLY IMPLEMENTED** | semantic.c (analyze_return); llvm_lowering.c (implicit ret void) | neg_n_voidret, neg_n_intvoid, neg_n_voidarg, probe STM-005 x2, B.5 return rows, e2e_pos_void - PASS |
| CM-STM-006 | Final top-level return in every int function | 6 | Every int function including main must end with an explicit top-level return <int-expression>; statement. | **FULLY IMPLEMENTED** | semantic.c (has_final_return, analyze_function) | neg_n_nofinal, probe STM-006 x3, B.5 missing final return, srs_conformance CM-SEM-007 - PASS |
| CM-IR-001 | Documented, distinct student IR | 7 | Define a documented, inspectable student intermediate representation (e.g., three-address code or control-flow graph) distinct from both source AST and selected backend IL. Generating backend IL directly from AST without an independent student IR does not satisfy this stage. | **FULLY IMPLEMENTED** | `compiler/include/ir.h` — IR data model (IRValue/IRInstrKind/IRBlock/IRFunction/IRModule); `compiler/src/ir_builder.c` — `generate_ir` (746), `gen_function` (645), `gen_stmt` (446), `gen_expr` (321); `compiler/src/ir.c` — `ir_validate` (446), `ir_validate_function` (289); `compiler/src/ir_printer.c` — `ir_dump` (150); `docs/ir_specification.md` | run_tests.py `dump_--dump-ir` (PASS), `reg_student_ir_distinct` (IR ≠ .ll, no `define` in the IR; PASS), `ir_validate_unit` (`tests/unit/ir_validate_test.c`: 0 failures; PASS); srs_probe.py `IR-004 student IR differs from LLVM IL` (PASS); srs_conformance_checks.py `EXT-005`: for 36/36 examples, the IR handed to llc equals `--emit-backend-ir` output (PASS) |
| CM-IR-002 | IR content coverage | 7 | The IR shall represent constants, unique local/parameter identities, assignment, signed arithmetic, comparison, boolean normalization, branches, labels, direct calls, call arguments, return values and function boundaries. | **FULLY IMPLEMENTED** | `compiler/src/ir_builder.c` — `xname_with_id` (59), `new_local` (142), `slot_for_key` (149), `binop_ir_name` (206), `gen_short_circuit` (235), `gen_expr` (321), `gen_function` (645-745); `compiler/include/ir.h` — instruction kinds; `compiler/src/ir_printer.c` — `instr_dump` (47) | run_tests.py `dump_--dump-ir`, `e2e_cg_long_identifiers` (native exit 0), 37 native `e2e_*` programs (all PASS); Golden `tests/golden/cminor/*.ir.txt` byte-identical (Linux, 36 examples); Windows `--dump-ir` spot check: a function with `<`, `while`, `break`, `continue`, `&&`, `\|\|`, `!` and unary `-` shows every listed construct |
| CM-IR-003 | Explicit, consistent IR control flow | 7 | Explicit IR control flow shall preserve if/else, loops, break/continue, early returns, recursion and short-circuit semantics; label destinations and temporary definitions shall be consistent. | **FULLY IMPLEMENTED** | `compiler/src/ir_builder.c` — `push_loop` (176), `pop_loop` (191), `gen_short_circuit` (235), `gen_stmt` IF (464) / WHILE (498) / FOR (529) / BREAK (589) / CONTINUE (598) / RETURN (607); `compiler/src/ir.c` — `ir_check_use` (249), `ir_define_temp` (277), `ir_validate_function` (289-444); `compiler/src/compiler.c` — `ir_validate` call (86-95) | run_tests.py `ir_validate_unit`: hand-built malformed IR rejected, 0 failures (PASS); run_tests.py native runs (exit code compared): `e2e_pos_ifelse`, `e2e_pos_nested_if`, `e2e_pos_while_break`, `e2e_pos_break`, `e2e_pos_continue`, `e2e_pos_for_cont`, `e2e_pos_early`, `e2e_pos_fact`, `e2e_pos_mutual`, `e2e_pos_sc`, `e2e_pos_sidefx` (all PASS); srs_probe.py `STM-003 while continue rechecks`, `STM-003 for continue runs update`, `STM-003 nested break inner only`, `EXP-005 short-circuit fn call`, `STM-004 deep recursion fib(20)`, `STM-004 mutual recursion` (all PASS) |
| CM-IR-004 | Deterministic --dump-ir, not renamed backend IL | 7 | Provide a deterministic --dump-ir output. The student IR dump shall not be a renamed or verbatim copy of LLVM/QBE IL; reviewers must be able to identify the meaningful student-developed intermediate form and the translation to backend IL. | **FULLY IMPLEMENTED** | `compiler/src/ir_printer.c` — `ir_dump` (150), `function_dump` (115), `instr_dump` (47); `compiler/src/llvm_lowering.c` — `lower_function` (127) | run_tests.py `reg_dumps_deterministic` (two runs of all five dumps byte-identical; PASS), `reg_student_ir_distinct` (PASS); srs_probe.py `IR-004 student IR differs from LLVM IL` (no `define `, `alloca i32`, `target triple`, `icmp `, `%brcond` in the IR; PASS), `NFR-004 deterministic dumps/IR/.ll/.s` (PASS); linux_full.log `cminor_golden`: 180/180 dumps byte-identical to the committed golden files (PASS) |
| CM-CG-001 | Student-written IR→LLVM lowering, valid IL | 7 | Students shall write the transformation from student IR to textual LLVM IR (.ll) or QBE IL (.ssa); generated backend IL shall be syntactically and semantically valid for the selected released backend. The backend may handle machine instruction selection, register allocation and ABI encoding. | **FULLY IMPLEMENTED** | `compiler/src/llvm_lowering.c` — `lower_ir_to_llvm` (291), `lower_function` (127-289), `mangle_dup` (68), `prefixed_dup` (82), `val_dup` (95) | run_tests.py `llvm_ir_verifier_all_positive`: `opt -passes=verify` accepts the `.ll` of 36/36 positive programs (PASS, Linux); srs_conformance_checks.py `EXT-005`: the IR handed to llc for 36/36 examples equals `--emit-backend-ir`, and the `.s` equals real llc output (PASS); 37 native `e2e_*` executions (PASS) |
| CM-CG-002 | Lowering of identities, reads/writes, branches, calls, entry/exit | 7 | Students shall translate variable identity, reads/writes, branch conditions, expression temporaries, calls, function entry/exit and returns. Backend IL may use abstract storage operations (LLVM alloca/load/store or QBE alloc4/loadw/storew) or correctly formed SSA/phi values. Students are NOT required to compute physical addresses, stack-frame offsets, processor register assignments, or write assembly by hand. | **PARTIALLY IMPLEMENTED** | `compiler/src/llvm_lowering.c` — `lower_function` IR_INSTR_ALLOC (156-160), STORE/LOAD (162-177), CALL (217-240), BR (247-257), RET (259-285); `compiler/src/ir_builder.c` — `slot_for_key` (149-174), `gen_short_circuit` alloca (238-241), `gen_block` local slot (632), for-init slot (537) | run_tests.py: 37 native `e2e_*` programs exit as expected (PASS). All of them are short-running.; srs_probe.py: 44 execution cases (e.g. `STM-004 six args runtime`, `EXP-006 left-to-right args`), all PASS; Independent reproduction, 2026-12-15, cminor-verify:alpine (reference image: LLVM 20.1.8, Flex/Bison build), `--network none`: `vA.cm` (block-local inside a 1,000,000-iteration while) → compile rc=0, executable exit 139 (SIGSEGV). `vB.cm` (`&&` inside the loop) → exit 139. Controls `vC.cm`/`vD.cm` (no local, no `&&`) → exit 0. `vE.cm` (100,000 iterations) → exit 0. Same results on cminor-asan:local (Ubuntu, LLVM 18.1.3). The `.s` shows `subq $16, %rsp` inside the loop body.; No test in run_tests.py or srs_probe.py runs a loop long enough to expose this. |
| CM-CG-003 | LLVM typing and C Minor semantics in IL | 7 | LLVM mode shall use signed i32 arithmetic, i32 parameter/return values, i1 branch tests, and explicit int-valued normalization for comparison/logical results. QBE mode shall use w (32-bit word) values, signed arithmetic where required, and valid QBE control-flow instructions. All selected IL must respect C Minor semantics. | **PARTIALLY IMPLEMENTED** | `compiler/src/llvm_lowering.c` — UNARY (178-193: `sub i32 0,x`, `icmp eq`+`zext` for `!`), BINOP (194-216), BR (247-257), function signature (129-138) | srs_probe.py `CG-003 i32 + i1 branches + normalization` (PASS), `EXP-003 bool 0/1`, `EXP-004 div trunc`, `EXP-004 a==(a/b)*b+a%b`, `EXP-008 i32 wrap-free large` (PASS); run_tests.py `llvm_ir_verifier_all_positive` 36/36 (PASS); Counter-evidence: `vA.cm`/`vB.cm` reproduction (exit 139) under CM-CG-002 |
| CM-CG-004 | .s from backend, assembled and linked with GNU tools | 7 | The selected backend must output .s from student-generated backend IL. The students must use existing GNU-compatible assembler and linker facilities on this .s to generate .o and an executable that runs correctly. Direct backend object output without the .s artifact does not satisfy the baseline. | **FULLY IMPLEMENTED** | `compiler/src/backend.c` — `backend_llc_emit_asm` (182-372; argv 286-294); `tests/run_tests.py` — `native_compile_run` (207-240); `scripts/run_demo.sh` (gcc -c / gcc -no-pie, l.31-33) | run_tests.py: 37 `e2e_*` native tests (.cm → .s → .o → executable, exit compared): PASS; linux_full.log `demo`: complete_demo .s → .o → executable, exit status 0 (PASS); `ev/demo.log` shows the commands; srs_conformance_checks.py `EXT-005`: the `.s` equals real llc output for 36/36 examples (PASS) |
| CM-CG-005 | Selected backend identified; --backend restricted | 7 | The team must identify its selected backend in --capabilities and may implement both only as an optional extension. The default CLI uses the team-selected backend; --backend=<name> may select only a backend that the implementation actually supports. | **FULLY IMPLEMENTED** | `compiler/src/driver.c` — `compiler_options_init` (44), `driver_parse_args` (116-123), `driver_capabilities_text` (148-191), `driver_run` (372-380) | run_tests.py `cli_capabilities` (PASS), `cli_bad_backend` (`--backend=qbe` → rc=1 `QBE backend not implemented`; PASS), `reg_backend_unknown_exit2` (PASS); srs_probe.py `CG-005 --backend=qbe refused (not supported)`, `CLI-004 caps: qbe not listed as supported`, `CLI-002 --backend=llvm` (PASS); ev/verification/capabilities_linux.txt: `backends: llvm`, `llvm.llc: LLVM version 20.1.8` |
| CM-CG-006 | Baseline llc flags | 7 | The default baseline flags are LLVM llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm or QBE qbe -t amd64_sysv. QBE has no required matching "optimization off" switch; QBE internal optimization remains permitted and is not student optimization. | **FULLY IMPLEMENTED** | `compiler/src/backend.c` — llc argv (286-294); `compiler/include/compiler.h` — `CMINOR_TARGET_TRIPLE` (26/28) | srs_conformance_checks.py `EXT-005` (llc spy): argv == ['-O0', '-mtriple=x86_64-pc-linux-gnu', '-march=x86-64', '-filetype=asm'] for 36/36 examples (PASS, Linux 2026-12-15); srs_probe.py `CG-006 target triple linux` (PASS); run_tests.py `asm_deterministic` (PASS) |
| CM-CG-007 | Backend failure propagation and atomic .s replacement | 7 | Any backend error (including unavailable backend executable, invalid backend IL, failure to emit assembly) shall propagate as failure. New final .s shall be replaced atomically only after successful backend completion. Existing destination .s must survive a failed replacement; temporary artifacts must be cleaned. | **FULLY IMPLEMENTED** | `compiler/src/backend.c` — `backend_llc_emit_asm` (182-372): llc discovery (190-217), temp files (246-269), failure handling (296-309), atomic replace (337-357), cleanup (361-371) | run_tests.py `backend_preserve_on_llc_fail` (`CMINOR_LLC=/no/such/llc-binary`: rc=1 and existing `.s` kept; PASS), `backend_bad_outdir` (`-o <directory>` → IO_ERROR rc=1, unrelated file intact; PASS); srs_probe.py `CG-007 temp artifacts cleaned`, `CG-007 no .s.tmp left behind`, `DIA-001 backend error names tool/args/exit` (PASS); Windows spot check, 2026-12-15: `CMINOR_LLC=where.exe` (llc exits 2) → `BACKEND_ERROR: llc failed (exit 2)`, rc=1, and an existing `keep.s` still contains `PREVIOUS`. A nonexistent llc → exit -1, rc=1, file preserved. Alpine `CMINOR_LLC=/bin/false` → rc=1. |
| CM-CG-008 | Ordinary Linux startup/linking; main ABI | 7 | Executable construction shall use ordinary Linux executable startup and linking facilities available with the selected system toolchain (for example, the GCC linker driver). The function main shall be exported with the specified int main(void) interface and ABI. No additional project-specific runtime interface is required. | **FULLY IMPLEMENTED** | `compiler/src/llvm_lowering.c` — `lower_function` signature (129-138); `tests/run_tests.py` — `native_compile_run` (225-226); `scripts/run_demo.sh` (33) | run_tests.py: 37 `e2e_*` native tests (PASS); linux_full.log `demo` exit 0 (PASS); srs_conformance_checks.py `CM-VER-005`: 81 execution cases agree with a clang oracle (PASS) |
| CM-CG-009 | No third-party semantic/lowering substitutes | 7 | The compiler shall implement any helper code needed for its student-owned IR-to-backend lowering. Ordinary formatting and data-structure utilities may be reused, but third-party packages performing source-language semantic translation or complete student IR-to-LLVM/QBE lowering are prohibited substitutes. | **FULLY IMPLEMENTED** | `compiler/src/llvm_lowering.c` — `gs_append` (20), `gs_appendf` (39), `mangle_dup` (68), `prefixed_dup` (82), `val_dup` (95), `find_func` (114); `compiler/Makefile` — LDFLAGS (5, 77) | run_tests.py `e2e_cg_long_identifiers` (130-character identifiers through helpers; native exit 0; PASS); srs_conformance_checks.py `EXT-005` static info (process creation only in process.c) and `EXT-009` (dependencies and generated files disclosed): PASS |
| CM-CLI-001 | cminorcc command, one source, -o / default .s | 7 | Ship a runnable command named cminorcc (binary or executable wrapper). It accepts exactly one .cm or .c source file in default mode. On success, cminorcc input.cm -o out.s generates GNU-compatible assembly; without -o the default path is input.s. | **FULLY IMPLEMENTED** | `compiler/src/main.c` — `main` (7); `compiler/src/driver.c` — `driver_parse_args` (79-146), `valid_source_suffix` (193), `default_output_path` (204), `driver_run` output path (404-415), `driver_main` (431) | srs_probe.py `CLI-001 default output input.s`, `CLI-001 .c accepted`, `CLI-001 .txt rejected` (rc=2), `CLI-001 two sources -> 2` (all PASS); run_tests.py `cli_help`, `cli_version`, `cli_missing_src` (PASS); native tests use `-o` (PASS); Windows spot check: `cminorcc.exe --dump-tokens ok.cm ok.cm` → rc=2; no arguments → rc=2 |
| CM-CLI-002 | Required options | 8 | Implement --check, --dump-tokens, --dump-ast, --dump-symbols, --dump-ir, --emit-backend-ir, --capabilities, --help, --version, and --backend=llvm\|qbe (subject to actual supported choice). --check runs through semantic analysis and does not invoke the native backend. | **FULLY IMPLEMENTED** | `compiler/src/driver.c` — `usage` (22), `driver_parse_args` (79-146), `driver_run` stage selection (318-331), check branch (357-362) | run_tests.py `cli_help`, `cli_version`, `cli_capabilities`, `dump_--dump-tokens`, `dump_--dump-ast`, `dump_--dump-symbols`, `dump_--dump-ir`, `dump_--emit-backend-ir`, `pos_*` (36 `--check` cases) (all PASS); srs_probe.py `CLI-002 --help`, `CLI-002 --version`, `CLI-002 --backend=llvm`, `CLI-003 --check creates no .s` (PASS); srs_conformance_checks.py `CM-DEL-002`: guide checked against live `--help` (17 flags) (PASS) |
| CM-CLI-003 | Dump semantics and mutual exclusion | 8 | Each --dump-* action prints a deterministic human-readable stage dump to stdout and does not create final .s; --emit-backend-ir writes textual .ll or .ssa to -o PATH when supplied, or to stdout otherwise. Options --check and stage dumps are mutually exclusive with each other for simplicity; incompatible combinations cause command-misuse status. | **FULLY IMPLEMENTED** | `compiler/src/driver.c` — `stage_flag_count` (53-77), parse check (137-139), dump branches (292-370), emit-backend-ir (382-402) | srs_probe.py `CLI-003 dumps mutually exclusive -> 2`, `CLI-003 emit-backend-ir stdout`, `CLI-003 emit-backend-ir -o`, `CLI-003 --dump-tokens/--dump-ast/--dump-symbols/--dump-ir/--check creates no .s` (all PASS); run_tests.py `cli_mutex`, `cli_diag_category` (`--check --dump-ast` → rc=2 COMMAND_ERROR), `reg_clean_stdout_--dump-tokens/--dump-ir/--emit-backend-ir`, `reg_dumps_deterministic` (PASS); Windows spot check: `--check --dump-ir` → 2; `--emit-backend-ir --check` → 2 |
| CM-CLI-004 | --capabilities content | 8 | --capabilities reports language version, target, supported backend(s) and exact installed version(s), accepted source forms, resource limits, disabled preprocessing, and optional extensions. A selectable but unimplemented backend shall not be listed as supported. | **FULLY IMPLEMENTED** | `compiler/src/driver.c` — `driver_capabilities_text` (148-191); `compiler/src/backend.c` — `backend_llvm_version` (84) | srs_probe.py `CLI-004 caps: language version`, `target`, `backend + installed version` (['backends: llvm', 'llvm.llc:   LLVM version 20.1.8']), `qbe not listed as supported`, `limits`, `preprocessing disabled`, `optional extensions`, `accepted forms (.cm/.c)` (all PASS); run_tests.py `cli_capabilities`, `reg_capabilities_exclusions` (PASS); ev/verification/capabilities_linux.txt (refreshed in c4a0650) |
| CM-CLI-005 | Exit codes and stream discipline | 8 | Exit codes: 0 on successful requested action; 1 on source, file, unsupported-feature, compiler or external-backend error; 2 on invalid command line. Diagnostics go to stderr; stdout holds dumps or requested textual backend IL. A failed compilation must never be reported as success. | **FULLY IMPLEMENTED** | `compiler/include/driver.h` — exit enum (16-18); `compiler/src/driver.c` — `driver_main` (431-445), `driver_run` (all return paths); `compiler/src/diagnostics.c` — `diag_print_all` (196) | srs_probe.py `CLI-005 unknown flag -> 2`, `CLI-005 --backend=foo -> 2`, `CLI-005 missing file -> 1 IO_ERROR` (PASS); run_tests.py `cli_mutex` (2), `cli_missing_file` (1), `reg_backend_unknown_exit2` (2), `cli_bad_backend` (1), `cli_diag_category` (2), 36 `neg_*` (rc=1), `backend_preserve_on_llc_fail` (1) (all PASS); srs_conformance_checks.py `CM-DEL-002` checks driver.h exit codes [0, 1, 2] (PASS); Windows spot check: `--check ok.cm` → rc=0 with stdout and stderr both 0 bytes; missing file → rc=1 IO_ERROR |
| CM-DIA-001 | Diagnostic content and external-tool errors | 8 | Source errors contain a stable category/code, severity, file path, 1-based line and column, and a concise explanation. Show related declaration location where helpful. External-tool errors identify the tool, command/arguments and its exit status; a source location is required only when available. | **PARTIALLY IMPLEMENTED** | `compiler/src/diagnostics.c` — `diag_print_one` (183-194), `diag_error_related` (161), `diag_category_name` (41); `compiler/src/semantic.c` — related-location callers (108, 118, 123, 274, 353); `compiler/src/backend.c` — llc failure message (296-302); `compiler/src/lexer.l`, `compiler/src/lexer_support.c` — line/column tracking | run_tests.py `reg_loc_name` (3:7), `reg_loc_undeclared`, `reg_loc_lexer_token_start`, `reg_loc_crlf`, `reg_loc_func_redef_note` (`:3:1` error + `:2:1` note) (all PASS); srs_probe.py `DIA-001 has severity+category+path:line:col`, `DIA-001 related decl location shown`, `DIA-001 location line:col` (PASS). `DIA-001 backend error names tool/args/exit` PASSes because it checks only for `llc` and `exit`; observed text `error [BACKEND_ERROR]: llc failed (exit -1)` has no arguments.; srs_conformance_checks.py `CM-VER-005`: 36/36 negatives carry an in-range path:line:col (PASS); Windows spot check: `CMINOR_LLC=where.exe` → `error [BACKEND_ERROR]: llc failed (exit 2): ERROR: Invalid pattern…`. Alpine `CMINOR_LLC=/bin/false` → `llc failed (exit 1)`. Neither shows the command line. |
| CM-DIA-002 | Required diagnostic categories | 8 | The compiler shall distinguish at least LEXICAL_ERROR, SYNTAX_ERROR, NAME_ERROR, TYPE_ERROR, CALL_ERROR, RETURN_ERROR, CONTROL_FLOW_ERROR, UNSUPPORTED_FEATURE, UNSUPPORTED_PREPROCESSING_DIRECTIVE, UNSUPPORTED_LINE_SPLICING, IO_ERROR, BACKEND_ERROR and COMMAND_ERROR (or documented equivalents). | **FULLY IMPLEMENTED** | `compiler/include/diagnostics.h` — DiagnosticCategory; `compiler/src/diagnostics.c` — `diag_category_name` (41-74) | run_tests.py negatives (category asserted): LEXICAL_ERROR `neg_n_untermin`; SYNTAX_ERROR `neg_n_else`, `neg_n_missing_semi`; NAME_ERROR `neg_n_und`; TYPE_ERROR `neg_n_badmain`; CALL_ERROR `neg_n_argc`; RETURN_ERROR `neg_n_nofinal`; CONTROL_FLOW_ERROR `neg_n_break`; UNSUPPORTED_FEATURE `neg_n_hex`; UNSUPPORTED_PREPROCESSING_DIRECTIVE `neg_n_include`; UNSUPPORTED_LINE_SPLICING `neg_n_splice` (all PASS); IO_ERROR: srs_probe.py `CLI-005 missing file -> 1 IO_ERROR`, run_tests.py `backend_bad_outdir`. BACKEND_ERROR: `cli_bad_backend`, `backend_preserve_on_llc_fail`. COMMAND_ERROR: `cli_diag_category`. LIMIT_ERROR: `reg_nested17_rejected`. All PASS. |
| CM-DIA-003 | No preprocessing; C23 features reported as outside C Minor | 8 | The scanner shall not preprocess #include, #define, #if, #ifdef, #pragma, #embed or %: directive forms. Comments containing these spellings remain valid. Unsupported C23 features shall be reported as outside C Minor when recognizable. | **FULLY IMPLEMENTED** | `compiler/src/lexer.l` — directive and unsupported-token rules; `compiler/src/lexer_support.c` — handwritten lexer equivalents | run_tests.py `neg_n_include`, `neg_n_pct`, `reg_pp_after_spaces`, `reg_pp_after_comment`, `reg_pp_tab_digraph`, `reg_hash_midline_still_lexical`, `reg_kw__Bool`, `reg_kw_constexpr`, `reg_kw_alignas`, `reg_kw_typeof`, `reg_kw_thread_local`, `reg_kw_static_assert`, `reg_kw__Generic`, `reg_ptr_decl`, `neg_n_float`, `neg_n_arr`, `neg_n_ternary`, `neg_n_shift` (all PASS); srs_probe.py `DIA-003 #if 1`, `#ifdef X`, `#embed "x"`, `#pragma x`, `%:include <a>`, `LEX-005 directive after ws` (#define), `LEX-003 #/%: in comments ok`, `B.5 // #include comment ok` (all PASS) |
| CM-DIA-004 | Bounded recovery and controlled failure responses | 8 | Parser recovery may report independent errors but must not cause repeated or unbounded cascades, a crash, a hang, or successful assembly from invalid source. The compiler shall have a controlled response to missing input, permission failures, resource exhaustion and backend failure. | **FULLY IMPLEMENTED** | `compiler/src/parser.y` — error productions, `%destructor` (240-249); `compiler/src/parser_rd.c` — recovery; `compiler/src/semantic.c` — depth guards (170-190, 392-397, 453-458); `compiler/src/source.c` — `source_load` (40-120); `compiler/src/backend.c` — `backend_llc_emit_asm` | run_tests.py `reg_syntax_recovery` (2 independent errors at :2: and :4:; PASS), `reg_unary_400_bounded` (LIMIT_ERROR, no crash; PASS), `robust_000`..`robust_099` (rc ∈ {0,1,2} within 5 s; 100/100 PASS); srs_probe.py `SYN-005 reports multiple independent errors`, `DIA-004 bounded cascade` (200 independent `x = ;` → 200 error lines, rc=1), `NFR-003 300-deep parens no crash`, `NFR-003 500-deep blocks no crash` (PASS); Sanitizer evidence: Sanitizer run 2026-12-15 (cminor-asan:local, Ubuntu 24.04 gcc, -fsanitize=address,undefined, detect_leaks=1), output only in the session scratchpad `asan/asanout/leak2/`: run_tests 303/303, C17 65/65, robust 30/30, srs_probe 226/0, 2,293-invocation dump sweep with 0 return codes >=128, and 0 sanitizer log files. The earlier `leak/` phase (before the parser.y `%destructor` fix in 972e128) wrote 482 LeakSanitizer logs (yyparse discarding `cm_strdup` values). The snapshot's C Minor sources are byte-identical to HEAD except for `driver.c` (where the `--opt` guard sits, plus the `.cm`-under-`--lang=c17` guard) and `compiler/src/c17/c17_pp.c`; Windows spot check, 2026-12-15: a file denied read access through an ACL → `…noperm.cm:0:0: error [IO_ERROR]: cannot open input file …: Permission denied`, rc=1. There is no automated permission test (the Linux containers run as root). |
| CM-NFR-001 | Offline Linux x86-64 build and test | 8 | The compiler source and test workflow shall build/run offline after installation of documented public dependencies in Linux x86-64. Students may develop elsewhere (including WSL2), but must demonstrate the required Linux target. | **FULLY IMPLEMENTED** | `scripts/full_verify.ps1` (93: `--network none`); `scripts/full_verify_linux.sh`; `compiler/Makefile`; `Dockerfile`; `docs/dependency_versions.md` | ev/linux_full.log: all 9 STEPs PASS (build, suite 472/0, probe 226/0, demo, golden 180/180, C17 383/0, C17 robust 30/0, conformance 9/0); srs_conformance_checks.py `CM-DEL-001`: documented versions match the installed reference image (Alpine 3.25.0) (PASS); Windows full_verify.ps1: PASS=23 FAIL=0 (reported by the caller, not re-run here) |
| CM-NFR-002 | Quality minima and controlled LIMIT_ERROR | 8 | All minima in the preceding table are compulsory. Source exceeding a documented declared implementation limit may be rejected with a controlled LIMIT_ERROR; every program inside the minimum supported limits must work. | **PARTIALLY IMPLEMENTED** | `compiler/include/compiler.h` — limits (32-39); `compiler/src/semantic.c` — `CMINOR_MAX_EXPR_AST_DEPTH` (24), `analyze_expr` (170-190), `analyze_local` (330), block depth (392-397, 453-458), `register_function` (75-83); `compiler/src/source.c` — size/line checks (68-71, 104-107); `compiler/src/lexer.l` (110), `compiler/src/lexer_support.c` (55), `compiler/src/flex_tokenize.c` (167) — token cap; `compiler/src/driver.c` — size and token checks (285-310) | run_tests.py `bound_nest16`, `bound_expr16`, `bound_fn32` (31 + main), `bound_params6`, `bound_locals64`, `bound_tokens_ok`, `bound_longline`, `bound_32kib` (31,879 B), `reg_flat_chain_40_terms`, `reg_nested16_with_ops`, `reg_nested17_rejected` (all PASS; `--check` only); srs_probe.py runs natively: `NFR 16 nested blocks`, `NFR 16 expr nesting`, `NFR 16 mixed expr nesting`, `NFR 32 functions`, `NFR 64 locals`, `NFR long line (1991 chars code)`, `NFR ~3990 tokens`, `NFR 32KiB valid (32429 B)`; rejects: `NFR >4000 tokens controlled reject`, `NFR >32KiB controlled reject` (all PASS); Counter-evidence, 2026-12-15 (reference Alpine image and Windows): `flat256.cm` → rc=1 LIMIT_ERROR; `flat255.cm` → rc=0; `vA.cm`/`vB.cm` → executable exit 139 |
| CM-NFR-003 | No crash/hang/memory corruption; 100 malformed inputs with 5 s timeout | 8 | Students shall ensure no unexplained crash, hang or compiler memory corruption on required tests. Every one of at least 100 distinct malformed/mutated inputs has a five-second compiler timeout; unknown outcomes are not passes. | **FULLY IMPLEMENTED** | `tests/run_tests.py` — `TIMEOUT` (17), `test_robustness_mutations` (115-140); `compiler/src/semantic.c` — depth guards; `compiler/src/parser.y` — `%destructor` (240-249) | run_tests.py `robust_000`..`robust_099`: 100/100 PASS (Linux, 2026-12-15; ledger category `malformed` = 100); srs_probe.py `NFR-003 300-deep parens no crash`, `NFR-003 500-deep blocks no crash` (PASS); Sanitizer run 2026-12-15 (cminor-asan:local, Ubuntu 24.04 gcc, -fsanitize=address,undefined, detect_leaks=1), output only in the session scratchpad `asan/asanout/leak2/`: run_tests 303/303, C17 65/65, robust 30/30, srs_probe 226/0, 2,293-invocation dump sweep with 0 return codes >=128, and 0 sanitizer log files. The earlier `leak/` phase (before the parser.y `%destructor` fix in 972e128) wrote 482 LeakSanitizer logs (yyparse discarding `cm_strdup` values). The snapshot's C Minor sources are byte-identical to HEAD except for `driver.c` (where the `--opt` guard sits, plus the `.cm`-under-`--lang=c17` guard) and `compiler/src/c17/c17_pp.c`; Note: the in-repo `outputs/verification/test_results_asan_ubuntu.txt` (copied to ev/verification) is stale, from an older 232-test suite. It predates the `%destructor` fix and should not be cited as current evidence. |
| CM-NFR-004 | Reproducible dumps, IR, backend IL and .s | 9 | For identical source, source-relative paths, compiler version, backend version, target and options, the stage dumps, student IR and emitted backend IL shall be reproducible. Deterministic .s is expected for the same complete installed toolchain and configuration. | **FULLY IMPLEMENTED** | `compiler/src/llvm_lowering.c` — header/`source_filename` (`lower_ir_to_llvm`, 291); `compiler/src/ir_builder.c` — counters; `compiler/src/ir_printer.c` — `ir_dump`; `tests/golden/cminor/` | run_tests.py `reg_dumps_deterministic`, `asm_deterministic` (PASS); srs_probe.py `NFR-004 deterministic dumps/IR/.ll/.s` (sha256 over 5 dumps + .s, two runs; PASS); linux_full.log `cminor_golden`: 180/180 byte-identical (PASS) |
| CM-NFR-005 | Structured process arguments; no shell | 9 | When the driver launches external programs, it must use structured process arguments or equivalently safe quoting, not source-derived shell command interpolation. Source file names must never be evaluated as shell commands. | **FULLY IMPLEMENTED** | `compiler/src/process.c` — `process_run_posix` (77), `process_run_fork` (140), `process_run` POSIX (200) / Windows (312), `append_quoted_arg` (267); `compiler/src/backend.c` — argv construction (286-294); `backend/src/compiler/processAdapter.js` — `spawn` with `shell: false` (47-50); `backend/src/compiler/sandbox.js` — `exec` (164) | srs_probe.py `NFR-005 no shell interpolation`: source named `a b;$(touch PWNED).cm` compiles (rc=0) and no `PWNED` file appears (PASS); srs_conformance_checks.py `EXT-005` static info (process creation only in process.c; PASS) |
| CM-VER-001 | Traceability record for every compulsory ID | 9 | CSV ledger rows for all 98 compulsory IDs, validated against SHA-256-pinned srs_ids.txt and test_ledger.json. | **FULLY IMPLEMENTED** | docs/requirement_traceability.csv; tests/srs_ids.txt; scripts/srs_conformance_checks.py | srs_conformance:CM-VER-001 PASS |
| CM-VER-002 | >=50 positive/negative cases covering all constructs | 9 | 72 functional (36 pos + 36 neg) plus 39 reg, 8 bound, 100 robust, 37 e2e; srs_probe 226; goldens 180. | **FULLY IMPLEMENTED** | tests/cases_data.py; tests/run_tests.py; scripts/srs_probe.py | suite 275/275; srs_probe 226/226; goldens 180/180 |
| CM-VER-003 | Execution tests through student pipeline; no C compiled by GCC/Clang | 9 | test_native: cminorcc -> llc -> gcc -c .s -> gcc -no-pie .o -> run, exit compared; llc spy proves only student IL reaches llc. | **FULLY IMPLEMENTED** | tests/run_tests.py; scripts/srs_conformance_checks.py | e2e_* (37); srs_conformance:EXT-005 |
| CM-VER-004 | Reproducible commands with tool versions and exit statuses | 9 | run_demo.sh (set -e) logs commands; full_verify STEP log; versions in dependency_versions.md and --capabilities. | **FULLY IMPLEMENTED** | scripts/run_demo.sh; scripts/full_verify_linux.sh; outputs/demo/commands.log; docs/dependency_versions.md | demo PASS; srs_conformance:CM-DEL-001 |
| CM-VER-005 | Execution cases avoid UB; negatives nonzero with locations | 9 | Self-tested UB oracle over 81 execution cases (0 UB); 36/36 negatives nonzero with path:line:col. | **FULLY IMPLEMENTED** | scripts/srs_conformance_checks.py; tests/cases_data.py | srs_conformance:CM-VER-005 PASS |
| CM-VER-006 | Baseline acceptance incl. student-owned walkthrough | 9 | Clean build, all suites, evidence and docs done; walkthrough prepared (viva_guide.md) but not held. | **PARTIALLY IMPLEMENTED** | scripts/full_verify_linux.sh; scripts/full_verify.ps1; outputs/demo/; docs/viva_guide.md | full_verify_linux 9/9; full_verify.ps1 PASS=23; walkthrough: none (pending) |
| CM-DEL-001 | Source, runnable cminorcc, dependency list, build/test, examples, results | 9 | All present; checked automatically. | **FULLY IMPLEMENTED** | compiler/; README.md; docs/dependency_versions.md; examples/ | srs_conformance:CM-DEL-001 PASS |
| CM-DEL-002 | User guide | 9 | USER_GUIDE.md covers grammar, exclusions, flags, exit codes, environment, backend, limits, optional extensions. | **FULLY IMPLEMENTED** | docs/USER_GUIDE.md | srs_conformance:CM-DEL-002 PASS |
| CM-DEL-003 | Developer report | 9 | DEVELOPER_REPORT.md covers all 9 topics with resolving code pointers. | **FULLY IMPLEMENTED** | docs/DEVELOPER_REPORT.md | srs_conformance:CM-DEL-003 PASS |
| CM-DEL-004 | Output evidence for every stage plus failure diagnostics | 9 | Stage outputs for complete_demo.cm (loop + call) committed and regenerated; failure-diagnostic evidence is one UTF-16 PowerShell-polluted file (break_outside_loop.txt, 2026-12-10). | **PARTIALLY IMPLEMENTED** | scripts/run_demo.sh; outputs/demo/; outputs/diagnostics/break_outside_loop.txt | demo PASS; CM-VER-005 negatives (not archived) |
| CM-DEL-005 | Test results, ledger, packages/licenses, assistance | 9 | test_results.md, test_ledger.json, traceability CSV, licenses, AI disclosure, viva guide. | **FULLY IMPLEMENTED** | docs/test_results.md; docs/requirement_traceability.csv; docs/third_party_licenses.md; docs/ai_assistance_disclosure.md | srs_conformance:CM-DEL-005 PASS |
| CM-DEL-006 | Self-contained submission | 9 | Repository plus public apk/npm packages only; Linux run from repository copy. | **FULLY IMPLEMENTED** | Dockerfile; scripts/full_verify_linux.sh; docs/docker_setup.md | full_verify_linux 9/9 |
| CM-CHG-001 | Change control via documented course-wide amendment | 10 | Course-administration process; project builds on SRS v1.0 unchanged (IDs SHA-256 pinned). | **NOT APPLICABLE** | tests/srs_ids.txt; docs/requirement_traceability.csv | srs_conformance:CM-VER-001 |
| CM-CHG-002 | Optional features preserve baseline; identified in capabilities/reports | 10 | cminor default; C17-only flags exit 2; .cm refused under c17; capabilities list optional_extensions; reports give scope/dependencies/test status. Stale doc lines remain. | **FULLY IMPLEMENTED** | compiler/src/driver.c; docs/USER_GUIDE.md; docs/c17_mode.md; docs/feature_matrix.md | goldens 180/180; suite 275/275; reg_capabilities_exclusions; optimizer.test.js; capabilities_linux.txt |
| CM-CHG-003 | Automated regression case per corrected compulsory defect | 10 | 39 reg_* regressions plus 180 goldens; 972e128 leak fix covered only by the opt-in ASan script (not routine). | **FULLY IMPLEMENTED** | tests/run_tests.py; tests/golden/cminor/; scripts/ubuntu_asan_verify.sh | reg_* 39 PASS; goldens 180/180 |
| OPT-IR-001 | Optional student IR optimization with before/after and regression evidence | 7 | Optimizer (folding, propagation, CSE, strength reduction, DCE, branch folding) exists only for the C17 typed IR with --dump-ir/--dump-opt-ir and --opt reruns; C Minor IR has none (flags exit 2); no archived before/after artifact. | **PARTIALLY IMPLEMENTED** | compiler/src/c17/c17_opt.c; compiler/src/c17/c17_driver.c; compiler/src/driver.c; tests/c17/opt/ | run_c17_tests.py 383/383 (run-O1, opt-ir checks); backend/tests/optimizer.test.js; manual: 5 -> 1 instructions |
| OPT-EXT-001 | Optional extra types, arrays, globals, pointers, aggregates | 10 | Implemented in --lang=c17 with student semantics and lowering, documented libc/-lm dependencies, and tests (some sub-features marked untested in feature_matrix.md). | **FULLY IMPLEMENTED** | compiler/src/c17/; docs/c17_mode.md; docs/feature_matrix.md | run_c17_tests 383/383; c17_* 197/197; C17 robust 30/30 |
| OPT-EXT-002 | Optional extra operators/literals/statements | 10 | Implemented in --lang=c17 and identified in feature_matrix; C Minor baseline and exclusions unchanged. | **FULLY IMPLEMENTED** | compiler/src/c17/; compiler/src/driver.c; docs/feature_matrix.md | run_c17_tests 383/383; goldens 180/180; reg_capabilities_exclusions; neg_* |
| OPT-EXT-003 | Optional second approved backend | 10 | QBE not implemented; --backend=qbe gives BACKEND_ERROR; not listed in capabilities. | **NOT IMPLEMENTED** | compiler/src/driver.c; docs/known_limitations.md | manual: --backend=qbe exit 1 |
| OPT-EXT-004 | Optional student optimization and output/reporting mechanisms | 10 | C17 optimizer with behavior-preservation reruns; Studio web UI (optional reporting); llc -O0 only. | **FULLY IMPLEMENTED** | compiler/src/c17/c17_opt.c; tests/run_c17_tests.py; backend/; frontend/ | run_c17_tests 383/383; backend unit 43/2 skipped; vitest 15/15; API 96/96; stress 32/32 |
| OPT-EXT-005 | Optional own toolchain/runtime or external library calls | 10 | libc calls only in documented --lang=c17; no own assembler/linker/runtime; C Minor input never preprocessed (.cm refused under c17). The refusal has no automated test. | **FULLY IMPLEMENTED** | compiler/src/c17/c17_headers.c; compiler/src/c17/c17_pp.c; compiler/src/driver.c; docs/c17_mode.md | run_c17_tests 383/383 (io_*, memory, mathlib); manual: --lang=c17 x.cm exit 2 |
| UNNUMBERED-A01 | Section 3 compulsory/excluded profile table (documentation-only) | 4 | The Section 3 table defines the compulsory profile and the constructs excluded from the baseline (types, literal forms, operators, statements, function features, preprocessing). | **FULLY IMPLEMENTED** | lexer.l; parser.y; driver.c (driver_capabilities_text) | neg_n_* exclusion cases, reg_ptr_decl, probe SYN cast/comma/do-while/switch/goto, LANG-002 global, reg_capabilities_exclusions - PASS (labels/variadics/function pointers lack dedicated tests) |
| UNNUMBERED-A02 | Appendix A framing: token separation, f(void) vs f() call, no comma operator (documentation-only) | 10 | Whitespace/comments separate but never change tokens; zero-parameter functions are declared f(void) and called f(); no comma operator. | **FULLY IMPLEMENTED** | lexer.l; parser.y (param_list_opt, primary_expr, arg_list_opt) | probe B.5 int/**/name, SYN f() prototype/definition, STM-004 zero-arg call f(), SYN comma operator, neg_n_emptypar - PASS |
| UNNUMBERED-A03 | Appendix A.2 semantic guards (documentation-only) | 11 | Grammar permits shaped-but-invalid assignments for semantic rejection; guards require identifier lvalues, visible compatible functions, no globals, one int main(void), 0-6 params and final returns. | **FULLY IMPLEMENTED** | parser.y (assignment_expr); semantic.c (is_modifiable_lvalue, declare_function, pass_collect_externals, has_final_return) | probe SEM assign to literal, SEM (x)=1, proto/def mismatch, LANG-002 global, SEM two mains, SEM 7 params, STM-006 - PASS |
| UNNUMBERED-A04 | Appendix B.1-B.4 positive acceptance examples (documentation-only) | 11 | The B.1-B.4 example programs must compile and exit with status 0. | **FULLY IMPLEMENTED** | examples/b1_precedence.cm; b2_recursion.cm; b3_loops.cm; b4_functions.cm | pos_b1..b4, e2e_pos_b1..b4 (exe_exit=0), probe B.1-B.4 - PASS |
| UNNUMBERED-A05 | Appendix B.5 language-level negative cases (documentation-only) | 12 | B.5 negative cases must yield the listed diagnostic categories with locations identifying the real offending input. | **FULLY IMPLEMENTED** | lexer.l; parser.y; semantic.c; diagnostics.c | probe B.5 language rows 22/22 (category asserted), neg_n_* - PASS; exact line:col asserted only by reg_loc_* and DIA-001, in-range by srs_conformance CM-VER-005 |
| UNNUMBERED-B01 | Quality minima table: at least 50 distinct positive/negative test cases | 8 | Section 12 table, row "Test cases": At least 50 distinct positive/negative cases, with production and boundary coverage. (SRS p.8) | **FULLY IMPLEMENTED** | `tests/run_tests.py`; `tests/cases.py`, `tests/cases_data.py`; `scripts/srs_probe.py` | ev/verification/test_summary.json: positive 36, negative 36, malformed 100, native 37, boundary 8; PASS 472 / FAIL 0 |
| UNNUMBERED-B02 | Quality minima table: 100 malformed inputs, 5 s per-case timeout | 8 | Section 12 table, row "Robustness": 100 mutated or malformed inputs; per-case compiler timeout 5 s. (SRS p.8) | **FULLY IMPLEMENTED** | `tests/run_tests.py` — `test_robustness_mutations` (115-140) | run_tests.py `robust_000`..`robust_099`: 100/100 PASS |
| UNNUMBERED-B03 | Quality minima table: Linux x86-64 / System V AMD64 ABI environment | 8 | Section 12 table, row "Environment": Linux x86-64, System V AMD64 ABI; offline after dependencies installed. (SRS p.8) | **FULLY IMPLEMENTED** | `compiler/include/compiler.h` — `CMINOR_TARGET_TRIPLE` (26/28); `scripts/full_verify.ps1` (93) | srs_probe.py `CG-006 target triple linux` (PASS); ev/linux_full.log (all steps PASS, offline) |
| UNNUMBERED-C01 | Acceptance basis | 1 | All compulsory requirements, grammar and verification criteria; walkthrough pending, EXT-006/CM-DEL-004 gaps. | **PARTIALLY IMPLEMENTED** | docs/requirement_traceability.csv | srs_conformance 9/9; all suites PASS |
| UNNUMBERED-C02 | Reference target Linux x86-64 SysV ELF | 1 | Triple x86_64-pc-linux-gnu; ELF64 x86-64 SYSV executable. | **FULLY IMPLEMENTED** | compiler/include/compiler.h; compiler/src/backend.c | file outputs/demo/complete_demo; EXT-005 spy argv |
| UNNUMBERED-C03 | Compulsory student stages; optional optimization stage; permitted backends | 1 | Five stages are team code; llc backend; optimization only in optional C17 mode. | **FULLY IMPLEMENTED** | compiler/src/lexer.l; compiler/src/parser.y; compiler/src/semantic.c; compiler/src/ir_builder.c; compiler/src/llvm_lowering.c | dump_*; e2e_*; goldens 180/180 |
| UNNUMBERED-C04 | Requirement classification and stable identifiers | 1 | IDs used verbatim in ledger/tests; 98 compulsory pinned; OPTIONAL IDs not in ledger. | **FULLY IMPLEMENTED** | tests/srs_ids.txt; docs/requirement_traceability.csv; scripts/srs_probe.py | srs_conformance:CM-VER-001 |
| UNNUMBERED-C05 | Interpretation rules; no full-C23 conformance claim | 2 | No C23/C17 conformance claim in docs; language C Minor 1.0. | **FULLY IMPLEMENTED** | docs/c17_mode.md; docs/feature_matrix.md; README.md | inspection only |
| UNNUMBERED-C06 | Section 2 approved-tool table boundaries | 3 | Compulsory workflow uses approved tools; clang oracle crosses the 'not user C Minor source' boundary; PowerShell/Node/Docker only for optional/Windows layers. | **PARTIALLY IMPLEMENTED** | compiler/Makefile; scripts/full_verify_linux.sh; scripts/srs_conformance_checks.py | full_verify_linux 9/9 |
| UNNUMBERED-C07 | Section 3 compulsory/excluded language profile table | 3 | Compulsory features implemented; excluded ones rejected and listed in --capabilities excluded. | **FULLY IMPLEMENTED** | compiler/src/driver.c; compiler/src/lexer.l; compiler/src/parser.y; compiler/src/semantic.c | reg_capabilities_exclusions; neg_* 36; reg_kw_*; srs_probe B.5 |
| UNNUMBERED-C08 | Section 12 quality-minima table | 8 | Limits defined and reported; bound_* and 100 robust inputs with 5 s timeout. | **FULLY IMPLEMENTED** | compiler/include/compiler.h; tests/run_tests.py | bound_* 8; robust_* 100 |
| UNNUMBERED-C09 | Milestones M1-M6 exit evidence | 9 | M2-M5 evidenced; M1 Appendix C tiny-IL smoke compile not evidenced; M6 walkthrough pending. | **PARTIALLY IMPLEMENTED** | scripts/check_environment.sh; docs/dependency_versions.md; outputs/demo/; docs/viva_guide.md | suites PASS; no Appendix C.2 smoke artifact |
| UNNUMBERED-C10 | Appendix A normative compulsory grammar implemented completely | 10 | Every Appendix A production maps to parser.y (and parser_rd.c); extras are diagnostic/recovery only. | **FULLY IMPLEMENTED** | compiler/src/parser.y; compiler/src/parser_rd.c; compiler/src/lexer.l | srs_conformance:CM-DEL-002 (30 productions); srs_probe 226/226; neg_n_emptypar; reg_syn004_*; bison %expect 0 |
| UNNUMBERED-C11 | Appendix A semantic guards, f(void)/f(), no comma operator | 11 | Guards enforced in semantic.c and parser actions. | **FULLY IMPLEMENTED** | compiler/src/semantic.c; compiler/src/parser.y | neg_n_emptypar; neg_n_argc; neg_n_nofinal; bound_params6; srs_probe |
| UNNUMBERED-C12 | Appendix B acceptance examples B.1-B.5 | 11 | B.1-B.4 run natively; every B.5 row probed incl. backend/IO .s preservation. | **FULLY IMPLEMENTED** | scripts/srs_probe.py; tests/cases_data.py; examples/ | srs_probe 226/226; e2e_pos_b1..b4; backend_preserve_on_llc_fail; backend_bad_outdir |
| UNNUMBERED-C13 | Appendix C tool recipes and driver examples | 12 | One-command LLVM path and all C.5 flags work; QBE recipes N/A. | **FULLY IMPLEMENTED** | compiler/src/driver.c; compiler/src/backend.c; scripts/run_demo.sh | demo PASS; cli_* 8; dump_* 6; EXT-005 spy |

## 5. Detailed Requirement-by-Requirement Analysis

Subsections follow the SRS document order (CM-SCP, EXT, CM-LANG, CM-LEX, CM-SYN, CM-SEM, CM-EXP, CM-STM, CM-IR, CM-CG, CM-CLI, CM-DIA, CM-NFR, CM-VER, CM-DEL, CM-CHG), then the OPTIONAL IDs, then the unnumbered normative obligations. `UNNUMBERED-*` labels are documentation-only references created for this document; they are **not** SRS identifiers.

### 5.1 Numbered SRS requirements

#### CM-SCP-001 - Accept all compulsory programs, reject invalid source with useful diagnostics
**SRS Requirement:** "The compiler shall accept every compulsory C Minor program defined by this document, reject invalid/unsupported source with useful diagnostics, and preserve specified behavior for all defined compulsory programs." COMPULSORY (SRS p.3)
**Our Implementation:** `cminorcc` runs a full staged pipeline: source load, lexing, parsing, semantic analysis, student IR, LLVM IL and `llc`. Valid programs are compiled to `.s`. Invalid programs stop at the first failing stage with `path:line:col: error [CATEGORY]: message` diagnostics and exit status 1.
**Implementation Details:** `driver_run` calls `compile_source`. `compile_source` stops after lexing or parsing if any errors are present (`compiler.c` line 55), and after semantic errors (line 66). Only a clean front end reaches `generate_ir`, then `lower_ir_to_llvm`, then `backend_llc_emit_asm`. Diagnostics are collected in a `DiagnosticBag` with a category, a location and an optional related note.
**Source Files:**
- `compiler/src/driver.c` — `driver_run` (217), error gate (333), `backend_llc_emit_asm` call (417)
- `compiler/src/compiler.c` — `compile_source` (34)
- `compiler/src/diagnostics.c` — diagnostic bag and formatting
- `compiler/src/lexer.l`, `compiler/src/parser.y`, `compiler/src/semantic.c`, `compiler/src/ir_builder.c`, `compiler/src/llvm_lowering.c`, `compiler/src/backend.c`
**Test Evidence:**
- `pos_*` (36 tests, `--check` of `examples/*.cm`): expected rc=0, actual rc=0, PASS.
- `e2e_pos_*` (36 tests) and `e2e_cg_long_identifiers`: compile, then `gcc -c`, link and run. Exit status matched the expected value in every case, including `e2e_pos_early` with exit 1, PASS.
- `neg_n_*` (36 tests): expected rc=1 plus the expected category, PASS. These assert the category only. Locations are additionally checked by `srs_conformance` CM-VER-005 ("36/36 nonzero exit with in-range path:line:col") and exactly by `reg_loc_*` (5 tests), all PASS.
- `robust_000`..`robust_099` (100 random mutations): each run returns rc in {0,1,2} within the timeout, with no crash or hang, PASS.
- `srs_probe.py` B.1–B.4 (run, rc=0) and all B.5 rows, PASS. The whole probe gave 226/226.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. "Every compulsory program" is shown by coverage (every Appendix A production plus the B examples), not by proof.

#### CM-SCP-002 - Student-implemented compiler stages
**SRS Requirement:** "Students shall personally implement lexical analysis, syntax analysis and AST construction, semantic analysis and symbol tables, a separately inspectable student IR, and the translation of that IR to an approved backend IL. Optimization by students is optional." COMPULSORY (SRS p.3)
**Our Implementation:** Every required stage is project source code in the repository. There is a Flex specification (with a handwritten scanner on Windows), a Bison grammar (with a recursive-descent parser on Windows), AST construction and printing, a semantic pass with a scope stack and symbol table, a separate student IR with its own printer and validator, and a lowering from student IR to LLVM IL. No third-party C frontend is used.
**Implementation Details:** The flow is tokens (`lexer.l` / `lexer_support.c`) → AST (`parser.y` / `parser_rd.c`, `ast.c`) → symbols (`semantic.c`, `scope.c`, `symbol_table.c`) → student IR (`ir_builder.c` `generate_ir`, `ir_printer.c`, `ir.c` `ir_validate`) → LLVM IL (`llvm_lowering.c` `lower_ir_to_llvm`). Each stage can be inspected separately with `--dump-tokens`, `--dump-ast`, `--dump-symbols`, `--dump-ir` and `--emit-backend-ir`.
**Source Files:**
- `compiler/src/lexer.l` (whole file); `compiler/src/lexer_support.c` — `lexer_handwritten_tokenize` (191)
- `compiler/src/parser.y` (grammar 262–899); `compiler/src/parser_rd.c` — `parse_program` (1082)
- `compiler/src/ast.c` — `ast_print_program` (482)
- `compiler/src/semantic.c` — `semantic_analyze` (607), `semantic_dump_symbols` (578)
- `compiler/src/ir_builder.c` — `generate_ir` (746); `compiler/src/ir.c` — `ir_validate` (446); `compiler/src/ir_printer.c`
- `compiler/src/llvm_lowering.c` — `lower_ir_to_llvm` (291)
**Test Evidence:**
- `dump_--dump-tokens`, `dump_--dump-ast`, `dump_--dump-symbols`, `dump_--dump-ir`, `dump_--emit-backend-ir`: all PASS.
- `reg_student_ir_distinct` (student IR has no `define` and differs from the LL output): PASS.
- `ir_validate_unit` and `llvm_ir_verifier_all_positive` (36/36): PASS.
- C Minor goldens: 180/180 byte-identical (tokens, AST, symbols, IR and LL for 36 examples).
- `srs_conformance` EXT-009 PASS: generated files `lex.yy.c`, `parser.tab.c` and `parser.tab.h` are disclosed. The check notes that git history was not available inside the container, so the AI co-author cross-check was skipped.
**Compliance Status:** IMPLEMENTED BUT NOT VERIFIED
**Remaining Work:** All technical stages exist and are tested. The normative obligation, however, is that students *personally* implement them, and no automated test can show that. In `git log`, 17 of the 23 commits carry an AI `Co-Authored-By` trailer; AI help is disclosed in `docs/ai_assistance_disclosure.md`. The team must show ownership in the review and walkthrough (see EXT-009 and CM-VER-006).

#### CM-SCP-003 - Single self-contained source file, no preprocessing
**SRS Requirement:** "Input shall be exactly one self-contained .cm or .c file. No preprocessor is run or expected. Preprocessing directives and source line-splicing syntax are rejected rather than expanded or silently ignored." COMPULSORY (SRS p.3)
**Our Implementation:** The CLI accepts exactly one positional source path ending in `.cm` or `.c`. The source is read as-is with no preprocessor. Directives and backslash-newline are diagnosed by the lexer.
**Implementation Details:** `driver_parse_args` returns `DRIVER_EXIT_USAGE` (2) when there is a second positional argument. `valid_source_suffix` rejects other extensions with `COMMAND_ERROR`. `source_load` reads the bytes, which go straight to the scanner. In `lexer.l`, the `#` and `%:` rules (150/167) and the splice rule (144) raise `UNSUPPORTED_PREPROCESSING_DIRECTIVE` and `UNSUPPORTED_LINE_SPLICING`. Compiler sources never spawn `gcc`/`clang` (process creation exists only in `process.c` and is called only from `backend.c`).
**Source Files:**
- `compiler/src/driver.c` — `driver_parse_args` (79; second positional at 130), `valid_source_suffix` (193, used at 248)
- `compiler/src/source.c` — `source_load` (40)
- `compiler/src/lexer.l` — splice rule (144), `#` rule (150), `%:` rule (167)
- `compiler/src/lexer_support.c` — directive and splice handling (133, 209–218) [Windows build]
**Test Evidence:**
- Probe `CLI-001 two sources -> 2` (rc=2 COMMAND_ERROR), `CLI-001 .txt rejected` (rc=2), `CLI-001 .c accepted`: PASS.
- `neg_n_include`, `neg_n_pct` (UNSUPPORTED_PREPROCESSING_DIRECTIVE at 1:1) and `neg_n_splice` (UNSUPPORTED_LINE_SPLICING at 1:25): PASS.
- Probe `EXT-006 compiler never invokes gcc/clang on source`: PASS. `srs_conformance` EXT-005 static check: process creation only in `process.c`, PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. The optional `--lang=c17` mode contains its own preprocessor (`compiler/src/c17/c17_pp.c`), but it is off by default and refuses `.cm` inputs (`driver.c` line 273). The C Minor baseline is not affected.

#### CM-SCP-004 - Normal compile emits backend-generated x86-64 assembly
**SRS Requirement:** "The normal compiler command shall produce backend-generated x86-64 GNU-compatible assembly (.s); the team shall independently demonstrate assembly (.o), linking and execution by approved external tools." COMPULSORY (SRS p.3)
**Our Implementation:** `cminorcc file.cm -o file.s` (the default output is `file.s`) lowers to LLVM IL and calls `llc -O0 -mtriple=x86_64-pc-linux-gnu -march=x86-64 -filetype=asm`. The test suite and the demo script then call `gcc -c` and `gcc -no-pie` and run the executable.
**Implementation Details:** `driver_run` calls `backend_llc_emit_asm`. That function writes a temporary `.ll`, runs `llc` through `process_run` (argv list, no shell) and puts the `.s` in place atomically, so an existing `.s` is kept if `llc` fails.
**Source Files:**
- `compiler/src/backend.c` — `backend_find_tool` (41), `backend_llc_emit_asm` (182)
- `compiler/src/process.c` — `process_run` (200 POSIX / 312 Win32)
- `compiler/src/driver.c` — `driver_run` (217, backend call 417)
- `scripts/run_demo.sh`; `tests/run_tests.py` — `native_compile_run` (207)
**Test Evidence:**
- `e2e_pos_*` ×36 and `e2e_cg_long_identifiers` (native category, 37): compile to `.s`, `gcc -c`, link, run. Exit status as expected, PASS.
- `asm_deterministic`: PASS. Probe `CLI-001 default output input.s`: PASS. Probe `CG-006 target triple linux`: PASS.
- `srs_conformance` EXT-005: 36/36 examples. The IR handed to `llc` equals `--emit-backend-ir`, the argv is the expected one, and the `.s` equals real `llc` output. PASS.
- `demo` step: executable exit status 0.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. The reference host uses LLVM 20.1.8, not the SRS reference 23.1.3; the version is documented under EXT-004. The Windows binary on this host reports `llvm.llc: not installed`, so this audit did not reproduce native runs on Windows (the caller reports that `full_verify.ps1` native runs pass).

#### CM-SCP-005 - Course language is C Minor, not ISO C23
**SRS Requirement:** "The course language is C Minor, not ISO C23. C-like syntax and ordinary signed-int behavior follow the explicit teaching profile here; unsupported C23 constructs must not be presented as inherently invalid C23." COMPULSORY (SRS p.3)
**Our Implementation:** Only the C Minor profile is accepted. Excluded C23 constructs get diagnostics worded as *C Minor* limits, for example "reserved word is not a C Minor identifier", "arrays are not supported in C Minor", "operator is not supported" and "pointer declarations are not supported". No diagnostic calls the source "invalid C" or "invalid C23": this audit grepped every `*.c/*.l/*.y` under `compiler/src` and found no such wording.
**Implementation Details:** Reserved C23 words are caught by `cm_is_reserved_c23` (`lexer.l` line 39) and `is_reserved_c23` (`lexer_support.c` line 110). Unsupported operators and literals have dedicated `UNSUPPORTED_FEATURE` rules. Signed-int semantics use `i32` with `sdiv`/`srem` and signed comparisons.
**Source Files:**
- `compiler/src/lexer.l` — `cm_is_reserved_c23` (39), unsupported-operator rules (184–195, 268–282), literal rules (230–266)
- `compiler/src/parser.y` — pointer diagnostic (450–452), empty-parameter diagnostic (352)
- `compiler/src/ir_builder.c` — `binop_ir_name` (206)
**Test Evidence:**
- `reg_kw__Bool`, `reg_kw_constexpr`, `reg_kw_alignas`, `reg_kw_typeof`, `reg_kw_thread_local`, `reg_kw_static_assert`, `reg_kw__Generic`: all UNSUPPORTED_FEATURE, PASS.
- Probe: 21 `LEX-001 reserved '<kw>' not identifier` cases, PASS.
- `neg_n_float`, `neg_n_arr`, `neg_n_char`, `reg_ptr_decl`: PASS. The observed messages use C Minor wording.
- `capabilities` output: `language: C Minor 1.0` plus the `excluded:` list (`reg_capabilities_exclusions` PASS).
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. The "not presented as invalid C23" wording is shown by the messages observed in passing tests and by source inspection. No test asserts the absence of such wording.

#### CM-SCP-006 - End-to-end trace from source to executable
**SRS Requirement:** "The student submission shall show a trace from source → tokens → AST → symbols/diagnostics → student IR → backend IL → assembly → object → executable, including at least one loop and one recursive or ordinary function call." COMPULSORY (SRS p.3)
**Our Implementation:** `scripts/run_demo.sh` compiles `examples/complete_demo.cm`, which has a `for` loop calling the ordinary function `add`. It writes `tokens.txt`, `ast.txt`, `symbols.txt`, `student_ir.txt`, `complete_demo.ll`, `complete_demo.s`, `complete_demo.o`, the executable, `commands.log` and `execution_result.txt` into `outputs/demo/`.
**Implementation Details:** The script runs `--dump-tokens`, `--dump-ast`, `--dump-symbols`, `--dump-ir`, `--emit-backend-ir -o .ll`, then a normal compile to `.s`, then `gcc -c`, then `gcc -no-pie`, then runs the executable and records the exit status.
**Source Files:**
- `scripts/run_demo.sh` (dump commands at lines 18–25, gcc at 30–33)
- `examples/complete_demo.cm`
- `outputs/demo/` (artifacts present in the repository)
**Test Evidence:**
- `full_verify_linux` step `demo`: PASS, "executable exit status: 0". `ev/demo.log` lists every command of the chain.
- `reg_dumps_deterministic` (all five dumps of `complete_demo.cm` byte-identical across two runs): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. The trace demo is a clean program, so the "diagnostics" part of the chain is shown by the negative suites rather than by the demo itself.

#### CM-SCP-007 - Buildable with approved public dependencies; reproducible build and test
**SRS Requirement:** "The baseline compiler shall be implementable using the approved publicly available dependencies identified in this specification. Student teams shall obtain and configure these dependencies and provide reproducible build and test procedures. A separate project-specific runtime, test harness, backend adapter, starter compiler, or distributed binary package is not a required dependency." COMPULSORY (SRS p.3)
**Our Implementation:** The compiler is written in C11 and built with GNU Make, GCC, Flex and Bison. Backend code generation uses LLVM `llc`, and assembly and linking use GCC/binutils. Python and Bash scripts drive the tests. Pinned versions and download sources are listed in `docs/dependency_versions.md`. The build and test procedures are `Dockerfile`, `scripts/full_verify_linux.sh`, `scripts/full_verify.ps1`, `scripts/build.sh` and `tests/run_tests.py`. No runtime library is linked: executables use only the normal startup files.
**Implementation Details:** `compiler/Makefile` runs `bison -d` and `flex`, then compiles everything with `-std=c11 -Wall -Wextra`. The build log reports 0 warnings.
**Source Files:**
- `compiler/Makefile`; `Dockerfile`; `scripts/full_verify_linux.sh`; `scripts/full_verify.ps1`
- `docs/dependency_versions.md` (Alpine 3.25, flex 2.6.4, bison 3.8.2, llvm 20.1.8)
**Test Evidence:**
- `full_verify_linux` step `build`: PASS "flex+bison, 0 warnings". The Windows build has 0 warnings (`full_verify.ps1`, PASS=23 FAIL=0, as reported by the caller).
- `srs_conformance` CM-DEL-001: PASS, "documented versions match the installed reference image (Alpine 3.25.0)".
- Native e2e (37 tests) links with plain `gcc -no-pie` and needs no runtime: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. `llc` 20.1.8 differs from the reference 23.1.3; the deviation is documented under EXT-004.

#### EXT-001 - Default implementation languages

**SRS Requirement:** "The only default implementation languages are C, C++, Java and Python. Teams may use their standard libraries for maps, arrays, strings, files, diagnostics, processes and tests. A different implementation language requires an explicit common course-scope amendment." (SRS p.3)

**Our Implementation:** The compiler is written in C11; the test and verification harnesses are Python 3 and Bash.

**Implementation Details:** All compiler sources are `.c`/`.h` plus the Flex/Bison specifications (`compiler/src/lexer.l`, `compiler/src/parser.y`). The C sources include only the C standard library and OS process headers (`<stdio.h> <stdlib.h> <string.h> <stdarg.h> <errno.h> <ctype.h> <stdint.h> <math.h>`, plus `<unistd.h> <spawn.h> <sys/wait.h> <fcntl.h>` / `<windows.h>` for process launch in `process.c`). `compiler/Makefile` links no extra libraries (`LDFLAGS ?=`, empty). The optional Studio (`backend/`, `frontend/`) is JavaScript/TypeScript, and `scripts/full_verify.ps1` is PowerShell. Neither is part of the compiler implementation.

**Source Files:** `compiler/src/*.c`, `compiler/src/c17/*.c`, `compiler/include/*.h`, `compiler/Makefile`, `tests/run_tests.py`, `tests/run_c17_tests.py`, `scripts/*.py`, `scripts/*.sh`

**Test Evidence:** The Linux reference build passes (`STEP build PASS flex+bison, 0 warnings`). A grep of `#include <...>` across `compiler/src` and `compiler/include` finds only standard and OS headers.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. Optionally, the reports could say explicitly that the JS/TS Studio and the PowerShell script are outside the compiler implementation.

#### EXT-002 - Permitted scanner/parser mechanisms; student-authored lexer and grammar

**SRS Requirement:** "GNU Flex, GNU Bison and ANTLR 4, or handwritten equivalents, are permitted as parser/scanner mechanisms. Student-authored lexical specifications, grammar, AST actions and parse error handling are required. A complete third-party C parser or compiler frontend may not supply these stages." (SRS p.3)

**Our Implementation:** A team-written Flex scanner and Bison grammar are the canonical front end on Linux. A handwritten recursive-descent fallback (`parser_rd.c`) is used for native Windows MinGW builds.

**Implementation Details:** `compiler/Makefile` lines 12-17 set `USE_FLEX_BISON ?= 1` on non-Windows hosts and `0` on Windows_NT. Line 51 adds `-DCMINOR_USE_FLEX_BISON=1`. `parser.y` contains the grammar rules (`program` at l.262 through `arg_list` at l.882), the AST construction actions, `%expect 0`, and an `error TOK_SEMI` recovery rule (l.492). Since commit 972e128 it also has `%destructor`s. `--capabilities` reports `frontend: flex+bison` (driver.c l.155-159). No third-party C parser is present; see EXT-003.

**Source Files:** `compiler/src/lexer.l`, `compiler/src/parser.y`, `compiler/src/parse_fb.c`, `compiler/src/flex_tokenize.c`, `compiler/src/parser_rd.c`, `compiler/src/lexer_support.c`, `compiler/Makefile`

**Test Evidence:** Linux suite 275/275 C Minor tests on the Flex/Bison build (`dump_tokens_flex_kinds` and others). `outputs/verification/capabilities_linux.txt` shows `frontend: flex+bison`. Goldens 180/180 byte-identical. Windows full_verify (handwritten fallback) PASS=23.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. The two front ends (Flex/Bison and RD) must stay in parity. Today only the Windows layer exercises the RD parser.

#### EXT-003 - Student-implemented semantics, IR, lowering; prohibited substitutes

**SRS Requirement:** "Students shall implement name/scope/type rules, student IR, control-flow lowering and backend-IL emission. Existing C-language semantic checkers, GCC/Clang frontends, C-to-LLVM translators, generators that accept original/regenerated C and emit LLVM/QBE IL, and prebuilt C Minor compilers are prohibited substitutes." (SRS p.3)

**Our Implementation:** Each of these stages is implemented in team C code: semantic analysis, the student TAC IR, IR validation and textual LLVM IR emission.

**Implementation Details:** `semantic.c`, `scope.c` and `symbol_table.c` hold the name, scope and type rules. `ir_builder.c`, `ir.c` and `ir_printer.c` hold the student IR. `llvm_lowering.c` turns the student IR into `.ll` text. `backend.c` hands that text to `llc`. The compiler links no LLVM or Clang library (no `llvm-c`/`clang-c` include; empty `LDFLAGS`). The archived Python prototype (`_archive_python_cminorcc/`) is an earlier team-written exploration, not a third-party compiler.

**Source Files:** `compiler/src/semantic.c`, `scope.c`, `symbol_table.c`, `ir_builder.c`, `ir.c`, `ir_printer.c`, `llvm_lowering.c`, `backend.c`

**Test Evidence:** `dump_--dump-symbols`, `dump_--dump-ir`, `ir_validate_unit`, `llvm_ir_verifier_all_positive` and `reg_student_ir_distinct` all PASS in the 472-test ledger. The `srs_conformance` EXT-005 static check finds no clang/gcc/opt tool literal in compiler sources and process creation only in `process.c`.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### EXT-004 - Approved backend family (LLVM llc or QBE); one selected; version documentation

**SRS Requirement:** "Only LLVM llc and QBE qbe are approved machine-code-generating backend families. Teams choose exactly one for baseline acceptance. LLVM 23.1.3 and QBE 1.3 are reference releases; a different release of the same backend family is allowed only if the student documents its version, target and successful compatibility tests; baseline functionality remains unchanged." (SRS p.4)

**Our Implementation:** LLVM `llc` is the only backend. The project uses LLVM 20.1.8 instead of the 23.1.3 reference release and documents this deviation.

**Implementation Details:** `backend.c:backend_llc_emit_asm` (l.182) finds `llc` (or the `CMINOR_LLC` override), and `backend_llvm_version` reports its version. `--backend=qbe` is accepted by the parser (driver.c l.116-122) but rejected at compile time with `BACKEND_ERROR "QBE backend not implemented in this baseline"` (driver.c l.372-375). `--capabilities` prints `backends: llvm` and `llvm.llc: LLVM version 20.1.8`. `docs/dependency_versions.md` l.72 and `docs/known_limitations.md` item 7 document the version (20.1.8 Alpine; 18.1.3 Ubuntu), the target x86_64-pc-linux-gnu, and the compatibility test results.

**Source Files:** `compiler/src/backend.c`, `compiler/src/driver.c`, `docs/dependency_versions.md`, `docs/known_limitations.md`, `Dockerfile` (`llvm20`)

**Test Evidence:** `capabilities_linux.txt` (refreshed in c4a0650) shows `llvm.llc: LLVM version 20.1.8`. 37 `e2e_*` native tests and the demo PASS on the reference image. `reg_backend_unknown_exit2` PASS. Manual check: `--backend=qbe` gives exit 1 with BACKEND_ERROR.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** Minor. `docs/final_release_verification.md` l.33 still names LLVM 19.1.7 and should be updated. The reference `Dockerfile` installs unversioned `clang` (23.1.6, used only by the CM-VER-005 oracle), which sits awkwardly next to the "23.1.x unavailable" rationale for llc. Consider a one-line explanation.

#### EXT-005 - Backend may only do machine-level work; no substitution of source semantics

**SRS Requirement:** "LLVM/QBE may perform native instruction selection, register allocation, machine stack-frame layout, ABI handling, assembly emission and internal optimizations. Their output is not student-developed optimization credit. An existing tool shall not substitute for student-developed source-language branch, call, return, scope or variable semantics." (SRS p.4)

**Our Implementation:** `llc` only receives the student-generated `.ll`, with fixed flags. All branches, calls and returns are already explicit in the student IL. No backend optimization is claimed as student optimization.

**Implementation Details:** `backend.c` llc argv: `-O0 -mtriple=<triple> -march=x86-64 -filetype=asm -o`. `process.c` is the only file that creates processes, and only `backend.c` calls `process_run`.

**Source Files:** `compiler/src/backend.c`, `compiler/src/process.c`, `compiler/src/llvm_lowering.c`, `scripts/srs_conformance_checks.py:check_ext_005` (l.254)

**Test Evidence:** `srs_conformance` EXT-005 PASS on Linux: "36/36 examples/*.cm -> llc spy: handed IR == --emit-backend-ir, argv == ['-O0', '-mtriple=x86_64-pc-linux-gnu', '-march=x86-64', '-filetype=asm'], .s == real llc output, branches/calls/returns already explicit in student IL".

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### EXT-006 - Assembler/linker use; GCC/Clang never compile C Minor source

**SRS Requirement:** "Public assembler, linker and host startup components may be used. GCC may be invoked with generated .s for assembling and .o for linking; GCC or Clang shall NEVER receive the original or regenerated C Minor program as C/C++ source for compilation." (SRS p.4; also restated in Appendix C.4, p.13: "Tools must not receive the original C Minor file as C input.")

**Our Implementation:** The compiler pipeline complies. `cminorcc` never runs gcc or clang. The test harness, demo and Studio call `gcc -c file.s` and `gcc -no-pie file.o` only. However, the team's verification script feeds C Minor test programs to clang/gcc as C for a UB check (details below).

**Implementation Details:**
- `tests/run_tests.py` l.225-226 runs `gcc -c <s>` and `gcc -no-pie <o>`.
- `scripts/run_demo.sh` records `gcc -c ....s` and `gcc -no-pie ....o` in `outputs/demo/commands.log`.
- The Studio (`backend/src/services/compilerService.js` l.816 and l.830) runs `cc -c output.s` and `cc -no-pie output.o`.
- The EXT-005 static check shows that compiler sources contain no gcc/clang tool literal.
- **Conflict with the literal wording:** `scripts/srs_conformance_checks.py:oracle_cmds`/`oracle` (l.521 and l.538, used by `check_ver_005`, l.592) writes each C Minor execution test program (36 e2e + 1 + 44 probe programs) to `<name>.c` and compiles it with `clang -x c -std=c11 -fsanitize=...` (or gcc) as a test-only UB oracle.
- `docs/dependency_versions.md` states that clang is "used only by the CM-VER-005 verification oracle, never by cminorcc".
- The oracle's binaries are never delivered or used as the compiled program. Still, this is GCC/Clang receiving original C Minor programs as C source for compilation, which the SRS says shall NEVER happen.

**Source Files:** `compiler/src/backend.c`, `compiler/src/process.c`, `tests/run_tests.py`, `scripts/run_demo.sh`, `backend/src/services/compilerService.js`, `scripts/srs_conformance_checks.py` (oracle)

**Test Evidence:** `e2e_pos_*` (37) PASS; the demo PASS (`outputs/demo/commands.log`); `srs_conformance` EXT-005 PASS (no gcc/clang in the product). The oracle use shows up in the conformance output: `oracle: clang -fsanitize=signed-integer-overflow,integer-divide-by-zero (trap) ... execution cases checked: 81`.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** The compiler pipeline is compliant. To meet the literal "NEVER", do one of the following:
- (a) replace the clang/gcc UB oracle in `check_ver_005` with a check that doesn't compile C Minor source as C, for example a UB-trapping interpreter over the student IR, or
- (b) get a documented course ruling (CM-CHG-001) that a test-only oracle is acceptable, and cite it in the ledger.

#### EXT-007 - No preprocessing in the C Minor source pipeline

**SRS Requirement:** "Preprocessing is prohibited in the C Minor source pipeline, including using gcc -E or clang -E to bypass source restrictions. Ordinary preprocessing performed while building the compiler implementation itself is allowed." (SRS p.4)

**Our Implementation:** In C Minor mode, directives are rejected by the lexer with `UNSUPPORTED_PREPROCESSING_DIRECTIVE`, and no `-E` invocation exists anywhere. The optional C17 mode has its own team-written preprocessor (`compiler/src/c17/c17_pp.c`). It is reachable only with `--lang=c17` on `.c` files. `--lang=c17` with a `.cm` input is refused with `COMMAND_ERROR`, exit 2 (driver.c l.268-280).

**Implementation Details:** Directive detection is in `lexer.l` / `lexer_support.c`. `llc` is the only spawned tool (EXT-005 check).

**Source Files:** `compiler/src/lexer.l`, `compiler/src/lexer_support.c`, `compiler/src/driver.c`, `compiler/src/backend.c`

**Test Evidence:** `neg_n_include`, `neg_n_pct`, `reg_pp_after_spaces`, `reg_pp_after_comment`, `reg_pp_tab_digraph` and `reg_hash_midline_still_lexical` PASS; `srs_probe` B.5 `#include` / `%:define` PASS. Manual check: `cminorcc --check pp.c` containing `#include <stdio.h>` gives exit 1 with UNSUPPORTED_PREPROCESSING_DIRECTIVE, and `--lang=c17 --check pp.cm` gives exit 2 with COMMAND_ERROR.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for C Minor. Recommended: add an automated test for the `--lang=c17 x.cm` refusal. No test in `tests/`, `scripts/` or `backend/tests/` targets it (see OPT-EXT-005).

#### EXT-008 - Team-developed reproducible build and test procedures with recorded results

**SRS Requirement:** "Approved build and testing utilities may be used. Student teams shall develop and execute their own reproducible build and testing procedures and record tool commands, versions, observed results and expected results." (SRS p.4)

**Our Implementation:** The team-written build and test procedure uses Make, Python and Bash, with recorded commands, versions and results.

**Implementation Details:** The procedure consists of:
- `compiler/Makefile`
- `tests/run_tests.py`, which writes `test_ledger.json` with per-test `expected`/`observed`/`status`
- `tests/run_c17_tests.py`
- `scripts/srs_probe.py`
- `scripts/full_verify_linux.sh`, which logs one `STEP <name> PASS|FAIL` line per step
- `scripts/full_verify.ps1`, for Windows and the Studio layers
- `scripts/run_demo.sh`, which writes `outputs/demo/commands.log`

Versions are recorded in `docs/dependency_versions.md`, and CM-DEL-001 cross-checks them against the installed image.

**Source Files:** `compiler/Makefile`, `tests/run_tests.py`, `scripts/full_verify_linux.sh`, `scripts/full_verify.ps1`, `scripts/run_demo.sh`, `docs/dependency_versions.md`, `docs/test_results.md`

**Test Evidence:** `linux_full.log`: all 9 steps PASS, `FULL_VERIFY_LINUX_FAILS=0`. `test_ledger.json` has 472 entries, all PASS. Windows full_verify PASS=23 FAIL=0.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. (Some ledger entries such as `cli_help` have an empty `expected` field. A richer expected value would be nicer but isn't required.)

#### EXT-009 - Disclosure of third-party material and AI assistance; ownership

**SRS Requirement:** "Teams shall disclose third-party libraries, generated code, copied material and AI assistance according to the institution/course academic-integrity rules, and demonstrate ownership of all compulsory compiler logic during review." (SRS p.4)

**Our Implementation:** The disclosure documents exist and are checked automatically. Ownership is demonstrated in the review walkthrough (CM-VER-006), which has not been held yet.

**Implementation Details:**
- `docs/third_party_licenses.md` covers the npm dependencies and toolchain components.
- `docs/ai_assistance_disclosure.md` names Cursor, Grok Build and Claude Code (Claude Opus 5.5) and lists what they helped with, including the lexer/parser drafts, semantics, IR and lowering. These match the git `Co-Authored-By` trailers: Claude Opus 5.5 ×17, Cursor ×3, Grok Build ×1.
- Generated files `lex.yy.c`, `parser.tab.c` and `parser.tab.h` are disclosed.
- `docs/viva_guide.md` §10 lists component-ownership questions.

**Source Files:** `docs/ai_assistance_disclosure.md`, `docs/third_party_licenses.md`, `docs/viva_guide.md`, `scripts/srs_conformance_checks.py:check_ext_009` (l.399)

**Test Evidence:** `srs_conformance` EXT-009 PASS on Linux: "25 npm direct deps + 9 toolchain components licensed; generated files [...] disclosed". The git co-author cross-check was skipped in the Linux image ("git history unavailable here"). This author verified the trailers manually against the disclosure, and they match.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** The "demonstrate ownership during review" part is a human event, tied to CM-VER-006, and is still pending. The disclosure records substantial AI authorship of compulsory components, which makes that demonstration essential for acceptance.

#### EXT-010 - No project-specific runtime; same-file calls only

**SRS Requirement:** "The compulsory C Minor language shall require no project-specific runtime library. Execution may rely on the standard startup and linking facilities of the installed Linux toolchain. A baseline C Minor program may call only functions defined within the same source file." (SRS p.4)

**Our Implementation:** Executables are linked with plain `gcc -no-pie file.o`, with no extra library. Semantic analysis rejects any call to a function that has no definition in the file.

**Implementation Details:** `tests/run_tests.py` l.226 and `scripts/run_demo.sh` link with no `-l` flags. `semantic.c` reports a declared-but-undefined function as NAME_ERROR. The demo executable is an `ELF 64-bit LSB executable, x86-64 ... interpreter /lib/ld-musl-x86_64.so.1` (output of `file`). External library calls exist only in the optional `--lang=c17` mode (see OPT-EXT-005).

**Source Files:** `compiler/src/semantic.c`, `tests/run_tests.py`, `scripts/run_demo.sh`

**Test Evidence:** 37 `e2e_*` tests PASS; the demo PASS (`executable exit status: 0`); `srs_probe` "B.5 proto no def" NAME_ERROR PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-LANG-001 - int is the only value type; restricted use of void
**SRS Requirement:** "The only value/object/parameter type is signed 32-bit int (two's-complement on the target). The keyword void is allowed only as a function return type or the sole marker (void) for an empty parameter list. There are no compulsory implicit conversions between different user value types." COMPULSORY (SRS p.4)
**Our Implementation:** The grammar allows only `int` for locals and parameters. `void` is allowed only in `type_spec` (return type) and as the sole `(void)` parameter list. Every other type keyword is rejected by the lexer as a reserved word. Values lower to `i32`.
**Implementation Details:** In `parser.y`, `local_decl` (431) and `param` (384) start with `TOK_INT`. `param_list_opt` (347/355) accepts a lone `TOK_VOID`. Using a void call result as a value is rejected by `require_int` and `analyze_local` (TYPE_ERROR). Lowering uses `i32` everywhere (`llvm_lowering.c` `lower_function` 127).
**Source Files:**
- `compiler/src/parser.y` — `type_spec` (304), `param_list_opt` (347), `param` (384), `local_decl` (431)
- `compiler/src/parser_rd.c` — `parse_param_list` (266), `parse_local_decl` (727) [Windows]
- `compiler/src/semantic.c` — `require_int` (137), `analyze_local` (328)
- `compiler/src/lexer.l` — `cm_is_reserved_c23` (39)
**Test Evidence:**
- `neg_n_float` (`float x;`), `reg_kw__Bool`, `reg_ptr_decl`, `neg_n_arr` (UNSUPPORTED_FEATURE) and `neg_n_typeassign` (`int x = void;` gives SYNTAX_ERROR): PASS.
- Probe `SYN void param named` (`int f(void x)` gives ERROR), `SEM void as value`, `SEM return void call in int fn` and `neg_n_voidarg`: PASS.
- This audit, Windows build: `void x;` local gives SYNTAX_ERROR, and `int f(int a, void)` gives SYNTAX_ERROR.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. A local `void x;` has no automated test of its own; the Windows build rejects it.

#### CM-LANG-002 - Compilation unit structure and main
**SRS Requirement:** "A valid compilation unit contains one or more function declarations/definitions and exactly one definition int main(void), with no source definitions of global objects. Every other declared function must have exactly one compatible definition in the same file; unresolved declarations are source-profile errors." COMPULSORY (SRS p.4)
**Our Implementation:** The grammar has only function prototypes and definitions at file scope. The semantic pass collects all externals first, then checks that `main` exists, is defined and is `int main(void)`. It also checks that no function is defined twice, that every prototype agrees with its definition, and that every declared function is defined.
**Implementation Details:** `pass_collect_externals` calls `declare_function` for each external. A return-type or arity conflict gives TYPE_ERROR "conflicting declarations of function". A double definition gives NAME_ERROR with a related note. A missing `main` gives NAME_ERROR; a wrong `main` signature gives TYPE_ERROR. A declared but undefined function gives NAME_ERROR. A global such as `int g;` cannot match `external` and gives SYNTAX_ERROR.
**Source Files:**
- `compiler/src/parser.y` — `program` (262), `external` (283), `func_proto` (309), `func_def` (324)
- `compiler/src/semantic.c` — `declare_function` (85), `pass_collect_externals` (527)
**Test Evidence:**
- `neg_n_nomain`, `neg_n_badmain`, `neg_n_mainargs`, `neg_n_undefn`, `neg_n_dupfn`: PASS.
- Probe `LANG-002 global int`, `LANG-002 global init`, `SEM two mains`, `SEM main prototype only`, `SEM proto/def param mismatch`, `SEM proto/def return mismatch`, `SEM duplicate definition`, `SYN empty file`: PASS.
- `pos_proto` and `reg_call_after_proto_ok` (rc 0): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-LANG-003 - Function parameters, declaration-before-call, recursion
**SRS Requirement:** "Each function takes zero through six int parameters. Function names are declared before calls by an earlier definition or compatible prototype. Recursion and mutual recursion must work. Separate modules, external library declarations and built-in print functions are not part of the baseline." COMPULSORY (SRS p.4)
**Our Implementation:** More than six parameters is rejected in the parser and again in semantics, and more than six call arguments is rejected in the parser. A call to a function whose first declaration comes after the calling function is rejected. Self- and mutual recursion lower to direct `call i32 @f`. There are no built-in functions, so `printf` is just an undeclared name.
**Implementation Details:** `param_list` (`parser.y` 367/378) gives UNSUPPORTED_FEATURE "functions may have at most 6 parameters". `arg_list` (882/893) gives CALL_ERROR "at most 6 arguments allowed". `register_function` records `first_external`. `analyze_expr` EXPR_CALL compares it with `current_external` and reports NAME_ERROR "called before its declaration". Argument-count mismatches give CALL_ERROR.
**Source Files:**
- `compiler/src/parser.y` — `param_list` (367), `arg_list` (882)
- `compiler/src/semantic.c` — `register_function` (75), `declare_function` (85), `analyze_expr` EXPR_CALL (256)
- `compiler/src/ir_builder.c` — `gen_expr` EXPR_CALL (414); `compiler/src/llvm_lowering.c` — call emission (231–234)
**Test Evidence:**
- `bound_params6`, `neg_n_7params`, `neg_n_call7`, `neg_n_argc`, `reg_call_before_decl`, `reg_call_after_proto_ok`, `reg_self_recursion_ok`: PASS.
- `pos_fact`/`e2e_pos_fact`, `pos_mutual`/`e2e_pos_mutual`, `pos_b2`/`e2e_pos_b2`: PASS.
- Probe `STM-004 mutual recursion`, `STM-004 deep recursion fib(20)`, `STM-004 six args runtime`, `SEM call undeclared fn`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-LANG-004 - Local declarations, one name each, shadowing and for-scope
**SRS Requirement:** "Every declared local is one scalar int with optional initializer. A declaration declares exactly one name. Names may be reused in a nested inner block (shadowing), but not declared twice in the same scope. for-initializer declarations follow the scope of that for loop." COMPULSORY (SRS p.4)
**Our Implementation:** `local_decl` is `int IDENT [= assignment_expr];`, so a comma-separated list is a syntax error. Each block pushes a scope. `scope_declare` reports a conflict only inside the current scope. A `for` loop pushes its own scope around the initializer, condition, update and body.
**Implementation Details:** `analyze_block` pushes and pops `SCOPE_BLOCK`. `analyze_local` reports NAME_ERROR "redefinition of 'x' in the same scope" with a related note. STMT_FOR in `analyze_stmt` pushes a scope before the init declaration and pops it after the body. In IR, each declaration gets its own slot keyed by its AST node (`slot_for_key`), so shadowed names never alias.
**Source Files:**
- `compiler/src/parser.y` — `local_decl` (431), `block_item` (418), `for_init` (543)
- `compiler/src/semantic.c` — `analyze_local` (328), `analyze_stmt` STMT_FOR (391), `analyze_block` (448)
- `compiler/src/scope.c` — scope stack
- `compiler/src/ir_builder.c` — `slot_for_key` (149)
**Test Evidence:**
- `neg_n_redef`, `reg_loc_name` (exact 3:7 plus note at 2:7), `pos_shadow`/`e2e_pos_shadow`, `pos_b3`/`e2e_pos_b3` (shadowed `sum`): PASS.
- Probe `LANG-004 multi-declarator` (SYNTAX_ERROR), `SEM for-var invisible after loop` (NAME_ERROR), `SEM for-var shadows outer` (run rc 0), `SEM dup param`: PASS.
- `bound_locals64`, `pos_many_locals`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-LANG-005 - Exit status is the only compulsory output
**SRS Requirement:** "The only compulsory output from execution is the process exit status of main. Positive test programs shall return 0 for pass and a nonzero value for failure. Standard output, printf, cm_print_int and cm_print_char are neither compulsory nor predefined or reserved." COMPULSORY (SRS p.4)
**Our Implementation:** `main` lowers to `define i32 @main()`, and its return value becomes the process exit status. The compiler has no built-in or reserved I/O names.
**Implementation Details:** `lower_function` emits an `i32` return. Names such as `printf` and `cm_print_int` are ordinary identifiers. Calling one without defining it gives NAME_ERROR "call to undeclared function"; defining one as a user function is allowed.
**Source Files:**
- `compiler/src/llvm_lowering.c` — `lower_function` (127)
- `compiler/src/semantic.c` — `analyze_expr` EXPR_CALL (undeclared-function path)
**Test Evidence:**
- Probe `LANG-005 nonzero exit propagates` (`return 42;` gives exe exit 42): PASS.
- `e2e_pos_*` (exit 0) and `e2e_pos_early` (exit 1): PASS.
- This audit, Windows build: a file that defines `int cm_print_int(int)` and `int printf(int)` and calls them passes `--check` (rc 0). Calling an undefined `printf(1)` gives `1:18: error [NAME_ERROR]: call to undeclared function 'printf'`.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** Test gap, non-blocking: no automated test asserts that `printf`, `cm_print_int` and `cm_print_char` are neither predefined nor reserved. Add a regression case.

#### CM-LANG-006 - Capabilities documents exclusions and limits; extensions never change the baseline
**SRS Requirement:** "The compiler shall document exclusions and limits in --capabilities. The optional extension catalogue in Section 14 never changes the compulsory acceptance grammar." COMPULSORY (SRS p.5)
**Our Implementation:** `--capabilities` prints the language version, target, backend, `llc` version, frontend, source forms, `preprocessing: disabled`, types, all numeric limits (params 6, 32 KiB, 4000 tokens, nesting 16/16, 64 locals, 2048-char lines, 32 functions), the optional extensions (`c17`, `c17-optimizer`, both off by default) and a full `excluded:` list. The optional C17 mode is a separate frontend under `compiler/src/c17/`, selected only by `--lang=c17`.
**Implementation Details:** `driver_capabilities_text` formats the text from the `CMINOR_MAX_*` macros in `compiler.h` (32–39), so the documented limits are the enforced ones.
**Source Files:**
- `compiler/src/driver.c` — `driver_capabilities_text` (148)
- `compiler/include/compiler.h` — `CMINOR_MAX_*` (32–39)
**Test Evidence:**
- `cli_capabilities`, `reg_capabilities_exclusions` ("excluded:" and "pointers"): PASS.
- Probe `CLI-004 caps: limits`, `caps: preprocessing disabled`, `caps: optional extensions`, `LANG-006 caps: exclusions`: PASS.
- `cminor_golden` 180/180 byte-identical in default mode (no `--lang`), so the baseline does not change with the extension present.
- This audit, Windows build: `--capabilities` output shows the same limits and exclusions, with `frontend: handwritten-fallback`.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. Note that `cli_capabilities` also requires the text "flex", so it would fail against the Windows handwritten build. It is a Linux-only test.

#### CM-LEX-001 - Identifiers, token locations, keywords and reserved words
**SRS Requirement:** "Identifiers begin with an ASCII letter or underscore and continue with ASCII letters, digits or underscores. Track token source path, 1-based line and 1-based column. int, void, if, else, while, for, break, continue and return are the only supported keywords; other recognized C23 reserved words are not usable as identifiers." COMPULSORY (SRS p.5)
**Our Implementation:** The Flex pattern is `IDENT [_a-zA-Z][_a-zA-Z0-9]*`. The 9 keyword rules return `TOK_*`. Every other C23 keyword or alternative spelling (50 entries, including `_Bool`, `typeof_unqual`, `_BitInt`, `nullptr`, `constexpr`) gives UNSUPPORTED_FEATURE "reserved word is not a C Minor identifier". Each token carries path, line, column and end column.
**Implementation Details:** `cm_user_action` (YY_USER_ACTION) keeps its own 1-based `cm_line` and `cm_col` counters and sets `yylloc`, which also counts columns correctly after CR. The `Token` struct (`token.h` 62–70) has `path`, `line`, `col` and `end_col`. `dump_tokens` prints `line:col KIND lexeme`. Diagnostics print `path:line:col`.
**Source Files:**
- `compiler/src/lexer.l` — `cm_is_reserved_c23` (39), `cm_user_action` (73), keyword rules (197–205), `{IDENT}` rule (284)
- `compiler/src/lexer_support.c` — `is_reserved_c23` (110), `push_tok` (53), `dump_tokens` (405) [token dump / Windows lexer]
- `compiler/src/flex_tokenize.c` — `flex_lexer_tokenize_all` (193) [Linux `--dump-tokens`]
- `compiler/include/token.h` — `Token` (62)
**Test Evidence:**
- `reg_kw_*` (7) and probe `LEX-001 reserved '<kw>' not identifier` ×21: PASS.
- `reg_loc_name` (3:7), `reg_loc_undeclared` (4:10), `reg_loc_lexer_token_start` (3:4): exact line:col asserted, PASS.
- `dump_tokens_flex_kinds` and probe `LEX-001 tokens have path/line/col` (first line "1:1 TOK_INT int"): PASS. The probe only checks that ":" appears, but the token goldens (36 `*.tokens.txt`, byte-identical) lock every token position.
- `neg_n_badident` (`int 1x`, rejected): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. The path is stored on each token and printed in diagnostics; `--dump-tokens` prints line:col only.

#### CM-LEX-002 - Integer literal forms and range
**SRS Requirement:** "Accepted integer literals are exactly 0 or a nonzero decimal digit followed by decimal digits, with an integer value at most 2147483647. ... 00, 012, 0x10, 0b10, 4u, 1.0 and 2147483648 are unsupported/malformed literal forms, not multiple adjacent valid tokens. Unary minus is a separate operator; -2147483648 is outside this baseline literal rule." COMPULSORY (SRS p.5)
**Our Implementation:** Ordered Flex rules handle literals. `0[xX]…` and `0[bB]…` give "non-decimal integer literal". `0{DIGIT}+` gives "leading-zero integer literal". `{DIGIT}+` is range-checked with `strtoull` against 2147483647. `{DIGIT}({DIGIT}|[A-Za-z_.])*` gives "unsupported or malformed numeric literal". All of these are UNSUPPORTED_FEATURE, and longest-match keeps each malformed form as one token.
**Implementation Details:** After the malformed-literal diagnostic, the rule returns a placeholder `TOK_INT_LIT` so that no "unexpected ;" syntax error follows. The compile already fails because of the diagnostic. `-` is always a separate `TOK_MINUS`, and the expression is built as EXPR_UNARY.
**Source Files:**
- `compiler/src/lexer.l` — literal rules (230–266)
- `compiler/src/lexer_support.c` — literal scanning (245–290) [Windows]
**Test Evidence:**
- `neg_n_hex`, `neg_n_oct`, `neg_n_big`: PASS. `reg_lit_4u`, `reg_lit_1_0`, `reg_lit_1e5`, `reg_lit_12abc` (UNSUPPORTED_FEATURE with no SYNTAX_ERROR, so one token and no split): PASS.
- Probe `LEX-002 00`, `0b10`, `4u`, `1.0` (each at 2:9), `LEX-002 2147483647 ok`, `LEX-002 -2147483647-1 runtime` (rc 0), and B.5 `0x10`, `2147483648`, `012`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. In the Windows build, the handwritten lexer stops at the first lexical error, so only the first bad literal in a file is reported. The Flex build reports all of them.

#### CM-LEX-003 - Whitespace, comments and token boundaries
**SRS Requirement:** "Ignore ASCII whitespace (space, horizontal tab, vertical tab, form feed and LF/CRLF) and recognize both // comments through line end/EOF and non-nested /* ... */ comments. Preserve token boundaries: a/**/b yields identifiers a then b. Unterminated block comments are errors. Comments may contain # or %: without producing preprocessing diagnostics." COMPULSORY (SRS p.5)
**Our Implementation:** `WS [ \t\v\f\r]+`, a separate `\n` rule, `LINE_COMMENT \/\/[^\n\r]*` and a non-nested `BLOCK_COMMENT`. A greedy fallback rule for `/*` without a closing `*/` gives LEXICAL_ERROR "unterminated block comment". A comment is a match of its own, so it always separates the tokens around it. Text inside comments never reaches the `#` or `%:` rules.
**Implementation Details:** The whitespace and comment rules call `cm_keep_line_start` so that directive-position tracking (CM-LEX-005) treats them as non-items.
**Source Files:**
- `compiler/src/lexer.l` — `WS`/`LINE_COMMENT`/`BLOCK_COMMENT` definitions (125–127), rules (134–142)
- `compiler/src/lexer_support.c` — `skip_ws_comments` (124) [Windows]
**Test Evidence:**
- Probe `LEX-003 VT/FF whitespace`, `LEX-003 // comment to EOF`, `LEX-003 #/%: in comments ok`, B.5 `// #include comment ok`, B.5 `int/**/name`, B.1 (`int/**/b = 2;`, run rc 0): PASS.
- `pos_b1`/`e2e_pos_b1`, `neg_n_untermin` (LEXICAL_ERROR at 1:24), `reg_loc_crlf`: PASS.
- Probe `LEX-003 a/**/b two tokens` passes, but its check is weak: it accepts rc==1. The B.5 and B.1 cases give the real evidence.
- This audit, Windows build: `int/**/c = a;` gives rc 0. `// #include x` plus `/* %: # */` gives rc 0. VT/FF gives rc 0. `//` at EOF with no newline gives rc 0.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-LEX-004 - Required punctuators and operators; unsupported operators diagnosed
**SRS Requirement:** "Recognize (){};, and required operators + - * / % < <= > >= == != ! && || = using longest-token matching. Recognizable unsupported multi-character operators such as ++, --, +=, << or ? shall be reported as unsupported operators, not silently split into valid tokens." COMPULSORY (SRS p.5)
**Our Implementation:** Flex longest-match rules cover all required tokens. `UNSUPPORTED3` covers `<<= >>= += -= *= /= %= &= |= ^=`, `UNSUPPORTED2` covers `<< >> -> ++ --`, and `?`, `& | ^ ~`, `[ ]` and `. :` each have their own rule. All of these give UNSUPPORTED_FEATURE at the start column of the operator.
**Implementation Details:** Because Flex prefers the longest match, `++` matches `UNSUPPORTED2` before `+` can match. The diagnostic uses `cm_tok_line` and `cm_tok_col`, captured before the counters advance.
**Source Files:**
- `compiler/src/lexer.l` — `UNSUPPORTED2/3` (129–130), rules (184–195), required tokens (207–228), `[ ] & | ^ ~ . :` (268–282)
- `compiler/src/lexer_support.c` — operator scanning (305–360) [Windows]
**Test Evidence:**
- `neg_n_pp` (`x++`), `neg_n_shift`, `neg_n_ternary`, `neg_n_bitand`, `reg_loc_lexer_token_start` (exact 3:4 for `x++`): PASS.
- Probe `LEX-004 op` `++ -- += -= << >> ? & | ^ ~ -> ...` (13 cases, all at 2:25, UNSUPPORTED_FEATURE): PASS.
- `pos_relops`, `pos_logic`, `pos_arith` (required operators work): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** Edge case, non-blocking:
- The digraph punctuators `<%` and `%>` have no rule in either lexer. They split into `<` `%` / `%` `>` and are rejected as SYNTAX_ERROR rather than "unsupported operator". `<:` and `:>` are caught through `:`.
- Frontend divergence: `:` gives UNSUPPORTED_FEATURE in Flex but LEXICAL_ERROR "unknown character" in the Windows handwritten lexer (seen by this audit for `L: ;`).

#### CM-LEX-005 - Preprocessing directives at directive position
**SRS Requirement:** "At a preprocessing-directive position (first non-whitespace, non-comment item of a source line), # or %: shall raise UNSUPPORTED_PREPROCESSING_DIRECTIVE without invoking a preprocessor. The same characters elsewhere outside a comment are lexical errors; other directive syntaxes are never accepted. A # inside comments has no effect." COMPULSORY (SRS p.5)
**Our Implementation:** The scanner keeps `cm_at_line_start` and `cm_was_line_start`. Whitespace and comment matches keep the line-start state. Any other token clears it. When `#` or `%:` appears while the line-start flag is set, the lexer reports UNSUPPORTED_PREPROCESSING_DIRECTIVE and skips the rest of the line. Elsewhere it reports LEXICAL_ERROR "unexpected '#'" or "unexpected digraph '%:'".
**Implementation Details:** `cm_user_action` sets the flags; `cm_keep_line_start` and `RETURN_AT_LINE_START` update them. No preprocessor is run.
**Source Files:**
- `compiler/src/lexer.l` — `cm_user_action` (73), `cm_keep_line_start` (99), `RETURN_AT_LINE_START` (105), `#` rule (150), `%:` rule (167)
- `compiler/src/lexer_support.c` — directive check (209–218) [Windows]
**Test Evidence:**
- `neg_n_include` (1:1), `neg_n_pct` (1:1), `reg_pp_after_spaces` (1:4), `reg_pp_after_comment` (1:9), `reg_pp_tab_digraph` (1:2), `reg_hash_midline_still_lexical` (LEXICAL_ERROR, and no directive diagnostic): PASS.
- Probe `LEX-005 # mid-line`, `directive after ws`, `directive after comment`, and `DIA-003 #if`, `#ifdef`, `#embed`, `#pragma`, `%:include`: PASS.
- This audit, Windows build: `  /* c */ #define` gives the directive error at 1:11. Mid-line `#` and `%:` give LEXICAL_ERROR at 1:29.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. No automated test covers a mid-line `%:` (only mid-line `#`), but the code path is symmetric and this audit confirmed it on Windows.

#### CM-LEX-006 - Line splicing, LF/CRLF locations, non-ASCII characters
**SRS Requirement:** "Source backslash immediately followed by LF or CRLF outside comments shall receive UNSUPPORTED_LINE_SPLICING. No line joining occurs. LF and CRLF shall produce correct source line/column locations. Unsupported non-ASCII source characters shall be diagnosed, not normalized." COMPULSORY (SRS p.5)
**Our Implementation:** The rule `"\\"[\r]?\n` raises UNSUPPORTED_LINE_SPLICING at the backslash and lines are not joined. `\r` is ordinary whitespace and `\n` advances the line, so CRLF files get the same line:col as LF files. The catch-all rule reports bytes above 127 as LEXICAL_ERROR "unsupported non-ASCII character".
**Implementation Details:** `//` comments match `[^\n\r]*`, so a backslash at the end of a comment line is consumed inside the comment. No splice diagnostic is raised and no joining happens, which matches "outside comments".
**Source Files:**
- `compiler/src/lexer.l` — splice rule (144), `cm_user_action` (73), default `.` rule (306)
- `compiler/src/lexer_support.c` — splice (133), non-ASCII (205) [Windows]
**Test Evidence:**
- `neg_n_splice` (1:25), probe `LEX-006 splice LF` (1:29), `LEX-006 splice CRLF` (1:29): PASS.
- `reg_loc_crlf` (exact 3:7 in a CRLF file) and probe `LEX-006 CRLF location` (3:7 plus note 2:7): PASS.
- Probe `LEX-006 non-ASCII` (LEXICAL_ERROR at 2:16): PASS.
- This audit, Windows build: CRLF splice at 1:29, CRLF redefinition at 3:7 with note at 2:6, `é` at 1:22.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. Interpretation note: non-ASCII bytes *inside comments* are accepted silently (probe `LEX-006 non-ASCII inside comment (info)`, rc 0). This audit reads that as allowed, since comment text is not source tokens.

#### CM-LEX-007 - Controlled errors for bad tokens; full Appendix A lexical coverage
**SRS Requirement:** "Unknown characters, quoted string/character tokens, invalid literals and unterminated tokens shall yield controlled errors. The scanner shall never silently delete meaningful source characters. The lexer must support the full syntax specified in Appendix A, including constructs not illustrated by the acceptance examples." COMPULSORY (SRS p.5)
**Our Implementation:**
- String and character literals each have a rule that gives UNSUPPORTED_FEATURE.
- The catch-all `.` rule gives LEXICAL_ERROR "unknown character" or "unsupported non-ASCII character" for every other byte. An unterminated quote therefore falls to `.` and is diagnosed.
- Unterminated block comments give LEXICAL_ERROR.
- No byte is dropped without a diagnostic: every non-token rule either is whitespace or a comment, or emits a diagnostic.
**Implementation Details:** Every token in Appendix A (keywords, identifiers, integer literals, the 22 operators and punctuators) has a dedicated rule.
**Source Files:**
- `compiler/src/lexer.l` — string/char rules (295–304), unterminated comment (138), default rule (306–315)
- `compiler/src/lexer_support.c` — `lexer_handwritten_tokenize` (191; unknown character 371) [Windows]
**Test Evidence:**
- `neg_n_str`, `neg_n_char`, `neg_n_untermin`: PASS.
- Probe `LEX-007 string`, `LEX-007 char lit`, `LEX-007 unknown char @`, `LEX-007 unknown char $`: PASS.
- `robust_000`..`robust_099` (random mutations over an alphabet that includes `#@$[]\"'`): no crash, rc ∈ {0,1,2}, PASS.
- Every Appendix A token is exercised by the 36 positive programs and the goldens (`*.tokens.txt` byte-identical).
- This audit, Windows build: an unterminated `"abc` gives a controlled UNSUPPORTED_FEATURE at 1:29.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** Test gap, non-blocking: no dedicated automated test covers an unterminated string or character quote.

#### CM-SYN-001 - All Appendix A productions with precedence and associativity
**SRS Requirement:** "Implement every compulsory production in Appendix A and the listed precedence and associativity. Unsupported forms are rejected rather than treated as implied C23 support." COMPULSORY (SRS p.5)
**Our Implementation:** `parser.y` follows Appendix A rule by rule:
- External forms: program, external, function_decl/def, prototype and definition params (unnamed prototype params are allowed; a definition param needs a name), local_decl, block, block_item, statement, expr_stmt, if/while/for, for_init.
- The stratified expression grammar: assignment (right-recursive), then logical_or, logical_and, equality, relational, additive and multiplicative (all left-recursive), then unary, primary and arg_list.

The grammar has `%expect 0`; the dangling-else conflict is settled with `%precedence`. The Windows `parser_rd.c` mirrors the same levels with recursive descent.
**Implementation Details:** C23 `f()` in a declaration or definition gives SYNTAX_ERROR "empty parameter list must be written as (void)", but `f()` as a call is allowed. Casts, the comma operator, globals, do/switch/goto and labels have no production and are rejected.
**Source Files:**
- `compiler/src/parser.y` — `%expect 0` (187), `%precedence` (189–190), rules `program` (262) … `arg_list` (882)
- `compiler/src/parser_rd.c` — `parse_external` (338), `parse_param_list` (266), `parse_assignment_expr` (420) … `parse_primary` (625), `parse_statement` (971) [Windows]
**Test Evidence:**
- All 36 `pos_*` and 36 `e2e_pos_*`: PASS.
- Probe `SYN f() prototype`, `SYN f() definition`, `SYN unnamed prototype param ok`, `SYN unnamed definition param`, `SYN comma operator`, `SYN do-while`, `SYN switch`, `SYN goto`, `SYN cast`, `SYN void param named`, `SYN missing semicolon`, `SYN unbalanced brace`, `STM-004 zero-arg call f()`, `EXP-002 precedence`/`left assoc`, `EXP-002 a = b = 3`: PASS.
- `neg_n_else`, `neg_n_missing_semi`, `neg_n_emptypar`: PASS.
- `srs_conformance` CM-DEL-002 checks the guide against "SRS Appendix A (30 productions)": PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-SYN-002 - Inspectable AST
**SRS Requirement:** "Construct an inspectable AST with function prototypes, function bodies, parameter declarations, locals, blocks, expressions, calls, conditionals, loops and jump/return statements." COMPULSORY (SRS p.5)
**Our Implementation:** `ast.h` defines Program, External (FuncDecl/FuncDef), Param, Block, BlockItem, LocalDecl, Stmt (EXPR/IF/WHILE/FOR/BREAK/CONTINUE/RETURN/BLOCK/empty) and Expr (INT_LIT, VAR, GROUP, UNARY, BINARY, ASSIGN, CALL). Bison actions or the RD parser build the nodes. `--dump-ast` prints them as an indented tree.
**Implementation Details:** `ast_print_program` calls `ast_print_func_decl`, `ast_print_func_def`, `ast_print_block`, `ast_print_stmt` and `ast_print_expr`. Each FunctionDecl and FunctionDef header shows its signature, for example `FunctionDef int main(void)`.
**Source Files:**
- `compiler/include/ast.h`; `compiler/src/ast.c` — `ast_print_func_decl` (279), `ast_print_func_def` (288), `ast_print_local` (298), `ast_print_block` (312), `ast_print_stmt` (329), `ast_print_expr` (423), `ast_print_program` (482)
- `compiler/src/parser.y` — semantic actions
**Test Evidence:**
- `dump_--dump-ast` (non-empty, rc 0): PASS.
- `cminor_golden`: 36 `*.ast.txt` files byte-identical. Together they contain the node kinds FunctionDecl (4), FunctionDef, LocalDecl, Block, If/Else, While (6), For (5), Break, Continue, Return, ExprStmt, EmptyStmt, Call, Assign, Unary, Binary, Group, Var and IntLit, so every required node kind is locked.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-SYN-003 - Source spans in AST; stable, precedence-revealing --dump-ast
**SRS Requirement:** "Retain source spans in the AST. The --dump-ast command shall give stable readable output for a fixed input/implementation, sufficient to distinguish parenthesization and operator precedence." COMPULSORY (SRS p.5)
**Our Implementation:** Every node has a `Span {path, start_line, start_col, end_line, end_col}`. It is filled from Bison `%locations` through `LOC_SPAN(@$)`, or from token spans in `parser_rd.c`. The dump prints `@line:col` for every node. Parentheses become explicit `Group` nodes, and precedence shows as tree nesting.
**Implementation Details:** `print_span_suffix` (`ast.c` 16) prints the start position only; the end position is kept in memory for diagnostics. The output is deterministic because it walks the AST without addresses or hashing.
**Source Files:**
- `compiler/src/parser.y` — `%locations` (186), `LOC_SPAN` (178)
- `compiler/include/ast.h` — `Span` (25)
- `compiler/src/ast.c` — `print_span_suffix` (16), `ast_print_expr` (423)
- `compiler/src/parser_rd.c` — `span_from_token` (35), `span_between_tokens` (39) [Windows]
**Test Evidence:**
- `reg_dumps_deterministic` (two runs identical) and probe `NFR-004 deterministic dumps/IR/.ll/.s`: PASS.
- `cminor_golden` 180/180 byte-identical, including 6 AST goldens with `Group` nodes (`p_parens`, `arithmetic`, `p_logic`, `p_relops`, `short_circuit`, `b3_loops`).
- Probe `SYN-003 AST shows precedence` (18 lines): PASS. This check only asserts non-empty output.
- This audit, Windows build: `(1 + 2) * 3` dumps as `Binary * [Group [Binary +]] IntLit 3`, and `1 + 2 * 3` as `Binary + [IntLit 1, Binary *]`, each node with an `@line:col`.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None. Optionally, print end positions in the dump as well.

#### CM-SYN-004 - Declaration placement and dangling else
**SRS Requirement:** "A declaration may appear only as a block item or as a for initializer; a bare unbraced declaration where a statement is expected is not valid compulsory syntax. The else always belongs to the closest unmatched if." COMPULSORY (SRS p.5)
**Our Implementation:** `local_decl` is reachable only from `block_item` and `for_init`; `stmt` has no declaration alternative. For the dangling else, `if_stmt` without else carries `%prec TOK_RPAREN`, which is lower than `TOK_ELSE`, so Bison shifts `else` onto the nearest `if`. `parser_rd.c` reports "declaration is not allowed here; use a block".
**Implementation Details:** Bison builds with `%expect 0`, so the grammar has no unresolved conflicts.
**Source Files:**
- `compiler/src/parser.y` — `block_item` (418), `stmt` (469), `if_stmt` (505), `for_init` (543), `%precedence` (189–190)
- `compiler/src/parser_rd.c` — `parse_statement` (971), `parse_if_stmt` (775) [Windows]
**Test Evidence:**
- `reg_syn004_if_bare_decl` (2:10 SYNTAX_ERROR), `reg_syn004_while_bare_decl` (2:13): PASS. Probe `SYN-004 bare decl in if` and `in while`: PASS.
- Probe `SYN dangling else` (`if (1) if (0) r = 1; else r = 2;` at run time gives r==2, rc 0): PASS.
- `pos_for` and the for-init declarations in B.3: PASS.
- This audit, Windows build: bare declarations in a `for` body and an `else` branch both give SYNTAX_ERROR. The dangling-else program gives rc 0.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-SYN-005 - Syntax error recovery; never accept invalid input
**SRS Requirement:** "Syntax recovery should report independent later errors when possible, but shall never accept invalid input or produce a successful final .s. Grammar rejection is distinct from a recognized unsupported language extension." COMPULSORY (SRS p.5)
**Our Implementation:**
- Bison uses `stmt: error TOK_SEMI { yyerrok; … }` to resynchronise at `;`. Discarded values are freed by `%destructor`.
- `parser_rd.c` has `synchronize_stmt` and `synchronize_external`.
- Any diagnostic makes `compile_source` stop before IR generation, so no `.s` is written.
- Grammar rejections use SYNTAX_ERROR. Recognised unsupported constructs (operators, literals, reserved words, arrays, pointers, 7 parameters) use UNSUPPORTED_FEATURE.
**Implementation Details:** `yyerror` (`parser.y` 901) reports `path:line:col` from `yylloc`. Cascades are bounded: probe DIA-004 gives fewer than 300 error lines for 200 bad statements.
**Source Files:**
- `compiler/src/parser.y` — `error TOK_SEMI` recovery (492), `%destructor` (239–256), `yyerror` (901)
- `compiler/src/parser_rd.c` — `synchronize_external` (169), `synchronize_stmt` (181) [Windows]
- `compiler/src/compiler.c` — `compile_source` gate (55); `compiler/src/driver.c` — gate (333)
**Test Evidence:**
- `reg_syntax_recovery` (≥2 SYNTAX_ERRORs, at lines 2 and 4): PASS. Probe `SYN-005 reports multiple independent errors` (2 errors) and `DIA-004 bounded cascade` (200 lines): PASS.
- `reg_sem005_no_asm_on_error` and probe `SEM-005 no .s from invalid source`: PASS. Both use a *semantic* error input.
- `robust_000`..`robust_099`: PASS.
- The ledger shows distinct categories: `neg_n_missing_semi` gives SYNTAX_ERROR, while `neg_n_pp` and `neg_n_arr` give UNSUPPORTED_FEATURE.
- This audit, Windows build: `int x = ;` on two lines gives 2 SYNTAX_ERRORs (2:10, 3:10).
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** Non-blocking:
1. No automated test produces `.s` from a *syntax*-error source. The gate code is shared with the semantic case that is tested.
2. Several Section 3 exclusions are reported as plain SYNTAX_ERROR rather than as a recognised unsupported feature: casts (`(int) 1`), the comma operator and global declarations. Examples: "unexpected TOK_INT" and "unexpected TOK_SEMI, expecting TOK_LPAREN". These programs are rejected correctly, but the distinction is weaker for these forms.
3. Bison messages expose internal token names (`TOK_RBRACE`).

#### CM-SEM-001 - Scopes and name resolution
**SRS Requirement:** Implement file-level function signature lookup, function parameter scope, nested block scopes and for-initializer declaration scopes. Resolve each variable or function use to the correct declaration. (SRS p.5)

**Our Implementation:** A scope stack (file → function → block, and a separate block scope for each `for`) is built by `semantic.c`. Each `EXPR_VAR` and `EXPR_CALL` is bound to its `Symbol` (`expr->resolved_symbol`). The IR then gives every declaration a unique identity (`x.1`, `x.2`, `i.3`, `a.p1`).

**Implementation Details:** `pass_collect_externals` registers every prototype and definition in the file scope before any body is analysed. `analyze_function` pushes `SCOPE_FUNCTION` and declares the parameters. `analyze_block` pushes `SCOPE_BLOCK` for nested blocks. `STMT_FOR` pushes its own scope around the init declaration, condition, update and body, then pops it (the variable is invisible after the loop). Lookups go through `scope_lookup` (walks the chain) and `scope_lookup_current` (duplicate check only).

**Source Files:**
- `compiler/src/semantic.c` — `pass_collect_externals` (527), `analyze_function` (489), `analyze_block` (448), `analyze_stmt` STMT_FOR (391-415), `analyze_expr` EXPR_VAR (201) / EXPR_CALL (256-300)
- `compiler/src/scope.c` — `scope_push` (35), `scope_lookup` (72), `scope_lookup_current` (85), `scope_declare` (92)
- `compiler/src/symbol_table.c` — `symbol_create` (28)
- `compiler/src/ir_builder.c` — `slot_for_key` (149), `new_local` (142): unique local identities

**Test Evidence:**
- run_tests.py `pos_shadow` / `e2e_pos_shadow`: inner block shadows outer → --check rc=0, native exit 0 (PASS)
- srs_probe.py `SEM for-var invisible after loop`: expect NAME_ERROR → `undeclared identifier 'i'` rc=1 (PASS); `SEM for-var shadows outer` → runs, exit 0 (PASS); `SEM local shadows function name` → exit 0 (PASS)
- run_tests.py `pos_proto`, `pos_mutual` / `e2e_pos_mutual`: prototype lookup and mutual recursion (PASS)
- Windows (handwritten frontend) spot check: `--dump-ir` on a program with a shadowed `x` gives distinct slots `x.1` / `x.2`, and the inner assignment updates only `x.2`

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-SEM-002 - Declaration rules and prototype compatibility
**SRS Requirement:** Enforce declaration-before-use, unique local/parameter declaration within a scope, legal inner shadowing, function prototype/definition compatibility and no undefined user function. (SRS p.5)

**Our Implementation:** Local and parameter redeclaration in the same scope → NAME_ERROR, with the earlier declaration attached as a related location. A prototype or definition whose return type or parameter count differs → TYPE_ERROR "conflicting declarations of function". Two definitions → NAME_ERROR. A prototype with no definition → NAME_ERROR "declared but not defined". A call that appears before the callee's first declaration → NAME_ERROR "called before its declaration" (`first_external` ordering).

**Implementation Details:** Declaration-before-use for locals is automatic because declarations are entered into scope in source order (`analyze_local` analyses the initializer, then declares). For functions, `register_function` records the index of the first external that declared each function, and `analyze_expr` EXPR_CALL compares it with `current_external`.

**Source Files:**
- `compiler/src/semantic.c` — `declare_function` (85-135), `register_function` (75), `analyze_local` (328-360), `analyze_function` param loop (493-512), `pass_collect_externals` undefined check (551-558), EXPR_CALL ordering check (268-280)

**Test Evidence:**
- run_tests.py negatives (--check, expect rc=1 + category): `neg_n_redef` NAME_ERROR, `neg_n_und` NAME_ERROR, `neg_n_undefn` NAME_ERROR (`function 'f' declared but not defined`), `neg_n_dupfn` NAME_ERROR, all PASS
- run_tests.py `reg_call_before_decl` (expect NAME_ERROR) and `reg_call_after_proto_ok` (rc=0), both PASS
- srs_probe.py: `SEM use before decl`, `SEM call before decl (def later)`, `SEM proto/def param mismatch` (TYPE_ERROR), `SEM proto/def return mismatch` (TYPE_ERROR), `SEM duplicate definition`, `SEM dup param`, `SEM param redeclared in body top block`, all PASS
- Legal shadowing: `pos_shadow`, `SEM for-var shadows outer`, both PASS

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-SEM-003 - Expression typing, lvalues and void misuse
**SRS Requirement:** Annotate every AST expression with int or void result category and whether it is a modifiable int identifier lvalue. Reject undeclared variables, assignment to functions, assigning to a non-lvalue and using void results as values. (SRS p.5)

**Our Implementation:** Every `Expr` node has `inferred_type`, `is_lvalue` and `resolved_symbol` fields (`ast.h` l.191-193), which `analyze_expr` fills in. A `Group` passes lvalue-ness through, so `(x) = 1` is legal. `require_int` reports a TYPE_ERROR wherever a void result is used as a value.

**Implementation Details:** `is_modifiable_lvalue` (l.152) accepts only a resolved variable or parameter identifier, through parentheses. Assigning to a function name gives "function 'f' used as a value" (TYPE_ERROR). Assigning to a literal or other non-lvalue gives "assignment target must be a modifiable int variable". A void call used as an initializer, operand, argument or return value gives TYPE_ERROR. These annotations live in memory only: `--dump-ast` runs at STAGE_PARSE, so it never prints them.

**Source Files:**
- `compiler/include/ast.h` — Expr fields `inferred_type`, `is_lvalue`, `resolved_symbol` (191-193)
- `compiler/src/semantic.c` — `require_int` (137), `is_modifiable_lvalue` (152), `analyze_expr` (162-302), `analyze_local` void-initializer check (336-340)

**Test Evidence:**
- srs_probe.py (all PASS, rc=1 with the expected category): `SEM undeclared var` NAME_ERROR, `SEM assign to function` TYPE_ERROR, `SEM assign to non-lvalue` TYPE_ERROR, `SEM assign to literal` TYPE_ERROR, `SEM void as value` TYPE_ERROR, `SEM return void call in int fn`, `SEM fn name as value`; positive `SEM (x) = 1 parenthesized lvalue` → exit 0
- run_tests.py `neg_n_voidarg` (`return f();` where f is void → TYPE_ERROR `return value has void type`), PASS
- Caveat: the CSV cites `neg_n_typeassign` and `neg_n_intvoid` for this ID, but those fixtures produce SYNTAX_ERROR (`int x = void;`) and RETURN_ERROR (`return;` in an int function). Neither exercises SEM-003 annotation.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for the requirement. Optional: print `inferred_type`/`is_lvalue` in a semantic dump so the annotation can be inspected. Fix the evidence column in the CSV ledger.

#### CM-SEM-004 - Call, loop-jump, return-form and main checks
**SRS Requirement:** Check call argument counts and function categories; direct calls only, with 0..6 int arguments. Check loop-only break/continue; function return forms; the exact main signature; and the final-return course restriction in Section 8. (SRS p.6)

**Our Implementation:** Wrong argument count → CALL_ERROR. More than 6 arguments → CALL_ERROR from the parser. More than 6 parameters → UNSUPPORTED_FEATURE. Calling a variable gives NAME_ERROR (only named functions are callable). `break`/`continue` outside a loop → CONTROL_FLOW_ERROR. `return expr` in a void function, or a bare `return;` in an int function → RETURN_ERROR. Anything other than `int main(void)` → TYPE_ERROR; no `main` → NAME_ERROR. An int function whose last top-level item is not `return <expr>;` → RETURN_ERROR (`has_final_return`).

**Implementation Details:** Call checks are in `analyze_expr` EXPR_CALL. `loop_depth` is tracked by `analyze_stmt`. Return forms are checked by `analyze_return`, the main signature by `pass_collect_externals`, and the final-return rule by `has_final_return` + `analyze_function`.

**Source Files:**
- `compiler/src/semantic.c` — EXPR_CALL (256-300), `analyze_return` (304-326), STMT_BREAK/CONTINUE (421-433), `has_final_return` (477), `analyze_function` final-return check (517-521), `pass_collect_externals` main check (542-549), `declare_function` 6-param check (88-93)
- `compiler/src/parser_rd.c` (Windows) / `compiler/src/parser.y` (Linux reference) — 6-parameter/6-argument caps (parser_rd.c 313-321, 655; parser.y 377, 892)

**Test Evidence:**
- run_tests.py (all PASS): `neg_n_argc` CALL_ERROR, `neg_n_call7` CALL_ERROR, `neg_n_7params` UNSUPPORTED_FEATURE, `neg_n_break`/`neg_n_cont` CONTROL_FLOW_ERROR, `neg_n_voidret`/`neg_n_intvoid`/`neg_n_nofinal` RETURN_ERROR, `neg_n_badmain`/`neg_n_mainargs` TYPE_ERROR, `neg_n_nomain` NAME_ERROR, `neg_n_voidarg` TYPE_ERROR; `pos_six`/`e2e_pos_six` 6-argument call runs
- srs_probe.py (all PASS): `SEM too many args`, `SEM too few args`, `SEM 7 params`, `SEM 7 args`, `SEM call a variable`, `SEM no main`, `SEM two mains`, `SEM void main`, `SEM main(int)`, `SEM main() C23 spelling`, `SEM main prototype only`, `SEM continue outside loop`, `STM-006 final item is block`, `STM-006 final item ; after return`, `STM-006 int fn w/o final return`, `STM-005 int return;`
- srs_conformance_checks.py `CM-SEM-007`: 4 final-return violations rejected with RETURN_ERROR (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-SEM-005 - No .s from invalid source
**SRS Requirement:** Report semantic errors before final backend emission. No complete .s file shall be produced from a source that fails syntax or semantic analysis. (SRS p.6)

**Our Implementation:** `compile_source` stops at the first failing stage: parse, then semantics, IR, IR validation and lowering. `driver_run` calls `backend_llc_emit_asm` only after `compile_source` succeeds with an empty error bag, so llc is never started for invalid source and no `.s` file is created or touched.

**Implementation Details:** Stage gating is in `compile_source` (`semantic_analyze` failure → return -1). The diagnostics are printed to stderr and the driver returns DRIVER_EXIT_ERROR (1) before it computes the output path.

**Source Files:**
- `compiler/src/compiler.c` — `compile_source` (34-116)
- `compiler/src/driver.c` — `driver_run` (333-339 gating; backend call 417)

**Test Evidence:**
- run_tests.py `reg_sem005_no_asm_on_error`: `return x;` with `-o reg_sem005_out.s` → rc=1 and the file is absent (PASS)
- srs_probe.py `SEM-005 no .s from invalid source` (PASS)
- srs_conformance_checks.py `CM-VER-005`: 36/36 negative cases give a nonzero exit (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-SEM-006 - --dump-symbols content
**SRS Requirement:** Implement --dump-symbols with names, kinds, lexical scopes, source locations, function signatures and name-resolution relationships; outputs shall be reproducible for fixed input. (SRS p.6)

**Our Implementation:** `semantic_dump_symbols` prints one line per declared symbol, in declaration order: kind (`function`/`local`/`param`), type, name, full signature for functions, numeric `scope=<id>`, `defined=` for functions, and `@line:col`. The output is deterministic.

**Implementation Details:** The dump has no name-resolution relationships. No line maps a use site to the declaration it resolves to, and none records which scope encloses which (only a flat numeric `scope=` id). For a function with a prototype, the location shown is the definition's; the prototype location is overwritten in `declare_function` (l.128-132). Uses are resolved internally (`expr->resolved_symbol`) but never printed.

**Source Files:**
- `compiler/src/semantic.c` — `semantic_dump_symbols` (578-605), `track_symbol` (40)
- `compiler/src/driver.c` — `driver_run` dump_symbols branch (349-355)

**Test Evidence:**
- run_tests.py `dump_--dump-symbols`: complete_demo.cm → rc=0, non-empty stdout (PASS). This checks presence only, not content.
- srs_probe.py `SEM-006 dump-symbols` (PASS; checks for a `# Symbols` header and line count)
- run_tests.py `reg_dumps_deterministic` and the golden comparison (180/180 byte-identical, includes `*.symbols.txt`) cover reproducibility (PASS)
- Windows spot check, 2026-12-15: a program that uses a shadowed `x` and a for-variable `i` gives lines like `local int x scope=3 @5:9`, with no use→declaration mapping and no scope parent chain

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Add name-resolution relationships to `--dump-symbols`, for example a `uses:` section (`x @5:16 -> local x scope=3 @5:9`) built from `resolved_symbol`, plus each scope's kind and parent. Keep both prototype and definition locations. Then regenerate the golden files.

#### CM-SEM-007 - No proof obligations beyond the bounded rule
**SRS Requirement:** A compiler is not required to prove definite initialization, termination or absence of every undefined-behavior case. Compulsory runtime tests use programs within the defined behavior contract. (SRS p.6)

**Our Implementation:** The compiler does no definite-initialization or termination analysis. The only return-path rule is the bounded syntactic check (`has_final_return`). Runtime test programs are checked for UB by an external oracle in `srs_conformance_checks.py`.

**Implementation Details:** `check_sem_007` (srs_conformance_checks.py) confirms that programs needing such proofs (uninitialized-looking reads, infinite-looking loops) are accepted, while bounded-rule violations are rejected. The UB-freedom of the execution corpus is delegated to the CM-VER-005 check (clang sanitizer oracle: 81 execution cases OK, 0 UB).

**Source Files:**
- `compiler/src/semantic.c` — `has_final_return` (477), `analyze_function` (516-521)
- `scripts/srs_conformance_checks.py` — CM-SEM-007 check and CM-VER-005 oracle

**Test Evidence:**
- srs_conformance_checks.py `CM-SEM-007`: 8 no-proof-needed programs accepted; 4 bounded-rule violations rejected with RETURN_ERROR (PASS, Linux 2026-12-15)
- srs_conformance_checks.py `CM-VER-005`: 81 execution cases → {OK: 81, UB: 0} (PASS)
- run_tests.py `neg_n_nofinal` (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-EXP-001 - Supported expression forms
**SRS Requirement:** "Support decimal int literals, local/parameter identifiers, parenthesized expressions, direct named calls, unary + - !, binary + - * / %, relational < <= > >=, equality == !=, logical && || and assignment =." COMPULSORY (SRS p.6)
**Our Implementation:** Every listed form has a grammar production, an AST kind, a semantic rule and IR lowering:
- Unary `pos`/`neg`/`not`
- `add`/`sub`/`mul`/`sdiv`/`srem`
- `slt`/`sle`/`sgt`/`sge`/`eq`/`ne`
- Short-circuit `&&`/`||`
- Store-returning assignment
- Direct `call`
**Implementation Details:** `gen_expr` switches on the Expr kind, and `lower_function` maps each IR op to LLVM.
**Source Files:**
- `compiler/src/parser.y` — `unary_expr` (799), `primary_expr` (833), binary levels (632–798)
- `compiler/src/ir_builder.c` — `binop_ir_name` (206), `gen_expr` (321)
- `compiler/src/llvm_lowering.c` — `lower_function` (127; unary 182–188, binop 207–210)
**Test Evidence:**
- `pos_unary`, `pos_parens`, `pos_assign`, `pos_call_chain`, `pos_arith`, `pos_relops`, `pos_logic` and their `e2e_*` runs: PASS.
- Probe `EXP-001 unary chains` (run rc 0): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-002 - Precedence, associativity and assignment lvalues
**SRS Requirement:** "Follow Appendix A precedence. Binary arithmetic/comparison/equality/logical operators associate left to right when chained. Assignment associates right to left. A syntactically allowed assignment expression is semantically valid only when its left operand denotes a modifiable local/parameter identifier (parentheses do not change that identity)." COMPULSORY (SRS p.6)
**Our Implementation:** Binary levels use left-recursive rules, and `assignment_expr: logical_or_expr '=' assignment_expr` is right-recursive. `is_modifiable_lvalue` looks through EXPR_GROUP and accepts only an EXPR_VAR bound to a local or parameter. Anything else gives TYPE_ERROR "assignment target must be a modifiable int variable". A function name used as a value gives TYPE_ERROR.
**Implementation Details:** At IR level, `gen_expr` EXPR_ASSIGN also removes Group wrappers to find the target slot.
**Source Files:**
- `compiler/src/parser.y` — `assignment_expr` (617) … `multiplicative_expr` (762)
- `compiler/src/semantic.c` — `is_modifiable_lvalue` (152), `analyze_expr` EXPR_ASSIGN (244)
- `compiler/src/ir_builder.c` — `gen_expr` EXPR_ASSIGN (396)
**Test Evidence:**
- Probe `EXP-002 left assoc` (`10-3-2`, `100/10/5`, `20%7%4`, `1<2<3`, `3>2>1`), `EXP-002 precedence`, `EXP-002 a = b = 3`, `SEM (x) = 1 parenthesized lvalue` (all run rc 0): PASS.
- Probe `SEM assign to function`, `SEM assign to non-lvalue`, `SEM assign to literal`: PASS.
- `pos_b1`/`e2e_pos_b1` and `pos_arith`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-003 - Integer results and 0/1 truth values
**SRS Requirement:** "Every non-void expression evaluates to int. Comparisons, equality and logical expressions yield exactly 0 or 1. Conditions test whether int is zero, and !x yields 1 iff x is zero." COMPULSORY (SRS p.6)
**Our Implementation:**
- Comparisons lower to `icmp <op> i32` followed by `zext i1 to i32`.
- `!x` lowers to `icmp eq i32 x, 0` with `zext`.
- `&&` and `||` store 0, 1 or `(rhs != 0)` into a slot.
- Conditions lower to `icmp ne i32 c, 0` and `br i1`.
**Implementation Details:** Semantic analysis sets `inferred_type = CM_TYPE_INT` for every non-call expression. A call takes the callee's return type, and `require_int` rejects void where an int is needed.
**Source Files:**
- `compiler/src/llvm_lowering.c` — `lower_function` (`not` 187–188, compare 207–208, branch 252–253)
- `compiler/src/ir_builder.c` — `gen_short_circuit` (235)
- `compiler/src/semantic.c` — `analyze_expr` (162), `require_int` (137)
**Test Evidence:**
- Probe `EXP-003 bool 0/1` (run rc 0) and probe `CG-003 i32 + i1 branches + normalization`: PASS.
- `pos_relops`, `pos_logic`, `llvm_ir_verifier_all_positive` (36/36): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-004 - Signed division and remainder
**SRS Requirement:** "Signed integer division truncates toward zero, and remainder satisfies a == (a/b)*b + a%b for defined operands. Overflow, division by zero, INT_MIN divided by -1, and reading an uninitialized automatic int are undefined: runtime tests shall avoid these cases. No trapping/bounds diagnostics are required." COMPULSORY (SRS p.6)
**Our Implementation:** `/` lowers to LLVM `sdiv i32` and `%` to `srem i32`. Both truncate toward zero, which satisfies the identity. No runtime traps are inserted.
**Implementation Details:** The UB-avoidance clause is a test-suite obligation. It is checked by the CM-VER-005 oracle, which compiles every execution case with clang `-fsanitize=signed-integer-overflow,integer-divide-by-zero` and uninit checks.
**Source Files:**
- `compiler/src/ir_builder.c` — `binop_ir_name` (206: `sdiv`, `srem`)
- `compiler/src/llvm_lowering.c` — binop emission (210)
**Test Evidence:**
- Probe `EXP-004 div trunc` (`-7/2`, `7/-2`, `-7%2`, `7%-2`) and `EXP-004 a==(a/b)*b+a%b` (run rc 0): PASS.
- `pos_divrem`/`e2e_pos_divrem`: PASS.
- `srs_conformance` CM-VER-005: 81 execution cases, `{'OK': 81, 'UB': 0, 'DIVERGED': 0}`, PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-005 - Short-circuit && and ||
**SRS Requirement:** "Logical && and || shall short-circuit. The right expression is not evaluated when the left determines the result, even if the right has function calls or assignment side effects." COMPULSORY (SRS p.6)
**Our Implementation:** `gen_short_circuit` evaluates the left operand and branches with `br`. The `sc.false` / `sc.true` block stores the constant result. Only the `sc.rhs` block evaluates the right operand, so its calls and assignments run only on that path.
**Implementation Details:** The result goes through an alloca'd slot (`sc`) that is joined in `sc.join`. This gives explicit control flow in the student IR and in LLVM.
**Source Files:**
- `compiler/src/ir_builder.c` — `gen_short_circuit` (235), dispatch in `gen_expr` EXPR_BINARY (375)
**Test Evidence:**
- `pos_sc`/`e2e_pos_sc`, `pos_b3`/`e2e_pos_b3` (`0 && (touched = 1)`, `1 || (touched = 2)`): PASS.
- Probe B.3 (run rc 0) and probe `EXP-005 short-circuit fn call`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-006 - Left-to-right evaluation; assignment value before store
**SRS Requirement:** "For this course-defined C Minor profile, evaluation of binary operands and call arguments proceeds left to right, with each completed operand taking effect before the next starts; assignment evaluates its right operand before storing to its identifier target. ..." COMPULSORY (SRS p.6)
**Our Implementation:** `gen_expr` emits the left operand fully before the right one for binary operators. It emits call arguments in index order before the `call`. For assignments it emits the value first, then the `store`. Because every sub-expression is emitted as straight-line IR in that order, each side effect is complete before the next operand starts.
**Implementation Details:** Lowering keeps instruction order inside each block. LLVM call operands are already-computed temporaries, so `llc` cannot reorder observable effects.
**Source Files:**
- `compiler/src/ir_builder.c` — `gen_expr` EXPR_BINARY (375), EXPR_ASSIGN (396), EXPR_CALL (414)
**Test Evidence:**
- Probe `EXP-006 left-to-right args`, `EXP-006 left-to-right binary`, `EXP-006 assignment value` (run rc 0): PASS.
- `pos_sidefx`/`e2e_pos_sidefx`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-007 - Sequencing preserved through student IR and backend IL
**SRS Requirement:** "Nested function calls, assignment expressions and expression statements must preserve the selected sequencing order through student IR and backend IL. Acceptance tests shall not assume behavior that this language profile leaves undefined." COMPULSORY (SRS p.6)
**Our Implementation:** The order fixed in `gen_expr` (CM-EXP-006) is kept in the student IR and translated one-for-one by `lower_function`. Expression statements are evaluated and their value discarded (`gen_stmt` STMT_EXPR), so calls inside them still run.
**Implementation Details:** `srs_conformance` EXT-005 confirms that branches, calls and returns are already explicit in the student IL handed to `llc`. The CM-VER-005 UB oracle shows that the tests stay within defined behaviour.
**Source Files:**
- `compiler/src/ir_builder.c` — `gen_expr` (321), `gen_stmt` STMT_EXPR (457)
- `compiler/src/llvm_lowering.c` — `lower_function` (127)
**Test Evidence:**
- `pos_call_chain`, `pos_assign`, `pos_sidefx` and their `e2e_*` runs: PASS.
- Probe `STM-001 expression statements`, `EXP-006 *`: PASS.
- IR and LL goldens (36 + 36, byte-identical) lock the emitted order.
- `srs_conformance` CM-VER-005 (81 OK, 0 UB) and EXT-005: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-EXP-008 - Signed 32-bit results in lowered IR; i1 normalisation
**SRS Requirement:** "All integer operations in lowered IR shall preserve signed 32-bit results for defined inputs. LLVM i32 and QBE w are approved representations; boolean tests in LLVM use appropriate i1 comparisons/branches while results exposed as C Minor int are normalized to i32 0 or 1." COMPULSORY (SRS p.6)
**Our Implementation:** Every value, slot, parameter and return is `i32`. Comparisons produce `i1` and are `zext`-ed to `i32` when used as values. Branch conditions use `icmp ne i32 …, 0` with `br i1`.
**Implementation Details:** Allocas are `alloca i32`, loads and stores are `i32`, and calls are `call i32` (or `void`).
**Source Files:**
- `compiler/src/llvm_lowering.c` — `lower_function` (127; alloca 158, load/store 165/173, cmp+zext 207–208, br 252–253, ret 264)
**Test Evidence:**
- Probe `CG-003 i32 + i1 branches + normalization` and `EXP-008 i32 wrap-free large` (`46340*46340`, `INT_MAX` arithmetic, run rc 0): PASS.
- `llvm_ir_verifier_all_positive` (36/36) and LL goldens (36, byte-identical): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-STM-001 - Supported statement forms
**SRS Requirement:** "Support blocks, mixed local declarations/statements, expression statements, empty statements, if/else, while, for, break, continue and return." COMPULSORY (SRS p.6)
**Our Implementation:** Each listed form has a grammar production (`stmt`, `block_items` with mixed `block_item`), a semantic case (`analyze_stmt`) and IR lowering (`gen_stmt`):
- `if.then`/`if.else`/`if.join`
- `while.cond`/`body`/`end`
- `for.cond`/`body`/`step`/`end`
- Jumps to the loop-stack targets
- `ret`

An empty statement `;` is an ExprStmt with a null expression.
**Implementation Details:** `block_sealed` avoids emitting code after a terminator, and dead blocks get an implicit terminator in lowering.
**Source Files:**
- `compiler/src/parser.y` — `block_items` (409), `stmt` (469), `expr_stmt` (596)
- `compiler/src/semantic.c` — `analyze_stmt` (362), `analyze_block` (448)
- `compiler/src/ir_builder.c` — `gen_stmt` (446), `gen_block` (624)
**Test Evidence:**
- `pos_ifelse`, `pos_while`, `pos_for`, `pos_nested_if`, `pos_nested_loop`, `pos_break`, `pos_continue` and their `e2e_*` runs: PASS.
- Probe `SYN null statements` (`; ; { ; } for (;;) { break; } while (0) ;`, run rc 0) and `STM-001 expression statements`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-STM-002 - for-loop forms and for-declaration scope
**SRS Requirement:** "for initializer may be omitted, be an expression or be one local int declaration; condition and update may independently be absent. Missing condition means true. A for-declared variable lives through the loop body/update and is invisible afterward." COMPULSORY (SRS p.6)
**Our Implementation:** `for_init` accepts `local_decl`, `assignment_expr ;` or `;`. `for_cond_opt` and `for_update_opt` are optional. A missing condition lowers to an unconditional `jmp` to the body. A scope is pushed around the whole for statement, so the variable is visible in the condition, update and body and gone afterwards.
**Implementation Details:** `gen_stmt` STMT_FOR emits the init (with its own slot for a declared variable), then `for.cond` (branch, or `jmp` if there is no condition), then `for.body`, then `for.step` (update), then back to `for.cond`.
**Source Files:**
- `compiler/src/parser.y` — `for_init` (543), `for_cond_opt` (549), `for_update_opt` (554), `for_stmt` (559)
- `compiler/src/semantic.c` — `analyze_stmt` STMT_FOR (391)
- `compiler/src/ir_builder.c` — `gen_stmt` STMT_FOR (529)
**Test Evidence:**
- `pos_for`, `pos_for_empty`, `pos_for_cont` and their `e2e_*` runs: PASS.
- Probe `STM-002 for no cond + expr init`, `STM-002 for all empty`, `SEM for-var invisible after loop` (NAME_ERROR at 2:39), `SEM for-var shadows outer`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-STM-003 - break and continue semantics
**SRS Requirement:** "break exits the innermost enclosing loop; continue in while goes to condition recheck, while continue in for goes to the update expression then condition recheck. Outside a loop, either is invalid." COMPULSORY (SRS p.6)
**Our Implementation:** A loop stack holds the continue and break labels. `while` pushes (`while.cond`, `while.end`) and `for` pushes (`for.step`, `for.end`). `break` and `continue` jump to the top entry. Semantic analysis counts `loop_depth` and reports CONTROL_FLOW_ERROR when it is 0.
**Implementation Details:** Because loops are nested, the top of the stack is always the innermost loop.
**Source Files:**
- `compiler/src/ir_builder.c` — `push_loop` (176), `pop_loop` (191), `gen_stmt` STMT_WHILE (498), STMT_FOR (529), STMT_BREAK (589), STMT_CONTINUE (598)
- `compiler/src/semantic.c` — `analyze_stmt` STMT_BREAK (421), STMT_CONTINUE (428)
**Test Evidence:**
- Probe `STM-003 while continue rechecks`, `STM-003 for continue runs update`, `STM-003 nested break inner only`, `SEM break inside if inside loop` (all run rc 0): PASS.
- `neg_n_break` and `neg_n_cont` (CONTROL_FLOW_ERROR at 1:18), probe `SEM continue outside loop`, B.5 `break outside`: PASS.
- `pos_break`, `pos_continue`, `pos_while_break`, `pos_for_cont`, `pos_b3` and their `e2e_*` runs: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-STM-004 - Functions: int and void, six arguments, early returns, recursion, exact main
**SRS Requirement:** "Support int- and void-returning functions, up to six int arguments, multiple early returns, forward prototypes and direct/mutual recursion. main must be exactly int main(void)." COMPULSORY (SRS p.6)
**Our Implementation:** `type_spec` is `int` or `void`. Parameters lower to `i32 %argN` and are stored in slots. Calls are direct. `return` lowers to `ret`, and blocks after it are sealed. Prototypes are resolved by `declare_function`. A wrong `main` signature gives TYPE_ERROR, and `main()` gives SYNTAX_ERROR.
**Implementation Details:** `gen_function` creates parameter slots, and `lower_function` emits `define i32|void @name(i32 %arg0, …)`.
**Source Files:**
- `compiler/src/parser.y` — `type_spec` (304), `func_proto` (309), `func_def` (324)
- `compiler/src/semantic.c` — `declare_function` (85), `pass_collect_externals` main check (542–550)
- `compiler/src/ir_builder.c` — `gen_function` (645); `compiler/src/llvm_lowering.c` — `lower_function` (127)
**Test Evidence:**
- `pos_six`, `pos_early` (exe exit 1 as designed), `pos_fact`, `pos_mutual`, `pos_void`, `pos_proto`, `pos_b2`, `pos_b4` and their `e2e_*` runs: PASS.
- Probe `STM-004 multiple early returns`, `mutual recursion`, `deep recursion fib(20)`, `six args runtime`, `zero-arg call f()`: PASS.
- `neg_n_badmain`, `neg_n_mainargs`, probe `SEM main() C23 spelling`, `SEM void main`, `SEM main(int)`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-STM-005 - Return forms match the function type
**SRS Requirement:** "In an int-returning function, return must supply an int expression. In void functions, return; has no expression and reaching the closing brace is allowed. Return-type mismatches are errors." COMPULSORY (SRS p.6)
**Our Implementation:** `analyze_return` gives RETURN_ERROR "void function cannot return a value" and "int function must return a value". A void call used as an int return value gives TYPE_ERROR "return value has void type". A void function that reaches `}` gets `ret void` in lowering.
**Implementation Details:** `lower_function` adds `ret void` for an unterminated void block (lines 270–285).
**Source Files:**
- `compiler/src/semantic.c` — `analyze_return` (304)
- `compiler/src/llvm_lowering.c` — `lower_function` implicit terminator (276–285)
**Test Evidence:**
- `neg_n_voidret` (1:16 RETURN_ERROR), `neg_n_intvoid` (1:18 RETURN_ERROR), `neg_n_voidarg` (TYPE_ERROR): PASS.
- Probe `STM-005 void fn falls off end` (run rc 0), `STM-005 int return;`, B.5 `return; in main`, `void returns 1`: PASS.
- `pos_void`/`e2e_pos_void` and `pos_b4`/`e2e_pos_b4`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### CM-STM-006 - Final top-level return in every int function
**SRS Requirement:** "To avoid a general control-flow return-path proof, every int function, including main, shall have as its last top-level block item an explicit return <int-expression>; statement. Other earlier returns are permitted. This is a stated C Minor course restriction, not the full C23 rule." COMPULSORY (SRS p.6)
**Our Implementation:** `has_final_return` checks that the last item of the function body block is a STMT_RETURN with an expression. If not, `analyze_function` reports RETURN_ERROR "int function 'f' must end with a top-level return <expr>;" at the function start.
**Implementation Details:** A nested block ending in a return, or an empty `;` after the return, does not count, which is the strict reading of the rule.
**Source Files:**
- `compiler/src/semantic.c` — `has_final_return` (477), `analyze_function` (489)
**Test Evidence:**
- `neg_n_nofinal` (1:1 RETURN_ERROR), probe B.5 `missing final return`, `STM-006 final item is block`, `STM-006 final item ; after return`, `STM-006 int fn w/o final return`: PASS.
- `srs_conformance` CM-SEM-007: "4 bounded-rule violations rejected with RETURN_ERROR", PASS. `pos_early` (earlier returns allowed): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

---

The following entries are **unnumbered normative statements** found in this part's SRS sections (Section 3 profile table and Appendices A–B). They have no SRS ID. They are listed for documentation and traceability only, and they are not counted among the numbered compulsory requirements.

#### CM-IR-001 - Documented, distinct student IR
**SRS Requirement:** Define a documented, inspectable student intermediate representation (e.g., three-address code or control-flow graph) distinct from both source AST and selected backend IL. Generating backend IL directly from AST without an independent student IR does not satisfy this stage. (SRS p.7)

**Our Implementation:** The student IR is a three-address code with basic blocks (`IRModule` → `IRFunction` → `IRBlock` → `IRInstr`, with kinds ALLOC/STORE/LOAD/BINOP/UNARY/CALL/JMP/BR/RET). `generate_ir` builds it from the AST, `ir_validate` checks it, and `lower_ir_to_llvm` consumes only the IR. The lowering never reads the AST. `docs/ir_specification.md` documents it.

**Implementation Details:** Pipeline in `compile_source`: `parse_file` → `semantic_analyze` → `generate_ir` → `ir_validate` → `lower_ir_to_llvm(ir, …)`. `llvm_lowering.c` includes only `ir.h`, never `ast.h`. `--dump-ir` prints the IR (`ir_dump`).

**Source Files:**
- `compiler/include/ir.h` — IR data model (IRValue/IRInstrKind/IRBlock/IRFunction/IRModule)
- `compiler/src/ir_builder.c` — `generate_ir` (746), `gen_function` (645), `gen_stmt` (446), `gen_expr` (321)
- `compiler/src/ir.c` — `ir_validate` (446), `ir_validate_function` (289)
- `compiler/src/ir_printer.c` — `ir_dump` (150)
- `docs/ir_specification.md`

**Test Evidence:**
- run_tests.py `dump_--dump-ir` (PASS), `reg_student_ir_distinct` (IR ≠ .ll, no `define` in the IR; PASS), `ir_validate_unit` (`tests/unit/ir_validate_test.c`: 0 failures; PASS)
- srs_probe.py `IR-004 student IR differs from LLVM IL` (PASS)
- srs_conformance_checks.py `EXT-005`: for 36/36 examples, the IR handed to llc equals `--emit-backend-ir` output (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-IR-002 - IR content coverage
**SRS Requirement:** The IR shall represent constants, unique local/parameter identities, assignment, signed arithmetic, comparison, boolean normalization, branches, labels, direct calls, call arguments, return values and function boundaries. (SRS p.7)

**Our Implementation:** Constants are `IR_VAL_CONST`. Locals and parameters get unique slot names (`x.1`, `a.p1`). Assignment is `store`. Arithmetic uses `add/sub/mul/sdiv/srem`, comparisons `slt/sle/sgt/sge/eq/ne`, unary ops `neg/not/pos`. Boolean normalization appears as `ne t, 0` in short-circuit code and 0/1 compare results. Control flow uses labels plus `br`/`jmp`. Calls are `call @f(args)`. Returns are `ret v` / `ret void`. Each function is a `func … { }` block with `locals:`.

**Implementation Details:** `binop_ir_name` maps AST operators to signed IR ops. `xname_with_id` and `new_local` produce the unique identities, and `e2e_cg_long_identifiers` exercises them with 130-character names. Parameters are copied from `argN` into slots at entry (`gen_function`).

**Source Files:**
- `compiler/src/ir_builder.c` — `xname_with_id` (59), `new_local` (142), `slot_for_key` (149), `binop_ir_name` (206), `gen_short_circuit` (235), `gen_expr` (321), `gen_function` (645-745)
- `compiler/include/ir.h` — instruction kinds
- `compiler/src/ir_printer.c` — `instr_dump` (47)

**Test Evidence:**
- run_tests.py `dump_--dump-ir`, `e2e_cg_long_identifiers` (native exit 0), 37 native `e2e_*` programs (all PASS)
- Golden `tests/golden/cminor/*.ir.txt` byte-identical (Linux, 36 examples)
- Windows `--dump-ir` spot check: a function with `<`, `while`, `break`, `continue`, `&&`, `||`, `!` and unary `-` shows every listed construct

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for IR expressiveness. Note: the IR places `alloca` at the declaration point, including inside loop bodies; see the stack-growth defect under CM-CG-002.

#### CM-IR-003 - Explicit, consistent IR control flow
**SRS Requirement:** Explicit IR control flow shall preserve if/else, loops, break/continue, early returns, recursion and short-circuit semantics; label destinations and temporary definitions shall be consistent. (SRS p.7)

**Our Implementation:** `gen_stmt` lowers `if`/`while`/`for` to cond/body/step/join blocks. A loop stack (`push_loop`/`pop_loop`) gives `break` its exit label and `continue` its condition label (`while`) or step label (`for`). `return` ends the block. `&&`/`||` become branch diamonds that store 0/1 into a result slot. Every compile runs `ir_validate` (`compile_source`). It rejects: blocks without labels, duplicate labels, terminators that are not last, jumps or branches to undefined labels, temporaries used before definition or defined twice, unknown callees, call arity mismatches, value-producing void calls, and return-type mismatches.

**Implementation Details:** An invalid IR is an internal error: compilation fails with a diagnostic and no `.s` is produced.

**Source Files:**
- `compiler/src/ir_builder.c` — `push_loop` (176), `pop_loop` (191), `gen_short_circuit` (235), `gen_stmt` IF (464) / WHILE (498) / FOR (529) / BREAK (589) / CONTINUE (598) / RETURN (607)
- `compiler/src/ir.c` — `ir_check_use` (249), `ir_define_temp` (277), `ir_validate_function` (289-444)
- `compiler/src/compiler.c` — `ir_validate` call (86-95)

**Test Evidence:**
- run_tests.py `ir_validate_unit`: hand-built malformed IR rejected, 0 failures (PASS)
- run_tests.py native runs (exit code compared): `e2e_pos_ifelse`, `e2e_pos_nested_if`, `e2e_pos_while_break`, `e2e_pos_break`, `e2e_pos_continue`, `e2e_pos_for_cont`, `e2e_pos_early`, `e2e_pos_fact`, `e2e_pos_mutual`, `e2e_pos_sc`, `e2e_pos_sidefx` (all PASS)
- srs_probe.py `STM-003 while continue rechecks`, `STM-003 for continue runs update`, `STM-003 nested break inner only`, `EXP-005 short-circuit fn call`, `STM-004 deep recursion fib(20)`, `STM-004 mutual recursion` (all PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-IR-004 - Deterministic --dump-ir, not renamed backend IL
**SRS Requirement:** Provide a deterministic --dump-ir output. The student IR dump shall not be a renamed or verbatim copy of LLVM/QBE IL; reviewers must be able to identify the meaningful student-developed intermediate form and the translation to backend IL. (SRS p.7)

**Our Implementation:** `ir_dump` prints a `# C Minor Student IR` header and student syntax (`t3 = slt t1, t2`, `br t3, L1, L2`, `store v -> %x.1`, `jmp L`). Its form differs from the emitted LLVM, which uses `icmp` + `zext` + `icmp ne` + `br i1`, `ptr`-typed `load`/`store`, `%t_`/`%loc_` prefixes and `define`. Names come from deterministic counters, with no addresses or time stamps. `docs/ir_specification.md` describes the translation.

**Implementation Details:** Determinism: the counters (`temp_id`, `label_id`, `local_id`) reset per function and blocks are printed in creation order.

**Source Files:**
- `compiler/src/ir_printer.c` — `ir_dump` (150), `function_dump` (115), `instr_dump` (47)
- `compiler/src/llvm_lowering.c` — `lower_function` (127)

**Test Evidence:**
- run_tests.py `reg_dumps_deterministic` (two runs of all five dumps byte-identical; PASS), `reg_student_ir_distinct` (PASS)
- srs_probe.py `IR-004 student IR differs from LLVM IL` (no `define `, `alloca i32`, `target triple`, `icmp `, `%brcond` in the IR; PASS), `NFR-004 deterministic dumps/IR/.ll/.s` (PASS)
- linux_full.log `cminor_golden`: 180/180 dumps byte-identical to the committed golden files (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-CG-001 - Student-written IR→LLVM lowering, valid IL
**SRS Requirement:** Students shall write the transformation from student IR to textual LLVM IR (.ll) or QBE IL (.ssa); generated backend IL shall be syntactically and semantically valid for the selected released backend. The backend may handle machine instruction selection, register allocation and ABI encoding. (SRS p.7)

**Our Implementation:** `lower_ir_to_llvm` / `lower_function` are hand-written, about 317 lines of C. They walk the student IR and emit textual LLVM IR through a growable string. No LLVM library is linked: the Makefile has an empty LDFLAGS, and no source includes LLVM headers.

**Implementation Details:** The output carries a fixed header (`source_filename = "cminor"`, `target triple`), one `define` per IR function, `%arg<i>` parameters stored into slots, and an explicit terminator on every block (an unterminated block gets `ret void` / `ret i32 0`, `lower_function` l.279-284).

**Source Files:**
- `compiler/src/llvm_lowering.c` — `lower_ir_to_llvm` (291), `lower_function` (127-289), `mangle_dup` (68), `prefixed_dup` (82), `val_dup` (95)

**Test Evidence:**
- run_tests.py `llvm_ir_verifier_all_positive`: `opt -passes=verify` accepts the `.ll` of 36/36 positive programs (PASS, Linux)
- srs_conformance_checks.py `EXT-005`: the IR handed to llc for 36/36 examples equals `--emit-backend-ir`, and the `.s` equals real llc output (PASS)
- 37 native `e2e_*` executions (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for syntactic/verifier validity. The run-time defect in emitted storage placement is recorded under CM-CG-002/CM-CG-003.

#### CM-CG-002 - Lowering of identities, reads/writes, branches, calls, entry/exit
**SRS Requirement:** Students shall translate variable identity, reads/writes, branch conditions, expression temporaries, calls, function entry/exit and returns. Backend IL may use abstract storage operations (LLVM alloca/load/store or QBE alloc4/loadw/storew) or correctly formed SSA/phi values. Students are NOT required to compute physical addresses, stack-frame offsets, processor register assignments, or write assembly by hand. (SRS p.7)

**Our Implementation:** The lowering maps IR slots to `alloca i32` + `load`/`store`, temporaries to `%t_*`, branch conditions to `icmp ne i32 v, 0` + `br i1`, calls to `call i32/void @f(i32 …)`, and returns to `ret`. Parameters arrive as `%argN` and are stored into slots at entry.

**Implementation Details:** DEFECT: storage is not allocated at function entry. Defect reproduced on 2026-12-15: the program `int main(void){ int i=0; int s=0; while (i < 1000000) { int y = i; s = y; i = i + 1; } return 0; }` compiles (exit 0) but the executable segfaults (exit 139) on the reference image (Alpine, LLVM 20.1.8, Flex/Bison build) and on Ubuntu/LLVM 18.1.3. Same for a loop body containing `&&` (`if (i > 0 && i < 10) ...`). A control loop without a block-local or `&&`/`||` runs fine (exit 0), and the same program with 100,000 iterations runs fine. Cause: `ir_builder.c` emits `alloca` at the point of declaration (`slot_for_key`, l.149-174, called from `gen_block` l.632 / for-init l.537) and for every short-circuit result (`gen_short_circuit`, l.235-241). `llvm_lowering.c lower_function` (l.156-160) copies each `alloca` into the current basic block. At `llc -O0` a non-entry-block alloca is a dynamic stack allocation (`subq $16, %rsp` per iteration), so the stack grows by about 16 bytes per loop iteration until the 8 MiB stack overflows (about 520k iterations). Fix: hoist every IR `alloca` into the `entry` block. The IR already lists all slots in the function's `locals:` header, so either the builder or the lowering can emit them once at entry.

**Source Files:**
- `compiler/src/llvm_lowering.c` — `lower_function` IR_INSTR_ALLOC (156-160), STORE/LOAD (162-177), CALL (217-240), BR (247-257), RET (259-285)
- `compiler/src/ir_builder.c` — `slot_for_key` (149-174), `gen_short_circuit` alloca (238-241), `gen_block` local slot (632), for-init slot (537)

**Test Evidence:**
- run_tests.py: 37 native `e2e_*` programs exit as expected (PASS). All of them are short-running.
- srs_probe.py: 44 execution cases (e.g. `STM-004 six args runtime`, `EXP-006 left-to-right args`), all PASS
- Independent reproduction, 2026-12-15, cminor-verify:alpine (reference image: LLVM 20.1.8, Flex/Bison build), `--network none`: `vA.cm` (block-local inside a 1,000,000-iteration while) → compile rc=0, executable exit 139 (SIGSEGV). `vB.cm` (`&&` inside the loop) → exit 139. Controls `vC.cm`/`vD.cm` (no local, no `&&`) → exit 0. `vE.cm` (100,000 iterations) → exit 0. Same results on cminor-asan:local (Ubuntu, LLVM 18.1.3). The `.s` shows `subq $16, %rsp` inside the loop body.
- No test in run_tests.py or srs_probe.py runs a loop long enough to expose this.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Hoist all `alloca`s (declared locals and short-circuit result slots) into the entry block, in either `ir_builder.c` or `lower_function`. Then add a regression test that runs at least 1,000,000 iterations of a loop containing a block-local and `&&`/`||`, and regenerate the `.ll`/IR golden files.

#### CM-CG-003 - LLVM typing and C Minor semantics in IL
**SRS Requirement:** LLVM mode shall use signed i32 arithmetic, i32 parameter/return values, i1 branch tests, and explicit int-valued normalization for comparison/logical results. QBE mode shall use w (32-bit word) values, signed arithmetic where required, and valid QBE control-flow instructions. All selected IL must respect C Minor semantics. (SRS p.7)

**Our Implementation:** All values are `i32`. Division and remainder use `sdiv`/`srem`, comparisons `icmp slt/sle/sgt/sge/eq/ne`, and each result is normalized to `i32` with `zext i1 … to i32`. Branches test `icmp ne i32 v, 0` → `i1`. Parameters and returns are `i32` (`void` for void functions). QBE is not implemented, so the QBE clauses do not apply (see CM-CG-005).

**Implementation Details:** Typing and normalization are correct. "All selected IL must respect C Minor semantics" is not met for loops whose body contains a block-local declaration or `&&`/`||`: the IL allocates a new stack slot on every iteration, and a valid in-contract program crashes (see CM-CG-002).

**Source Files:**
- `compiler/src/llvm_lowering.c` — UNARY (178-193: `sub i32 0,x`, `icmp eq`+`zext` for `!`), BINOP (194-216), BR (247-257), function signature (129-138)

**Test Evidence:**
- srs_probe.py `CG-003 i32 + i1 branches + normalization` (PASS), `EXP-003 bool 0/1`, `EXP-004 div trunc`, `EXP-004 a==(a/b)*b+a%b`, `EXP-008 i32 wrap-free large` (PASS)
- run_tests.py `llvm_ir_verifier_all_positive` 36/36 (PASS)
- Counter-evidence: `vA.cm`/`vB.cm` reproduction (exit 139) under CM-CG-002

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Same fix as CM-CG-002 (allocate in the entry block), plus the long-loop regression test.

#### CM-CG-004 - .s from backend, assembled and linked with GNU tools
**SRS Requirement:** The selected backend must output .s from student-generated backend IL. The students must use existing GNU-compatible assembler and linker facilities on this .s to generate .o and an executable that runs correctly. Direct backend object output without the .s artifact does not satisfy the baseline. (SRS p.7)

**Our Implementation:** `backend_llc_emit_asm` writes the student `.ll` to a temporary file and runs `llc … -filetype=asm`. The result is placed atomically at the requested `.s`. Assembling and linking are separate steps using the system GCC driver (`gcc -c x.s -o x.o`; `gcc -no-pie x.o -o x`), done in `tests/run_tests.py native_compile_run` and `scripts/run_demo.sh`. The compiler never emits objects directly.

**Implementation Details:** `-filetype=asm` is hard-coded, and there is no `-filetype=obj` path.

**Source Files:**
- `compiler/src/backend.c` — `backend_llc_emit_asm` (182-372; argv 286-294)
- `tests/run_tests.py` — `native_compile_run` (207-240)
- `scripts/run_demo.sh` (gcc -c / gcc -no-pie, l.31-33)

**Test Evidence:**
- run_tests.py: 37 `e2e_*` native tests (.cm → .s → .o → executable, exit compared): PASS
- linux_full.log `demo`: complete_demo .s → .o → executable, exit status 0 (PASS); `ev/demo.log` shows the commands
- srs_conformance_checks.py `EXT-005`: the `.s` equals real llc output for 36/36 examples (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for the .s/.o/executable pipeline. Executables from long loops with block-locals or `&&`/`||` crash; that is tracked under CM-CG-002.

#### CM-CG-005 - Selected backend identified; --backend restricted
**SRS Requirement:** The team must identify its selected backend in --capabilities and may implement both only as an optional extension. The default CLI uses the team-selected backend; --backend=<name> may select only a backend that the implementation actually supports. (SRS p.7)

**Our Implementation:** `--capabilities` prints `backends: llvm` and the installed `llvm.llc` version. The default is `opts->backend = "llvm"`. `--backend=qbe` parses but is refused at run time with BACKEND_ERROR (exit 1). Any other `--backend=` value is a command-line error (exit 2).

**Implementation Details:** `driver_parse_args` accepts only `llvm` and `qbe` (l.116-123), and `driver_run` rejects anything but llvm before emission (l.372-380).

**Source Files:**
- `compiler/src/driver.c` — `compiler_options_init` (44), `driver_parse_args` (116-123), `driver_capabilities_text` (148-191), `driver_run` (372-380)

**Test Evidence:**
- run_tests.py `cli_capabilities` (PASS), `cli_bad_backend` (`--backend=qbe` → rc=1 `QBE backend not implemented`; PASS), `reg_backend_unknown_exit2` (PASS)
- srs_probe.py `CG-005 --backend=qbe refused (not supported)`, `CLI-004 caps: qbe not listed as supported`, `CLI-002 --backend=llvm` (PASS)
- ev/verification/capabilities_linux.txt: `backends: llvm`, `llvm.llc: LLVM version 20.1.8`

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-CG-006 - Baseline llc flags
**SRS Requirement:** The default baseline flags are LLVM llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm or QBE qbe -t amd64_sysv. QBE has no required matching "optimization off" switch; QBE internal optimization remains permitted and is not student optimization. (SRS p.7)

**Our Implementation:** llc is invoked with argv `{llc, -O0, -mtriple=x86_64-pc-linux-gnu, -march=x86-64, -filetype=asm, in.ll, -o, tmp.s}`. The triple comes from `CMINOR_TARGET_TRIPLE` (Linux; the Windows development build uses `x86_64-w64-windows-gnu`).

**Implementation Details:** The extra `-march=x86-64` is already the default architecture for that triple, so it does not change code generation. The emitted `.ll` also carries `target triple = "x86_64-pc-linux-gnu"` on Linux.

**Source Files:**
- `compiler/src/backend.c` — llc argv (286-294)
- `compiler/include/compiler.h` — `CMINOR_TARGET_TRIPLE` (26/28)

**Test Evidence:**
- srs_conformance_checks.py `EXT-005` (llc spy): argv == ['-O0', '-mtriple=x86_64-pc-linux-gnu', '-march=x86-64', '-filetype=asm'] for 36/36 examples (PASS, Linux 2026-12-15)
- srs_probe.py `CG-006 target triple linux` (PASS)
- run_tests.py `asm_deterministic` (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. Optional: document the extra `-march=x86-64` flag.

#### CM-CG-007 - Backend failure propagation and atomic .s replacement
**SRS Requirement:** Any backend error (including unavailable backend executable, invalid backend IL, failure to emit assembly) shall propagate as failure. New final .s shall be replaced atomically only after successful backend completion. Existing destination .s must survive a failed replacement; temporary artifacts must be cleaned. (SRS p.7)

**Our Implementation:** A missing llc, a failed spawn, a nonzero llc exit or an unreadable llc output each give BACKEND_ERROR with exit 1. llc writes to a private temp file (`mkstemps` / `GetTempFileNameA`). Its bytes are copied to `<out>.s.tmp` and then `rename()`d (POSIX) or `MoveFileExA(…REPLACE_EXISTING)`d (Windows) over the destination. On any failure the destination is left (or restored) as it was, and the `cleanup:` label unlinks the temp `.ll`/`.s`.

**Implementation Details:** Minor: on POSIX, if writing `<out>.s.tmp` itself fails part-way, that temp file is not unlinked (the Windows path deletes it in `cleanup`).

**Source Files:**
- `compiler/src/backend.c` — `backend_llc_emit_asm` (182-372): llc discovery (190-217), temp files (246-269), failure handling (296-309), atomic replace (337-357), cleanup (361-371)

**Test Evidence:**
- run_tests.py `backend_preserve_on_llc_fail` (`CMINOR_LLC=/no/such/llc-binary`: rc=1 and existing `.s` kept; PASS), `backend_bad_outdir` (`-o <directory>` → IO_ERROR rc=1, unrelated file intact; PASS)
- srs_probe.py `CG-007 temp artifacts cleaned`, `CG-007 no .s.tmp left behind`, `DIA-001 backend error names tool/args/exit` (PASS)
- Windows spot check, 2026-12-15: `CMINOR_LLC=where.exe` (llc exits 2) → `BACKEND_ERROR: llc failed (exit 2)`, rc=1, and an existing `keep.s` still contains `PREVIOUS`. A nonexistent llc → exit -1, rc=1, file preserved. Alpine `CMINOR_LLC=/bin/false` → rc=1.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. Optional: unlink `<out>.s.tmp` on the POSIX write-failure path.

#### CM-CG-008 - Ordinary Linux startup/linking; main ABI
**SRS Requirement:** Executable construction shall use ordinary Linux executable startup and linking facilities available with the selected system toolchain (for example, the GCC linker driver). The function main shall be exported with the specified int main(void) interface and ABI. No additional project-specific runtime interface is required. (SRS p.7)

**Our Implementation:** `main` is emitted as `define i32 @main()` (external linkage). Linking uses `gcc -no-pie x.o -o x`, which brings in the normal crt startup and libc. No project runtime library exists or is linked.

**Implementation Details:** The exit status of `main` is the process exit code that the tests compare.

**Source Files:**
- `compiler/src/llvm_lowering.c` — `lower_function` signature (129-138)
- `tests/run_tests.py` — `native_compile_run` (225-226)
- `scripts/run_demo.sh` (33)

**Test Evidence:**
- run_tests.py: 37 `e2e_*` native tests (PASS); linux_full.log `demo` exit 0 (PASS)
- srs_conformance_checks.py `CM-VER-005`: 81 execution cases agree with a clang oracle (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-CG-009 - No third-party semantic/lowering substitutes
**SRS Requirement:** The compiler shall implement any helper code needed for its student-owned IR-to-backend lowering. Ordinary formatting and data-structure utilities may be reused, but third-party packages performing source-language semantic translation or complete student IR-to-LLVM/QBE lowering are prohibited substitutes. (SRS p.7)

**Our Implementation:** The lowering helpers are student code: `GrowStr` string builder, `mangle_dup`, `prefixed_dup`, `val_dup`, `find_func`. The compiler links only libc. It has no LLVM C API, no LLVM headers, and an empty `LDFLAGS`. Flex/Bison are generator tools for the frontend only and are disclosed.

**Implementation Details:** Static check: `grep '#include <llvm|llvm-c|LLVMContext' compiler/` finds nothing. `srs_conformance_checks.py EXT-005` asserts that process creation exists only in process.c and is called only from backend.c.

**Source Files:**
- `compiler/src/llvm_lowering.c` — `gs_append` (20), `gs_appendf` (39), `mangle_dup` (68), `prefixed_dup` (82), `val_dup` (95), `find_func` (114)
- `compiler/Makefile` — LDFLAGS (5, 77)

**Test Evidence:**
- run_tests.py `e2e_cg_long_identifiers` (130-character identifiers through helpers; native exit 0; PASS)
- srs_conformance_checks.py `EXT-005` static info (process creation only in process.c) and `EXT-009` (dependencies and generated files disclosed): PASS

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-CLI-001 - cminorcc command, one source, -o / default .s
**SRS Requirement:** Ship a runnable command named cminorcc (binary or executable wrapper). It accepts exactly one .cm or .c source file in default mode. On success, cminorcc input.cm -o out.s generates GNU-compatible assembly; without -o the default path is input.s. (SRS p.7)

**Our Implementation:** The `cminorcc` binary (`main` → `driver_main`) is built by `compiler/Makefile` at the repository root (Linux `cminorcc`, Windows `cminorcc.exe`). A second positional argument → exit 2. A suffix other than `.cm`/`.c` → COMMAND_ERROR, exit 2. Without `-o`, `default_output_path` swaps the extension for `.s`.

**Implementation Details:** `valid_source_suffix` (l.193) and `default_output_path` (l.204) are in driver.c, and `-o`/`--output` handling is at l.111-116.

**Source Files:**
- `compiler/src/main.c` — `main` (7)
- `compiler/src/driver.c` — `driver_parse_args` (79-146), `valid_source_suffix` (193), `default_output_path` (204), `driver_run` output path (404-415), `driver_main` (431)

**Test Evidence:**
- srs_probe.py `CLI-001 default output input.s`, `CLI-001 .c accepted`, `CLI-001 .txt rejected` (rc=2), `CLI-001 two sources -> 2` (all PASS)
- run_tests.py `cli_help`, `cli_version`, `cli_missing_src` (PASS); native tests use `-o` (PASS)
- Windows spot check: `cminorcc.exe --dump-tokens ok.cm ok.cm` → rc=2; no arguments → rc=2

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-CLI-002 - Required options
**SRS Requirement:** Implement --check, --dump-tokens, --dump-ast, --dump-symbols, --dump-ir, --emit-backend-ir, --capabilities, --help, --version, and --backend=llvm|qbe (subject to actual supported choice). --check runs through semantic analysis and does not invoke the native backend. (SRS p.8)

**Our Implementation:** All ten options are parsed by `driver_parse_args`. `--check` maps to `STAGE_SEMANTIC` and returns before the backend. `--backend=llvm` works; `--backend=qbe` is refused with BACKEND_ERROR because QBE is not implemented.

**Implementation Details:** Extra options exist (`--lang=c17`, `--opt`/`-O1`, `--dump-opt-ir`, `-h`, `--output`). `--opt` without `--lang=c17` is a COMMAND_ERROR (exit 2), so the baseline is not affected.

**Source Files:**
- `compiler/src/driver.c` — `usage` (22), `driver_parse_args` (79-146), `driver_run` stage selection (318-331), check branch (357-362)

**Test Evidence:**
- run_tests.py `cli_help`, `cli_version`, `cli_capabilities`, `dump_--dump-tokens`, `dump_--dump-ast`, `dump_--dump-symbols`, `dump_--dump-ir`, `dump_--emit-backend-ir`, `pos_*` (36 `--check` cases) (all PASS)
- srs_probe.py `CLI-002 --help`, `CLI-002 --version`, `CLI-002 --backend=llvm`, `CLI-003 --check creates no .s` (PASS)
- srs_conformance_checks.py `CM-DEL-002`: guide checked against live `--help` (17 flags) (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-CLI-003 - Dump semantics and mutual exclusion
**SRS Requirement:** Each --dump-* action prints a deterministic human-readable stage dump to stdout and does not create final .s; --emit-backend-ir writes textual .ll or .ssa to -o PATH when supplied, or to stdout otherwise. Options --check and stage dumps are mutually exclusive with each other for simplicity; incompatible combinations cause command-misuse status. (SRS p.8)

**Our Implementation:** Each dump branch prints to stdout and returns before `backend_llc_emit_asm`. `--emit-backend-ir` writes `result.llvm_text` to `-o` (`fopen(…,"wb")`) or to stdout. `stage_flag_count` counts --check, the four dumps, --emit-backend-ir and --dump-opt-ir; more than one → DRIVER_EXIT_USAGE (2) with COMMAND_ERROR.

**Implementation Details:** Minor: the `fputs`/`fclose` results for `--emit-backend-ir -o` are not checked. A write error after a successful `fopen` (e.g. disk full) would still return 0.

**Source Files:**
- `compiler/src/driver.c` — `stage_flag_count` (53-77), parse check (137-139), dump branches (292-370), emit-backend-ir (382-402)

**Test Evidence:**
- srs_probe.py `CLI-003 dumps mutually exclusive -> 2`, `CLI-003 emit-backend-ir stdout`, `CLI-003 emit-backend-ir -o`, `CLI-003 --dump-tokens/--dump-ast/--dump-symbols/--dump-ir/--check creates no .s` (all PASS)
- run_tests.py `cli_mutex`, `cli_diag_category` (`--check --dump-ast` → rc=2 COMMAND_ERROR), `reg_clean_stdout_--dump-tokens/--dump-ir/--emit-backend-ir`, `reg_dumps_deterministic` (PASS)
- Windows spot check: `--check --dump-ir` → 2; `--emit-backend-ir --check` → 2

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. Optional: check `fputs`/`fclose` for `--emit-backend-ir -o`.

#### CM-CLI-004 - --capabilities content
**SRS Requirement:** --capabilities reports language version, target, supported backend(s) and exact installed version(s), accepted source forms, resource limits, disabled preprocessing, and optional extensions. A selectable but unimplemented backend shall not be listed as supported. (SRS p.8)

**Our Implementation:** `driver_capabilities_text` prints `language: C Minor 1.0`, the compiler version, the target triple, `backends: llvm`, the frontend kind, `llvm.llc: <llc --version line>` (probed at run time by `backend_llvm_version`), `source_forms: .cm .c`, `preprocessing: disabled`, the 8 limits, `optional_extensions` (c17, c17-optimizer) and `excluded:`. QBE is not listed.

**Implementation Details:** Linux reference output (2026-12-15): `llvm.llc: LLVM version 20.1.8`, `target: x86_64-pc-linux-gnu`, `frontend: flex+bison`. One limit is missing from the list: the internal expression AST-depth cap of 256 (see CM-NFR-002).

**Source Files:**
- `compiler/src/driver.c` — `driver_capabilities_text` (148-191)
- `compiler/src/backend.c` — `backend_llvm_version` (84)

**Test Evidence:**
- srs_probe.py `CLI-004 caps: language version`, `target`, `backend + installed version` (['backends: llvm', 'llvm.llc:   LLVM version 20.1.8']), `qbe not listed as supported`, `limits`, `preprocessing disabled`, `optional extensions`, `accepted forms (.cm/.c)` (all PASS)
- run_tests.py `cli_capabilities`, `reg_capabilities_exclusions` (PASS)
- ev/verification/capabilities_linux.txt (refreshed in c4a0650)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None (see CM-NFR-002 for the undocumented AST-depth limit).

#### CM-CLI-005 - Exit codes and stream discipline
**SRS Requirement:** Exit codes: 0 on successful requested action; 1 on source, file, unsupported-feature, compiler or external-backend error; 2 on invalid command line. Diagnostics go to stderr; stdout holds dumps or requested textual backend IL. A failed compilation must never be reported as success. (SRS p.8)

**Our Implementation:** `DRIVER_EXIT_OK=0`, `DRIVER_EXIT_ERROR=1`, `DRIVER_EXIT_USAGE=2` (`driver.h`). Every source, IO, limit, backend and internal failure path returns 1 after `diag_print_all(&bag, stderr)`. Argument errors return 2 and print usage to stderr. Dumps and IL go only to stdout.

**Implementation Details:** `driver_main` maps any parse failure to 2. `driver_run` returns 1 whenever `compile_source` fails or the error bag holds an error (l.333-339). The one unchecked write is noted under CM-CLI-003.

**Source Files:**
- `compiler/include/driver.h` — exit enum (16-18)
- `compiler/src/driver.c` — `driver_main` (431-445), `driver_run` (all return paths)
- `compiler/src/diagnostics.c` — `diag_print_all` (196)

**Test Evidence:**
- srs_probe.py `CLI-005 unknown flag -> 2`, `CLI-005 --backend=foo -> 2`, `CLI-005 missing file -> 1 IO_ERROR` (PASS)
- run_tests.py `cli_mutex` (2), `cli_missing_file` (1), `reg_backend_unknown_exit2` (2), `cli_bad_backend` (1), `cli_diag_category` (2), 36 `neg_*` (rc=1), `backend_preserve_on_llc_fail` (1) (all PASS)
- srs_conformance_checks.py `CM-DEL-002` checks driver.h exit codes [0, 1, 2] (PASS)
- Windows spot check: `--check ok.cm` → rc=0 with stdout and stderr both 0 bytes; missing file → rc=1 IO_ERROR

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-DIA-001 - Diagnostic content and external-tool errors
**SRS Requirement:** Source errors contain a stable category/code, severity, file path, 1-based line and column, and a concise explanation. Show related declaration location where helpful. External-tool errors identify the tool, command/arguments and its exit status; a source location is required only when available. (SRS p.8)

**Our Implementation:** `diag_print_one` prints `path:line:col: <severity> [CATEGORY]: message`. A related location, when present, is printed as `path:line:col: note: previous declaration/definition/declared here` (`diag_error_related`). Lines and columns are 1-based, from the lexer (`lexer.l` / `lexer_support.c`), with CRLF handled.

**Implementation Details:** Gaps: (1) external-tool errors name the tool and its exit status but not the command or arguments. `backend.c` l.298 prints only `llc failed (exit %d)` plus llc's stderr, never the llc path or argv. (2) File-level errors that have a path but no position print `path:0:0:` (e.g. `nofile.cm:0:0: error [IO_ERROR]…`, `…:0:0: error [LIMIT_ERROR]: input exceeds 32 KiB`), which is not a 1-based location. Those diagnostics would be better without a position.

**Source Files:**
- `compiler/src/diagnostics.c` — `diag_print_one` (183-194), `diag_error_related` (161), `diag_category_name` (41)
- `compiler/src/semantic.c` — related-location callers (108, 118, 123, 274, 353)
- `compiler/src/backend.c` — llc failure message (296-302)
- `compiler/src/lexer.l`, `compiler/src/lexer_support.c` — line/column tracking

**Test Evidence:**
- run_tests.py `reg_loc_name` (3:7), `reg_loc_undeclared`, `reg_loc_lexer_token_start`, `reg_loc_crlf`, `reg_loc_func_redef_note` (`:3:1` error + `:2:1` note) (all PASS)
- srs_probe.py `DIA-001 has severity+category+path:line:col`, `DIA-001 related decl location shown`, `DIA-001 location line:col` (PASS). `DIA-001 backend error names tool/args/exit` PASSes because it checks only for `llc` and `exit`; observed text `error [BACKEND_ERROR]: llc failed (exit -1)` has no arguments.
- srs_conformance_checks.py `CM-VER-005`: 36/36 negatives carry an in-range path:line:col (PASS)
- Windows spot check: `CMINOR_LLC=where.exe` → `error [BACKEND_ERROR]: llc failed (exit 2): ERROR: Invalid pattern…`. Alpine `CMINOR_LLC=/bin/false` → `llc failed (exit 1)`. Neither shows the command line.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Add the llc path and argv (e.g. `llc -O0 -mtriple=… -filetype=asm <tmp.ll> -o <tmp.s>`) to the BACKEND_ERROR message. Omit `:0:0` for diagnostics that have no source position. Make the probe check for the arguments.

#### CM-DIA-002 - Required diagnostic categories
**SRS Requirement:** The compiler shall distinguish at least LEXICAL_ERROR, SYNTAX_ERROR, NAME_ERROR, TYPE_ERROR, CALL_ERROR, RETURN_ERROR, CONTROL_FLOW_ERROR, UNSUPPORTED_FEATURE, UNSUPPORTED_PREPROCESSING_DIRECTIVE, UNSUPPORTED_LINE_SPLICING, IO_ERROR, BACKEND_ERROR and COMMAND_ERROR (or documented equivalents). (SRS p.8)

**Our Implementation:** The `DiagnosticCategory` enum has all 13 required categories plus LIMIT_ERROR, each printed under its exact SRS name by `diag_category_name`.

**Implementation Details:** Internal IR-generation, validation and lowering failures are reported as UNSUPPORTED_FEATURE with an `internal error:` prefix (`compiler.c` l.80, 88-92, 104). There is no separate INTERNAL category, and the SRS does not require one.

**Source Files:**
- `compiler/include/diagnostics.h` — DiagnosticCategory
- `compiler/src/diagnostics.c` — `diag_category_name` (41-74)

**Test Evidence:**
- run_tests.py negatives (category asserted): LEXICAL_ERROR `neg_n_untermin`; SYNTAX_ERROR `neg_n_else`, `neg_n_missing_semi`; NAME_ERROR `neg_n_und`; TYPE_ERROR `neg_n_badmain`; CALL_ERROR `neg_n_argc`; RETURN_ERROR `neg_n_nofinal`; CONTROL_FLOW_ERROR `neg_n_break`; UNSUPPORTED_FEATURE `neg_n_hex`; UNSUPPORTED_PREPROCESSING_DIRECTIVE `neg_n_include`; UNSUPPORTED_LINE_SPLICING `neg_n_splice` (all PASS)
- IO_ERROR: srs_probe.py `CLI-005 missing file -> 1 IO_ERROR`, run_tests.py `backend_bad_outdir`. BACKEND_ERROR: `cli_bad_backend`, `backend_preserve_on_llc_fail`. COMMAND_ERROR: `cli_diag_category`. LIMIT_ERROR: `reg_nested17_rejected`. All PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-DIA-003 - No preprocessing; C23 features reported as outside C Minor
**SRS Requirement:** The scanner shall not preprocess #include, #define, #if, #ifdef, #pragma, #embed or %: directive forms. Comments containing these spellings remain valid. Unsupported C23 features shall be reported as outside C Minor when recognizable. (SRS p.8)

**Our Implementation:** The lexer has no preprocessor. A `#` or `%:` at a directive position → UNSUPPORTED_PREPROCESSING_DIRECTIVE; elsewhere → LEXICAL_ERROR. Comments are skipped before directive detection, so `/* #define */` and `// %:include` are fine. Recognizable C23 keywords, types and operators (`float`, `_Bool`, `constexpr`, `alignas`, `typeof`, `thread_local`, `static_assert`, `_Generic`, arrays, pointers, `<<`, `?:`, `&`, string/char literals, hex/octal literals) → UNSUPPORTED_FEATURE.

**Implementation Details:** The directive-position logic is in both lexers: `lexer.l` (Flex, Linux reference) and `lexer_support.c` (handwritten, Windows build).

**Source Files:**
- `compiler/src/lexer.l` — directive and unsupported-token rules
- `compiler/src/lexer_support.c` — handwritten lexer equivalents

**Test Evidence:**
- run_tests.py `neg_n_include`, `neg_n_pct`, `reg_pp_after_spaces`, `reg_pp_after_comment`, `reg_pp_tab_digraph`, `reg_hash_midline_still_lexical`, `reg_kw__Bool`, `reg_kw_constexpr`, `reg_kw_alignas`, `reg_kw_typeof`, `reg_kw_thread_local`, `reg_kw_static_assert`, `reg_kw__Generic`, `reg_ptr_decl`, `neg_n_float`, `neg_n_arr`, `neg_n_ternary`, `neg_n_shift` (all PASS)
- srs_probe.py `DIA-003 #if 1`, `#ifdef X`, `#embed "x"`, `#pragma x`, `%:include <a>`, `LEX-005 directive after ws` (#define), `LEX-003 #/%: in comments ok`, `B.5 // #include comment ok` (all PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-DIA-004 - Bounded recovery and controlled failure responses
**SRS Requirement:** Parser recovery may report independent errors but must not cause repeated or unbounded cascades, a crash, a hang, or successful assembly from invalid source. The compiler shall have a controlled response to missing input, permission failures, resource exhaustion and backend failure. (SRS p.8)

**Our Implementation:** Bison `error` productions with `yyerrok` (Linux reference) and synchronising recursive descent (Windows) report independent syntax errors. Since 972e128, `%destructor`s free discarded values. Recursion is bounded by LIMIT_ERROR checks: expression nesting 16, AST depth 256, block nesting 16, plus the token, size and line caps. Missing or unreadable input → IO_ERROR (exit 1, with `strerror`). Backend failure → BACKEND_ERROR (exit 1). Invalid source never reaches llc (CM-SEM-005).

**Implementation Details:** Residual: heap exhaustion is not diagnosed. `xmalloc`/`xstrdup` call `abort()` (41 call sites), which ends with SIGABRT rather than a diagnostic. With the 32 KiB input cap this is not reachable in practice.

**Source Files:**
- `compiler/src/parser.y` — error productions, `%destructor` (240-249)
- `compiler/src/parser_rd.c` — recovery
- `compiler/src/semantic.c` — depth guards (170-190, 392-397, 453-458)
- `compiler/src/source.c` — `source_load` (40-120)
- `compiler/src/backend.c` — `backend_llc_emit_asm`

**Test Evidence:**
- run_tests.py `reg_syntax_recovery` (2 independent errors at :2: and :4:; PASS), `reg_unary_400_bounded` (LIMIT_ERROR, no crash; PASS), `robust_000`..`robust_099` (rc ∈ {0,1,2} within 5 s; 100/100 PASS)
- srs_probe.py `SYN-005 reports multiple independent errors`, `DIA-004 bounded cascade` (200 independent `x = ;` → 200 error lines, rc=1), `NFR-003 300-deep parens no crash`, `NFR-003 500-deep blocks no crash` (PASS)
- Sanitizer evidence: Sanitizer run 2026-12-15 (cminor-asan:local, Ubuntu 24.04 gcc, -fsanitize=address,undefined, detect_leaks=1), output only in the session scratchpad `asan/asanout/leak2/`: run_tests 303/303, C17 65/65, robust 30/30, srs_probe 226/0, 2,293-invocation dump sweep with 0 return codes >=128, and 0 sanitizer log files. The earlier `leak/` phase (before the parser.y `%destructor` fix in 972e128) wrote 482 LeakSanitizer logs (yyparse discarding `cm_strdup` values). The snapshot's C Minor sources are byte-identical to HEAD except for `driver.c` (where the `--opt` guard sits, plus the `.cm`-under-`--lang=c17` guard) and `compiler/src/c17/c17_pp.c`
- Windows spot check, 2026-12-15: a file denied read access through an ACL → `…noperm.cm:0:0: error [IO_ERROR]: cannot open input file …: Permission denied`, rc=1. There is no automated permission test (the Linux containers run as root).

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for the SRS obligations. Optional: add an automated non-root permission test; replace `abort()` on OOM with an IO/LIMIT diagnostic.

#### CM-NFR-001 - Offline Linux x86-64 build and test
**SRS Requirement:** The compiler source and test workflow shall build/run offline after installation of documented public dependencies in Linux x86-64. Students may develop elsewhere (including WSL2), but must demonstrate the required Linux target. (SRS p.8)

**Our Implementation:** `scripts/full_verify.ps1` runs `scripts/full_verify_linux.sh` inside `docker run --rm --network none -v <repo>:/work:ro cminor-verify:alpine`. That script builds with Flex/Bison and runs the suite, probe, golden, C17 and conformance steps. Dependencies are documented in `docs/dependency_versions.md` (checked by `CM-DEL-001`).

**Implementation Details:** Linux full verify, 2026-12-15: build PASS with 0 warnings and every step PASS, ending `FULL_VERIFY_LINUX_FAILS=0`. My own check: `make -C compiler USE_FLEX_BISON=1` succeeded with `--network none` on both cminor-verify:alpine and cminor-asan:local.

**Source Files:**
- `scripts/full_verify.ps1` (93: `--network none`)
- `scripts/full_verify_linux.sh`
- `compiler/Makefile`
- `Dockerfile`
- `docs/dependency_versions.md`

**Test Evidence:**
- ev/linux_full.log: all 9 STEPs PASS (build, suite 472/0, probe 226/0, demo, golden 180/180, C17 383/0, C17 robust 30/0, conformance 9/0)
- srs_conformance_checks.py `CM-DEL-001`: documented versions match the installed reference image (Alpine 3.25.0) (PASS)
- Windows full_verify.ps1: PASS=23 FAIL=0 (reported by the caller, not re-run here)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-NFR-002 - Quality minima and controlled LIMIT_ERROR
**SRS Requirement:** All minima in the preceding table are compulsory. Source exceeding a documented declared implementation limit may be rejected with a controlled LIMIT_ERROR; every program inside the minimum supported limits must work. (SRS p.8)

**Our Implementation:** Declared limits in `compiler.h` equal the SRS minima: 32768 bytes, 4000 tokens, 16 block nesting, 16 expression nesting (parenthesised groups and call argument lists), 32 functions, 6 parameters, 64 locals per block, 2048 characters per line. Each is enforced with LIMIT_ERROR (or UNSUPPORTED_FEATURE/CALL_ERROR for parameters and arguments) and printed by `--capabilities`. Boundary programs at each minimum compile and run.

**Implementation Details:** Gaps: (1) an undocumented extra limit, `CMINOR_MAX_EXPR_AST_DEPTH 256` (semantic.c l.24). Flat operator chains do not count as nesting under the project's own definition (`reg_flat_chain_40_terms`), yet a chain of 256 terms, e.g. `a = 1+1+…+1` (about 530 tokens, a 545-character line), is rejected with `LIMIT_ERROR: expression is too deeply nested`. Confirmed on the Linux reference image and on Windows; 255 terms pass. (2) Programs inside every minimum fail at run time: a loop with a block-local or `&&`/`||` running for more than about 520k iterations segfaults (CM-CG-002). (3) Out-of-limit behaviour: with more than 32 functions, the 33rd and later are silently not registered (`register_function` l.76-78). If `main` is among them, the diagnostic is a misleading `NAME_ERROR: program must define exactly one int main(void)` rather than LIMIT_ERROR. That is still controlled, so it is not a violation of the minimum.

**Source Files:**
- `compiler/include/compiler.h` — limits (32-39)
- `compiler/src/semantic.c` — `CMINOR_MAX_EXPR_AST_DEPTH` (24), `analyze_expr` (170-190), `analyze_local` (330), block depth (392-397, 453-458), `register_function` (75-83)
- `compiler/src/source.c` — size/line checks (68-71, 104-107)
- `compiler/src/lexer.l` (110), `compiler/src/lexer_support.c` (55), `compiler/src/flex_tokenize.c` (167) — token cap
- `compiler/src/driver.c` — size and token checks (285-310)

**Test Evidence:**
- run_tests.py `bound_nest16`, `bound_expr16`, `bound_fn32` (31 + main), `bound_params6`, `bound_locals64`, `bound_tokens_ok`, `bound_longline`, `bound_32kib` (31,879 B), `reg_flat_chain_40_terms`, `reg_nested16_with_ops`, `reg_nested17_rejected` (all PASS; `--check` only)
- srs_probe.py runs natively: `NFR 16 nested blocks`, `NFR 16 expr nesting`, `NFR 16 mixed expr nesting`, `NFR 32 functions`, `NFR 64 locals`, `NFR long line (1991 chars code)`, `NFR ~3990 tokens`, `NFR 32KiB valid (32429 B)`; rejects: `NFR >4000 tokens controlled reject`, `NFR >32KiB controlled reject` (all PASS)
- Counter-evidence, 2026-12-15 (reference Alpine image and Windows): `flat256.cm` → rc=1 LIMIT_ERROR; `flat255.cm` → rc=0; `vA.cm`/`vB.cm` → executable exit 139

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Raise or remove the 256 AST-depth cap for left-associative chains (e.g. iterate over binary chains, or set the cap above the 4000-token bound), or declare it in `--capabilities` and the user guide. Fix the loop stack-growth defect (CM-CG-002). Make `register_function` emit LIMIT_ERROR past 32 functions. Add matching regression tests.

#### CM-NFR-003 - No crash/hang/memory corruption; 100 malformed inputs with 5 s timeout
**SRS Requirement:** Students shall ensure no unexplained crash, hang or compiler memory corruption on required tests. Every one of at least 100 distinct malformed/mutated inputs has a five-second compiler timeout; unknown outcomes are not passes. (SRS p.8)

**Our Implementation:** `test_robustness_mutations` makes 100 deterministic mutations of a valid program (seed 0xC0FFEE) and runs each with `--check` under `TIMEOUT = 5.0`. A pass requires rc ∈ {0,1,2} within 5 s; a TIMEOUT is recorded as FAIL. Recursion is bounded by depth guards. ASan/UBSan runs found no memory errors after the `%destructor` fix (972e128).

**Implementation Details:** The 100 mutation inputs come from 1-5 random edits each and are not checked for distinctness, but the LCG seeds produce different sources. The test passes rc 0 (a mutation that happens to stay valid), which counts as a known, controlled outcome. The C17 extension has a separate robust corpus (30/30).

**Source Files:**
- `tests/run_tests.py` — `TIMEOUT` (17), `test_robustness_mutations` (115-140)
- `compiler/src/semantic.c` — depth guards
- `compiler/src/parser.y` — `%destructor` (240-249)

**Test Evidence:**
- run_tests.py `robust_000`..`robust_099`: 100/100 PASS (Linux, 2026-12-15; ledger category `malformed` = 100)
- srs_probe.py `NFR-003 300-deep parens no crash`, `NFR-003 500-deep blocks no crash` (PASS)
- Sanitizer run 2026-12-15 (cminor-asan:local, Ubuntu 24.04 gcc, -fsanitize=address,undefined, detect_leaks=1), output only in the session scratchpad `asan/asanout/leak2/`: run_tests 303/303, C17 65/65, robust 30/30, srs_probe 226/0, 2,293-invocation dump sweep with 0 return codes >=128, and 0 sanitizer log files. The earlier `leak/` phase (before the parser.y `%destructor` fix in 972e128) wrote 482 LeakSanitizer logs (yyparse discarding `cm_strdup` values). The snapshot's C Minor sources are byte-identical to HEAD except for `driver.c` (where the `--opt` guard sits, plus the `.cm`-under-`--lang=c17` guard) and `compiler/src/c17/c17_pp.c`
- Note: the in-repo `outputs/verification/test_results_asan_ubuntu.txt` (copied to ev/verification) is stale, from an older 232-test suite. It predates the `%destructor` fix and should not be cited as current evidence.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for the requirement. Commit the 2026-12-15 sanitizer logs (asanout/leak2) or re-run `scripts/ubuntu_asan_verify.sh` so the repository holds current memory-safety evidence.

#### CM-NFR-004 - Reproducible dumps, IR, backend IL and .s
**SRS Requirement:** For identical source, source-relative paths, compiler version, backend version, target and options, the stage dumps, student IR and emitted backend IL shall be reproducible. Deterministic .s is expected for the same complete installed toolchain and configuration. (SRS p.9)

**Our Implementation:** Every output is a pure function of the input. Counters reset per function, `source_filename = "cminor"` is fixed (no host path in the `.ll`), and nothing time-, address- or hash-order-dependent appears. llc reads a temp `.ll`, but the temp name does not leak into the `.s` (checked by `asm_deterministic`).

**Implementation Details:** Golden files under `tests/golden/cminor/` pin the tokens/AST/symbols/IR/`.ll` output of 36 examples across runs and machines (180 files).

**Source Files:**
- `compiler/src/llvm_lowering.c` — header/`source_filename` (`lower_ir_to_llvm`, 291)
- `compiler/src/ir_builder.c` — counters
- `compiler/src/ir_printer.c` — `ir_dump`
- `tests/golden/cminor/`

**Test Evidence:**
- run_tests.py `reg_dumps_deterministic`, `asm_deterministic` (PASS)
- srs_probe.py `NFR-004 deterministic dumps/IR/.ll/.s` (sha256 over 5 dumps + .s, two runs; PASS)
- linux_full.log `cminor_golden`: 180/180 byte-identical (PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-NFR-005 - Structured process arguments; no shell
**SRS Requirement:** When the driver launches external programs, it must use structured process arguments or equivalently safe quoting, not source-derived shell command interpolation. Source file names must never be evaluated as shell commands. (SRS p.9)

**Our Implementation:** The only external program is llc, launched through `process_run` with a NULL-terminated argv: `posix_spawnp` (fork/execvp fallback) on POSIX, and `CreateProcessA` with per-argument quoting (`append_quoted_arg`) on Windows. There are no `system()`/`popen()` calls in the C Minor compiler. llc gets only private temp paths, never the source name. The Studio backend launches `cminorcc`/`gcc` with `spawn(…, { shell: false })` and argument arrays.

**Implementation Details:** `srs_conformance_checks.py EXT-005` asserts statically that process creation exists only in process.c and that `process_run` is called only from backend.c.

**Source Files:**
- `compiler/src/process.c` — `process_run_posix` (77), `process_run_fork` (140), `process_run` POSIX (200) / Windows (312), `append_quoted_arg` (267)
- `compiler/src/backend.c` — argv construction (286-294)
- `backend/src/compiler/processAdapter.js` — `spawn` with `shell: false` (47-50)
- `backend/src/compiler/sandbox.js` — `exec` (164)

**Test Evidence:**
- srs_probe.py `NFR-005 no shell interpolation`: source named `a b;$(touch PWNED).cm` compiles (rc=0) and no `PWNED` file appears (PASS)
- srs_conformance_checks.py `EXT-005` static info (process creation only in process.c; PASS)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-VER-001 - Traceability record for every compulsory ID

**SRS Requirement:** "Each compulsory requirement ID shall have a traceability record with one or more tests/inspection checks, expected result, observed result and evidence. No untested compulsory requirement can be marked complete." (SRS p.9)

**Our Implementation:** `docs/requirement_traceability.csv` has one row per compulsory ID, with columns for implementation, test_id, expected, actual, evidence and status. An automated check validates the ledger against the SRS-derived ID list.

**Implementation Details:** `tests/srs_ids.txt` lists 98 compulsory IDs, pinned to the PDF by SHA-256 `a22750414d...`. `scripts/srs_conformance_checks.py:check_ver_001` (l.901) checks that:
- the ledger's compulsory rows equal the 98 IDs,
- every column is filled,
- every path, name and test_id resolves against `test_ledger.json`,
- every VERIFIED row has PASSing automated tests.

The CSV has 100 rows: the 98 IDs plus two non-SRS supplementary rows, `CM-NFR-asan` and `WEB-CONTRACT`.

**Source Files:** `docs/requirement_traceability.csv`, `docs/TRACEABILITY.md`, `tests/srs_ids.txt`, `scripts/srs_conformance_checks.py`

**Test Evidence:** `srs_conformance` CM-VER-001 PASS: "98 SRS IDs (sha256-pinned to the PDF) == ledger compulsory rows; statuses {'VERIFIED': 96, 'TEAM_PENDING': 2}; test_ids resolved against test_ledger.json (472 tests)". This author re-derived the IDs from the SRS text: 104 IDs in total, 98 COMPULSORY and 6 OPTIONAL. That matches `srs_ids.txt` (98) exactly.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** The ledger records CM-DEL-004 and EXT-006 as VERIFIED, but this review finds gaps in both (see those entries). Update those rows and add rows for the 6 OPTIONAL IDs (not required by CM-VER-001, but useful for CM-CHG-002 test-status reporting).

#### CM-VER-002 - At least 50 positive/negative cases covering all compulsory constructs

**SRS Requirement:** "At least 50 distinct positive/negative cases shall cover all compulsory grammar constructs, precedence, comments, rejected directives, scopes, function signatures, control flow, short-circuiting, calls, recursion, int behavior, diagnostics and output preservation." (SRS p.9)

**Our Implementation:** The C Minor ledger has 275 tests, and a separate SRS probe adds 226 requirement-tagged cases.

**Implementation Details:** `tests/cases_data.py` defines 36 positive and 36 negative programs with expected categories, so 72 distinct functional inputs. `tests/run_tests.py` adds:
- `reg_*` (39 regressions)
- `bound_*` (8 boundary tests)
- `robust_*` (100 mutated inputs, 5 s timeout, `TIMEOUT = 5.0` at l.17)
- `e2e_*` (37), `dump_*`, `cli_*`, `backend_*`

`scripts/srs_probe.py` adds 226 checks per requirement ID, including Appendix B.1-B.5. Golden dumps: 180.

**Source Files:** `tests/cases_data.py`, `tests/run_tests.py`, `scripts/srs_probe.py`, `tests/golden/cminor/`

**Test Evidence:** Linux C Minor suite 275/275 PASS (by prefix: pos 36, neg 36, reg 39, bound 8, robust 100, e2e 37, cli 8, dump 6, backend 2, ir/llvm/asm 3); srs_probe 226/226; goldens 180/180.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-VER-003 - Execution tests through the student pipeline; prove no C compiled by GCC/Clang

**SRS Requirement:** "Execution tests shall run student source through student lexer/parser/semantics/IR/lowering, selected backend, existing assembler and linker, then compare main exit status with reviewed expected results. Tests must prove that no original/regenerated C source is compiled by GCC/Clang." (SRS p.9)

**Our Implementation:** `test_native` builds and runs every positive example through the full pipeline and compares exit codes. The EXT-005 spy and the static check show that only `llc` sees the student IL and that the product never invokes gcc or clang.

**Implementation Details:** `tests/run_tests.py:test_native` (l.242) runs `cminorcc x.cm -o x.s`, then `gcc -c x.s`, `gcc -no-pie x.o`, runs the result and compares the exit code (l.225-226). `scripts/srs_conformance_checks.py:check_ext_005` proves that the `.ll` handed to llc equals `--emit-backend-ir`, that the `.s` equals llc's own output, and that no gcc/clang tool name appears in compiler sources.

**Source Files:** `tests/run_tests.py`, `tests/cases_data.py`, `scripts/srs_conformance_checks.py`, `outputs/e2e/`

**Test Evidence:** 37 `e2e_*` PASS (Linux). `srs_conformance` EXT-005 PASS (36/36 examples).

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for the execution tests themselves. Note the related EXT-006 finding: the separate CM-VER-005 UB oracle compiles C Minor test programs with clang as C. That is outside the execution tests, but it weakens a "no C Minor source ever reaches GCC/Clang" claim.

#### CM-VER-004 - Reproducible commands with tool versions and exit statuses

**SRS Requirement:** "Students shall submit reproducible build/compile/assemble/link/test commands and record tool versions and exit statuses. Use of the installed system startup/runtime is permitted; no course-provided runtime functions or harness may be presumed." (SRS p.9)

**Our Implementation:** The build, compile, assemble, link and test commands are scripted and logged, and tool versions are recorded.

**Implementation Details:**
- `scripts/run_demo.sh` uses `set -euo pipefail`, so any failing step aborts. It logs every command to `outputs/demo/commands.log` and writes the program exit status to `execution_result.txt`.
- `scripts/full_verify_linux.sh` logs `STEP ... PASS|FAIL` per stage.
- `test_ledger.json` records per-test status.
- `docs/dependency_versions.md` and `--capabilities` record the versions (gcc 15.2.0, flex 2.6.4, bison 3.8.2, llc 20.1.8, binutils 2.45.1, python 3.14.11, make 4.4.1).
- `README.md` and `docs/verification_runbook.md` give the commands.
- No course-provided harness is assumed.

**Source Files:** `scripts/run_demo.sh`, `scripts/full_verify_linux.sh`, `scripts/docker_verify.sh`, `outputs/demo/commands.log`, `docs/dependency_versions.md`, `README.md`

**Test Evidence:** `linux_full.log` `STEP demo PASS executable exit status: 0`. `commands.log` contains the 9 commands from tokens through executable. CM-DEL-001 conformance PASS ("documented versions match the installed reference image (Alpine 3.25.0)").

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** Optional: `commands.log` does not record a per-command exit status. Under `set -e` those statuses are implicitly 0, but writing them out would make the record explicit.

#### CM-VER-005 - Execution cases avoid UB; negatives verify nonzero status and locations

**SRS Requirement:** "Compulsory execution cases shall avoid undefined operations (signed overflow, divide by zero, INT_MIN/-1, uninitialized reads). Negative source tests shall verify nonzero failure statuses and meaningful error locations. Optional failures and missing extensions do not invalidate a fully passing baseline." (SRS p.9)

**Our Implementation:** An automated UB oracle checks every execution case. It first self-tests by detecting 6 planted UB programs. Every negative case is checked for a nonzero exit and an in-range `path:line:col`.

**Implementation Details:** `scripts/srs_conformance_checks.py:check_ver_005` (l.592) compiles each case with clang UBSan traps, `-Werror=uninitialized`, and `-ftrivial-auto-var-init` set to pattern and then zero; the two exit codes must agree. The planted cases are in `UB_PLANTED`. The negative cases come from `tests/cases_data.py` and are run with `cminorcc --check`.

**Source Files:** `scripts/srs_conformance_checks.py`, `tests/cases_data.py`, `scripts/srs_probe.py`

**Test Evidence:** `srs_conformance` CM-VER-005 PASS: "execution cases checked: 81 -> {'OK': 81, 'UB': 0, 'DIVERGED': 0, 'NOT_C': 0}; negative cases: 36/36 nonzero exit with in-range path:line:col".

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for this requirement. The oracle technique itself conflicts with the literal EXT-006 wording; see EXT-006.

#### CM-VER-006 - Baseline acceptance: clean build, all tests, evidence, docs, student walkthrough

**SRS Requirement:** "Successful baseline acceptance requires clean build; all compulsory requirements and tests passed; assembly, object, executable and source-to-output evidence; documentation; and a student-owned implementation walkthrough." (SRS p.9)

**Our Implementation:** The automatable conditions are met: clean build, all suites passing, stage evidence, and documentation. The student-owned walkthrough is a human event. It is prepared in `docs/viva_guide.md` but has not been held.

**Implementation Details:** `scripts/full_verify_linux.sh` and `scripts/full_verify.ps1` run the one-command verification. `outputs/demo/` holds tokens, AST, symbols, IR, `.ll`, `.s`, `.o` and the executable. `docs/viva_guide.md` maps sections 1-10 to requirement families.

**Source Files:** `scripts/full_verify_linux.sh`, `scripts/full_verify.ps1`, `outputs/demo/`, `docs/viva_guide.md`

**Test Evidence:** Linux: build PASS with 0 warnings, 9/9 steps PASS. Windows: PASS=23 FAIL=0. The walkthrough has no evidence because it has not taken place. The ledger status is `TEAM_PENDING`.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:**
- Hold the student-owned walkthrough and record its date and attendees.
- Also close the gaps this review found in CM-DEL-004 and EXT-006, since "all compulsory requirements" is a precondition of acceptance.
- Automation cannot complete this item.

#### CM-DEL-001 - Source, runnable cminorcc, dependency list, build steps, tests, examples, reproducibility

**SRS Requirement:** "Submit all student compiler source, runnable cminorcc command, dependency list (versions and download sources), build steps, test suite and commands, representative input programs, full reproducibility instructions and results." (SRS p.9)

**Our Implementation:** All of the listed items are in the repository, and an automated check confirms them.

**Implementation Details:**
- `compiler/src` (21 C sources) builds to `cminorcc` in the repository root, via `make -C compiler`.
- `docs/dependency_versions.md` lists versions and download sources.
- `README.md` gives the build, test and full_verify commands.
- `examples/` holds 36 `.cm` programs.
- Results are in `docs/test_results.md`, `docs/final_report.md` and `outputs/verification/`.

**Source Files:** `compiler/`, `README.md`, `docs/dependency_versions.md`, `examples/`, `tests/`, `scripts/srs_conformance_checks.py:check_del_001` (l.656)

**Test Evidence:** `srs_conformance` CM-DEL-001 PASS: "21 C sources, 36 example programs, dependency versions + download sources, README build/test/full_verify"; documented versions match the image.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** Minor: `README.md` l.148 still quotes "C17 runner 65/65", while the current figure is 383/383.

#### CM-DEL-002 - User guide

**SRS Requirement:** "Submit a user guide defining accepted grammar and exclusions, driver flags, expected exit codes, reference environment, selected backend, limits and any optional extensions." (SRS p.9)

**Our Implementation:** `docs/USER_GUIDE.md` has the following sections: Accepted grammar (Appendix A), Lexical and Semantic rules, Exclusions, Driver flags, Exit codes, Reference environment, Selected backend, Limits, Optional extensions and Troubleshooting.

**Implementation Details:** `check_del_002` (l.734) compares the guide against the live `--help` (17 flags), `--capabilities`, the `driver.h` exit codes {0,1,2} and the 30 Appendix A productions.

**Source Files:** `docs/USER_GUIDE.md`, `scripts/srs_conformance_checks.py`

**Test Evidence:** `srs_conformance` CM-DEL-002 PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-DEL-003 - Developer report

**SRS Requirement:** "Submit a developer report explaining lexer/token model, grammar/AST, scopes and semantic checks, student IR design, conversion to backend IL, native backend integration, error strategy, and major implementation decisions with code pointers." (SRS p.9)

**Our Implementation:** `docs/DEVELOPER_REPORT.md` has a section for each required topic, with file:function pointers. Its sections are: Lexer/token model, Grammar/AST, Scopes and semantic checks, Student IR design, Conversion to backend IL, Native backend integration, Error strategy, Major implementation decisions, Tests and Lab mapping.

**Implementation Details:** `check_del_003` (l.784) checks the 9 required topics and resolves every `file:function` pointer against the source tree.

**Source Files:** `docs/DEVELOPER_REPORT.md`, `docs/ir_specification.md`, `scripts/srs_conformance_checks.py`

**Test Evidence:** `srs_conformance` CM-DEL-003 PASS: "9 required topics, 23 source files referenced, 60 file:function pointers resolve".

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### CM-DEL-004 - Output evidence for every stage plus failure diagnostics

**SRS Requirement:** "Submit output evidence: tokens, AST, symbols, student IR, lowered LLVM/QBE IL, .s, .o and executable generation. Include at least one trace covering a loop and a function call and representative failure diagnostics." (SRS p.9)

**Our Implementation:** The stage outputs for `examples/complete_demo.cm` are committed. This program has a `for` loop that calls `add()` and returns 0. The stored failure-diagnostic evidence is weak.

**Implementation Details:**
- `outputs/demo/` contains `tokens.txt` (71 lines), `ast.txt`, `symbols.txt`, `student_ir.txt`, `complete_demo.ll`, `complete_demo.s`, `complete_demo.o` (ELF64 relocatable), `complete_demo` (ELF64 x86-64 executable), `commands.log` and `execution_result.txt` ("executable exit status: 0").
- These were regenerated by `scripts/run_demo.sh` in the Linux run.
- The stored failure diagnostics are a single file, `outputs/diagnostics/break_outside_loop.txt`, from commit d94120d (2026-12-10). It is UTF-16 output captured from Windows PowerShell and mixes the diagnostic line with PowerShell `NativeCommandError` noise.
- The 36 negative tests check diagnostics automatically, but their outputs are not archived as evidence.

**Source Files:** `scripts/run_demo.sh`, `outputs/demo/*`, `outputs/diagnostics/break_outside_loop.txt`, `examples/complete_demo.cm`

**Test Evidence:** `linux_full.log` `STEP demo PASS executable exit status: 0`; this author ran `file` on the `.o` and the executable. The 36/36 negatives with locations PASS (CM-VER-005), but the outputs are not stored.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Extend `run_demo.sh` to capture representative failure diagnostics as plain UTF-8 text from the Linux run. Cover several categories, for example LEXICAL_ERROR, SYNTAX_ERROR, NAME_ERROR, RETURN_ERROR, UNSUPPORTED_PREPROCESSING_DIRECTIVE and BACKEND_ERROR, and replace or regenerate `outputs/diagnostics/break_outside_loop.txt`.

#### CM-DEL-005 - Test results, traceability ledger, packages/licenses, assistance; team can explain

**SRS Requirement:** "Submit test results and requirement traceability ledger; list reused packages, licenses, and assistance under the applicable academic-integrity policy. Every student team must be able to explain its compulsory components." (SRS p.9)

**Our Implementation:** All the listed documents are present, and an automated check confirms them:
- `docs/test_results.md`
- `outputs/verification/test_ledger.json` (472 tests)
- `docs/requirement_traceability.csv` and `docs/TRACEABILITY.md`
- `docs/third_party_licenses.md`
- `docs/ai_assistance_disclosure.md`
- `docs/viva_guide.md`

**Implementation Details:** `check_del_005` (l.821).

**Source Files:** The documents listed above, plus `scripts/srs_conformance_checks.py`

**Test Evidence:** `srs_conformance` CM-DEL-005 PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** The "able to explain" part is demonstrated at the CM-VER-006 walkthrough, which is still pending.

#### CM-DEL-006 - Self-contained submission

**SRS Requirement:** "The project submission shall be self-contained with respect to student-developed source, tests, documentation, and reproducibility instructions, apart from the publicly obtainable tools and system components authorized by Section 2. Team size, assessment weights, deadlines and submission procedures are determined separately by course administration." (SRS p.9)

**Our Implementation:** Everything needed is in the repository. The only external inputs are public packages: Alpine apk packages through the `Dockerfile`, and npm packages for the optional Studio, pinned in lockfiles.

**Implementation Details:** `Dockerfile` (base `postgres:16-alpine`) plus apk `build-base flex bison llvm20 ...`. The Linux run builds and tests from a copy of the repository (`/tmp/w`).

**Source Files:** `Dockerfile`, `scripts/docker_verify.sh`, `scripts/full_verify_linux.sh`, `docs/docker_setup.md`

**Test Evidence:** Linux reference run from a repository copy: all steps PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. The second half of the requirement (team size, weights, deadlines) is administrative and not applicable to the project.

#### CM-CHG-001 - Change control via documented course-wide amendment

**SRS Requirement:** "This Version 1.0 establishes the compulsory baseline. Any change to compulsory requirements, the accepted grammar, approved tool families, reference target, or acceptance criteria shall be issued through a documented course-wide amendment before the affected work is evaluated." (SRS p.10)

**Our Implementation:** This is a course-administration process, not a project function. The project builds against SRS v1.0 unchanged: `tests/srs_ids.txt` is pinned to the PDF's SHA-256, and no amendment is claimed or relied on.

**Implementation Details:** `check_ver_001` fails if the SRS ID list changes. The ledger row is `TEAM_PENDING`.

**Source Files:** `tests/srs_ids.txt`, `docs/requirement_traceability.csv`

**Test Evidence:** `srs_conformance` CM-VER-001 PASS (98 IDs, SHA-256 pinned).

**Compliance Status:** NOT APPLICABLE

**Remaining Work:** No team implementation is possible. If the team needs a deviation ruling (the EXT-004 LLVM version is allowed by the SRS itself; the EXT-006 test oracle may need one), it must come through a documented course-wide amendment. Note that the CSV paraphrases this item as "instructor-approved revision", but the SRS says "documented course-wide amendment".

#### CM-CHG-002 - Optional features preserve baseline; reported in --capabilities and reports

**SRS Requirement:** "Optional features must preserve baseline mode; --capabilities and reports identify scope, dependencies and test status. An optional feature cannot replace or excuse a missing compulsory feature." (SRS p.10)

**Our Implementation:** C Minor is the default (`--lang=cminor`). The extensions are opt-in and gated:
- C17-only flags are refused in C Minor mode with exit 2 (driver.c l.222-232).
- `.cm` is refused under `--lang=c17`.

`--capabilities` reports `optional_extensions: c17 (--lang=c17; Extended C mode, off by default); c17-optimizer (--opt/-O1/--dump-opt-ir, --lang=c17 only)` and `languages: cminor c17` (driver.c l.173-174). The reports give scope (`c17_mode.md`, `USER_GUIDE.md` §Optional extensions), dependencies (`c17_mode.md` "Standard library": libc, `-lm`) and test status (`feature_matrix.md` per-feature test column, `final_report.md`, `test_results.md`).

**Implementation Details:** `driver_parse_args`, `driver_capabilities_text` (driver.c l.148-196), `driver_run`.

**Source Files:** `compiler/src/driver.c`, `docs/USER_GUIDE.md`, `docs/c17_mode.md`, `docs/feature_matrix.md`, `docs/final_report.md`

**Test Evidence:**
- C Minor goldens 180/180 byte-identical (baseline preserved), the C Minor suite 275/275, `reg_capabilities_exclusions` PASS.
- `capabilities_linux.txt`, refreshed in c4a0650, now contains the extension lines.
- `backend/tests/optimizer.test.js` checks that C Minor `--dump-opt-ir` exits 2.
- Manual check: `--opt` in C Minor mode gives exit 2.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** These are documentation consistency fixes:
- `docs/c17_mode.md` l.45 still says "No optimization passes yet (planned milestone)", which contradicts the optimizer section of the same file.
- `README.md` l.148 quotes "C17 runner 65/65" (current: 383/383).
- The `--capabilities` lines `preprocessing: disabled` and `excluded: ...` are not labelled as C Minor-only, although c17 mode supports those features. Consider prefixing them, for example `cminor.excluded:`.

#### CM-CHG-003 - Automated regression case for each corrected compulsory defect

**SRS Requirement:** "Each corrected compulsory defect requires an automated regression case; silent substitution of previously excluded behavior is not permitted." (SRS p.10)

**Our Implementation:** `tests/run_tests.py:test_srs_regressions` (l.338) holds 39 `reg_*` cases for the Milestone-1 compulsory fixes. These cover locations, CRLF, directive positions, literal forms, C23 keywords, pointer declarations, call-before-declaration, nesting limits, syntax recovery, unknown backend, capabilities exclusions, clean stdout, SYN-004 bare declarations, no `.s` on error, determinism and IR distinctness. The 180 goldens guard against silent behavior changes. No previously excluded behavior was silently substituted: the exclusions are still diagnosed (`reg_capabilities_exclusions`, `neg_*`).

**Implementation Details:** Two later fixes touch C Minor code without a routine regression case:
- **972e128 (parser.y `%destructor`s, memory leaks on error recovery):** it is covered only by the opt-in `scripts/ubuntu_asan_verify.sh` (`detect_leaks=1`). That script is not part of full_verify, and the persisted ASan evidence dates from 2026-12-10, before the fix.
- **b95ad4f (Windows unique llc temp files):** it is covered indirectly by `api_stress` (32/32 parallel runs).

Neither is clearly a "compulsory defect". Leaks are not memory corruption (CM-NFR-003), and Windows is not the reference target.

**Source Files:** `tests/run_tests.py`, `tests/golden/cminor/`, `scripts/ubuntu_asan_verify.sh`

**Test Evidence:** The 39 `reg_*` cases PASS in the 472-test ledger, and goldens are 180/180.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** Recommended: add the ASan leak run, or a leak-specific error-recovery test, to the routine verification, and archive a post-972e128 ASan result.

---

### 5.1 (continued) Optional numbered requirements (OPT-*)

#### OPT-IR-001 - Optional student IR optimization with before/after and regression evidence

**SRS Requirement:** "Student-developed constant folding, constant propagation, dead-code elimination and similar transformations are optional. Teams claiming them shall supply before/after IR and regression evidence; backend-internal optimization receives no student optimization credit." (SRS p.7)

**Our Implementation:** A team-written optimizer exists only for the optional Extended C mode, on its typed student IR. The C Minor student IR, which is the IR this SRS section governs, has no optimizer by design: `--opt`, `-O1` and `--dump-opt-ir` are refused in C Minor mode with COMMAND_ERROR, exit 2.

**Implementation Details:**
- `compiler/src/c17/c17_opt.c:c17_optimize` (l.826) runs these passes:
  - constant folding (`fold_bin` l.236, `fold_cmp` l.283, `fold_cast` l.324)
  - constant and copy propagation
  - local CSE
  - strength reduction
  - algebraic simplification (`simplify_bin` l.394)
  - dead-code elimination (`dce` l.660), dead-store and dead-alloca elimination (`dead_slots` l.689)
  - branch folding and unreachable-block elimination
- Pass statistics come from `c17_opt_stats_print` (l.835).
- `c17_driver.c` l.77-90 re-validates the IR after optimization.
- Before/after IR: `--lang=c17 --dump-ir` shows the unoptimized IR, and `--dump-opt-ir` shows the optimized IR with per-pass counts and `instructions: N -> M`.
- The C Minor gate is in driver.c l.222-232.

**Source Files:** `compiler/src/c17/c17_opt.c`, `compiler/src/c17/c17_opt.h`, `compiler/src/c17/c17_driver.c`, `compiler/src/driver.c`, `tests/c17/opt/*.c` and `*.check`, `tests/run_c17_tests.py`

**Test Evidence:**
- `run_c17_tests.py`: 383/383 on Linux. This re-runs every positive C17 program with `--opt` (groups `run-O1`, `opt-run-O1`), and the outputs must match. The `opt-ir` checks in `tests/c17/opt/*.check` (7 files) also require that the optimized IR is no larger than the unoptimized IR.
- `backend/tests/optimizer.test.js` (Windows unit layer, PASS).
- Manual check: `int a = 2 * 8; return a;` goes from 5 instructions to 1 (`ret i32 16`).
- No before/after IR artifact is stored in `outputs/`. The evidence is generated by the tests.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:**
- The optimizer covers only the optional C17 IR, not the C Minor student IR. That is acceptable, since the requirement is OPTIONAL and acceptance is unaffected, but it means the C Minor pipeline cannot claim optimization credit.
- If credit is sought, archive one before/after IR pair (`--dump-ir` vs `--dump-opt-ir`) under `outputs/`.
- Remove the stale line "No optimization passes yet (planned milestone)" from `docs/c17_mode.md` l.45.
- Add OPT-IR-001 to the traceability ledger (no OPT-* rows exist today).

#### OPT-EXT-001 - Optional additional types, arrays, globals, pointers, aggregates

**SRS Requirement:** "Additional scalar types (char, bool, floating), arrays, global objects, pointers or aggregates may be implemented only with student-developed supporting semantics and backend lowering, documented dependencies, and corresponding tests." (SRS p.10)

**Our Implementation:** These are implemented in the separate opt-in Extended C mode (`--lang=c17`) with team-written lexing, preprocessing, parsing, semantics, typed IR and LLVM lowering. C Minor mode is unchanged.

**Implementation Details:** `compiler/src/c17/` contains `c17_lex.c`, `c17_pp.c`, `c17_parse.c`, `c17_type.c`, `c17_sema.c`, `c17_ir.c`, `c17_llvm.c` and `c17_driver.c`. `docs/feature_matrix.md` lists `_Bool`/char/short/long/float/double, pointers, arrays, struct/union/enum/typedef, function pointers and globals, each with its test file. The dependencies are documented in `docs/c17_mode.md`: the real libc, `-lm` for math, and bundled header declarations.

**Source Files:** `compiler/src/c17/*`, `docs/c17_mode.md`, `docs/feature_matrix.md`, `tests/c17/*.c`

**Test Evidence:** `run_c17_tests.py` 383/383 PASS. The `c17_run_*`/`c17_neg_*` groups in `run_tests.py` pass 197/197, and C17 robust passes 30/30 (Linux). Some rows in `feature_matrix.md` are marked "no automated test", for example `long double`, `extern`, and binary literals.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** The untested sub-features flagged in `feature_matrix.md` should get tests or be documented as untested in the reports.

#### OPT-EXT-002 - Optional extra operators/literals/statements as identified, tested extensions

**SRS Requirement:** "Extra operators/literals, do-while, switch or advanced declarations may be added only as clearly identified tested extensions. Baseline programs and exclusions must continue to behave correctly." (SRS p.10)

**Our Implementation:** Extended C (`--lang=c17`) adds:
- compound assignment, `++`/`--`, `?:`, comma, casts, `sizeof`, bitwise operators and shifts
- hex, octal, binary and suffixed literals, plus floating, char and string literals
- do-while, switch/case, goto
- typedef and advanced declarations

C Minor mode still rejects all of these: they are listed in `--capabilities` `excluded:`.

**Implementation Details:** `c17_lex.c`, `c17_parse.c` and `c17_sema.c` implement the extensions, and `feature_matrix.md` identifies them. Mode separation: `--lang` defaults to `cminor` (driver.c l.123-127, l.268).

**Source Files:** `compiler/src/c17/*`, `compiler/src/driver.c`, `docs/feature_matrix.md`

**Test Evidence:**
- C17: `tests/c17/control.c`, `bits.c`, `arrays.c` and others, 383/383.
- Baseline: C Minor goldens 180/180 byte-identical. These were generated before the C17 front end was linked in (`docs/verification_runbook.md` l.43).
- Exclusions: `reg_capabilities_exclusions`, `neg_*` and the srs_probe B.5 `x++` and `0x10` cases still give UNSUPPORTED_FEATURE.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### OPT-EXT-003 - Optional second approved backend

**SRS Requirement:** "Students may add another approved backend only after their selected backend passes the complete compulsory suite. No additional machine-code backend family is preapproved." (SRS p.10)

**Our Implementation:** Not implemented. QBE is not supported. `--backend=qbe` is recognized only so the driver can return `BACKEND_ERROR "QBE backend not implemented in this baseline"` (driver.c l.372-375), and `--capabilities` lists only `backends: llvm`.

**Implementation Details:** None beyond the refusal path.

**Source Files:** `compiler/src/driver.c`, `docs/known_limitations.md` (item 4)

**Test Evidence:** Manual check: `cminorcc --backend=qbe ok.cm -o x.s` gives exit 1 with BACKEND_ERROR. This is consistent with CM-CLI-004/CM-CG-005, which forbid listing an unimplemented backend.

**Compliance Status:** NOT IMPLEMENTED

**Remaining Work:** None required. The item is optional and the project doesn't claim it.

#### OPT-EXT-004 - Optional student optimization passes and output/reporting mechanisms

**SRS Requirement:** "Student-owned optimization passes and optional output/reporting mechanisms may be included, with proof of preserved defined behavior. Backend internal optimization is never student optimizer credit." (SRS p.10)

**Our Implementation:** The project includes:
- the Extended-C optimizer (`--opt`/`-O1`) with the `--dump-opt-ir` report
- the optional Compiler Studio web UI, which has phase views including "Optimized IR", plus stdin/stdout console and artifact downloads

`llc` always runs at `-O0`, and backend optimization is not claimed.

**Implementation Details:** `compiler/src/c17/c17_opt.c` (see OPT-IR-001). `backend/src/services/compilerService.js` and `frontend/` contain the Studio, including `OptimizedIrViewer.tsx`. As documented, the Studio shows the optimized IR but builds programs without `--opt`.

**Source Files:** `compiler/src/c17/c17_opt.c`, `tests/run_c17_tests.py`, `tests/c17/opt/`, `backend/`, `frontend/`

**Test Evidence:**
- Proof of preserved behavior: every positive C17 program is re-run with `--opt` and must produce identical stdout and exit code (383/383 Linux).
- Studio: backend unit tests 43 pass / 2 skipped, frontend vitest 15/15, API feature 96/96, stress 32/32 (Windows full_verify PASS=23).

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None for the optional scope. Optimization applies to C17 only; C Minor mode has none.

#### OPT-EXT-005 - Optional own assembler/linker/runtime or external library calls

**SRS Requirement:** "A team may develop its own assembler/linker/runtime or add external library calls as a separately documented extension, but the compulsory project shall never require them. Added C Minor input preprocessing remains excluded by the baseline project policy." (SRS p.10)

**Our Implementation:** External library calls (real libc: printf, scanf, malloc, qsort, math with `-lm`, and others) exist only in the separately documented `--lang=c17` mode. There is no own assembler, linker or runtime. The C Minor compulsory path requires none of these. C Minor input preprocessing stays excluded: `.cm` files are refused under `--lang=c17` (driver.c l.268-277, with comment "C Minor input is never preprocessed or widened (SRS OPT-EXT-005)"), and C Minor mode rejects directives.

**Implementation Details:** `c17_headers.c` (bundled declaration-only headers), `c17_pp.c`, `docs/c17_mode.md` "Standard library" section, `USER_GUIDE.md` l.189-197.

**Source Files:** `compiler/src/c17/c17_headers.c`, `compiler/src/c17/c17_pp.c`, `compiler/src/driver.c`, `docs/c17_mode.md`, `docs/USER_GUIDE.md`

**Test Evidence:**
- `tests/c17/io_*.c`, `memory.c`, `funcptr.c` (qsort), `mathlib.c`: PASS in 383/383.
- C Minor: `neg_n_include` and srs_probe B.5 directives PASS.
- The `.cm` refusal under `--lang=c17` was verified by this author's manual check only (exit 2, COMMAND_ERROR). No automated test targets it.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** Add an automated regression test for `--lang=c17 <file>.cm` giving exit 2. It is the only mechanism that keeps C Minor input out of the C17 preprocessor, and it has no automated test today.

### 5.2 Unnumbered normative obligations (documentation-only references)

#### UNNUMBERED-A01 - Section 3 compulsory/excluded language profile table (documentation-only reference)
**SRS Requirement:** The Section 3 table lists what is compulsory (signed 32-bit int locals, parameters and results, void returns; ASCII identifiers; decimal literals 0..2147483647; `+ - * / %`, comparisons, `! && ||`, `=`, calls; blocks, if/else, while, for, break, continue, return, null statement; prototypes, definitions, 0..6 int parameters, recursion; `//` and `/* */` comments; ASCII whitespace; LF/CRLF). It also lists what is "Excluded from baseline": char, bool, unsigned, float/double, pointers, arrays, structs, globals; hex/octal/binary/floating/suffixed/string/char literals; `++ --`, compound assignment, bitwise, shifts, `?:`, casts, comma; do-while, switch/case, goto, labels; variadics, function pointers, separate translation units, external library calls; preprocessing directives and backslash-newline splicing. (SRS p.4)
**Our Implementation:** The compulsory column maps to CM-LANG-*, CM-LEX-*, CM-SYN-*, CM-EXP-* and CM-STM-* above. Every excluded item is rejected: by a lexer rule (reserved words, literals, operators, `[ ]`, `. :`, `#`, splice), by having no grammar production (casts, comma, globals, labels), or by semantics (calls to undeclared external functions). The same list is published in `--capabilities` under `excluded:`.
**Implementation Details:** See CM-LEX-001/002/004/005/006, CM-SYN-001/005, CM-LANG-002/003 and `driver_capabilities_text`.
**Source Files:**
- `compiler/src/lexer.l` (39, 184–304); `compiler/src/parser.y` (262–899); `compiler/src/driver.c` — `driver_capabilities_text` (148)
**Test Evidence:**
- `neg_n_float`, `neg_n_arr`, `neg_n_char`, `neg_n_str`, `neg_n_hex`, `neg_n_oct`, `neg_n_pp`, `neg_n_shift`, `neg_n_ternary`, `neg_n_bitand`, `reg_ptr_decl`, `neg_n_include`, `neg_n_splice`: PASS.
- Probe `SYN cast`, `SYN comma operator`, `SYN do-while`, `SYN switch`, `SYN goto`, `LANG-002 global int`, `LEX-004 op '...'`, `LEX-001 reserved 'struct'`-class words (21): PASS.
- `reg_capabilities_exclusions`: PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** Test gaps, non-blocking: labels (`L: ;`), variadic parameter lists (`int f(int a, ...)`) and function-pointer declarations have no dedicated automated case. They are rejected by construction. This audit checked `L: ;` on the Windows build: LEXICAL_ERROR there, while Flex gives UNSUPPORTED_FEATURE for `:`.

#### UNNUMBERED-A02 - Appendix A framing rules (documentation-only reference)
**SRS Requirement:** "Whitespace/comments can separate tokens but cannot change token identities. Lexical and semantic conditions in Sections 3–8 remain normative." (SRS p.10). "The ordinary C23 spelling f() is not part of this teaching grammar: functions with zero arguments use f(void) for declarations/definitions and f() when CALLING. ... No comma operator is included." (SRS p.11)
**Our Implementation:** Comments and whitespace are separate scanner matches, so they never join or split tokens. `param_list_opt` rejects an empty `()` in declarations and definitions ("empty parameter list must be written as (void)"), while `primary_expr` accepts `IDENT ( arg_list_opt )` for calls. The grammar has no comma operator; commas appear only in parameter and argument lists.
**Implementation Details:** See CM-LEX-003 and CM-SYN-001.
**Source Files:**
- `compiler/src/lexer.l` (134–142); `compiler/src/parser.y` — `param_list_opt` (347/352), `primary_expr` (833), `arg_list_opt` (877)
**Test Evidence:**
- Probe B.5 `int/**/name`, `SYN f() prototype (C23 spelling)`, `SYN f() definition`, `SEM main() C23 spelling`, `STM-004 zero-arg call f()`, `SYN comma operator`: PASS. `neg_n_emptypar` (1:7 SYNTAX_ERROR): PASS.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### UNNUMBERED-A03 - Appendix A.2 semantic guards (documentation-only reference)
**SRS Requirement:** "Semantic guards: the left side of assignment denotes an identifier lvalue (optionally parenthesized); functions must be visible and have compatible definitions; no global declarations; exactly one int main(void); 0–6 parameters; every int function ends with an explicit top-level return expression. The grammar intentionally permits syntactically shaped but semantically invalid assignments so the semantic analyzer can reject them." (SRS p.11)
**Our Implementation:** The grammar rule `assignment_expr: logical_or_expr '=' assignment_expr` accepts shaped-but-invalid targets such as `1 = 2`, and `semantic.c` rejects them. The other guards are enforced as described under CM-EXP-002, CM-LANG-002, CM-LANG-003 and CM-STM-006.
**Implementation Details:** `is_modifiable_lvalue` (152), `declare_function` (85), `pass_collect_externals` (527), `has_final_return` (477).
**Source Files:**
- `compiler/src/parser.y` — `assignment_expr` (617); `compiler/src/semantic.c` (as listed)
**Test Evidence:**
- Probe `SEM assign to literal` (gives TYPE_ERROR, so the input parsed and semantics rejected it), `SEM (x) = 1 parenthesized lvalue`, `SEM proto/def * mismatch`, `LANG-002 global *`, `SEM two mains`, `SEM 7 params`, `STM-006 *`: PASS.
- This audit, Windows build: `(a) = 3; 1 = 2;` gives TYPE_ERROR only for `1 = 2`.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### UNNUMBERED-A04 - Appendix B.1–B.4 positive acceptance examples (documentation-only reference)
**SRS Requirement:** The B.1 (precedence, comments, locals), B.2 (prototypes and recursion), B.3 (loops, continue, shadowing, short circuit) and B.4 (function arguments and void functions) programs must give process exit status 0 (normative expected outcomes). (SRS p.11–12)
**Our Implementation:** The four programs are stored verbatim as `examples/b1_precedence.cm`, `b2_recursion.cm`, `b3_loops.cm` and `b4_functions.cm`. They are compiled through the full pipeline and run.
**Implementation Details:** This is the full pipeline as in CM-SCP-001/004.
**Source Files:**
- `examples/b1_precedence.cm`, `examples/b2_recursion.cm`, `examples/b3_loops.cm`, `examples/b4_functions.cm`
**Test Evidence:**
- `pos_b1`..`pos_b4` (rc 0) and `e2e_pos_b1`..`e2e_pos_b4` (exe_exit=0): PASS.
- Probe `B.1`..`B.4` (stage=run rc=0, generated independently from SRS text): PASS.
- Goldens for all four (tokens, AST, symbols, IR and LL) are byte-identical.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** None.

#### UNNUMBERED-A05 - Appendix B.5 negative and boundary cases, language-level rows (documentation-only reference)
**SRS Requirement:** The B.5 table gives the expected diagnostic category for each case. `#include` and `%:define` give UNSUPPORTED_PREPROCESSING_DIRECTIVE. A `//` comment holding `#include` is valid, and `int/**/name` is valid. `/*` unterminated gives LEXICAL_ERROR. `0x10`, `2147483648`, `012`, `int x[2]`, `float x`/`int *p` and `x++` give UNSUPPORTED_FEATURE. A duplicate `x` and a prototype without a definition give NAME_ERROR. `break` outside a loop gives CONTROL_FLOW_ERROR. A missing final return, `return;` in main and `void f(void){return 1;}` give RETURN_ERROR. Codes may be documented equivalents, and "location information must identify the real offending input". The backend and IO rows belong to Sections 10–11 and are not covered here. (SRS p.12)
**Our Implementation:** Each row is implemented by the rules cited under CM-LEX-002..006, CM-LANG-002/004, CM-STM-003/005/006 and CM-SCP-003. Every diagnostic carries `path:line:col` from the offending token.
**Implementation Details:** Locations come from the Flex `cm_tok_line` and `cm_tok_col` (or token spans in RD), carried in AST spans into semantic diagnostics.
**Source Files:**
- `compiler/src/lexer.l`; `compiler/src/parser.y`; `compiler/src/semantic.c`; `compiler/src/diagnostics.c`
**Test Evidence:**
- Probe: all 22 language-level `B.5 …` rows PASS, with the category asserted. The observed locations point to the offending token, for example `0x10` at 2:9, the duplicate `x` at 2:16, `[` at 2:6, `*` at 2:5 and `break` at 2:1.
- `neg_n_*` equivalents: PASS.
- Exact locations are asserted only in `reg_loc_*` (5 cases) and probe `DIA-001`. The other rows assert the category, and `srs_conformance` CM-VER-005 asserts an in-range `path:line:col` for all 36 negatives.
**Compliance Status:** FULLY IMPLEMENTED
**Remaining Work:** Test strengthening, non-blocking: assert the exact `line:col` for every B.5 row, not just the category, or the category plus an in-range location.

#### UNNUMBERED-B01 - Quality minima table: at least 50 distinct positive/negative test cases
**SRS Requirement:** Section 12 table, row "Test cases": At least 50 distinct positive/negative cases, with production and boundary coverage. (SRS p.8)

**Our Implementation:** `tests/run_tests.py` has 36 positive and 36 negative cases, 8 boundary cases, 39 regression cases and 37 native executions (C Minor part: 275 tests). `srs_probe.py` adds 226 checks.

**Implementation Details:** Production coverage is also checked by `srs_conformance_checks.py` (`CM-DEL-002`: 30 Appendix A productions) and by CM-VER-002 (another part's scope).

**Source Files:**
- `tests/run_tests.py`
- `tests/cases.py`, `tests/cases_data.py`
- `scripts/srs_probe.py`

**Test Evidence:**
- ev/verification/test_summary.json: positive 36, negative 36, malformed 100, native 37, boundary 8; PASS 472 / FAIL 0

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-B02 - Quality minima table: 100 malformed inputs, 5 s per-case timeout
**SRS Requirement:** Section 12 table, row "Robustness": 100 mutated or malformed inputs; per-case compiler timeout 5 s. (SRS p.8)

**Our Implementation:** `test_robustness_mutations` runs 100 mutated inputs with `TIMEOUT = 5.0`.

**Implementation Details:** See CM-NFR-003.

**Source Files:**
- `tests/run_tests.py` — `test_robustness_mutations` (115-140)

**Test Evidence:**
- run_tests.py `robust_000`..`robust_099`: 100/100 PASS

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-B03 - Quality minima table: Linux x86-64 / System V AMD64 ABI environment
**SRS Requirement:** Section 12 table, row "Environment": Linux x86-64, System V AMD64 ABI; offline after dependencies installed. (SRS p.8)

**Our Implementation:** The Linux build targets `x86_64-pc-linux-gnu` (System V AMD64 ABI by default in llc) and links with the system GCC driver. Verification runs offline in `--network none` containers. The Windows build (`x86_64-w64-windows-gnu`) is a development convenience only, not the acceptance target.

**Implementation Details:** See CM-NFR-001 and CM-CG-006.

**Source Files:**
- `compiler/include/compiler.h` — `CMINOR_TARGET_TRIPLE` (26/28)
- `scripts/full_verify.ps1` (93)

**Test Evidence:**
- srs_probe.py `CG-006 target triple linux` (PASS)
- ev/linux_full.log (all steps PASS, offline)

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C01 - Acceptance basis (front matter)

**SRS Requirement:** Document identification table: "Acceptance basis: All COMPULSORY requirements, normative grammar, and verification criteria"; "Requirements labeled COMPULSORY are mandatory for acceptance." (SRS p.1)

**Our Implementation:** All 98 compulsory IDs are traced (CM-VER-001), and the normative grammar is implemented (C10 below). The verification criteria (CM-VER-001..005) are met, but CM-VER-006 (walkthrough) is pending. This review also rates EXT-006 and CM-DEL-004 below FULLY.

**Implementation Details:** See CM-VER-001 and CM-VER-006.

**Source Files:** `docs/requirement_traceability.csv`, `tests/srs_ids.txt`

**Test Evidence:** `srs_conformance` 9/9; all suites PASS (see header).

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Close CM-VER-006, CM-DEL-004 and EXT-006.

#### UNNUMBERED-C02 - Reference target Linux x86-64, System V AMD64 ABI, ELF (front matter)

**SRS Requirement:** "Reference target: Linux x86-64; System V AMD64 ABI; ELF". (SRS p.1)

**Our Implementation:** The `--capabilities` `target:` value is `x86_64-pc-linux-gnu` (`CMINOR_TARGET_TRIPLE`, compiler/include/compiler.h l.28; the Windows host build uses `x86_64-w64-windows-gnu`, l.26), and the llc triple matches. The reference verification runs on Alpine Linux x86-64.

**Implementation Details:** `driver.c:driver_capabilities_text`, `backend.c` llc argv `-mtriple=`.

**Source Files:** `compiler/src/driver.c`, `compiler/src/backend.c`, `Dockerfile`

**Test Evidence:** `file outputs/demo/complete_demo` reports `ELF 64-bit LSB executable, x86-64, version 1 (SYSV)`. The EXT-005 spy sees `-mtriple=x86_64-pc-linux-gnu`.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C03 - Compulsory student stages and optional optimization stage (front matter)

**SRS Requirement:** "Compulsory student stages: Lexical analysis, syntax analysis, semantic analysis, intermediate-code generation, IR-to-backend lowering"; "Optional student stage: Machine-independent optimization"; "Permitted native backend: LLVM llc or QBE qbe". (SRS p.1)

**Our Implementation:** All five compulsory stages exist as team code (see EXT-002, EXT-003). The backend is llc (EXT-004). Optimization is absent in C Minor mode and present only in optional C17 mode (OPT-IR-001).

**Implementation Details:** `lexer.l`, `parser.y`, `semantic.c`, `ir_builder.c`, `llvm_lowering.c`.

**Source Files:** As listed above.

**Test Evidence:** The `dump_*` tests for every stage, 37 `e2e_*`, and goldens 180/180.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C04 - Requirement classification and stable identifiers (front matter)

**SRS Requirement:** "Requirements labeled COMPULSORY are mandatory for acceptance. Requirements labeled OPTIONAL define nonessential extensions. Requirement identifiers are stable references for implementation, tests, and traceability." (SRS p.1)

**Our Implementation:** The ledger, the tests and `srs_probe.py` reference SRS IDs verbatim. `tests/srs_ids.txt` is generated from the PDF and SHA-256 pinned. The 6 OPTIONAL IDs are not in the ledger.

**Implementation Details:** `check_ver_001`; `srs_probe.py` records per-ID results.

**Source Files:** `tests/srs_ids.txt`, `docs/requirement_traceability.csv`, `scripts/srs_probe.py`

**Test Evidence:** CM-VER-001 PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** Optional: add OPT-* rows so that optional scope and test status are traceable by ID.

#### UNNUMBERED-C05 - Interpretation rules; no full-C23 conformance claim (p.2)

**SRS Requirement:** "Where interpretation is required, apply the explicit requirement, the normative grammar, the stated semantic rules, and the acceptance contract in that order. No full-C23 conformance claim is implied." (SRS p.2)

**Our Implementation:** The documentation makes no C23 conformance claim. The C17 extension disclaims ISO C17 conformance ("This is not a claim of ISO C17 conformance", in `docs/c17_mode.md`, `docs/feature_matrix.md` and `README.md` l.209). The `--capabilities` `language:` value is `C Minor 1.0`.

**Implementation Details:** Not applicable; this item governs documentation and interpretation.

**Source Files:** `docs/c17_mode.md`, `docs/feature_matrix.md`, `README.md`, `docs/USER_GUIDE.md`

**Test Evidence:** Inspection by this author only. No automated check exists.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C06 - Section 2 approved-tool table boundaries (p.3)

**SRS Requirement:** Approved tools table, which permits:
- Implementation languages: C, C++, Java, Python
- Lexing: handwritten or Flex
- Parsing: handwritten, Bison or ANTLR 4
- Native backend: "LLVM llc 23.1.3 OR QBE qbe 1.3. Backend translates supplied IL to assembly only."
- Assembly/linking: "GNU Binutils as, GCC driver and system linker. Only on generated .s/.o, not user C Minor source."
- Build/testing: "Make, CMake, Bash, Python, Git. Scripts owned and documented by team." (SRS p.3)

**Our Implementation:** The compulsory Linux workflow uses C11, Flex/Bison, llc (asm only), gcc/binutils on `.s`/`.o`, and Make/Bash/Python/Git. Some layers also use PowerShell (`full_verify.ps1`), Node/JS (Studio and its API tests) and Docker, all for the Windows and optional-Studio layers. The CM-VER-005 oracle uses clang on C Minor source (see EXT-006).

**Implementation Details:** See EXT-001..EXT-008.

**Source Files:** `compiler/Makefile`, `scripts/full_verify_linux.sh`, `scripts/full_verify.ps1`, `scripts/srs_conformance_checks.py`

**Test Evidence:** `linux_full.log` 9/9 steps.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Same as EXT-006: the "not user C Minor source" boundary is crossed by the test-only clang oracle. The non-listed utilities (PowerShell, Node, Docker) serve optional layers only. It is worth saying so in the reports.

#### UNNUMBERED-C07 - Section 3 compulsory/excluded language profile table (p.3)

**SRS Requirement:** The table of compulsory features (int locals/params, void return, decimal literals, the listed operators and statements, 0..6 params, comments, LF/CRLF) and of features excluded from the baseline (char/bool/unsigned/float/pointers/arrays/structs/globals, other literal forms, `++`/`--`/compound/bitwise/shift/`?:`/casts/comma, do-while/switch/goto/labels, variadics/function pointers/separate TUs/external calls, directives and line splicing). (SRS p.3)

**Our Implementation:** The compulsory features are implemented. The excluded features are rejected in C Minor mode and listed in `--capabilities` `excluded:` (driver.c l.175-179). This overlaps with the CM-LANG/LEX/SYN items owned by other parts of this document.

**Implementation Details:** `lexer.l` (unsupported operators and literals), `parser.y` (`pointer_rest`, l.463), `semantic.c`.

**Source Files:** `compiler/src/driver.c`, `compiler/src/lexer.l`, `compiler/src/parser.y`, `compiler/src/semantic.c`

**Test Evidence:** `reg_capabilities_exclusions`, `neg_*` (36), `reg_kw_*`, `reg_ptr_decl`, srs_probe B.5: all PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C08 - Section 12 quality-minima table (p.8)

**SRS Requirement:** Minima table:
- 32 KiB valid input and 4,000 tokens
- 16 block and 16 expression nesting levels
- 32 functions and 6 parameters per function
- 64 locals per block
- 2,048-character lines
- at least 50 test cases
- 100 mutated or malformed inputs with a 5 s timeout
- Linux x86-64 SysV, offline (SRS p.8)

**Our Implementation:** The limits are defined as constants and reported in `--capabilities` (`max_input_bytes: 32768`, `max_tokens: 4000`, `max_block_nesting: 16`, `max_expr_nesting: 16`, `max_locals_per_block: 64`, `max_line_chars: 2048`, `max_functions: 32`, `max_params: 6`). There are boundary tests and a 100-input robustness corpus with `TIMEOUT = 5.0`. CM-NFR-002/003 own the numbered requirements.

**Implementation Details:** `tests/run_tests.py:test_boundaries` (l.143), `test_robustness_mutations` (l.115).

**Source Files:** `compiler/include/compiler.h` (CMINOR_MAX_*, l.33 ff.), `compiler/src/driver.c`, `tests/run_tests.py`

**Test Evidence:** `bound_nest16`, `bound_expr16`, `bound_fn32`, `bound_params6`, `bound_locals64`, `bound_tokens_ok`, `bound_longline` and `bound_32kib` PASS. All 100 `robust_*` PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C09 - Milestones M1-M6 exit evidence (p.9-10)

**SRS Requirement:** Milestone table, with student-owned exit evidence for each:
- **M1:** "Approved tool installation and versions, target validation, compiling a tiny backend-IL sample from Appendix C"
- **M2:** tokens, AST, grammar coverage, directive and comment diagnostics
- **M3:** symbol tables and checks
- **M4:** separate readable IR
- **M5:** IL to `.s` to `.o` to executable, correct return
- **M6:** tests, documentation, traceability, student walkthrough; optional optimizer separately. (SRS p.9-10)

**Our Implementation:** M2-M5 have evidence (`outputs/demo/`, the suites). For M1, tool versions and target validation are recorded (`dependency_versions.md`, `scripts/check_environment.sh`, `--capabilities`). However, this author found no evidence anywhere in `scripts/`, `tests/` or `docs/` that the Appendix C.2 (LLVM IR `define i32 @main() { ret i32 0 }`) smoke sample was compiled. For M6, tests, docs and traceability are done, the walkthrough is pending, and the optimizer is kept separate (C17 only).

**Implementation Details:** `scripts/check_environment.sh` prints the tool versions only.

**Source Files:** `scripts/check_environment.sh`, `docs/dependency_versions.md`, `outputs/demo/`, `docs/viva_guide.md`

**Test Evidence:** Suites as in the header. No artifact exists for the Appendix C smoke sample.

**Compliance Status:** PARTIALLY IMPLEMENTED

**Remaining Work:** Add an Appendix C.2 smoke step (`llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm smoke.ll`, then `gcc -c`, `gcc -no-pie`, run, exit 0) to `check_environment.sh` or `full_verify_linux.sh`, and archive its output. Hold the M6 walkthrough.

#### UNNUMBERED-C10 - Appendix A normative compulsory grammar (EBNF), complete implementation

**SRS Requirement:** "Appendix A Normative compulsory grammar (EBNF)" with productions `program`, `external`, `return_type`, `function_decl`, `function_def`, `prototype_params`, `prototype_param`, `definition_params`, `definition_param`, `local_decl`, `block`, `block_item`, `statement`, `expr_stmt`, `if_stmt`, `while_stmt`, `for_stmt`, `for_init`, `assignment_expr`, `logical_or`, `logical_and`, `equality`, `relational`, `additive`, `multiplicative`, `unary`, `primary`, `arg_list`, `identifier` and `integer_literal`. "Whitespace/comments can separate tokens but cannot change token identities. Lexical and semantic conditions in Sections 3-8 remain normative." (SRS p.10-11)

**Our Implementation:** Every Appendix A production has a counterpart in `compiler/src/parser.y`, as mapped below. The handwritten `parser_rd.c` (`parse_program` l.1082, `parse_external` l.338, `parse_block` l.1023, `parse_statement` l.971, `parse_assignment_expr` l.420, `parse_logical_or` l.447, `parse_unary` l.605, `parse_primary` l.625) implements the same grammar for Windows builds.

**Implementation Details:** Mapping from Appendix A productions to `parser.y` rules:
- `program` / `{external}`: `program` (l.262) and `external_list` (l.274)
- `external`: l.283 (`func_proto ;` | `func_def`)
- `return_type`: `type_spec` (l.304)
- `function_decl` / `function_def`: `func_proto` (l.309) / `func_def` (l.324)
- `prototype_params` / `definition_params`: a shared `param_list_opt` (l.347), `param_list` (l.367) and `param` (l.384: `int [ident]`). The definition-only "name required" rule is enforced in the `func_def` action ("parameter name required in function definition", SYNTAX_ERROR). The C23 empty list `()` is parsed only to report SYNTAX_ERROR "empty parameter list must be written as (void)".
- `local_decl`: l.431. Its extra `int *...` alternative (`pointer_rest`, l.463) exists only to emit UNSUPPORTED_FEATURE.
- `block` / `block_item`: l.398 / l.418
- `statement`: `stmt` (l.469), plus an `error ;` recovery alternative
- `if_stmt` (l.505; dangling else resolved with `%precedence TOK_RPAREN`/`TOK_ELSE`, `%expect 0`), `while_stmt` (l.530)
- `for_stmt` / `for_init`: l.559 with `for_init` (l.543), `for_cond_opt` (l.549) and `for_update_opt` (l.554)
- `return [expr] ;`: `return_stmt` (l.575); `expr_stmt` (l.596)
- Expression chain: `assignment_expr` (l.617, right recursion, so right-associative), then `logical_or_expr` (l.632), `logical_and_expr` (l.647), `equality_expr` (l.662), `relational_expr` (l.688), `additive_expr` (l.736) and `multiplicative_expr` (l.762). All of these are left-recursive, so left-associative.
- `unary_expr` (l.799: `+ - !`), `primary_expr` (l.833: literal | ident | call | `( expr )`), `arg_list_opt` / `arg_list` (l.877 / l.882)
- `identifier` and `integer_literal`: Flex rules in `lexer.l`

No production is missing. The only additions are diagnostic-only or error-recovery alternatives, none of which accepts extra syntax.

**Source Files:** `compiler/src/parser.y`, `compiler/src/parser_rd.c`, `compiler/src/lexer.l`, `docs/USER_GUIDE.md` (grammar section)

**Test Evidence:**
- `srs_conformance` CM-DEL-002 matches the guide against the 30 Appendix A productions.
- srs_probe 226/226, including "SYN f() prototype/definition" rejected and "STM-004 zero-arg call f()" accepted.
- `neg_n_emptypar` gives SYNTAX_ERROR.
- `reg_syn004_if_bare_decl` and `reg_syn004_while_bare_decl` PASS.
- Bison builds with `%expect 0` (0 warnings).
- Goldens 180/180.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C11 - Appendix A semantic guards, f(void)/f() convention, no comma operator

**SRS Requirement:** "Semantic guards: the left side of assignment denotes an identifier lvalue (optionally parenthesized); functions must be visible and have compatible definitions; no global declarations; exactly one int main(void); 0-6 parameters; every int function ends with an explicit top-level return expression. ... functions with zero arguments use f(void) for declarations/definitions and f() when CALLING. ... No comma operator is included." (SRS p.11)

**Our Implementation:** The guards are enforced in `semantic.c` and in the parser actions: the 6-parameter limit (parser.y `param_list` action), the empty-parameter-list rejection, and `main` signature, final-return and lvalue checks in `semantic.c`. A comma between expressions outside an `arg_list` is a syntax error.

**Implementation Details:** Owned in detail by CM-SEM, CM-EXP and CM-STM (other parts of this document).

**Source Files:** `compiler/src/semantic.c`, `compiler/src/parser.y`

**Test Evidence:** `neg_n_emptypar`, `neg_n_argc`, `neg_n_nofinal`, `neg_n_voidarg`, srs_probe "SEM main() C23 spelling" (rejected), B.5 cases, and `bound_params6`: all PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C12 - Appendix B acceptance examples (normative expected outcomes)

**SRS Requirement:** B.1-B.4 positive programs must give exit status 0. The B.5 negative and boundary table must produce the listed categories, including "Nonexistent backend executable: BACKEND_ERROR; preserve existing .s" and "File output directory unwritable: IO_ERROR; preserve existing .s". "location information must identify the real offending input." (SRS p.11-12)

**Our Implementation:** B.1-B.4 are in `examples/b1..b4` and run natively. All B.5 rows are probed verbatim in `scripts/srs_probe.py`, including the missing-llc (`CMINOR_LLC=/no/such/llc` and an empty PATH) and unwritable-directory cases, with `.s` preservation asserted.

**Implementation Details:** `scripts/srs_probe.py`, sections "Appendix B.1-B.4" and "B.5 negatives".

**Source Files:** `scripts/srs_probe.py`, `tests/cases_data.py` (`pos_b1..b4`), `examples/`

**Test Evidence:** srs_probe 226/226 (Linux). `e2e_pos_b1`..`e2e_pos_b4`, `backend_preserve_on_llc_fail` and `backend_bad_outdir` PASS.

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None.

#### UNNUMBERED-C13 - Appendix C tool recipes and driver behavior examples

**SRS Requirement:** C.1 LLVM path: `cminorcc --backend=llvm demo.cm --emit-backend-ir -o demo.ll`, then `llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm`, `gcc -c`, `gcc -no-pie`, run. The "Equivalent one-command student compile ... (the driver internally invokes llc)". C.5 driver examples (`--check`, the `--dump-*` flags, `--emit-backend-ir`, `--capabilities`). "The normal cminorcc output remains .s, never a .c file compiled by GCC/Clang." C.3/C.4 (QBE) apply only if QBE is selected. (SRS p.12-13)

**Our Implementation:** The one-command path and the stage flags are implemented and demonstrated (`outputs/demo/commands.log`). `--emit-backend-ir -o x.ll` writes the `.ll` file. The driver accepts options in any order, as in C.1. QBE recipes are not applicable because QBE is not selected.

**Implementation Details:** `driver.c:driver_parse_args` / `driver_run`; `backend.c`.

**Source Files:** `compiler/src/driver.c`, `compiler/src/backend.c`, `scripts/run_demo.sh`

**Test Evidence:** The demo PASS, `cli_*` (8) and `dump_*` (6) PASS, and EXT-005 spy (handed IR == `--emit-backend-ir`).

**Compliance Status:** FULLY IMPLEMENTED

**Remaining Work:** None. The C.2 smoke sample is tracked under C09.

## 6. Six Compiler Phases - Detailed Technical Explanation

All paths are relative to the repository root `c:\lab\CC-project`. Every file, function, rule and flag named here was checked against the source at the current commit (`c4a0650`, branch `feature/srs-c17-online-compiler`). Unless a section says "Extended C17", it describes the default **C Minor** mode (SRS v1.0).

**Build variants of the C Minor front end.** `compiler/Makefile` selects the front end with `USE_FLEX_BISON`:

| Build | Selection | Lexer | Parser | `--capabilities` reports |
|---|---|---|---|---|
| Linux reference (also the Docker runner image, `Dockerfile.runner`: `make -C compiler USE_FLEX_BISON=1`) | `USE_FLEX_BISON=1` (default when `OS != Windows_NT`); defines `CMINOR_USE_FLEX_BISON=1` | GNU Flex `compiler/src/lexer.l` → `generated/lex.yy.c` | GNU Bison `compiler/src/parser.y` → `generated/parser.tab.c/.h` | `frontend: flex+bison` |
| Windows native (MSYS2 MinGW, `scripts/full_verify.ps1` runs `mingw32-make -C compiler USE_FLEX_BISON=0`) | `USE_FLEX_BISON=0`; links `parser_bison_stubs.c` | handwritten `lexer_handwritten_tokenize()` in `compiler/src/lexer_support.c` | handwritten recursive descent in `compiler/src/parser_rd.c` | `frontend: handwritten-fallback` |

Both variants share the same AST (`compiler/include/ast.h`), semantic analysis, student IR, LLVM lowering and `llc` back end. The pipeline is driven by `compile_source()` in `compiler/src/compiler.c`, which stops at the `CompileStage` requested by `driver_run()` in `compiler/src/driver.c` (`STAGE_LEX`, `STAGE_PARSE`, `STAGE_SEMANTIC`, `STAGE_IR`, `STAGE_LLVM`, `STAGE_ASM`).

**Diagnostics.** Every phase reports into one `DiagnosticBag` (`compiler/include/diagnostics.h`, `compiler/src/diagnostics.c`). Each diagnostic has one of 14 stable categories (`DiagnosticCategory`): `LEXICAL_ERROR`, `SYNTAX_ERROR`, `NAME_ERROR`, `TYPE_ERROR`, `CALL_ERROR`, `RETURN_ERROR`, `CONTROL_FLOW_ERROR`, `UNSUPPORTED_FEATURE`, `UNSUPPORTED_PREPROCESSING_DIRECTIVE`, `UNSUPPORTED_LINE_SPLICING`, `IO_ERROR`, `BACKEND_ERROR`, `COMMAND_ERROR` and `LIMIT_ERROR`. `diag_print_one()` prints `path:line:col: error [CATEGORY]: message`, with an optional `note:` line for related locations. The driver's exit codes are `DRIVER_EXIT_OK=0`, `DRIVER_EXIT_ERROR=1` and `DRIVER_EXIT_USAGE=2` (`compiler/include/driver.h`).

**Extended C17 mode.** `--lang=c17` makes `driver_run()` call `c17_driver_run()` in `compiler/src/c17/c17_driver.c`. That function runs a separate pipeline: `c17_tokenize` → `c17_preprocess` → `c17_parse` → `c17_sema` → `c17_irgen` → `c17_ir_validate` → [`c17_optimize` when `--opt`/`-O1`] → `c17_lower_llvm` → `backend_llc_emit_asm`. It accepts up to 256 KiB of input (`C17_MAX_SOURCE_BYTES`) and rejects `.cm` files with `COMMAND_ERROR`.

---

### 6.1 Lexical Analysis

**Workflow.** `source_load()` (`compiler/src/source.c`) reads the file into memory and enforces the 32 KiB input limit (`CMINOR_MAX_SOURCE_BYTES`) and the 2048-character line limit (`CMINOR_MAX_LINE_CHARS`). Scanning then turns the byte buffer into tokens with 1-based line and column numbers. Lexical diagnostics are recorded as the scanner goes.

**Where it is implemented (Linux reference): `compiler/src/lexer.l`.**

| Rule group | Flex patterns | Action |
|---|---|---|
| Whitespace / newlines | `\n`, `{WS}` = `[ \t\v\f\r]+` | skipped; line/column advanced in `cm_user_action()` |
| Comments | `{LINE_COMMENT}` = `\/\/[^\n\r]*`, `{BLOCK_COMMENT}` | skipped; `cm_keep_line_start()` keeps "start of line" status so a `#` after a comment still counts as a directive (CM-LEX-005) |
| Unterminated block comment | `"/"\*([^*]\|\*+[^*/])*\*?` | `LEXICAL_ERROR` "unterminated block comment" |
| Line splicing | `"\\"[\r]?\n` | `UNSUPPORTED_LINE_SPLICING` |
| Preprocessing | `"#"`, `"%:"` | at line start: `UNSUPPORTED_PREPROCESSING_DIRECTIVE`, and the rest of the line is consumed; elsewhere: `LEXICAL_ERROR` "unexpected '#'" or "unexpected digraph '%:'" |
| Unsupported operators | `{UNSUPPORTED3}` (`<<= >>= += -= *= /= %= &= \|= ^=`), `{UNSUPPORTED2}` (`<< >> -> ++ --`), `"?"` | `UNSUPPORTED_FEATURE` |
| Keywords | `int void if else while for break continue return` | `TOK_INT` … `TOK_RETURN` |
| Operators / punctuation | `<= >= == != && \|\| + - * / % < > ! = ( ) { } ; ,` | `TOK_LE` … `TOK_COMMA` |
| Integer literals | `{DIGIT}+` | parsed with `strtoull`; a value above 2147483647 gives `UNSUPPORTED_FEATURE`, otherwise `TOK_INT_LIT` with `yylval.ival` set |
| Rejected literal forms | `0[xX]…`, `0[bB]…`, `0{DIGIT}+`, `{DIGIT}({DIGIT}\|[A-Za-z_.])*` | `UNSUPPORTED_FEATURE` (non-decimal, leading zero, malformed or suffixed). The malformed form still returns `TOK_INT_LIT 0`, so the parser does not add a follow-on syntax error |
| Arrays / bitwise / member | `"\|"`, `"&"\|"\|"\|"^"\|"~"`, `"."\|":"` | `UNSUPPORTED_FEATURE` with a specific message ("arrays are not supported in C Minor", "bitwise operators …") |
| Identifiers | `{IDENT}` = `[_a-zA-Z][_a-zA-Z0-9]*` | reserved C/C23 words (`cm_is_reserved_c23()`: `char`, `struct`, `sizeof`, `_Bool`, `nullptr`, …) give `UNSUPPORTED_FEATURE`; any other identifier gives `TOK_IDENT` with `yylval.sval` set |
| String / char literals | `'…'`, `"…"` | `UNSUPPORTED_FEATURE` |
| Anything else | `.` | `LEXICAL_ERROR`: "unsupported non-ASCII character" (byte > 127) or "unknown character" |

**Token types and source locations.** `TokenKind` (`compiler/include/token.h`) has 9 keyword kinds, `TOK_INT_LIT`, `TOK_IDENT`, 6 punctuation kinds, 15 operator kinds and `TOK_EOF`. A `Token` holds `kind`, `lexeme`, `line`, `col`, `end_col`, `path` and `int_value`.

`YY_USER_ACTION` calls `cm_user_action()`, which:
- records the start position (`cm_tok_line`, `cm_tok_col`) before it advances,
- fills Bison's `yylloc` (`first_line`, `first_column`, `last_line`, `last_column`).

The `RETURN_AT_LINE_START` macro counts returned tokens and reports `LIMIT_ERROR` "token count exceeds 4000" (`CMINOR_MAX_TOKENS`). `cm_lexer_bind()` resets all scanner state before each parse.

**Token dump path.** `--dump-tokens` makes `driver_run()` call `lexer_tokenize_all()` (`compiler/src/lexer_support.c`):
- In the Flex build, this calls `flex_lexer_tokenize_all()` (`compiler/src/flex_tokenize.c`). That function runs `yylex()` over `yy_scan_bytes()` and maps Bison token numbers to `TokenKind` with `map_bison_tok()`. The dump therefore comes from the same scanner the parser uses.
- `dump_tokens()` prints `line:col<TAB>KIND<TAB>lexeme`, where KIND is `INT_LIT <value>`, `IDENT <name>`, `token_kind_name()` (for example `TOK_INT`) or `EOF`.

**Windows handwritten equivalent.** `lexer_handwritten_tokenize()` in `compiler/src/lexer_support.c` uses the helpers `skip_ws_comments()`, `is_reserved_c23()`, `starts_with()`, `consume_n()` and `push_tok()`, and an `UNSUP_OPS[]` table. It produces the same `Token` array and the same main categories. There are two verified differences (see §9.4):
1. Its main loop is `while (!diag_has_errors(bag))`, so it **stops at the first lexical error**.
2. Single `[ ] & | ^ ~ . :` fall through to `LEXICAL_ERROR "unknown character"`, where Flex reports `UNSUPPORTED_FEATURE` with a specific message. A probe with the current `cminorcc.exe` on `a = 1 & 2;` printed `1:31: error [LEXICAL_ERROR]: unknown character`.

**Extended C17 lexer.** `c17_tokenize()` in `compiler/src/c17/c17_lex.c` produces preprocessing tokens (`CTok`). `c17_preprocess()` (`compiler/src/c17/c17_pp.c`) handles `#include` of the bundled headers in `compiler/src/c17/c17_headers.c` (declarations only; the real libc is linked), object-like and function-like macros (`#`, `##`, `__VA_ARGS__`), conditional inclusion and `#pragma once`. `c17_convert_tokens()` turns the result into C tokens. `c17_dump_tokens()` (`compiler/src/c17/c17_dump.c`) prints the same format as C Minor, so one backend parser reads both modes.

**Input / output.** Input is `SourceFile.buffer`. Output is a `Token[]` (dump path) or a token stream read on demand by `yyparse()` (Bison path).

**Frontend integration.** `analyzeSourceInner()` in `backend/src/services/compilerService.js` runs `cminorcc --dump-tokens <src>`. `parseTokens()` (`backend/src/compiler/parsers/tokens.js`) turns each line into `{index, line, column, kind, lexeme, int_value?}`. The result is stored in `job.tokens` and `job.stages.lexical = passed {tokenCount}`. `TokenViewer` (`frontend/src/features/tokens/TokenViewer.tsx`) shows `result.tokens` in the **Tokens** tab, with search and click-to-navigate to `line:col`.

**Test evidence (2026-12-15).**
- `tests/run_tests.py` `test_dumps()`: `dump_--dump-tokens` and `dump_tokens_flex_kinds`, both PASS.
- `test_negatives()`: 36/36 PASS, including `neg_n_include`, `neg_n_splice`, `neg_n_hex` and `neg_n_pct`.
- `test_robustness_mutations()`: 100/100 malformed inputs PASS.
- Boundaries: `bound_tokens_ok` and `bound_longline` PASS.
- Regressions: `reg_loc_lexer_token_start` and `reg_loc_crlf` PASS.
- Golden dumps: 36 `*.tokens.txt` in `tests/golden/cminor`, byte-identical.
- `backend/tests/parsers.test.js`: PASS.
- `scripts/srs_probe.py`: 226/226 PASS.

---

### 6.2 Syntax Analysis

**Workflow.** `compile_source()` calls `parse_file()` (`compiler/src/parser_rd.c`):
- In the Flex/Bison build it calls `parse_file_flex_bison()` (`compiler/src/parse_fb.c`). That function calls `parser_reset()`, `parser_bind_diagnostics()`, `parser_bind_source_path()` and `cm_lexer_bind()`, then `yy_scan_bytes()` and `yyparse()`. It takes ownership of the AST with `cm_parser_steal_program()`.
- In the handwritten build it tokenizes with `lexer_tokenize_all()` and then calls `parse_tokens()` → `parse_program()`.

**`compiler/src/parser.y` — Bison grammar.**

- **Declarations:** `%define parse.error verbose`, `%locations`, `%expect 0` (the build fails if any shift/reduce or reduce/reduce conflict appears). There is a `%union` of AST node types and bundle types from `compiler/include/parser_bundles.h` (`ParamBundle`, `BlockBundle`, `ExternalBundle`, `ExprBundle`, `ForInitVal`).
- **Tokens:** `%token <ival> TOK_INT_LIT`, `%token <sval> TOK_IDENT`, plus the keyword, punctuation and operator tokens listed in 6.1.
- **Precedence and associativity:** the grammar declares **no `%left`/`%right`**. Operator precedence comes from the layered nonterminals, from lowest to highest: `assignment_expr` → `logical_or_expr` → `logical_and_expr` → `equality_expr` → `relational_expr` → `additive_expr` → `multiplicative_expr` → `unary_expr` → `primary_expr`. Binary levels are left-recursive (for example `additive_expr : additive_expr TOK_PLUS multiplicative_expr`), so they are **left-associative**. `assignment_expr : logical_or_expr TOK_ASSIGN assignment_expr` is right-recursive, so assignment is **right-associative**. Unary `+ - !` are prefix-recursive in `unary_expr`.
- **Dangling else:** the only precedence declarations are `%precedence TOK_RPAREN` and `%precedence TOK_ELSE`, used with `%prec TOK_RPAREN` on the `if` rule that has no `else`. An `else` therefore binds to the nearest `if`.
- **Key nonterminals:** `program`, `external_list`, `external` (`func_proto TOK_SEMI` or `func_def`), `type_spec`, `func_proto`, `func_def`, `param_list_opt`, `param_list`, `param`, `block`, `block_items`, `block_item`, `local_decl`, `pointer_rest`, `stmt`, `if_stmt`, `while_stmt`, `for_init`, `for_cond_opt`, `for_update_opt`, `for_stmt`, `return_stmt`, `expr_stmt`, the expression chain above, `arg_list_opt`, `arg_list`.
- **Errors raised inside semantic actions:**
  - empty `()` parameter list → `SYNTAX_ERROR` "empty parameter list must be written as (void)";
  - unnamed parameter in a definition → `SYNTAX_ERROR`;
  - more than 6 parameters → `UNSUPPORTED_FEATURE`;
  - more than 6 call arguments → `CALL_ERROR`;
  - `int *p` (through `pointer_rest`) → `UNSUPPORTED_FEATURE` "pointer declarations are not supported".
- **Error detection and recovery:** `yyerror()` records `SYNTAX_ERROR` at `yylloc.first_line:first_column`. The single error production `stmt : error TOK_SEMI { yyerrok; … }` resumes at the next `;`, so later independent errors are also reported. A placeholder empty `STMT_EXPR` is built in place of the bad statement.
- **`%destructor`:** declared for `<sval>`, `<expr>`, `<stmt>`, `<block>`, `<local>`, `<func_decl>`, `<func_def>`, `<param>`, `<params>`, `<block_item>`, `<block_items>`, `<external>`, `<externals>`, `<args>` and `<for_init>`. It uses `ast_free_*`, `free_local_decl`, `free_block_bundle`, `free_param_bundle`, `free_external_bundle` and `free_expr_bundle`. `<program>` deliberately has no destructor because it is owned by `g_parse_program`. This is the fix from commit `972e128` ("Free discarded Bison values on syntax-error recovery"); after it, the ASan/UBSan run reported 0 leaks.
- **Generation:** the `compiler/Makefile` rule runs `bison -d -o generated/parser.tab.c src/parser.y` and `flex -o generated/lex.yy.c src/lexer.l`.

**AST construction (`compiler/include/ast.h`, `compiler/src/ast.c`).**
- Every node carries a `Span {path, start_line, start_col, end_line, end_col}`, built by `LOC_SPAN(@$)` → `span_between()`.
- Node kinds:
  - `ExternalKind {EXT_FUNC_DECL, EXT_FUNC_DEF}`
  - `BlockItemKind {BLOCK_LOCAL, BLOCK_STMT}`
  - `StmtKind {STMT_EXPR, STMT_IF, STMT_WHILE, STMT_FOR, STMT_BREAK, STMT_CONTINUE, STMT_RETURN, STMT_BLOCK}`
  - `ExprKind {EXPR_INT_LIT, EXPR_VAR, EXPR_UNARY, EXPR_BINARY, EXPR_ASSIGN, EXPR_CALL, EXPR_GROUP}`
  - `UnaryOp {UNARY_PLUS, UNARY_MINUS, UNARY_NOT}`
  - `BinaryOp {BIN_ADD … BIN_OR}` (13 operators)
  - `CmType {CM_TYPE_INT, CM_TYPE_VOID}`
- `ast_print_program()` writes the `--dump-ast` text, one node per indented line with an `@line:col` suffix (for example `FunctionDef int add(int a, int b) @1:1`).
- Memory is released with `ast_free_program` / `ast_free_external` / `ast_free_stmt` / `ast_free_expr`.

**Handwritten RD parser (`compiler/src/parser_rd.c`).**
- `parse_program` → `parse_external` → `parse_param_list`, `parse_block`, `parse_local_decl`, `parse_statement` (`parse_if_stmt`, `parse_while_stmt`, `parse_for_stmt`, `parse_return_stmt`, `parse_expr_stmt`).
- Expressions follow the same precedence ladder: `parse_assignment_expr` → `parse_logical_or` → `parse_logical_and` → `parse_equality` → `parse_relational` → `parse_additive` → `parse_multiplicative` → `parse_unary` → `parse_primary`.
- Recovery uses `synchronize_stmt()` (skips to `;` or a statement keyword / `}` / `int`) and `synchronize_external()`.
- `CMINOR_WEAK` stubs (`yyparse`, `parser_reset`, …) are overridden when `parser.tab.o` is linked.

**Extended C17.** `c17_parse()` (`compiler/src/c17/c17_parse.c`) is a recursive-descent parser for the supported C17 subset. It tracks scopes during parsing so typedef names are recognised, and leaves errors about meaning to the semantic phase. `c17_dump_ast()` prints the same indented `@line:col` format.

**Frontend integration.** The backend runs `--dump-ast`. `backend/src/compiler/parsers/ast.js` turns the indented text into a tree with stable ids and spans, stored in `job.ast` and `stages.syntax`. `AstViewer` (`frontend/src/features/ast/AstViewer.tsx`, lazy-loaded) renders it in the **AST** tab; clicking a node moves the editor to its `line:col`.

**Test evidence.**
- `dump_--dump-ast` PASS.
- 36 golden `*.ast.txt` files byte-identical.
- Negatives covering syntax: 36/36 PASS.
- Malformed corpus: 100/100 PASS (each exits 1 with a categorised diagnostic and does not crash).
- `bound_nest16` and `bound_expr16` PASS.
- ASan/UBSan (Ubuntu 24.04, gcc 13): 0 memory errors, 0 UB, 0 leaks after the `%destructor` fix (`run_tests` 303/303 at that time, `srs_probe` 226/226, 2293-run dump sweep).
- `scripts/srs_conformance_checks.py` CM-DEL-002 checks SRS Appendix A (30 productions) against the user guide.

---

### 6.3 Semantic Analysis

**Entry point.** `semantic_analyze()` (`compiler/src/semantic.c`) creates a `SemanticContext`, opens a `SCOPE_FILE` scope and runs two passes over the AST.

1. **`pass_collect_externals()`** calls `declare_function()` for every prototype and definition, in source order. This lets calls go to functions declared earlier and supports mutual recursion through prototypes. It reports:
   - more than 6 parameters (`UNSUPPORTED_FEATURE`);
   - "redefinition of function" (`NAME_ERROR`, with a related note);
   - "conflicting declarations of function" (`TYPE_ERROR`);
   - more than 32 functions (`CMINOR_MAX_FUNCTIONS`, checked in `register_function()`);
   - a missing `main` — "program must define exactly one int main(void)" (`NAME_ERROR`);
   - a wrong `main` signature — "main must be declared as int main(void)" (`TYPE_ERROR`);
   - "function '%s' declared but not defined" (`NAME_ERROR`).
2. **`analyze_function()`** runs for each `EXT_FUNC_DEF`, but only if pass 1 found no errors. It:
   - pushes a `SCOPE_FUNCTION` scope and declares the parameters (`SYMBOL_PARAM`; a duplicate gives "redefinition of parameter");
   - walks the body with `analyze_block()` → `analyze_stmt()` / `analyze_local()` / `analyze_expr()`;
   - applies the final-return rule.

**Symbol table and scopes.**
- `compiler/include/symbol_table.h`: `Symbol {name, kind (SYMBOL_FUNCTION | SYMBOL_PARAM | SYMBOL_LOCAL), return_type, param_count, is_void_params, defined, line, col, scope_id, unique_id, ast_node}`.
- `compiler/src/scope.c`: `ScopeStack` of `Scope {SCOPE_FILE | SCOPE_FUNCTION | SCOPE_BLOCK}` with `scope_push`, `scope_pop`, `scope_lookup` (walks parent scopes, which gives block shadowing) and `scope_lookup_current` / `scope_declare` (which return the conflicting symbol).
- `scope_pop_keep_syms()` keeps every symbol in `ctx->all_symbols`, so `--dump-symbols` can list all of them.

**Checks performed (function → category).**

| Check | Where | Category |
|---|---|---|
| Undeclared identifier | `analyze_expr` `EXPR_VAR` | `NAME_ERROR` |
| Function used as a value | `analyze_expr` `EXPR_VAR` | `TYPE_ERROR` |
| `void` value used as an operand, argument, assignment value or initializer | `require_int()`; `analyze_local` ("cannot initialize variable with void expression") | `TYPE_ERROR` |
| Assignment target must be a modifiable int variable | `is_modifiable_lvalue()` in `EXPR_ASSIGN` | `TYPE_ERROR` |
| Call to undeclared function | `EXPR_CALL` | `NAME_ERROR` |
| Call before declaration ("add a prototype above") | `EXPR_CALL` (compares `first_external` with `current_external`) | `NAME_ERROR` + note |
| Argument count mismatch | `EXPR_CALL` | `CALL_ERROR` |
| Redeclaration in the same block | `analyze_local` | `NAME_ERROR` + related note |
| More than 64 locals per block / block nesting > 16 / expression nesting > 16 | `analyze_local`, `analyze_stmt`/`analyze_block`, `analyze_expr` | `LIMIT_ERROR` |
| `break` / `continue` outside a loop | `analyze_stmt` | `CONTROL_FLOW_ERROR` |
| `void` function returning a value / `int` function `return;` | `analyze_return()` | `RETURN_ERROR` |
| **Final-return rule:** an `int` function must end with a top-level `return <expr>;` | `has_final_return()` checked in `analyze_function()` | `RETURN_ERROR` "int function '%s' must end with a top-level return <expr>;" |

The pass also annotates the AST in place: it sets `expr->inferred_type`, `expr->is_lvalue` and `expr->resolved_symbol`.

**Dump.** `--dump-symbols` (or `--check`) stops at `STAGE_SEMANTIC`. `semantic_dump_symbols()` prints `# Symbols` followed by lines such as `function int add(int, int) scope=0 defined=true @1:1`, `param int a scope=1 @1:9` and `local int s scope=2 @3:7`.

**Extended C17.** `c17_sema()` (`compiler/src/c17/c17_sema.c`) computes C17 expression types (6.3 conversions, 6.5 operators), folds `sizeof` and integer constant expressions, resolves struct/union members, and checks lvalues, `const`, call arity and argument types, return forms, `break`/`continue`/`case` placement, `goto` labels and the signature of `main`. It uses the type system in `compiler/src/c17/c17_type.c`. `c17_dump_symbols()` adds the kinds `global`, `typedef`, `enumconst`, `struct`, `union` and `enum`.

**Frontend integration.** `parseSymbols()` (`backend/src/compiler/parsers/symbols.js`, regex `SYM_RE` covers both modes) builds `job.symbols`, shown by `SymbolViewer` (`frontend/src/features/symbols/SymbolViewer.tsx`) in the **Symbols** tab.

The backend decides which stage failed from real compiler runs. `failByStageDumps()` re-runs `--dump-tokens` and `--dump-ast`:
- `--dump-tokens` fails → lexical error;
- `--dump-tokens` passes, `--dump-ast` fails → syntax error;
- both pass → semantic error.

It does not guess from the category, because `UNSUPPORTED_FEATURE` can come from any front-end phase.

**Test evidence.**
- 36/36 negatives cover each category (`NAME`/`TYPE`/`CALL`/`RETURN`/`CONTROL_FLOW`).
- Boundaries `bound_fn32`, `bound_params6` and `bound_locals64` PASS.
- 39 `reg_*` regressions PASS (for example `reg_loc_name` and `reg_loc_undeclared`).
- 36 golden `*.symbols.txt` byte-identical.
- `srs_conformance` CM-SEM-007 PASS: 8 programs that need no proof are accepted; 4 violations of the bounded rules are rejected with `RETURN_ERROR`.
- C17: 32 `c17_neg_*` PASS.

---

### 6.4 Intermediate Code Generation

**Student IR model (`compiler/include/ir.h`).**
- `IRModule` → `IRFunction {name, return_type, params, locals, blocks}` → `IRBlock {label, instrs}` → `IRInstr`.
- `IRInstrKind` has 9 kinds: `IR_INSTR_ALLOC`, `IR_INSTR_STORE`, `IR_INSTR_LOAD`, `IR_INSTR_BINOP` (ops `add sub mul sdiv srem slt sle sgt sge eq ne and or`), `IR_INSTR_UNARY` (`pos neg not`), `IR_INSTR_CALL`, `IR_INSTR_JMP`, `IR_INSTR_BR`, `IR_INSTR_RET`.
- `IRValueKind {IR_VAL_CONST, IR_VAL_TEMP, IR_VAL_LOCAL}`.

**AST → IR (`compiler/src/ir_builder.c`).**
- `generate_ir()` calls `gen_function()` for each definition, which then walks the body with `gen_block()` → `gen_stmt()` / `gen_expr()`.
- **Temporaries:** `new_temp()` creates `t1, t2, …`.
- **Locals:** `new_local()` and `slot_for_key()` create unique slots `name.N`; parameters become `name.pN`.
- **Entry block:** `start_block(&b, "entry")` emits `alloca %x.pN` and then `store argI -> %x.pN` for each parameter.
- **Labels:** `new_label()` creates `if.then/if.else/if.join`, `while.cond/while.body/while.end` and `for.cond/for.body/for.step/for.end`. Short-circuit `&&`/`||` uses `gen_short_circuit()` with `sc.rhs/sc.join/sc.false/sc.true`. `push_loop()`/`pop_loop()` track the `break`/`continue` targets.
- **Dead code:** code after a terminator is placed in a fresh `deadN` block by `ensure_open()`.
- **Missing final return:** if the last block is not sealed, `gen_function()` appends `ret void` or `ret 0`.

**IR validation.** `ir_validate()` → `ir_validate_function()` (`compiler/src/ir.c`) checks:
- block labels are unique and every branch target is defined;
- terminators appear only at the end of a block;
- each temporary is defined exactly once and before use;
- locals are allocated before any load or store;
- every operator is known;
- calls go to known functions with matching arity and result;
- return forms match the function type.

`compile_source()` runs it before every later stage. A failure is reported as `internal error: invalid student IR (...)`.

**Dump.** `--dump-ir` calls `ir_dump()` (`compiler/src/ir_printer.c`), which prints `# C Minor Student IR` followed by `func int @name(params) {`, `locals:`, the labelled blocks and `}`. Example from the current build:

```
func int @main(void) {
  locals: s.1
entry:
  alloca %s.1
  store 0 -> %s.1
  t1 = call @add(2, 3)
  t2 = sgt t1, 4
  br t2, if.then1, if.join3
if.then1:
  store 1 -> %s.1
  jmp if.join3
if.join3:
  t3 = load %s.1
  ret t3
}
```

**CFG construction.** `cminorcc` has no separate CFG module. The basic blocks and the explicit `jmp`/`br`/`ret` instructions in the student IR already define the graph. The Studio derives the edges in `parseStudentIr()` (`backend/src/compiler/parsers/ir.js`) from the `--dump-ir` text:
- `jmp L` gives an `unconditional` edge;
- `br c, A, B` gives `true` and `false` edges;
- a block without a terminator gets a `fallthrough` edge to the next block. This is a defensive case; the builder normally seals every block.

The result is `job.cfg = [{function, blocks, edges}]`.

**Student IR vs LLVM IR.**

| | Student IR | LLVM IR |
|---|---|---|
| Typing | untyped `int` only | explicit `i32` / `i1` / `ptr` types |
| Variables | named locals (`%s.1`) | `alloca`'d slots (`%loc_s_1`) |
| Comparisons | yield `int` 0/1 | `icmp` + `zext` |
| Branches | `br` takes an `int` | `br` takes an `i1` (`icmp ne … 0` inserted) |

The student IR is the course artifact and does not depend on LLVM. LLVM IR is only the input to `llc`.

**Extended C17.** `c17_irgen()` (`compiler/src/c17/c17_ir.c`) produces a typed student IR (`IROp`: `I_ALLOCA`, `I_LOAD`, `I_STORE`, `I_BIN`, `I_CMP`, `I_CAST`, `I_FNEG`, `I_PTRADD`, `I_CALL`, `I_MEMCPY`, `I_MEMSET`, `I_JMP`, `I_BR`, `I_RET`, `I_UNREACHABLE`). It is validated by `c17_ir_validate()` and printed by `c17_ir_dump()`.

**Frontend integration.** `job.studentIr = {text, functions, instructions}`. `IrViewer` (`frontend/src/features/ir/IrViewer.tsx`) shows the **Student IR** tab. `CfgViewer` (`frontend/src/features/cfg/CfgViewer.tsx`, `@xyflow/react`) draws `job.cfg` in the **CFG** tab.

**Test evidence.**
- `dump_--dump-ir` PASS.
- `ir_validate_unit` PASS: `tests/unit/ir_validate_test.c` is linked with `compiler/src/ir.c` and feeds it hand-built malformed IR.
- 36 golden `*.ir.txt` byte-identical.
- `backend/tests/parsers.test.js` checks that CFG `true` and `unconditional` edges are produced.
- Native end-to-end runs: 37/37 PASS.

---

### 6.5 Code Optimization

**C Minor: no optimizer, by SRS design.** `driver_run()` rejects `--opt`, `-O1` and `--dump-opt-ir` unless `--lang=c17` is given. The current build prints `error [COMMAND_ERROR]: --opt/-O1/--dump-opt-ir require --lang=c17; optimization is not part of the C Minor SRS baseline` and exits with code 2. `--capabilities` reports `c17-optimizer (--opt/-O1/--dump-opt-ir, --lang=c17 only)` as an optional extension.

**LLVM optimization is not used.** `backend_llc_emit_asm()` always passes `-O0` to `llc`, and no source file invokes `opt`. The only use of LLVM's `opt` anywhere in the repository is in the test harness: `tests/run_tests.py` `test_codegen()` runs `opt -passes=verify -disable-output` as a verifier only. `srs_conformance` EXT-005 PASS confirms with an llc spy that the argv is exactly `['-O0', '-mtriple=x86_64-pc-linux-gnu', '-march=x86-64', '-filetype=asm']` and that the IR handed to llc equals `--emit-backend-ir`.

**Extended C17 student optimizer (`compiler/src/c17/c17_opt.c`, `c17_opt.h`).**
- `c17_optimize()` runs `optimize_fn()` on every function, iterating to a fixpoint for at most `C17_OPT_MAX_ITERS` = 16 rounds.
- Each round runs: `analyze_slots()` → `local_block()` on every block → `drop_unreachable()` → `rewrite_operands()` → `dce()` → `dead_slots()`.

| Pass (stat field) | Implemented in |
|---|---|
| Constant folding (`const_fold`) | `fold_bin()`, `fold_cmp()`, `fold_cast()`, `fold_fneg()` called from `local_block()` |
| Constant propagation (`const_prop`) | `resolve()`/`rewrite()`; store→load forwarding for non-address-taken scalar locals inside one block (`Slot.known`, `analyze_slots()`) |
| Copy propagation (`copy_prop`) | `replace_dest()` / `rewrite_operands()` |
| Local CSE (`cse`) | `same_expr()` for `pure_op()`s (`I_BIN`, `I_CMP`, `I_CAST`, `I_FNEG`, `I_PTRADD`) in `local_block()` |
| Strength reduction (`strength_red`) | `simplify_bin()` with `log2_exact()`: `mul x,2^k`→`shl`, `udiv`→`lshr`, `urem`→`and`. Signed `sdiv`/`srem` are never rewritten |
| Algebraic simplification (`algebraic`) | `simplify_bin()`: integer identities only (`x+0`, `x*1`, `x*0`, …) |
| Dead code / dead store / dead alloca (`dce`, `dead_stores`, `dead_allocas`) | `dce()` (uses `removable_if_unused()`, `count_use()`), `dead_slots()` |
| Branch folding / unreachable blocks (`branches_folded`, `unreachable_blocks`) | constant `br` → `jmp` in `local_block()`; `drop_unreachable()` |

**Safety rules (from the file header).** Integer arithmetic wraps at the operand width. The optimizer never folds division or remainder by zero, `INT_MIN/-1`, shifts by at least the width, `frem`, out-of-range float→int casts or non-finite results. It never simplifies floating-point algebra, and never deletes a division that might trap.

After optimizing, `c17_driver_run()` runs `c17_ir_validate()` again. `--dump-opt-ir` prints `c17_opt_stats_print()` (`# pass <name>: N`, `# instructions: A -> B`, `# iterations: N`) followed by the IR. Example from the current build: `int x = 2 * 8; return x + 0;` reduces from 6 instructions to 1 (`ret i32 16`).

**Studio behaviour.**
- For C17 only, `analyzeSourceInner()` also runs `--dump-opt-ir` and stores `job.optimizedIr = {text, functions, instructions, stats}`, with the stats parsed by `parseOptStats()`.
- **The executable is always built without `--opt`.** `buildBackend()` invokes `--emit-backend-ir src -o output.ll` and `src -o output.s` with no optimization flag. The **Optimized IR** tab is a side-by-side view, and the program that runs is the unoptimized build.
- `OptimizedIrViewer` (`frontend/src/features/ir/OptimizedIrViewer.tsx`, helpers in `frontend/src/utils/optIr.ts`) shows the before/after IR and the per-pass counts.
- In C Minor mode the tab shows the constant `CMINOR_NO_OPT_MESSAGE` ("Optimization is not part of the C Minor SRS baseline."). This is a static explanatory message, not simulated output; the backend returns `optimizedIr: null` for C Minor.

**Test evidence.**
- `tests/run_c17_tests.py` 383/383 PASS:
  - 165 positive programs, run plain;
  - 32 negatives;
  - the 165 positives re-run with `--opt` (`run-O1`), requiring identical stdout and exit code;
  - 7 `tests/c17/opt/*.c` run plain (`opt-run`) and with `--opt` (`opt-run-O1`);
  - 7 `opt-ir` checks (`.check` files with `contains`/`absent` rules, plus "optimized IR must not grow").
- `backend/tests/optimizer.test.js` (stat parsing; with a binary present, the real compiler folds the example to `ret i32 16` and C Minor `--dump-opt-ir` is rejected).
- `backend/tests/api.integration.test.js` "analyze returns optimized IR for C17 only".
- `frontend/src/utils/optIr.test.ts` PASS.

---

### 6.6 Target Code Generation

**LLVM IR lowering (`compiler/src/llvm_lowering.c`).**
- `lower_ir_to_llvm()` writes `; Generated by cminorcc`, `source_filename = "cminor"` (fixed, so the `.s` output is deterministic — CM-NFR-004) and `target triple = "<CMINOR_TARGET_TRIPLE>"`. The triple is `x86_64-pc-linux-gnu`, or `x86_64-w64-windows-gnu` when built with `_WIN32` (`compiler/include/compiler.h`).
- **No `target datalayout` line is emitted;** `llc` derives the layout from `-mtriple`.
- `lower_function()` emits `define i32|void @name(i32 %argN…)` and maps each instruction:

| Student IR | LLVM IR |
|---|---|
| `alloca` | `%loc_X = alloca i32, align 4` |
| `store` / `load` | `store i32` / `%t_X = load i32` |
| `add/sub/mul/sdiv/srem/and/or` | the same LLVM instruction |
| comparisons | `icmp <op>` + `zext i1 to i32` |
| `neg` | `sub i32 0, v` |
| `pos` | `add i32 v, 0` |
| `not` | `icmp eq v, 0` + `zext` |
| `br` | `%brcondN = icmp ne i32 c, 0` + `br i1` |
| `jmp` | `br label` |
| `call` | `call i32\|void @f(...)` |

- `mangle_dup()` makes labels and names LLVM-safe (`.` → `_`).
- A block without a terminator gets `ret void` / `ret i32 0`.

**LLVM verification.** The compiler has no built-in verifier pass; `llc` parses and verifies its input and fails with a non-zero exit on malformed IR. Separately, `tests/run_tests.py` test `llvm_ir_verifier_all_positive` passes all 36 positive programs through `opt -passes=verify` (2026-12-15: "36/36 verified").

**Assembly (`compiler/src/backend.c`).** `backend_llc_emit_asm()`:
1. locates `llc` from `$CMINOR_LLC`, then `llc` on `PATH`, then `llc19`, then `/usr/lib/llvm19/bin/llc` or `/usr/lib/llvm-19/bin/llc` (the runner image puts `/usr/lib/llvm20/bin` on `PATH`; evidence shows `LLVM version 20.1.8`);
2. writes the IR to a unique temp `.ll` (`mkstemps`, or `GetTempFileNameA` on Windows);
3. runs `llc -O0 -mtriple=<triple> -march=x86-64 -filetype=asm in.ll -o tmp.s` through `process_run()` (`compiler/src/process.c`, argv arrays, no shell);
4. copies the output to `<out>.s.tmp` and atomically `rename()`s / `MoveFileExA()`s it into place.

On any failure it reports `BACKEND_ERROR` (or `IO_ERROR`) and restores the previous `.s` file, so a partial `.s` never remains (CM-CG-007). `--backend=qbe` is a recognised name but reports `BACKEND_ERROR` "QBE backend not implemented in this baseline".

**Object, link, executable.** `cminorcc` stops at `.s`. Assembling and linking are done by the Studio backend (`buildBackend()` in `backend/src/services/compilerService.js`) or by the demo/test scripts, never on C source:
- **object:** `cc -c output.s -o output.o`;
- **link:** `cc -no-pie output.o -o program` (`program.exe` for native Windows), plus `-lm` for C17 only;
- `cc` is `gcc` inside the Docker runner (`DockerExecutor.cc`), the `cc` tool of the runner agent (`RemoteExecutor.cc`), or `config.gccPath` locally (`gcc`, or `clang` on Windows because GNU `as` cannot assemble LLVM's Windows SEH directives).

`srs_probe` EXT-006 PASS: "compiler never invokes gcc/clang on source".

**Running in the sandbox.** `DockerExecutor.runProgram()` (`backend/src/compiler/sandbox.js`) runs `docker exec -i -e CMRUN_WRITABLE=/tmp -e CMRUN_WRITE_DEVS=1 cminor-job-<id> cmrun <timeoutMs> /job/.cmrun-<hex> ./program` (`buildDockerExecProgramArgs()`).

The job container comes from `buildDockerRunArgs()`: `--network none`, `--memory 256m --memory-swap 256m`, `--cpus 1`, `--pids-limit 64`, `--read-only`, `--tmpfs /tmp:size=64m`, `--cap-drop ALL`, `--security-opt no-new-privileges`, `--user 10001:10001`, the job directory as the only mount, and `sleep <ttl>`.

`cmrun` (`scripts/sandbox/cmrun.c`) forks the program into its own process group and applies:
- `RLIMIT_CPU` (timeout/1000+1 s), `RLIMIT_FSIZE` 16 MiB and `RLIMIT_CORE` 0;
- optional `RLIMIT_AS` and `RLIMIT_NPROC` from `CMRUN_AS_MB` / `CMRUN_NPROC`;
- a Landlock write restriction to `CMRUN_WRITABLE`. If Landlock is unavailable the run is refused, not started without the restriction.

On wall-clock timeout `cmrun` kills the whole group with SIGKILL. It writes exactly one status line: `exit N`, `signal N`, `timeout` or `error …`.

**stdout/stderr/exit capture and normalisation.**
- `runProcess()` (`backend/src/compiler/processAdapter.js`) captures stdout and stderr up to `RUN_MAX_OUTPUT_BYTES` (64 KiB), setting `truncated` when it cuts output, and kills the process with SIGKILL on timeout.
- `applyCmrunStatus()` maps the status line to `exitCode` or a named `signal`, using `SIGNAL_NAMES`. This lets the Studio tell `return 139` apart from a real SIGSEGV.
- For the native Windows local executor, `normalizeNativeExit()` maps NTSTATUS codes (`0xC0000005`→SIGSEGV, `0xC0000094`→SIGFPE, …) to signals and other codes to `& 0xff`; the raw value is kept as `nativeExitCode`.
- `runSource()` records `job.execution = {exitCode, signal, timedOut, cancelled, truncated, durationMs, nativeExitCode, stdout, stderr, stdinBytes, sandbox, limits, outcome}` and sets the job status to `ok`, `run_timeout`, `run_error` or `cancelled`. A non-zero program exit counts as a valid result, not a failure.

**Frontend integration.** `job.llvmIr` (from `output.ll`) and `job.assembly` (from `output.s`) are shown by `CodeArtifactViewer` (`frontend/src/features/ir/CodeArtifactViewer.tsx`) in the **LLVM IR** and **Assembly** tabs, with download through `GET /api/compiler/artifacts/:jobId/:type`. `ExecutionPanel` (`frontend/src/features/execution/ExecutionPanel.tsx`) shows `result.execution`, `result.timings` and `result.languageNotes`.

**Test evidence.**
- 36 golden `*.ll` byte-identical.
- `asm_deterministic` PASS.
- `backend_preserve_on_llc_fail` and `backend_bad_outdir` PASS.
- `cli_bad_backend` PASS.
- Native end-to-end: 37/37 PASS (including `e2e_cg_long_identifiers`).
- Linux demo (`scripts/linux_demo.sh`): exit 0.
- Windows: `cminor_native_run` (cminorcc → .s → clang -c/link → exe exit 0) and `c17_native_run` (`"3 4"` → `Sum = 7`) PASS.
- `backend/tests/sandbox.test.js` and `runner.test.js` (argv builders, cmrun status mapping, BOM stripping) PASS.
- API: feature test 96/96, stress 32/32, 0 leftover `cminor-job-*` containers.
- Live Studio sweep: sandbox probes contained.

---

## 7. End-to-End Compiler Architecture

The system has three layers:

1. **`cminorcc`**, a standalone C11 CLI. It owns every translation phase from source text to x86-64 assembly. For C Minor it never calls a C compiler, and it uses `llc -O0` only to turn its own LLVM IR into assembly.
2. **The Express backend** (`backend/src`), which runs `cminorcc`, the assembler/linker and the user program inside an executor. It turns the compiler's text dumps into JSON.
3. **The React/Vite frontend** (`frontend/src`), which displays that JSON.

The C Minor and Extended C17 pipelines share the driver, the diagnostics format, the back end (`backend_llc_emit_asm()`) and the Studio integration. Only C17 has an optional optimizer between IR validation and LLVM lowering, and the Studio uses it only for display.

```mermaid
flowchart TD
    U["User: Monaco editor<br/>frontend/src/features/editor/SourceEditor.tsx"] -->|"POST /api/compiler/analyze | compile | run<br/>{source, lang, stdin}"| API["Express routes<br/>backend/src/routes/compiler.js<br/>controllers/compilerController.js"]
    API --> SVC["compilerService.js<br/>withJob / withConcurrency<br/>validateSource / validateStdin"]
    SVC --> EX{"createExecutor()<br/>sandbox.js"}
    EX -->|docker| DK["DockerExecutor<br/>per-job container cminor-job-ID"]
    EX -->|remote| RM["RemoteExecutor<br/>runner_agent.mjs sidecar"]
    EX -->|local| LC["LocalExecutor<br/>host toolchain"]

    subgraph CC["cminorcc (compiler/)"]
        SRC["source_load()<br/>32 KiB / 2048 chars/line"] --> LEX["Lexical analysis<br/>lexer.l (Flex) or lexer_handwritten_tokenize()"]
        LEX --> PAR["Syntax analysis<br/>parser.y (Bison) or parser_rd.c -> AST (ast.h)"]
        PAR --> SEM["Semantic analysis<br/>semantic_analyze(): scopes, symbols, types, final-return rule"]
        SEM --> IRG["Student IR<br/>generate_ir() + ir_validate()"]
        IRG -->|"--lang=c17 --opt only"| OPT["C17 optimizer<br/>c17_optimize() + c17_ir_validate()"]
        IRG --> LOW["LLVM IR text<br/>lower_ir_to_llvm() / c17_lower_llvm()"]
        OPT --> LOW
        LOW --> LLC["backend_llc_emit_asm()<br/>llc -O0 -mtriple -march=x86-64 -filetype=asm"]
        LLC --> ASM["output.s"]
    end

    DK --> CC
    RM --> CC
    LC --> CC
    ASM --> OBJ["cc -c output.s -o output.o<br/>(gcc in sandbox; clang on native Windows)"]
    OBJ --> LNK["cc -no-pie output.o -o program<br/>(+ -lm for C17 only)"]
    LNK --> RUN["cmrun supervisor<br/>rlimits + Landlock + process-group SIGKILL<br/>status: exit N / signal N / timeout"]
    RUN --> RES["job.execution: stdout, stderr, exitCode, signal, timedOut, truncated"]

    CC -.->|"--dump-tokens / --dump-ast / --dump-symbols / --dump-ir / --dump-opt-ir / stderr diagnostics"| PARSE["backend/src/compiler/parsers/<br/>tokens.js, ast.js, symbols.js, ir.js (+CFG), diagnostics.js"]
    PARSE --> JOB["publicJobView(job)"]
    RES --> JOB
    JOB -->|JSON| UI["WorkspacePage.tsx<br/>PipelineBar + tabs: Tokens, AST, Symbols, Student IR,<br/>Optimized IR, CFG, LLVM IR, Assembly, Execution + DiagnosticsPanel"]
```

**How data moves through one Run request.** `runSource()` → `analyzeSourceInner()` runs `cminorcc` once per view: `--check`, `--dump-tokens`, `--dump-ast`, `--dump-symbols`, `--dump-ir`, and for C17 also `--dump-opt-ir`. Every invocation compiles the same `input.cm`/`input.c` in the job directory, so each view comes from a real run, not a cached or synthetic artifact. Next, `buildBackend()` runs `--emit-backend-ir … -o output.ll`, then `cminorcc input -o output.s`, then the assemble and link commands. Finally `ctx.ex.runProgram()` runs the executable. Stage records (`pending/running/passed/failed/skipped`) and timings (`frontendMs`, `llvmMs`, `assemblyMs`, `objectMs`, `linkMs`, `runMs`, `totalMs`) are attached to the job.

---

## 8. Frontend and Backend Integration

### 8.1 API endpoints (`backend/src/routes/compiler.js`, mounted under `/api` in `backend/src/app.js`)

| Method & path | Controller → service | Purpose |
|---|---|---|
| `GET /api/health` | `health` → `getToolchainHealth()` | probes `cminorcc --version`, `llc --version`, `gcc --version` (or a fresh sandbox container); returns 503 if unhealthy |
| `GET /api/compiler/capabilities?lang=` | `capabilities` → `getCapabilities()` | real `cminorcc [--lang=c17] --capabilities`, parsed into `fields`; plus executor info and `languageNotes` |
| `GET /api/compiler/examples` | `examples` → `listExamples()` | `EXAMPLE_META` (16 C Minor) + `C17_EXAMPLE_META` mapped to files in `examples/` |
| `GET /api/compiler/examples/:id` | `exampleById` → `getExample()` | example source, with a path-traversal guard |
| `POST /api/compiler/check` | `check` → `checkSource()` | `--check` only; failing stage attributed by `failByStageDumps()` |
| `POST /api/compiler/analyze` | `analyze` → `analyzeSource()` | front end + all dumps (tokens/AST/symbols/IR/CFG, C17 optimized IR) |
| `POST /api/compiler/compile` | `compile` → `compileSource()` | analyze + LLVM IR + `.s` + object + executable |
| `POST /api/compiler/run` | `run` → `runSource()` | compile + sandboxed execution with stdin; a client disconnect cancels only this job (`attachRequestCancel`, `processTracker.js`) |
| `GET /api/compiler/artifacts/:jobId/:type` | `artifact` → `getArtifact()` | `source`, `llvm_ir`, `assembly`, `object`, `executable`; TTL 5 min (410 when expired) |
| `GET /api/compiler/tests/summary` | `testsSummary` → `getTestsSummary()` | reads recorded files in `outputs/verification/` (not a live re-run) |

### 8.2 Request flow, executors and limits

**Request flow.**
1. `helmet`, then `cors` (allow-list `CORS_ORIGIN`), `morgan`, `express.json` (body limit derived from the source and stdin limits) and `express-rate-limit` (120 requests / 60 s).
2. The controller runs `requireSource()` / `validateLang()` / `validateStdin()`.
3. `withJob()`: `validateSource()` (non-empty; 32 KiB for C Minor or 256 KiB for C17, else 413 `SOURCE_TOO_LARGE`), then `withConcurrency()` (4 active jobs, queue of 16, else 503 `QUEUE_FULL`).
4. Per-job directory and `writeJobSource()` (`input.cm` or `input.c`), then `jobContext()` → `createExecutor()`.
5. Phase functions, then `publicJobView()`.

**Executors** (`config.executor` from `CMINOR_EXECUTOR`; the default `auto` picks `docker` when the daemon answers):
- **docker:** one throwaway container per job (limits in §6.6); every toolchain step and the program run through `docker exec`; the container is removed on close.
- **remote:** every step is POSTed to `scripts/sandbox/runner_agent.mjs` (compose sidecar). Job files travel with the request; the agent runs the step under a per-request uid with cmrun limits.
- **local:** host toolchain. `runEnabled()` refuses to run user programs unless `ALLOW_UNSANDBOXED_RUN=1`.

All commands are argument arrays with job-relative file names; no shell is used.

**Limits** (`backend/src/config/index.js`): `COMPILE_TIMEOUT_MS` 15000, `RUN_TIMEOUT_MS` 5000, `MAX_OUTPUT_BYTES` 1 MiB (compiler), `RUN_MAX_OUTPUT_BYTES` 64 KiB (program), `MAX_STDIN_BYTES` 64 KiB, `SANDBOX_MEMORY_MB` 256, `SANDBOX_CPUS` 1, `SANDBOX_PIDS` 64, `SANDBOX_TMPFS_MB` 64, `JOB_RETENTION_MS` / `ARTIFACT_TTL_MS` 5 min. C Minor programs get no stdin: `WorkspacePage` sends `stdin` only when `lang === 'c17'`, and `languageNotes('cminor')` explains that results come through the exit code.

### 8.3 Data source of every UI element

The client is `frontend/src/services/api.ts`, used by `frontend/src/pages/WorkspacePage.tsx`. Every result view renders fields of the `CompileResult` returned by the API, and it renders an empty state when the result is stale (`isStale` = the source was edited after the last request).

| UI element | Component | Data source | Origin | Real? |
|---|---|---|---|---|
| Tokens tab | `frontend/src/features/tokens/TokenViewer.tsx` | `result.tokens` | `cminorcc --dump-tokens` → `parseTokens()` | Real |
| AST tab | `frontend/src/features/ast/AstViewer.tsx` | `result.ast` | `--dump-ast` → `backend/src/compiler/parsers/ast.js` | Real |
| Symbols tab | `frontend/src/features/symbols/SymbolViewer.tsx` | `result.symbols` | `--dump-symbols` → `parseSymbols()` | Real |
| Student IR tab | `frontend/src/features/ir/IrViewer.tsx` | `result.studentIr` | `--dump-ir` → `parseStudentIr()` | Real |
| Optimized IR tab | `frontend/src/features/ir/OptimizedIrViewer.tsx` | `result.optimizedIr` + `result.studentIr` | C17: `--dump-opt-ir` → `parseStudentIr()` + `parseOptStats()`; C Minor: static `CMINOR_NO_OPT_MESSAGE` (correct by SRS, not simulated) | Real (C17) / explanatory text (C Minor) |
| CFG tab | `frontend/src/features/cfg/CfgViewer.tsx` | `result.cfg` | edges derived from real `--dump-ir` blocks in `backend/src/compiler/parsers/ir.js` | Real (derived) |
| LLVM IR tab | `frontend/src/features/ir/CodeArtifactViewer.tsx` | `result.llvmIr` | file `output.ll` from `--emit-backend-ir` | Real |
| Assembly tab | `frontend/src/features/ir/CodeArtifactViewer.tsx` | `result.assembly` | file `output.s` produced by `llc` | Real |
| Execution tab | `frontend/src/features/execution/ExecutionPanel.tsx` | `result.execution`, `result.stages`, `result.timings`, `result.languageNotes` | cmrun status + captured stdout/stderr | Real |
| Diagnostics panel / editor markers | `frontend/src/features/diagnostics/DiagnosticsPanel.tsx`, `frontend/src/features/editor/SourceEditor.tsx` | `result.diagnostics` | `cminorcc` stderr → `parseDiagnostics()` | Real |
| Pipeline stage chips | `frontend/src/features/compiler/PipelineBar.tsx` | `result.stages` | set by `compilerService.js` from the exit code of each real step (`source` is always `passed` once the job is created) | Real |
| Artifact downloads | `frontend/src/features/artifacts/ArtifactMenu.tsx` | `api.artifactUrl()` | job-directory files | Real |
| Footer backend / target | `WorkspacePage.tsx` | `capabilities.fields.backends/target`, else `result.target` | real `--capabilities`; hard-coded fallbacks `'llvm'` / `'x86_64-pc-linux-gnu'` only if both are missing | Real, with fallback |
| Examples menu | `WorkspacePage.tsx` | `GET /api/compiler/examples` | `examples/` files | Real |
| **Language page** | `frontend/src/pages/LanguagePage.tsx` | none: static JSX | hand-written C Minor summary and limits | **Static text** (C Minor only; does not describe Extended C17) |
| **About page** | `frontend/src/pages/AboutPage.tsx` | none: static JSX | fixed pipeline string `Source → Flex → Bison/AST → … → gcc → ELF` | **Static text**; describes the Linux/Docker path only (native Windows uses the handwritten front end, clang and PE `.exe`) and does not mention C17 or the C17 optimizer |
| **Verification page** | `frontend/src/pages/VerificationPage.tsx` | `GET /api/compiler/tests/summary` | `outputs/verification/test_summary.json` + tails of `test_results_linux.txt`, `test_results_asan_ubuntu.txt`, `asan_ubuntu_result.txt` | **Recorded, not live** (labelled "Historical verification artifacts … Not a live re-run"); see the stale-data note below |

**Placeholder and mock search.** A search of `frontend/src` (excluding tests) for `mock`, `stub`, `fake`, `dummy`, `simulat` and `sample` found only input `placeholder=` attributes (search boxes, stdin box) and a doc comment in `api.ts`. No tab renders hard-coded compiler output.

**Stale Verification data.**
- The repository copy of `outputs/verification/test_summary.json` contains `"PASS": 275`, the C Minor suite at commit time. The fresh 2026-12-15 suite records `"PASS": 472` (275 C Minor + 197 C17). The page will show 275 until the file in `outputs/verification/` is refreshed.
- The repository `test_ledger.json` (54,991 bytes) is also older than the fresh one (91,929 bytes, 472 entries).
- Either way, the category tiles list only `positive/negative/malformed/native/boundary` (36+36+100+37+8 = 217), so they do not add up to `PASS`. `cli`, `dump`, `backend`, `codegen`, `regression` and `c17` are not shown.

---

## 9. Test Coverage Report

### 9.1 Suites and results (fresh evidence of 2026-12-15 unless marked)

| # | Suite | Location | Covers | Count | Result | Platform |
|---|---|---|---|---|---|---|
| 1 | Build | `compiler/Makefile` via `scripts/full_verify_linux.sh` | Flex + Bison generation, C11 build | 1 | PASS, 0 warnings | Linux |
| 2 | C Minor CLI suite (`suite_cminor`) | `tests/run_tests.py` (`test_cli` … `test_srs_regressions`) | CLI, positives, dumps, negatives, boundaries, 100 malformed, native end-to-end, backend, codegen, 39 regressions | 275 | 275/275 PASS | Linux |
| 3 | C17 ledger slice (`suite_c17`) | `tests/run_tests.py` `test_c17()` | 165 C17 programs run + 32 C17 negatives | 197 | 197/197 PASS | Linux |
| — | Ledger total | `outputs/verification/test_ledger.json` (fresh copy) | rows 2 + 3 | 472 | 472 PASS / 0 FAIL / 0 BLOCKED | Linux |
| 4 | SRS probe | `scripts/srs_probe.py` | independent black-box audit per SRS ID (atomic output, exit codes, no gcc on source, …) | 226 | 226/226 PASS | Linux |
| 5 | Demo | `scripts/linux_demo.sh` | every dump, `.ll`, `.s`, gcc `-c`/link, run of `examples/complete_demo.cm` | 1 | exit 0 PASS | Linux |
| 6 | Golden dumps | `tests/golden/cminor/` (step `cminor_golden` in `full_verify_linux.sh`) | 36 programs × {tokens, ast, symbols, ir, ll} | 180 | 180/180 byte-identical | Linux |
| 7 | C17 tests | `tests/run_c17_tests.py`, `tests/c17/` | 165 run + 32 neg + 165 run-O1 + 7 opt-run + 7 opt-run-O1 + 7 opt-ir | 383 | 383/383 PASS | Linux |
| 8 | C17 robustness | `tests/c17/run_robust.py`, `tests/c17/robust/` | truncated files, deep nesting, unbalanced `#if`, missing headers, … (exit 1 within 5 s) | 30 | 30/30 PASS | Linux |
| 9 | SRS conformance | `scripts/srs_conformance_checks.py` | EXT-005, EXT-009, CM-VER-005, CM-SEM-007, CM-DEL-001/002/003/005, CM-VER-001 | 9 | 9/9 PASS | Linux |
| 10 | Windows layer | `scripts/full_verify.ps1` (`windows` section) | MinGW build (handwritten front end), `cminor_check`, `capabilities`, `cminor_native_run`, `c17_native_run`, `srs_conformance_ext009` | 6 | all PASS, build 0 warnings | Windows |
| 11 | Backend unit/integration | `backend/tests/*.test.js` (`node --test`) | parsers, validation, sandbox argv, runner/cmrun mapping, optimizer stats, API integration | 45 | 43 pass / 0 fail / 2 skipped | Windows |
| 12 | Frontend type check | `npx tsc` | whole frontend | 1 | clean | Windows |
| 13 | Frontend unit | `frontend/src/utils/*.test.ts` (vitest) | `artifacts`, `formatC`, `language`, `optIr`, `hashStub` | 15 | 15/15 PASS | Windows |
| 14 | Frontend build | `vite build` | production bundle | 1 | ok | Windows |
| 15 | API feature test | `scripts/api_feature_test.mjs` | info endpoints, every example load + run, hand-written programs with known results, stage attribution and diagnostic positions, analyze populates every view, compile + artifacts, runtime behaviour, request validation, cancel and concurrency | 96 | 96/96 PASS | Windows host, Docker executor |
| 16 | API stress | `scripts/api_stress.mjs` | 4 rounds × 8 concurrent runs, each returns its own result | 32 | 32/32 PASS; 0 leftover containers | Windows host, Docker executor |
| 17 | ASan/UBSan (earlier run, same fix) | `scripts/ubuntu_asan_verify.sh`, `make sanitizer` | memory and UB safety across the suite, probe and a dump sweep | run_tests 303, probe 226, 2293 dump runs | 0 memory errors, 0 UB, 0 leaks | Ubuntu 24.04, gcc 13 |
| 18 | Live Studio sweep (manual/scripted session, not a committed suite) | browser + API | 40 C17 programs exact output; error-path cases with exact line:col; 14 C17-only features rejected in C Minor mode; sandbox probes | 40 + 14 + probes | all as expected | Studio |

### 9.2 `test_ledger.json` categories (fresh copy, 472 rows, all `PASS`)

| Category | Count | Producer in `tests/run_tests.py` | Example IDs |
|---|---|---|---|
| `cli` | 8 | `test_cli()` (+ `cli_diag_category`) | `cli_help`, `cli_mutex`, `cli_bad_backend` |
| `positive` | 36 | `test_positive_check()` | `pos_basic`, `pos_mutual`, `pos_sc` |
| `dump` | 6 | `test_dumps()` | `dump_--dump-tokens` … `dump_--emit-backend-ir`, `dump_tokens_flex_kinds` |
| `negative` | 36 | `test_negatives()` | `neg_n_include`, `neg_n_splice`, `neg_n_hex` |
| `boundary` | 8 | `test_boundaries()` | `bound_nest16`, `bound_expr16`, `bound_fn32`, `bound_params6`, `bound_locals64`, `bound_tokens_ok`, `bound_longline`, `bound_32kib` |
| `malformed` | 100 | `test_robustness_mutations()` | `robust_000` … `robust_099` |
| `native` | 37 | `test_native()` + `e2e_cg_long_identifiers` | `e2e_pos_basic` … |
| `backend` | 2 | `test_backend_preserve()` | `backend_bad_outdir`, `backend_preserve_on_llc_fail` |
| `codegen` | 3 | `test_codegen()` | `ir_validate_unit`, `llvm_ir_verifier_all_positive` (36/36 verified), `asm_deterministic` |
| `regression` | 39 | `test_srs_regressions()` | `reg_loc_name`, `reg_loc_crlf`, `reg_loc_lexer_token_start` |
| `c17` | 197 | `test_c17()` | 165 `c17_run_*` + 32 `c17_neg_*` |
| **Total** | **472** | | |

Requirement traceability (`docs/requirement_traceability.csv`, checked by CM-VER-001) covers 98 SRS IDs: 96 `VERIFIED` and 2 `TEAM_PENDING`.

### 9.3 NOT RUN / skipped items

- **Backend tests:** 2 of 45 were skipped by environment guards (`(hasCompiler ? it : it.skip)` in `backend/tests/api.integration.test.js`, `(BIN ? it : it.skip)` in `backend/tests/optimizer.test.js`). The evidence does not say which 2 of the 3 guarded tests were skipped. Their behaviour (C17-only optimized IR, C Minor `--dump-opt-ir` rejection) is also covered by the API feature test and by a direct CLI check in this review (exit 2, `COMMAND_ERROR`).
- **Remote executor:** no end-to-end compose run (`CMINOR_EXECUTOR=remote` with the real `scripts/sandbox/runner_agent.mjs`) is in the 2026-12-15 evidence. `RemoteExecutor` is covered only against a stub HTTP agent in `backend/tests/runner.test.js`.
- **Windows:** `tests/run_tests.py` does not run there. `native_compile_run`, `test_backend_preserve`, `test_codegen`, `test_srs_regressions` and `test_c17` return early on `win32`, and the Windows layer of `full_verify.ps1` runs only the 6 smoke steps. `tests/run_c17_tests.py` supports Windows but was run on Linux in this evidence.
- **ASan/UBSan:** not repeated on the current commit; the numbers above (303 tests) come from the run after the `%destructor` fix.
- **TEAM_PENDING requirements:** CM-VER-006 (live acceptance walkthrough) and CM-CHG-001 (instructor-approved change control) are human or course processes with no automated test.

### 9.4 Coverage gaps and regression risks

1. **Windows handwritten front end ≠ Flex/Bison front end (verified divergence, not covered by any test).** On the current `cminorcc.exe` (`frontend: handwritten-fallback`):
   - `int a[3];` gives `1:23: error [LEXICAL_ERROR]: unknown character`;
   - `a = 1 & 2;` gives `1:31: error [LEXICAL_ERROR]: unknown character`.

   The Flex rules report `UNSUPPORTED_FEATURE` ("arrays are not supported in C Minor" / "bitwise operators are not supported in C Minor"). `lexer_handwritten_tokenize()` also stops at the first lexical error, while Flex continues, and `parser_rd.c` uses different recovery (`synchronize_stmt`) than Bison's `error TOK_SEMI`. The golden dumps, the negative suite and `srs_probe` run only against the Flex/Bison build.

   Risk: when the Studio uses the **local executor on Windows**, diagnostic categories and multi-error output can differ from the Linux reference. The Docker and remote executors use the Flex/Bison build from `Dockerfile.runner`.

   Suggested check: run `test_negatives` and the golden token/AST comparisons against the handwritten build.
2. **CFG has no compiler-side source of truth.** Edges are built in JavaScript (`parseStudentIr()`) from the IR text. Only one CFG assertion exists (`parsers.test.js`: a `true` edge and an `unconditional` edge). There are no golden CFGs, and the `fallthrough` branch is not exercised. A change to the IR text format (`ir_printer.c`) could silently break the CFG tab while every compiler test still passes.
3. **Frontend components are untested.** The vitest suite covers only `frontend/src/utils/*` (15 tests). No test renders `TokenViewer`, `AstViewer`, `CfgViewer`, `OptimizedIrViewer`, `ExecutionPanel`, `DiagnosticsPanel` or `PipelineBar`. `frontend/src/utils/hashStub.test.ts` is a tautology: it compares two different string literals and does not exercise any app code. UI correctness rests on `tsc`, the API feature test and the live sweep, which is not a committed, repeatable suite.
4. **Verification page shows stale or partial numbers** (§8.3). The repository's `outputs/verification/test_summary.json` says 275 while the current total is 472, and the tiles omit 6 of 11 ledger categories.
5. **Static About and Language pages** describe only C Minor and the Linux toolchain. They will drift from the code because nothing tests them (for example, they do not mention `--lang=c17`, the C17 optimizer or the clang/PE path on native Windows).
6. **LLVM toolchain version drift.** `backend_llc_emit_asm()` probes for `llc19` and `/usr/lib/llvm19|llvm-19` paths, while the runner image ships LLVM 20 (found through `PATH`). The opaque-pointer IR (`ptr`) needs LLVM ≥ 15. `llvm_ir_verifier_all_positive` is skipped silently (only a printed note, no ledger row) when `opt` is not installed.
7. **C17 optimizer exposure.** Correctness is checked by output equivalence (165 `run-O1` programs plus 7 opt programs) and by 7 IR-shape checks. There is no differential or fuzz test of the folding rules for edge cases (wrap-around at i8/i16/i64, float rounding). The risk is limited because the Studio never executes optimized code.
8. **Determinism and timing.** `asm_deterministic` covers one program (`examples/complete_demo.cm`). Timeouts (`RUN_TIMEOUT_MS` 5 s; the frontend's `runTimeoutMs={5000}` default is overridden by `execution.limits.timeoutMs`) are tested through the API and runner tests, but not under host load beyond the 32-run stress test.

## 10. SRS Compliance Summary

### 10.1 Status counts

Denominator for percentages: the **97 applicable compulsory requirements** (98 compulsory IDs minus those classified NOT APPLICABLE). OPTIONAL IDs and unnumbered obligations are reported separately and are never counted as compulsory failures.

| Status | Compulsory (98) | % of applicable compulsory (97) | Optional (6) | Unnumbered (21) |
|---|---:|---:|---:|---:|
| Fully Implemented | 88 | 90.7% | 4 | 18 |
| Partially Implemented | 8 | 8.2% | 1 | 3 |
| Not Implemented | 0 | 0.0% | 1 | 0 |
| Implemented but Not Verified | 1 | 1.0% | 0 | 0 |
| Failed / Broken | 0 | 0.0% | 0 | 0 |
| Not Applicable | 1 | n/a (excluded) | 0 | 0 |
| **Total** | **98** | | **6** | **21** |


**Fully implemented and verified compulsory requirements: 88 of 97 (90.7%).**

- Compulsory requirements below FULLY: CM-SCP-002 (implemented but not verified), EXT-006 (partially implemented), CM-SEM-006 (partially implemented), CM-CG-002 (partially implemented), CM-CG-003 (partially implemented), CM-DIA-001 (partially implemented), CM-NFR-002 (partially implemented), CM-VER-006 (partially implemented), CM-DEL-004 (partially implemented), CM-CHG-001 (not applicable).
- Optional requirements below FULLY: OPT-IR-001 (partially implemented), OPT-EXT-003 (not implemented).
- Unnumbered obligations below FULLY: UNNUMBERED-C01 (partially implemented), UNNUMBERED-C06 (partially implemented), UNNUMBERED-C09 (partially implemented).

No compulsory requirement is NOT IMPLEMENTED or FAILED / BROKEN in the sense of a missing feature. The gaps are one code-generation defect (CM-CG-002, CM-CG-003, CM-NFR-002), incomplete evidence or output detail (CM-SEM-006, CM-DIA-001, CM-DEL-004), one test-harness practice that conflicts with a literal tool rule (EXT-006), and items that need people rather than code (CM-SCP-002, CM-VER-006, CM-CHG-001).

### 10.2 Mapping

All 104 numbered IDs and all 21 unnumbered obligations are mapped to implementation files and evidence (Sections 4 and 5). No requirement was left unmapped.

### 10.3 Differences from the existing ledger (`docs/requirement_traceability.csv`)

The ledger reports 96 VERIFIED and 2 TEAM_PENDING. This review is stricter and differs as follows:

| ID | Ledger | This review | Reason |
|---|---|---|---|
| CM-CG-002, CM-CG-003 | VERIFIED | PARTIALLY | Per-iteration `alloca` in loops overflows the stack on long-running valid programs (Section 11, C-1). |
| CM-NFR-002 | VERIFIED | PARTIALLY | Undocumented 256-deep expression limit rejects a 256-term flat sum that is inside the SRS minima; same runtime defect as CG-002. |
| EXT-006 | VERIFIED | PARTIALLY | The CM-VER-005 undefined-behaviour oracle in `scripts/srs_conformance_checks.py` compiles C Minor test programs as C with Clang; the SRS forbids GCC/Clang receiving the original C Minor program as C source. The product itself complies. |
| CM-SEM-006 | VERIFIED | PARTIALLY | `--dump-symbols` lacks use→declaration links and the scope parent chain. |
| CM-DIA-001 | VERIFIED | PARTIALLY | External-tool failures omit the command/arguments; file-level errors print `path:0:0`. |
| CM-DEL-004 | VERIFIED | PARTIALLY | Representative failure-diagnostic evidence is one stale, UTF-16 file. |
| CM-SCP-002 | VERIFIED | IMPLEMENTED BUT NOT VERIFIED | "Students shall personally implement" cannot be shown by tests; AI assistance is disclosed. |
| CM-VER-006 | TEAM_PENDING | PARTIALLY | Automatable parts done; live walkthrough not yet held. |
| CM-CHG-001 | TEAM_PENDING | NOT APPLICABLE | Course amendment process; the project uses SRS v1.0 unchanged. |

Evidence-reference corrections found in the ledger (no status impact): CM-SEM-003 cites tests that fail for other reasons (real evidence is `srs_probe.py` SEM checks); CM-SCP-003 cites `cli_mutex` for two-source rejection (actual: probe `CLI-001`); CM-STM-005 expects TYPE_ERROR where tests observe RETURN_ERROR; CM-SCP-007 cites Alpine 3.22 for the toolchain image where the verification image is Alpine 3.25; CM-NFR-003 and `CM-NFR-asan` cite the 2026-12-10 sanitizer run (PASS=232), which predates the 2026-12-15 `parser.y` `%destructor` fix; the six OPTIONAL IDs have no ledger rows.

## 11. Remaining Work and Priority

### Critical

| ID | Requirement ID | Problem | Required modification | Relevant files | Suggested test |
|---|---|---|---|---|---|
| C-1 | CM-CG-002, CM-CG-003, CM-NFR-002 | Stack slots for block-local variables and `&&`/`\|\|` results are allocated where they occur, so every loop iteration grows the stack; a valid 1,000,000-iteration loop crashes with SIGSEGV (exit 139). | Allocate every local and short-circuit slot once in the function entry block (hoist `alloca`s), keep stores where they are. | `compiler/src/ir_builder.c` (`slot_for_key`, `gen_short_circuit`), `compiler/src/llvm_lowering.c` (`lower_function`) | Native e2e: a 1,000,000-iteration `while` with a block-local `int` and with `&&` must exit with the expected code; update goldens only if IR text changes. |
| C-2 | EXT-006 | Test-only UB oracle passes C Minor programs to Clang as C source. | Replace the oracle with one that never gives Clang the C Minor source (e.g. a check on the student IR or an interpreter of the student IR), or obtain and record a course ruling. | `scripts/srs_conformance_checks.py` (`oracle_cmds`, `oracle`, `check_ver_005`) | CM-VER-005 must still catch planted overflow / division by zero / uninitialised reads. |

### High

| ID | Requirement ID | Problem | Required modification | Relevant files | Suggested test |
|---|---|---|---|---|---|
| H-1 | CM-VER-006 | Live, student-owned walkthrough not yet held. | Hold the session using `docs/viva_guide.md`; record date and outcome. | `docs/viva_guide.md` | Human acceptance. |
| H-2 | CM-SCP-002 | Personal implementation cannot be proven by tests; heavy AI co-authorship recorded. | Each student demonstrates and explains their stage during the walkthrough. | `docs/ai_assistance_disclosure.md` | Human review. |
| H-3 | CM-NFR-002 | `CMINOR_MAX_EXPR_AST_DEPTH 256` rejects a flat 256-term sum within the SRS minima; >32 functions gives a misleading NAME_ERROR. | Measure nesting as the SRS defines it (parenthesis/operator nesting, not chain length) and report LIMIT_ERROR for too many functions. | `compiler/src/semantic.c` | Boundary tests: 1,000-term flat sum accepted; 17-level parenthesised nesting rejected with LIMIT_ERROR; 33 functions → LIMIT_ERROR. |
| H-4 | CM-NFR-003 | Committed sanitizer evidence is stale. | Re-run `ubuntu_asan_verify.sh` on the current commit and commit the logs. | `outputs/verification/asan_ubuntu_result.txt`, `test_results_asan_ubuntu.txt` | Sanitizer run with 0 reports. |

### Medium

| ID | Requirement ID | Problem | Required modification | Relevant files | Suggested test |
|---|---|---|---|---|---|
| M-1 | CM-DIA-001 | Tool errors lack command/arguments; file-level errors use `0:0`. | Print the failing command line; use `1:1` or omit location consistently with the SRS. | `compiler/src/backend.c`, `compiler/src/diagnostics.c` | Probe asserting the command text and a 1-based location. |
| M-2 | CM-SEM-006 | Symbol dump lacks resolution relationships. | Add use→declaration references and the scope parent chain; keep prototype and definition locations. | `compiler/src/semantic.c` (symbol dump) | Golden for `--dump-symbols` with shadowing and prototypes. |
| M-3 | CM-DEL-004 | Failure-diagnostic evidence is one stale file. | Save the outputs of representative negative cases (lexical, syntax, semantic, limit, tool) as UTF-8 evidence. | `outputs/diagnostics/`, `tests/run_tests.py` | Regenerated by the suite and compared. |
| M-4 | CM-LEX-004, CM-SYN-005 (quality) | Windows handwritten frontend gives different categories (`LEXICAL_ERROR` vs `UNSUPPORTED_FEATURE`) and stops at the first lexical error; no test compares the two frontends. | Align `lexer_support.c` with `lexer.l`, or run the negative/golden suites on Windows too. | `compiler/src/lexer_support.c`, `compiler/src/parser_rd.c`, `tests/run_tests.py` | Cross-frontend diagnostic comparison on all negative cases. |
| M-5 | OPT-EXT-005 (guard) | No automated test that `--lang=c17` refuses `.cm` input. | Add a CLI test. | `tests/run_tests.py` | `cminorcc --lang=c17 x.cm` → exit 2, COMMAND_ERROR. |

### Low

| ID | Requirement ID | Problem | Required modification | Relevant files | Suggested test |
|---|---|---|---|---|---|
| L-1 | — (Studio) | Verification page reads the committed, older `outputs/verification/test_summary.json` (275) and shows 5 of 11 categories. | Regenerate and commit the ledger/summary from the reference run; show all categories. | `outputs/verification/`, frontend Verification page | UI shows totals equal to the ledger. |
| L-2 | — (Studio) | About/Language pages describe only C Minor and the Linux toolchain. | Mention Extended C17 mode, the optimizer and the Windows path. | frontend pages | Manual review. |
| L-3 | — (docs) | Stale lines: `docs/c17_mode.md` "No optimization passes yet", `README.md` "C17 runner 65/65", `docs/final_release_verification.md` LLVM 19.1.7. | Update text. | those files | `srs_conformance` doc checks. |
| L-4 | CM-LEX-007, CM-LANG-005, CM-SYN-005 | Missing dedicated tests (unterminated quotes; `printf`/`cm_print_*` not predefined; no-`.s` on syntax error). | Add regression tests. | `tests/run_tests.py` | As named. |
| L-5 | OPT-IR-001, OPT-EXT-003 | Optimizer only for C17 IR, no archived before/after artifact; no QBE backend. | Optional work. | `compiler/src/c17/c17_opt.c` | `--dump-ir` vs `--dump-opt-ir` evidence file. |

## 12. Final Conclusion

The project implements the compulsory C Minor compiler described by SRS v1.0 end to end: a Flex/Bison front end with a full Appendix A grammar, a semantic analyser, a student IR with validation, student lowering to LLVM IR, `llc -O0` code generation, and linking to a running executable, all driven by an SRS-conformant command line with stage dumps, categorised diagnostics and exit codes. The fresh 2026-12-15 evidence is strong: 472/472 suite tests (275 C Minor), 226/226 SRS probe checks, 180/180 byte-identical golden outputs, 9/9 SRS conformance checks, 0 build warnings on Linux and Windows, and a full Studio verification of 23/23 steps.

Measured strictly, **88 of 97 applicable compulsory requirements (90.7%) are fully implemented and verified.** The project therefore does **not yet satisfy 100% of the SRS**. The most important gap is a real runtime defect — valid programs with block-local variables or `&&`/`||` inside long loops overflow the stack — which no existing test detects and which affects CM-CG-002, CM-CG-003 and CM-NFR-002. The second is that one verification script gives Clang the C Minor test programs as C source, which conflicts with the literal wording of EXT-006 even though the product never does so. The remaining items are output-detail and evidence gaps of moderate size, plus three obligations that only the team or the course can close: the live walkthrough (CM-VER-006), demonstration of personal implementation (CM-SCP-002), and change control (CM-CHG-001, not applicable while SRS v1.0 is used unchanged).

With the Critical and High items in Section 11 resolved and the walkthrough held, every applicable compulsory requirement would have implementation and verification evidence.
