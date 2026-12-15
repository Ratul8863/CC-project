# C Minor Compiler Studio — Complete Project Technical Report

| | |
|---|---|
| Course | Compiler Construction — course project |
| Governing specification | `C_Minor_Compiler_SRS_v1_0.pdf` (SRS 1.0, 9 October 2026) |
| Repository state | branch `feature/srs-c17-online-compiler`, commit `c4a0650` |
| Evidence date | 2026-12-15 (fresh verification runs; Section 9) |
| Companion document | [`SRS_REQUIREMENTS_TRACEABILITY.md`](SRS_REQUIREMENTS_TRACEABILITY.md) — requirement-by-requirement analysis of all 104 SRS IDs |

## Contents

1. Project Introduction
2. Original SRS Analysis
3. Technology Stack and Tools
4. System Architecture
5. Six Compiler Phases — Detailed Implementation
6. Online Compiler Workflow
7. API and Frontend–Backend Integration
8. SRS Requirement Implementation Mapping
9. Testing and Quality Assurance
10. Requirement Compliance Summary
11. Limitations and Future Improvements
12. Project Conclusion

## Part 1: Project Introduction

### 1.1 Background

Compiler construction courses traditionally ask students to build the front end of a compiler and observe its behaviour through command-line dumps. That workflow makes it hard to see how a source program is transformed step by step, and hard for an instructor to check that each stage really belongs to the students. The course SRS answers the second problem: it defines a small language, *C Minor*, and requires that lexical analysis, syntax analysis, semantic analysis, intermediate-representation generation and lowering are written by the students, while only approved external tools (Flex/Bison as generators, LLVM `llc` or QBE as the native backend, GCC/Clang only as assembler and linker) may be used (SRS §1–2).

### 1.2 What C Minor Compiler Studio is

C Minor Compiler Studio is that student compiler, `cminorcc`, together with an interactive web environment built around it. A user writes a program in a browser editor, and the Studio shows the output of every compiler phase — tokens, abstract syntax tree, symbol table, student IR, control-flow graph, LLVM IR and assembly — and can compile the program to a native executable and run it in an isolated container, showing its exit code, standard output and diagnostics. All views come from real `cminorcc` runs; none of the result tabs uses simulated data (Section 6.4).

### 1.3 Objectives

1. Implement a compiler that accepts every compulsory C Minor program and rejects invalid ones with categorised, located diagnostics (SRS CM-SCP-001).
2. Keep each compiler stage visible and separately testable through stage dumps (`--dump-tokens`, `--dump-ast`, `--dump-symbols`, `--dump-ir`, `--emit-backend-ir`).
3. Generate real executables through an approved backend without delegating any front-end or IR work to GCC/Clang.
4. Provide an online compiler experience — editor, examples, phase views, run with input/output — that is safe to expose: user programs never run inside the application server.
5. Back every automatable SRS requirement with repeatable, automated verification.

### 1.4 Problems addressed

- **Visibility.** Students and instructors can see each transformation, side by side with the source.
- **Ownership and compliance.** The pipeline is structured so that the prohibited shortcuts (compiling the source with GCC/Clang, using LLVM to do semantic work) are absent and checked (`scripts/srs_conformance_checks.py`, EXT-005).
- **Safe execution.** Untrusted programs run in throwaway Docker containers with no network, memory/CPU/process limits, a read-only root file system and a Landlock write restriction.
- **Evidence.** One command (`scripts/full_verify.ps1`) rebuilds and tests everything on Linux and Windows and through the web API.

### 1.5 Intended users

Course students (to develop and study the compiler), instructors and evaluators (to inspect each phase and the requirement evidence), and learners who want to experiment with small C programs online.

### 1.6 Major features

| Feature | Where |
|---|---|
| SRS-conformant C Minor compiler with stage dumps, diagnostics and exit codes | `compiler/` |
| Optional Extended C17 mode (`--lang=c17`): larger C subset, real `printf`/`scanf`, bundled headers | `compiler/src/c17/` |
| Student optimizer for the C17 IR (`--opt`, `--dump-opt-ir`) | `compiler/src/c17/c17_opt.c` |
| Web Studio: Monaco editor, language selector, examples, Check / Analyze / Compile / Run, stdin panel, phase tabs, artifact downloads | `frontend/src/` |
| REST API with validation, rate limiting, concurrency limits and cancel | `backend/src/` |
| Sandboxed execution (per-job Docker container or compose runner sidecar) | `backend/src/compiler/sandbox.js`, `Dockerfile.runner`, `scripts/sandbox/` |
| Verification: 472 suite tests, 226 SRS probes, 180 golden outputs, SRS conformance checks, C17 corpus, API and stress tests | `tests/`, `scripts/` |

### 1.7 Scope

In scope: the compulsory C Minor language of SRS §3 and Appendix A, the compiler pipeline to a Linux x86-64 executable, the Studio and its sandbox, and the verification infrastructure. The Extended C17 mode is an addition reported under the SRS optional-extension rules (§14); it is off by default and makes **no ISO C17 conformance claim**, just as the SRS makes no full-C23 claim for C Minor.

## Part 2: Original SRS Analysis

This part analyses the governing requirements document, *C Minor Compiler — Software Requirements Specification*, Version 1.0 (file `C_Minor_Compiler_SRS_v1_0.pdf`, 13 pages). Everything below comes from the text of that document. Page references take the form "(SRS p.N)". Requirement identifiers, classification labels, diagnostic category names, command lines and numeric limits are given exactly as the SRS states them. The text was extracted from the PDF. Where extraction split a token across a line break (for example `--emit-` / `backend-ir`, `--` / `check`, `longest-` / `token`), this part shows the token in joined form. The extraction contained no garbled passage that affects meaning.

---

### 2.1 Document Identification

#### 2.1.1 Identification Data

The title page (SRS p.1) carries the running header "C MINOR COMPILER | SOFTWARE REQUIREMENTS SPECIFICATION", the course line "COMPILER CONSTRUCTION • COURSE PROJECT", and a "Document identification" table. The table is reproduced here:

| Field | Specification (verbatim, SRS p.1) |
|---|---|
| Document title | C Minor Compiler — Software Requirements Specification |
| Document version | 1.0 |
| Date | 9 October 2026 (title block and page header "SRS 1.0 • 9 October 2026") |
| Source language | C Minor (course-defined subset; not complete ISO C23) |
| Reference target | Linux x86-64; System V AMD64 ABI; ELF |
| Compulsory student stages | Lexical analysis, syntax analysis, semantic analysis, intermediate-code generation, IR-to-backend lowering |
| Optional student stage | Machine-independent optimization |
| Permitted native backend | LLVM `llc` or QBE `qbe` |
| Acceptance basis | All COMPULSORY requirements, normative grammar, and verification criteria |

**Authors and course.** The document names no author, instructor or institution. The only course identification is the line "COMPILER CONSTRUCTION • COURSE PROJECT" (SRS p.1). Section 13 (CM-DEL-006) leaves team size, assessment weights, deadlines and submission procedures to "course administration" (SRS p.9).

**Purpose.** The SRS states its purpose as follows: "This specification establishes the functional, non-functional, interface, verification, and delivery requirements for a compiler for the course-defined C Minor language. It defines the compulsory implementation boundaries, approved external tools, target execution environment, and acceptance conditions." (SRS p.1)

#### 2.1.2 Requirement Classification

The SRS uses two classification labels (SRS p.1): "Requirements labeled COMPULSORY are mandatory for acceptance. Requirements labeled OPTIONAL define nonessential extensions. Requirement identifiers are stable references for implementation, tests, and traceability."

Each requirement is written as *identifier – label – statement*. Three identifier families appear:

- **`CM-<AREA>-NNN`**: core C Minor requirements. All of them are COMPULSORY. The areas are SCP, LANG, LEX, SYN, SEM, EXP, STM, IR, CG, CLI, DIA, NFR, VER, DEL and CHG.
- **`EXT-NNN`**: the external-tool policy requirements in Section 2. All of them are COMPULSORY. The prefix "EXT" here does **not** mean "extension". These ten requirements are mandatory.
- **`OPT-<AREA>-NNN`**: OPTIONAL requirements. These are OPT-IR-001 (Section 9) and OPT-EXT-001 to OPT-EXT-005 (Section 14).

#### 2.1.3 Scope of the Baseline and the Interpretation Rule

The contents page (SRS p.2) lists fifteen numbered sections (1 to 15) and four appendices (A to D). It then gives the following "Interpretation rules", quoted verbatim:

> "The requirements in Sections 1–15 and the normative appendices jointly define the compulsory baseline. Where interpretation is required, apply the explicit requirement, the normative grammar, the stated semantic rules, and the acceptance contract in that order. No full-C23 conformance claim is implied." (SRS p.2)

The precedence order for interpretation is therefore:

1. the explicit requirement;
2. the normative grammar (Appendix A);
3. the stated semantic rules;
4. the acceptance contract.

Three points of precision follow from the exact wording:

- **Which appendices are normative.** The rule says "the normative appendices". It does not say "Appendices A–D". Only two appendix titles call themselves normative: Appendix A, "Normative compulsory grammar (EBNF)", and Appendix B, "Acceptance examples (normative expected outcomes)" (SRS pp.2, 10, 11). Appendix C, "Tool commands and backend examples" (titled "Self-contained tool recipes and backend examples" in the body), states that its command sequences and samples "define supported integration paths" (SRS p.12), but it does not label itself normative. Appendix D, "Technical references", is a list of links and also carries no normative label. This report therefore treats Appendices A and B as explicitly normative. It treats C as defining the reference integration paths and D as informative.
- **"Where interpretation is required".** The SRS frames the ordered list as a rule for cases where interpretation is required. It does not use the word "conflict" at this point. Conflict and change control are covered separately in Section 15 (SRS p.10).
- **C23.** The SRS disclaims ISO C23 conformance in several places: "No full-C23 conformance claim is implied" (SRS p.2); "C Minor (course-defined subset; not complete ISO C23)" (SRS p.1); "The course language is C Minor, not ISO C23" (CM-SCP-005, SRS p.3). The SRS also describes several rules as course restrictions rather than C23 rules (CM-EXP-006, CM-STM-006). The C23 standard appears in Appendix D only as "background only" (SRS p.13).

#### 2.1.4 Section Titles: Contents Page Versus Body

Several titles on the contents page differ slightly from the headings used in the body of the document:

| No. | Contents page (SRS p.2) | Body heading |
|---|---|---|
| 7 | Expressions and evaluation | Expressions and evaluation semantics (p.6) |
| 9 | Intermediate representation and optimization | Student IR and optional optimization (p.7) |
| 11 | Driver and diagnostics | Compiler driver and diagnostics (p.7) |
| 12 | Quality limits and testing | Quality minima and verification (p.8) |
| App. C | Tool commands and backend examples | Self-contained tool recipes and backend examples (p.12) |

The subsections below use the body headings.

---

### 2.2 Section-by-Section Analysis

#### 2.2.1 Section 1 — Scope and ownership (SRS p.3)

Section 1 sets out what the compiler must accomplish and which parts students must write themselves. The compiler must accept every compulsory C Minor program and reject invalid or unsupported source with useful diagnostics. Students must personally implement every front-end and middle-end stage, up to and including the translation of their own IR into a backend IL. Input is a single self-contained file, and no preprocessor is involved. The normal output is assembly produced by the backend. The submission must demonstrate the whole pipeline from source to executable.

| ID | Class | Meaning |
|---|---|---|
| CM-SCP-001 | COMPULSORY | Accept every compulsory C Minor program, reject invalid or unsupported source with useful diagnostics, and preserve specified behaviour. |
| CM-SCP-002 | COMPULSORY | Students personally implement lexing, parsing and AST construction, semantic analysis and symbol tables, a "separately inspectable student IR", and the translation of that IR to an approved backend IL. Optimization is optional. |
| CM-SCP-003 | COMPULSORY | Input is "exactly one self-contained .cm or .c file". No preprocessor is run. Preprocessing directives and line splicing are rejected, not expanded or ignored. |
| CM-SCP-004 | COMPULSORY | The normal command produces backend-generated x86-64 GNU-compatible assembly (`.s`). The team separately demonstrates assembly (`.o`), linking and execution with approved external tools. |
| CM-SCP-005 | COMPULSORY | The language is C Minor, not ISO C23. Unsupported C23 constructs "must not be presented as inherently invalid C23". |
| CM-SCP-006 | COMPULSORY | Show a trace source → tokens → AST → symbols/diagnostics → student IR → backend IL → assembly → object → executable, including at least one loop and one recursive or ordinary function call. |
| CM-SCP-007 | COMPULSORY | The compiler must be implementable with the approved public dependencies. Teams provide reproducible build and test procedures. No project-specific runtime, harness, backend adapter, starter compiler or binary package is a required dependency. |

#### 2.2.2 Section 2 — Approved external tools and prohibited substitutions (SRS pp.3–4)

Section 2 defines the boundary between permitted third-party tooling and the work students must do themselves. It opens with a table of tool roles (SRS p.3):

| Role | Approved | Permitted boundary |
|---|---|---|
| Implementation languages | C, C++, Java, Python | Any one; ordinary libraries permitted. |
| Lexing | Handwritten or GNU Flex | Students author rules/actions/token policy. |
| Parsing | Handwritten, GNU Bison or ANTLR 4 | Students author grammar/AST and error strategy. |
| Semantic analysis | Language standard libraries | Student-developed checks; no existing C frontend. |
| IR and lowering | Own code + non-semantic utility libraries | Students choose IR/control flow and emit backend IL. |
| Native backend | LLVM llc 23.1.3 OR QBE qbe 1.3 | Backend translates supplied IL to assembly only. |
| Assembly/linking | GNU Binutils as, GCC driver and system linker | Only on generated .s/.o, not user C Minor source. |
| Build/testing | Make, CMake, Bash, Python, Git | Scripts owned and documented by team. |

| ID | Class | Meaning |
|---|---|---|
| EXT-001 | COMPULSORY | Default implementation languages are only C, C++, Java and Python, with their standard libraries. Any other language requires "an explicit common course-scope amendment". |
| EXT-002 | COMPULSORY | Flex, Bison, ANTLR 4 or handwritten equivalents are permitted. Students must author the lexical specifications, grammar, AST actions and parse-error handling. "A complete third-party C parser or compiler frontend may not supply these stages." |
| EXT-003 | COMPULSORY | Students implement name, scope and type rules, the student IR, control-flow lowering and backend-IL emission. **Prohibited substitutes:** existing C semantic checkers, GCC/Clang frontends, C-to-LLVM translators, generators that accept original or regenerated C and emit LLVM/QBE IL, and prebuilt C Minor compilers. |
| EXT-004 | COMPULSORY | Only LLVM `llc` and QBE `qbe` are approved backend families, and a team chooses exactly one for baseline acceptance. LLVM 23.1.3 and QBE 1.3 are the reference releases. Another release of the same family is allowed only if its version, target and compatibility tests are documented. |
| EXT-005 | COMPULSORY | The backend may do instruction selection, register allocation, frame layout, ABI handling, assembly emission and internal optimization. This earns no student optimization credit, and the backend may not substitute for source-level branch, call, return, scope or variable semantics. |
| EXT-006 | COMPULSORY | Public assembler, linker and startup components may be used. GCC may receive generated `.s` and `.o` files. "GCC or Clang shall NEVER receive the original or regenerated C Minor program as C/C++ source for compilation." |
| EXT-007 | COMPULSORY | Preprocessing is prohibited in the C Minor source pipeline, "including using gcc -E or clang -E". Preprocessing while building the compiler itself is allowed. |
| EXT-008 | COMPULSORY | Approved build and test utilities may be used. Teams develop their own reproducible procedures and record commands, versions, observed results and expected results. |
| EXT-009 | COMPULSORY | Disclose third-party libraries, generated code, copied material and AI assistance under academic-integrity rules, and demonstrate ownership of all compulsory logic during review. |
| EXT-010 | COMPULSORY | No project-specific runtime library is required. Execution may rely on the standard Linux startup and linking facilities. A baseline program "may call only functions defined within the same source file". |

#### 2.2.3 Section 3 — Compulsory C Minor language profile (SRS pp.4–5)

Section 3 defines C Minor by listing what is in the compulsory baseline and what is excluded from it (SRS p.4):

| Compulsory | Excluded from baseline |
|---|---|
| Signed 32-bit int locals, parameters, expression results; void return functions | char, bool, unsigned, float/double, pointers, arrays, structs, globals |
| ASCII identifiers; decimal integer literals 0..2147483647 | Hex/octal/binary, floating, suffixes, strings/character literals |
| + - * / %, comparisons, ! && \|\|, assignment =, function calls | ++, --, compound assignments, bitwise, shifts, ?:, casts, comma operator |
| Blocks; if/else; while; for; break; continue; return; null statement | do-while, switch/case, goto, labels, advanced statements |
| Function prototypes, definitions, 0..6 int parameters, direct calls, recursion | Variadics, function pointers, separate translation units, external library calls |
| // and /* */ comments; ASCII whitespace; LF and CRLF | Preprocessing directives and backslash-newline splicing |

| ID | Class | Meaning |
|---|---|---|
| CM-LANG-001 | COMPULSORY | The only value, object and parameter type is signed 32-bit `int` (two's complement). `void` is allowed only as a return type or as the sole `(void)` parameter marker. There are no compulsory implicit conversions. |
| CM-LANG-002 | COMPULSORY | A unit contains one or more function declarations or definitions and exactly one definition `int main(void)`, with no global object definitions. Every other declared function has exactly one compatible definition in the same file. Unresolved declarations are errors. |
| CM-LANG-003 | COMPULSORY | Functions take 0 to 6 `int` parameters and must be declared before calls, by an earlier definition or a compatible prototype. Recursion and mutual recursion must work. There are no separate modules, external library declarations or built-in print functions. |
| CM-LANG-004 | COMPULSORY | Each local is one scalar `int` with an optional initializer, and each declaration declares one name. Shadowing in an inner block is legal. Redeclaration in the same scope is not. A for-initializer declaration takes the scope of its loop. |
| CM-LANG-005 | COMPULSORY | The only compulsory execution output is `main`'s exit status: 0 means pass and nonzero means failure. `printf`, `cm_print_int` and `cm_print_char` are "neither compulsory nor predefined or reserved". |
| CM-LANG-006 | COMPULSORY | Document exclusions and limits in `--capabilities`. The optional catalogue in Section 14 "never changes the compulsory acceptance grammar". |

#### 2.2.4 Section 4 — Lexical analysis (SRS p.5)

Section 4 specifies the token model. It fixes the forms of identifiers, keywords and literals, the handling of whitespace and comments, longest-match operator recognition, and the controlled rejection of preprocessing syntax, line splicing and non-ASCII characters.

| ID | Class | Meaning |
|---|---|---|
| CM-LEX-001 | COMPULSORY | Identifiers have the form `[A-Za-z_][A-Za-z0-9_]*`. Each token records its source path, 1-based line and 1-based column. The **only** keywords are `int, void, if, else, while, for, break, continue, return`. Other recognized C23 reserved words cannot be used as identifiers. |
| CM-LEX-002 | COMPULSORY | A literal is `0` or a nonzero digit followed by digits, with value ≤ 2147483647. The forms `00, 012, 0x10, 0b10, 4u, 1.0` and `2147483648` are "unsupported/malformed literal forms, not multiple adjacent valid tokens". Unary minus is a separate operator, and `-2147483648` lies outside the literal rule. |
| CM-LEX-003 | COMPULSORY | Ignore ASCII whitespace (space, HT, VT, FF, LF/CRLF). Recognize `//` comments and non-nested `/* ... */` comments. `a/**/b` yields `a` then `b`. An unterminated block comment is an error. `#` or `%:` inside comments raises no diagnostic. |
| CM-LEX-004 | COMPULSORY | Recognize `( ) { } ; ,` and the operators `+ - * / % < <= > >= == != ! && \|\| =` with longest-token matching. Unsupported operators such as `++, --, +=, <<` or `?` are reported as unsupported, "not silently split into valid tokens". |
| CM-LEX-005 | COMPULSORY | `#` or `%:` at a directive position (the first non-whitespace, non-comment item on a line) raises `UNSUPPORTED_PREPROCESSING_DIRECTIVE` without invoking a preprocessor. Elsewhere, outside comments, these characters are lexical errors. |
| CM-LEX-006 | COMPULSORY | A backslash immediately followed by LF or CRLF outside comments raises `UNSUPPORTED_LINE_SPLICING`, and no lines are joined. LF and CRLF must give correct locations. Non-ASCII characters are diagnosed, not normalized. |
| CM-LEX-007 | COMPULSORY | Unknown characters, quoted string or character tokens, invalid literals and unterminated tokens produce controlled errors. The scanner never silently deletes meaningful characters. The lexer must support the full Appendix A syntax. |

#### 2.2.5 Section 5 — Syntax analysis and AST (SRS p.5)

Section 5 requires a parser for the full grammar in Appendix A and an inspectable AST with source spans. It also fixes two syntactic rules (declaration placement and else binding) and constrains error recovery.

| ID | Class | Meaning |
|---|---|---|
| CM-SYN-001 | COMPULSORY | Implement every compulsory Appendix A production with the listed precedence and associativity. Reject unsupported forms. |
| CM-SYN-002 | COMPULSORY | Build an inspectable AST covering prototypes, bodies, parameter declarations, locals, blocks, expressions, calls, conditionals, loops and jump/return statements. |
| CM-SYN-003 | COMPULSORY | Retain source spans. `--dump-ast` gives stable, readable output that is sufficient to distinguish parenthesization and precedence. |
| CM-SYN-004 | COMPULSORY | A declaration may appear only as a block item or a for initializer, never as a bare unbraced statement. `else` binds to the closest unmatched `if`. |
| CM-SYN-005 | COMPULSORY | Recovery should report independent later errors, but must never accept invalid input or produce a successful final `.s`. Grammar rejection is distinct from a recognized unsupported extension. |

#### 2.2.6 Section 6 — Semantic analysis and declarations (SRS pp.5–6)

Section 6 covers scope construction, name resolution, declaration rules, expression categorization (int or void, lvalue or not), call and control-flow checks, a symbol dump, and the requirement that semantic errors block emission.

| ID | Class | Meaning |
|---|---|---|
| CM-SEM-001 | COMPULSORY | Implement file-level function lookup, parameter scope, nested block scopes and for-initializer scopes, and resolve every use to its declaration. |
| CM-SEM-002 | COMPULSORY | Enforce declaration-before-use, unique declarations per scope, legal shadowing, prototype/definition compatibility and no undefined user function. |
| CM-SEM-003 | COMPULSORY | Annotate each expression with an int or void category and a modifiable-int-lvalue flag. Reject undeclared variables, assignment to functions, assignment to non-lvalues and void results used as values. |
| CM-SEM-004 | COMPULSORY | Check argument counts and function categories (direct calls only, 0 to 6 int arguments), loop-only `break`/`continue`, return forms, the exact `main` signature and the final-return restriction in Section 8. |
| CM-SEM-005 | COMPULSORY | Report semantic errors before backend emission. "No complete .s file shall be produced" from a source that fails syntax or semantic analysis. |
| CM-SEM-006 | COMPULSORY | `--dump-symbols` shows names, kinds, lexical scopes, locations, signatures and name-resolution relationships, reproducibly. |
| CM-SEM-007 | COMPULSORY | The compiler need not prove definite initialization, termination or absence of undefined behaviour. Runtime tests stay within the defined behaviour contract. |

#### 2.2.7 Section 7 — Expressions and evaluation semantics (SRS p.6)

Section 7 defines the operator set, associativity, `int` result semantics, division and remainder semantics, short-circuit evaluation, a course-specific left-to-right sequencing rule, and how expressions map to backend types.

| ID | Class | Meaning |
|---|---|---|
| CM-EXP-001 | COMPULSORY | Support decimal literals, local and parameter identifiers, parentheses, direct named calls, unary `+ - !`, binary `+ - * / %`, `< <= > >=`, `== !=`, `&& \|\|` and `=`. |
| CM-EXP-002 | COMPULSORY | Precedence follows Appendix A. Binary operators are left-associative and assignment is right-associative. An assignment is semantically valid only if its left operand is a modifiable local or parameter identifier, and parentheses do not change that identity. |
| CM-EXP-003 | COMPULSORY | Every non-void expression is `int`. Comparison, equality and logical results are exactly 0 or 1. `!x` is 1 if and only if x is zero. |
| CM-EXP-004 | COMPULSORY | Division truncates toward zero, and `a == (a/b)*b + a%b`. Overflow, division by zero, `INT_MIN / -1` and uninitialized reads are undefined, and runtime tests avoid them. No trapping diagnostics are required. |
| CM-EXP-005 | COMPULSORY | `&&` and `\|\|` short-circuit, even when the right operand contains calls or assignments. |
| CM-EXP-006 | COMPULSORY | Binary operands and call arguments are evaluated left to right, each completing before the next starts. Assignment evaluates its right operand before storing. The SRS calls this "an explicit teaching-language sequencing rule, not a claim that C23 imposes it generally". |
| CM-EXP-007 | COMPULSORY | Nested calls, assignments and expression statements preserve this order through the student IR and the backend IL. Tests do not rely on undefined behaviour. |
| CM-EXP-008 | COMPULSORY | Lowered IR preserves signed 32-bit results. LLVM `i32` and QBE `w` are the approved representations. LLVM boolean tests use `i1`, and results exposed as `int` are normalized to `i32` 0 or 1. |

#### 2.2.8 Section 8 — Statements and functions (SRS p.6)

Section 8 defines the statement repertoire, `for`-loop scoping and its optional clauses, `break`/`continue` targets, function and return rules, and a mandatory final-return restriction that replaces a general return-path analysis.

| ID | Class | Meaning |
|---|---|---|
| CM-STM-001 | COMPULSORY | Support blocks, mixed declarations and statements, expression statements, empty statements, `if/else`, `while`, `for`, `break`, `continue` and `return`. |
| CM-STM-002 | COMPULSORY | The `for` initializer may be omitted, an expression, or one `int` declaration. The condition and update are each optional, and a missing condition means true. A for-declared variable lives through the body and update and is invisible after the loop. |
| CM-STM-003 | COMPULSORY | `break` exits the innermost loop. `continue` in a `while` loop rechecks the condition. `continue` in a `for` loop runs the update and then rechecks the condition. Either statement outside a loop is invalid. |
| CM-STM-004 | COMPULSORY | Support `int`- and `void`-returning functions, up to six arguments, multiple early returns, forward prototypes and direct and mutual recursion. `main` must be exactly `int main(void)`. |
| CM-STM-005 | COMPULSORY | In an `int` function, `return` must supply an `int` expression. In a `void` function, `return;` takes no expression and falling off the closing brace is allowed. Return-type mismatches are errors. |
| CM-STM-006 | COMPULSORY | The last top-level block item of every `int` function, including `main`, must be an explicit `return <int-expression>;`. The SRS describes this as "a stated C Minor course restriction, not the full C23 rule". |

#### 2.2.9 Section 9 — Student IR and optional optimization (SRS p.7)

Section 9 requires a distinct, documented, inspectable intermediate representation that the students design themselves, together with a deterministic dump. Optimization over this IR is the only optional item in this section.

| ID | Class | Meaning |
|---|---|---|
| CM-IR-001 | COMPULSORY | Define an inspectable student IR (e.g. three-address code or a CFG) that is distinct from both the AST and the backend IL. Emitting backend IL directly from the AST does not satisfy this stage. |
| CM-IR-002 | COMPULSORY | The IR represents constants, unique local and parameter identities, assignment, signed arithmetic, comparison, boolean normalization, branches, labels, direct calls, arguments, return values and function boundaries. |
| CM-IR-003 | COMPULSORY | Explicit IR control flow preserves `if/else`, loops, `break/continue`, early returns, recursion and short-circuit evaluation. Labels and temporaries must be consistent. |
| CM-IR-004 | COMPULSORY | `--dump-ir` is deterministic. The IR dump must not be a renamed or verbatim copy of LLVM or QBE IL. |
| OPT-IR-001 | OPTIONAL | Constant folding, constant propagation, dead-code elimination and similar passes are optional. Claims require before-and-after IR and regression evidence. Backend-internal optimization earns no credit. |

#### 2.2.10 Section 10 — Student lowering, approved backends and executable (SRS p.7)

Section 10 places the student/tool boundary at textual backend IL. Students must lower their IR to LLVM IR or QBE IL. The backend then produces `.s`, and GNU-compatible tools assemble and link it. The section also fixes the backend flags and the error-propagation and atomic-output rules.

| ID | Class | Meaning |
|---|---|---|
| CM-CG-001 | COMPULSORY | Students write the lowering from their IR to textual LLVM IR (`.ll`) or QBE IL (`.ssa`), and the result must be valid for the selected backend release. |
| CM-CG-002 | COMPULSORY | Translate variable identity, reads and writes, branch conditions, temporaries, calls, function entry and exit, and returns. The IL may use `alloca/load/store` (LLVM), `alloc4/loadw/storew` (QBE) or SSA/phi. Students are "NOT required" to compute addresses, frame offsets or register assignments, or to write assembly by hand. |
| CM-CG-003 | COMPULSORY | LLVM mode uses signed `i32` arithmetic, `i32` parameters and returns, `i1` branch tests and explicit int normalization. QBE mode uses `w` values, signed arithmetic where required, and valid control-flow instructions. |
| CM-CG-004 | COMPULSORY | The backend must output `.s`, which is then assembled to `.o` and linked into a correct executable with GNU-compatible tools. "Direct backend object output without the .s artifact does not satisfy the baseline." |
| CM-CG-005 | COMPULSORY | `--capabilities` identifies the selected backend. Implementing both backends is an optional extension. `--backend=<name>` may select only an actually supported backend. |
| CM-CG-006 | COMPULSORY | The baseline flags are `llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm` or `qbe -t amd64_sysv`. QBE has no required "optimization off" switch. |
| CM-CG-007 | COMPULSORY | Backend errors (missing executable, invalid IL, emission failure) propagate as failure. The new `.s` replaces the old one atomically, and only on success. An existing `.s` survives a failure, and temporary files are cleaned up. |
| CM-CG-008 | COMPULSORY | Linking uses ordinary Linux startup and link facilities (for example the GCC linker driver). `main` is exported with the `int main(void)` ABI, and no project-specific runtime is required. |
| CM-CG-009 | COMPULSORY | The compiler implements its own lowering helpers. Third-party packages that perform source-language semantic translation or complete IR-to-LLVM/QBE lowering are prohibited substitutes. |

#### 2.2.11 Section 11 — Compiler driver and diagnostics (SRS pp.7–8)

Section 11 specifies the command-line interface of `cminorcc`, its stage-dump options, exit codes and stream use, the content and categories of diagnostics, and the required robustness of error handling.

| ID | Class | Meaning |
|---|---|---|
| CM-CLI-001 | COMPULSORY | Ship a runnable command named `cminorcc`, which accepts exactly one `.cm` or `.c` file. `cminorcc input.cm -o out.s` emits assembly. Without `-o`, the default output path is `input.s`. |
| CM-CLI-002 | COMPULSORY | Implement `--check, --dump-tokens, --dump-ast, --dump-symbols, --dump-ir, --emit-backend-ir, --capabilities, --help, --version` and `--backend=llvm\|qbe`. `--check` runs through semantic analysis without invoking the backend. |
| CM-CLI-003 | COMPULSORY | `--dump-*` options print deterministic dumps to stdout and create no `.s`. `--emit-backend-ir` writes `.ll` or `.ssa` to `-o PATH`, or to stdout if no path is given. `--check` and the dump options are mutually exclusive, and incompatible combinations produce the command-misuse status. |
| CM-CLI-004 | COMPULSORY | `--capabilities` reports the language version, target, supported backends with their exact installed versions, accepted source forms, resource limits, the fact that preprocessing is disabled, and optional extensions. Unimplemented backends are not listed. |
| CM-CLI-005 | COMPULSORY | **Exit codes:** `0` means the requested action succeeded. `1` covers source, file, unsupported-feature, compiler or external-backend errors. `2` means an invalid command line. Diagnostics go to stderr. Stdout holds dumps or textual backend IL. |
| CM-DIA-001 | COMPULSORY | A source error contains a stable category or code, severity, file path, 1-based line and column, and an explanation, plus the related declaration location where helpful. A tool error names the tool, its command and arguments, and its exit status. |
| CM-DIA-002 | COMPULSORY | At least these categories: `LEXICAL_ERROR, SYNTAX_ERROR, NAME_ERROR, TYPE_ERROR, CALL_ERROR, RETURN_ERROR, CONTROL_FLOW_ERROR, UNSUPPORTED_FEATURE, UNSUPPORTED_PREPROCESSING_DIRECTIVE, UNSUPPORTED_LINE_SPLICING, IO_ERROR, BACKEND_ERROR, COMMAND_ERROR` ("or documented equivalents"). |
| CM-DIA-003 | COMPULSORY | Do not preprocess `#include, #define, #if, #ifdef, #pragma, #embed` or `%:` forms. Comments containing these spellings remain valid. Recognizable C23 features are reported as outside C Minor. |
| CM-DIA-004 | COMPULSORY | Recovery must not cause repeated or unbounded cascades, crashes, hangs, or assembly from invalid source. The compiler responds in a controlled way to missing input, permission failures, resource exhaustion and backend failure. |

The SRS uses thirteen diagnostic categories in CM-DIA-002. A fourteenth category, `LIMIT_ERROR`, is introduced separately in CM-NFR-002 (Section 12). It does not appear in the CM-DIA-002 list.

#### 2.2.12 Section 12 — Quality minima and verification (SRS pp.8–9)

Section 12 sets quantitative capacity minima, offline Linux operation, robustness, determinism and process-launch safety. It also sets the verification obligations: traceability, test coverage, end-to-end execution tests and acceptance conditions. The minima table (SRS p.8) is reproduced here:

| Dimension | Baseline minimum |
|---|---|
| Input size | 32 KiB valid input; 4,000 tokens |
| Nesting | 16 levels of block nesting and 16 expression nesting levels |
| Definitions | 32 user-defined functions and 6 parameters per function |
| Locals | 64 local declarations within one block |
| Line length | 2,048 source characters |
| Test cases | At least 50 distinct positive/negative cases, with production and boundary coverage |
| Robustness | 100 mutated or malformed inputs; per-case compiler timeout 5 s |
| Environment | Linux x86-64, System V AMD64 ABI; offline after dependencies installed |

| ID | Class | Meaning |
|---|---|---|
| CM-NFR-001 | COMPULSORY | The compiler builds and runs offline on Linux x86-64 once documented dependencies are installed. Development elsewhere (including WSL2) is allowed, but the Linux target must be demonstrated. |
| CM-NFR-002 | COMPULSORY | All the minima above are compulsory. Source beyond a documented limit may be rejected with a controlled `LIMIT_ERROR`. Every program within the minima must work. |
| CM-NFR-003 | COMPULSORY | No unexplained crash, hang or memory corruption on the required tests. Each of at least 100 malformed or mutated inputs gets a 5-second timeout, and "unknown outcomes are not passes". |
| CM-NFR-004 | COMPULSORY | Given identical inputs, toolchain and options, the dumps, student IR and backend IL are reproducible. A deterministic `.s` is expected for the same complete toolchain. |
| CM-NFR-005 | COMPULSORY | External programs are launched with structured arguments or safe quoting, never with source-derived shell interpolation. File names are never evaluated as shell commands. |
| CM-VER-001 | COMPULSORY | Every compulsory ID has a traceability record (tests or inspection, expected result, observed result, evidence). No untested requirement may be marked complete. |
| CM-VER-002 | COMPULSORY | At least 50 cases cover all grammar constructs, precedence, comments, rejected directives, scopes, signatures, control flow, short-circuiting, calls, recursion, int behaviour, diagnostics and output preservation. |
| CM-VER-003 | COMPULSORY | Execution tests run the full student pipeline, the backend, the assembler and the linker, then compare `main`'s exit status with reviewed expectations. Tests must prove that no C source is compiled by GCC or Clang. |
| CM-VER-004 | COMPULSORY | Submit reproducible build, compile, assemble, link and test commands, and record tool versions and exit statuses. No course-provided runtime or harness may be assumed. |
| CM-VER-005 | COMPULSORY | Execution cases avoid undefined operations. Negative tests verify nonzero status and meaningful locations. Optional failures do not invalidate a passing baseline. |
| CM-VER-006 | COMPULSORY | Acceptance requires a clean build, all compulsory requirements and tests passing, assembly, object, executable and trace evidence, documentation, and a student-owned walkthrough. |

#### 2.2.13 Section 13 — Deliverables and milestones (SRS pp.9–10)

Section 13 lists the required submission artefacts and six milestones, each with its own exit evidence.

| ID | Class | Meaning |
|---|---|---|
| CM-DEL-001 | COMPULSORY | Submit the compiler source, a runnable `cminorcc`, a dependency list (versions and sources), build steps, the test suite and commands, representative inputs, reproducibility instructions and results. |
| CM-DEL-002 | COMPULSORY | Submit a user guide covering the grammar and exclusions, flags, exit codes, environment, backend, limits and extensions. |
| CM-DEL-003 | COMPULSORY | Submit a developer report covering the token model, grammar and AST, scopes and checks, IR design, lowering, backend integration, error strategy and key decisions, with code pointers. |
| CM-DEL-004 | COMPULSORY | Submit output evidence for tokens, AST, symbols, IR, LLVM/QBE IL, `.s`, `.o` and the executable, including at least one trace with a loop and a function call, plus failure diagnostics. |
| CM-DEL-005 | COMPULSORY | Submit test results and the traceability ledger, and list reused packages, licences and assistance. Every team must be able to explain its compulsory components. |
| CM-DEL-006 | COMPULSORY | The submission is self-contained apart from the public tools authorized in Section 2. Team size, weights, deadlines and procedures are set by course administration. |

| Milestone | Student-owned exit evidence (SRS pp.9–10) |
|---|---|
| M1: environment/scope | Approved tool installation and versions, target validation, compiling a tiny backend-IL sample from Appendix C. |
| M2: lexer/parser | Tokens, AST, grammar coverage, unsupported directive/comment diagnostics. |
| M3: semantics | Symbol tables, scope/type/call/return checks and diagnostics. |
| M4: student IR | Separate readable IR for conditions, loops, calls, short-circuit. |
| M5: lowering/integration | LLVM/QBE IL → .s → .o → executable, correct process return. |
| M6: release | Tests, documentation, traceability, student walkthrough; optional optimizer separately. |

#### 2.2.14 Section 14 — Optional extensions (SRS p.10)

Section 14 catalogues the permitted extensions. Each one must be documented and tested, and must not disturb the baseline.

| ID | Class | Meaning |
|---|---|---|
| OPT-EXT-001 | OPTIONAL | Additional scalar types (`char`, `bool`, floating point), arrays, globals, pointers or aggregates, each with student-developed semantics, lowering, documentation and tests. |
| OPT-EXT-002 | OPTIONAL | Extra operators and literals, `do-while`, `switch` or advanced declarations, as clearly identified and tested extensions. Baseline behaviour must be unchanged. |
| OPT-EXT-003 | OPTIONAL | A second approved backend, allowed only after the selected backend passes the full compulsory suite. "No additional machine-code backend family is preapproved." |
| OPT-EXT-004 | OPTIONAL | Student optimization passes and extra output or reporting, with proof that defined behaviour is preserved. Backend optimization never earns credit. |
| OPT-EXT-005 | OPTIONAL | A team's own assembler, linker or runtime, or external library calls, as documented extensions that the baseline never requires. Preprocessing of C Minor input "remains excluded". |

#### 2.2.15 Section 15 — Change and conflict control (SRS p.10)

Section 15 freezes Version 1.0 as the baseline, requires a course-wide amendment for any change, keeps optional features subordinate to the baseline, and requires regression tests for corrected defects.

| ID | Class | Meaning |
|---|---|---|
| CM-CHG-001 | COMPULSORY | Version 1.0 is the baseline. Any change to compulsory requirements, the grammar, tool families, the target or the acceptance criteria requires "a documented course-wide amendment" before the affected work is evaluated. |
| CM-CHG-002 | COMPULSORY | Optional features preserve baseline mode and are identified in `--capabilities` and in reports. An optional feature cannot replace or excuse a missing compulsory one. |
| CM-CHG-003 | COMPULSORY | Each corrected compulsory defect requires an automated regression case. Silent substitution of previously excluded behaviour is not permitted. |

---

### 2.3 Appendices

#### 2.3.1 Appendix A — Normative compulsory grammar (EBNF) (SRS pp.10–11)

**Notation and status.** Quoted text denotes a literal token, `{X}` means zero or more, `[X]` means optional, and `|` separates alternatives. "Whitespace/comments can separate tokens but cannot change token identities. Lexical and semantic conditions in Sections 3–8 remain normative." (SRS p.10). The appendix has two parts. The first part (p.10) has no sub-numbered heading in the extracted text. The second part is headed "A.2 Expressions and lexical forms" (p.11). It is not clear whether an "A.1" heading exists in the PDF but was lost in extraction; the extracted text does not show one.

**Declarations and statements (SRS p.10).** Productions as given:

```
program           = { external } ;
external          = function_decl | function_def ;
return_type       = "int" | "void" ;
function_decl     = return_type identifier "(" prototype_params ")" ";" ;
function_def      = return_type identifier "(" definition_params ")" block ;
prototype_params  = "void" | prototype_param { "," prototype_param } ;
prototype_param   = "int" [ identifier ] ;
definition_params = "void" | definition_param { "," definition_param } ;
definition_param  = "int" identifier ;
local_decl        = "int" identifier [ "=" assignment_expr ] ";" ;
block             = "{" { block_item } "}" ;
block_item        = local_decl | statement ;
statement         = block | expr_stmt | if_stmt | while_stmt | for_stmt
                  | "break" ";" | "continue" ";"
                  | "return" [ assignment_expr ] ";" ;
expr_stmt         = [ assignment_expr ] ";" ;
if_stmt           = "if" "(" assignment_expr ")" statement [ "else" statement ] ;
while_stmt        = "while" "(" assignment_expr ")" statement ;
for_stmt          = "for" "(" for_init [ assignment_expr ] ";" [ assignment_expr ] ")" statement ;
for_init          = local_decl | [ assignment_expr ] ";" ;
```

**Expressions and lexical forms (A.2, SRS p.11):**

```
assignment_expr = logical_or [ "=" assignment_expr ] ;
logical_or      = logical_and { "||" logical_and } ;
logical_and     = equality { "&&" equality } ;
equality        = relational { ( "==" | "!=" ) relational } ;
relational      = additive { ( "<" | "<=" | ">" | ">=" ) additive } ;
additive        = multiplicative { ( "+" | "-" ) multiplicative } ;
multiplicative  = unary { ( "*" | "/" | "%" ) unary } ;
unary           = ( "+" | "-" | "!" ) unary | primary ;
primary         = integer_literal | identifier [ "(" [ arg_list ] ")" ]
                | "(" assignment_expr ")" ;
arg_list        = assignment_expr { "," assignment_expr } ;
identifier      = (ASCII letter | "_") {ASCII letter | digit | "_"} ;
integer_literal = "0" | ("1" ... "9") {"0" ... "9"} ;
```

**Inventory.** The grammar has 31 nonterminals:

- *Top level and declarations (11):* program, external, return_type, function_decl, function_def, prototype_params, prototype_param, definition_params, definition_param, local_decl, block_item.
- *Statements (7):* block, statement, expr_stmt, if_stmt, while_stmt, for_stmt, for_init.
- *Expressions (10):* assignment_expr, logical_or, logical_and, equality, relational, additive, multiplicative, unary, primary, arg_list.
- *Lexical (2):* identifier, integer_literal.

The terminals are:

- the keywords `int void if else while for break continue return`;
- the punctuators `( ) { } ; ,`;
- the operators `= || && == != < <= > >= + - * / % !`.

Precedence follows the nesting of the productions, from lowest to highest: assignment (right-recursive, so right-associative); then `||`, `&&`, equality, relational, additive and multiplicative (all iterative, so left-associative); then prefix unary; then primary.

**Semantic guards (verbatim summary, SRS p.11).** The left side of an assignment must denote an identifier lvalue (optionally parenthesized). Functions must be visible and have compatible definitions. There are no global declarations, exactly one `int main(void)`, and 0 to 6 parameters. Every `int` function ends with an explicit top-level return expression. "The grammar intentionally permits syntactically shaped but semantically invalid assignments so the semantic analyzer can reject them." On calls: "The ordinary C23 spelling f() is not part of this teaching grammar: functions with zero arguments use f(void) for declarations/definitions and f() when CALLING… No comma operator is included."

#### 2.3.2 Appendix B — Acceptance examples (normative expected outcomes) (SRS pp.11–12)

Appendix B gives four positive programs, each expected to exit with status 0, and a table of negative and boundary cases.

| Example | Content | Demonstrates (SRS wording) |
|---|---|---|
| B.1 Positive: precedence, comments and local variables | `#include` inside a `//` comment, a block comment, `int/**/b = 2;`, and `total = a + b * 3` checked against 16 | "comment handling, token boundaries, precedence and integer expressions" |
| B.2 Positive: prototypes and recursion | Prototype `int fact(int n);` before `main`, and recursive `fact(5) == 120` | "forward prototypes, visible calls, recursion and int returns" |
| B.3 Positive: loops, continue, shadowing and short circuit | A `for` loop over 1..5 that skips 3, an inner shadowed `sum`, and `0 && (touched = 1)` / `1 \|\| (touched = 2)` | "1 + 2 + 4 + 5 = 12, for-loop continue target, independent shadowed local, and skipped short-circuit assignments" |
| B.4 Positive: function arguments and void functions | `void noop(void) { return; }`, and `add(19, 23) == 42` | "void-as-statement calls, int arguments and function results". "The generated executable does not need a custom runtime." |

**B.5 Negative source and boundary cases (SRS p.12):**

| Example / situation | Expected diagnostic category |
|---|---|
| `#include <stdio.h>` at line start | UNSUPPORTED_PREPROCESSING_DIRECTIVE |
| `%:define X 5` | UNSUPPORTED_PREPROCESSING_DIRECTIVE |
| `// #include <stdio.h>` | Valid comment, no preprocessing error |
| `int/**/name = 1;` in a block | Valid separated tokens |
| `int x /* unterminated` | LEXICAL_ERROR |
| `int x = 0x10;` | UNSUPPORTED_FEATURE literal |
| `int x = 2147483648;` | UNSUPPORTED_FEATURE / literal range |
| `int x = 012;` | UNSUPPORTED_FEATURE / leading-zero literal |
| `int x = 5; int x = 6;` same scope | NAME_ERROR |
| `int x[2];` | UNSUPPORTED_FEATURE |
| `float x;` or `int *p;` | UNSUPPORTED_FEATURE |
| `int f(void);` no f definition | NAME_ERROR / undefined function |
| `break;` outside a loop | CONTROL_FLOW_ERROR |
| `int main(void) { if (1) return 0; }` | RETURN_ERROR: missing top-level final return |
| `int main(void) { int x = 2; x++; return 0; }` | UNSUPPORTED_FEATURE operator |
| `int main(void) { return; }` | RETURN_ERROR |
| `void f(void) { return 1; }` | RETURN_ERROR |
| Nonexistent backend executable | BACKEND_ERROR; preserve existing .s |
| File output directory unwritable | IO_ERROR; preserve existing .s |

The appendix adds three notes. Negative snippets are to be wrapped in an otherwise valid program where necessary. Documented equivalent codes are acceptable, but the reported location must identify the real offending input. Positive checks rely on `main` returning 0, not on stdout.

#### 2.3.3 Appendix C — Self-contained tool recipes and backend examples (SRS pp.12–13)

Appendix C states that its reference command sequences and minimal IL samples "define supported integration paths. The student compiler shall generate its own backend IL for submitted source programs." (SRS p.12)

**C.1 LLVM backend path:**

```sh
# cminorcc is the student-developed program.
cminorcc --backend=llvm demo.cm --emit-backend-ir -o demo.ll
llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm demo.ll -o demo.s
gcc -c demo.s -o demo.o
gcc -no-pie demo.o -o demo
./demo
printf 'exit=%s\n' "$?"
```

The appendix also gives an equivalent one-command form, `cminorcc --backend=llvm demo.cm -o demo.s`, in which "the driver internally invokes llc on emitted LLVM IR". "-no-pie simplifies this reference example; alternate compatible ELF linking configurations are permitted if tests pass." (SRS p.13)

**C.2 Minimal LLVM IR smoke-test example** ("For testing tool installation only; not credit as student compiler output"):

```llvm
target triple = "x86_64-pc-linux-gnu"
define i32 @main() {
entry:
    ret i32 0
}
```

**C.3 QBE backend path:**

```sh
cminorcc --backend=qbe demo.cm --emit-backend-ir -o demo.ssa
qbe -t amd64_sysv -o demo.s demo.ssa
gcc -c demo.s -o demo.o
gcc -no-pie demo.o -o demo
./demo
printf 'exit=%s\n' "$?"
```

**C.4 Minimal QBE IL smoke-test example** (also "not credit as student compiler output"):

```
export function w $main() {
@start
    ret 0
}
```

The appendix explains the mapping: "QBE uses w for a 32-bit word and export for the main symbol. LLVM i32 and QBE w map to the compulsory source int. Tools must not receive the original C Minor file as C input."

**C.5 Driver behavior examples:**

```sh
cminorcc sample.cm -o sample.s          # normal compile to assembly
cminorcc --check sample.cm              # semantic validation only
cminorcc --dump-tokens sample.cm        # tokens on stdout
cminorcc --dump-ast sample.cm           # AST on stdout
cminorcc --dump-symbols sample.cm       # symbols on stdout
cminorcc --dump-ir sample.cm            # student IR on stdout
cminorcc --emit-backend-ir sample.cm -o sample.ll
cminorcc --capabilities                 # supported backend/profile
```

"When QBE is selected, --emit-backend-ir shall use the .ssa output format instead of .ll. The normal cminorcc output remains .s, never a .c file compiled by GCC/Clang." (SRS p.13)

#### 2.3.4 Appendix D — Technical references (SRS p.13)

| Reference | URL (as given) |
|---|---|
| LLVM llc reference | https://llvm.org/docs/CommandGuide/llc.html |
| LLVM IR language reference | https://llvm.org/docs/LangRef.html |
| LLVM release 23.1.3 | https://discourse.llvm.org/t/llvm-23-1-3-released/92432 |
| QBE released versions (1.3 on 2026-06-01) | https://c9x.me/compile/releases.html |
| QBE IL | https://c9x.me/compile/doc/il-v1.2.html |
| QBE home | https://c9x.me/compile/ |
| GNU compiler driver | https://gcc.gnu.org/onlinedocs/gcc/Overall-Options.html |
| GNU Binutils assembler | https://sourceware.org/binutils/docs/as/ |
| C23 published standard (background only) | https://www.iso.org/standard/82075.html |

The QBE IL reference points to the `il-v1.2` document, while the reference QBE release is 1.3. This is how the SRS gives it, and it is recorded here without correction.

---

### 2.4 Requirement Summary

The following table summarizes the requirements by section. Page ranges are those on which each section's requirements and tables appear.

| § | Title (body heading) | Pages | Requirement IDs | Compulsory | Optional |
|---|---|---|---|---|---|
| 1 | Scope and ownership | 3 | CM-SCP-001 – CM-SCP-007 | 7 | 0 |
| 2 | Approved external tools and prohibited substitutions | 3–4 | EXT-001 – EXT-010 | 10 | 0 |
| 3 | Compulsory C Minor language profile | 4–5 | CM-LANG-001 – CM-LANG-006 | 6 | 0 |
| 4 | Lexical analysis | 5 | CM-LEX-001 – CM-LEX-007 | 7 | 0 |
| 5 | Syntax analysis and AST | 5 | CM-SYN-001 – CM-SYN-005 | 5 | 0 |
| 6 | Semantic analysis and declarations | 5–6 | CM-SEM-001 – CM-SEM-007 | 7 | 0 |
| 7 | Expressions and evaluation semantics | 6 | CM-EXP-001 – CM-EXP-008 | 8 | 0 |
| 8 | Statements and functions | 6 | CM-STM-001 – CM-STM-006 | 6 | 0 |
| 9 | Student IR and optional optimization | 7 | CM-IR-001 – CM-IR-004; OPT-IR-001 | 4 | 1 |
| 10 | Student lowering, approved backends and executable | 7 | CM-CG-001 – CM-CG-009 | 9 | 0 |
| 11 | Compiler driver and diagnostics | 7–8 | CM-CLI-001 – CM-CLI-005; CM-DIA-001 – CM-DIA-004 | 9 | 0 |
| 12 | Quality minima and verification | 8–9 | CM-NFR-001 – CM-NFR-005; CM-VER-001 – CM-VER-006 | 11 | 0 |
| 13 | Deliverables and milestones | 9–10 | CM-DEL-001 – CM-DEL-006 | 6 | 0 |
| 14 | Optional extensions | 10 | OPT-EXT-001 – OPT-EXT-005 | 0 | 5 |
| 15 | Change and conflict control | 10 | CM-CHG-001 – CM-CHG-003 | 3 | 0 |
| A–D | Appendices | 10–13 | none | 0 | 0 |
| | **Total** | | **104 identifiers** | **98** | **6** |

**Verification of the totals.** Counting the identifiers in the SRS text gives:

- **88** `CM-*` COMPULSORY requirements (7 + 6 + 7 + 5 + 7 + 8 + 6 + 4 + 9 + 5 + 4 + 5 + 6 + 6 + 3);
- **10** `EXT-*` COMPULSORY requirements;
- a compulsory total of **98**;
- **6** OPTIONAL requirements (OPT-IR-001 and OPT-EXT-001 to OPT-EXT-005).

This makes 104 identifiers in all. Every identifier is labelled consistently, with COMPULSORY on all CM-* and EXT-* entries and OPTIONAL on all OPT-* entries. No identifier is duplicated and none is missing within its numbered series.

## Part 3: Technology Stack and Tools

### 3.1 Method of identification

Every technology in this part was found in the repository's build, configuration or dependency files, and its version was checked against real tool output on 2026-12-15. The sources were:

- `compiler/Makefile`, `Makefile`, `Dockerfile`, `Dockerfile.runner`, `Dockerfile.web` and `docker-compose.yml`
- `backend/package.json` and `backend/package-lock.json`
- `frontend/package.json`, `frontend/package-lock.json`, `frontend/tsconfig.json`, `frontend/vite.config.ts`, `frontend/tailwind.config.js`, `frontend/postcss.config.js` and `frontend/playwright.config.ts`
- `.github/workflows/cminor-linux.yml`
- the test and verification scripts under `tests/` and `scripts/`

Versions come from three places:

- **npm packages:** the lock files, which record the installed versions. The `^` ranges in `package.json` are only minimums.
- **Container tools:** `<tool> --version` run inside the local images `cminor-runner:local`, `cminor-verify:alpine`, `cminor-runner-agent:local` and `cminor-studio:local`.
- **Host tools:** the same commands run on the Windows host.

`docs/dependency_versions.md` was used only as a cross-check; differences are listed at the end of 3.9.

### 3.2 Programming languages

| Language | Where used (verified paths) | Responsibility | Version / standard |
|---|---|---|---|
| C (ISO C11) | `compiler/src/*.c`, `compiler/src/c17/*.c`, `compiler/include/`; `scripts/sandbox/cmrun.c`; `tests/unit/ir_validate_test.c` | The whole compiler `cminorcc`: driver, lexers, parsers, semantic analysis, Student IR, LLVM IR lowering, the C17 optimiser and the `llc` invocation. Also the `cmrun` execution supervisor. | `CFLAGS ?= -std=c11 -Wall -Wextra -Wno-unused-function -O0 -g`, with `-D_POSIX_C_SOURCE=200809L` (`compiler/Makefile`) |
| Flex specification | `compiler/src/lexer.l` | C Minor lexical analyser (canonical Linux build) | Flex 2.6.4 |
| Bison grammar | `compiler/src/parser.y` | C Minor LALR parser (canonical Linux build) | GNU Bison 3.8.2 |
| JavaScript (ES modules, Node) | `backend/src/**` (`"type": "module"`); `scripts/sandbox/runner_agent.mjs`; `scripts/api_feature_test.mjs`, `scripts/api_stress.mjs`; `backend/tests/*.test.js` | Express REST API, job orchestration, executors, the runner sidecar agent, API tests | Node ≥ 20 required (`"engines"`). Observed: host v24.11.1, `cminor-studio:local` and `cminor-runner-agent:local` v22.24.0 |
| TypeScript / TSX | `frontend/src/**/*.ts(x)`, `frontend/e2e/studio.spec.ts`, `frontend/vite.config.ts` | React user interface | TypeScript 5.9.3; `target: ES2022`, `jsx: react-jsx`, `strict: true` (`frontend/tsconfig.json`) |
| CSS (Tailwind utilities) | `frontend/src/index.css` (`@tailwind base/components/utilities` plus CSS custom properties) | Styling and the light/dark theme | Tailwind CSS 3.4.19 |
| Python 3 (standard library only) | `tests/run_tests.py`, `tests/cases.py`, `tests/cases_data.py`, `tests/run_c17_tests.py`, `tests/c17/run_robust.py`, `tests/write_pos_examples.py`, `scripts/srs_probe.py`, `scripts/srs_conformance_checks.py`, `backend/scripts/smoke_execution.py` | Test runners and SRS conformance audits. The imports are only `argparse`, `glob`, `hashlib`, `json`, `os`, `re`, `shutil`, `subprocess`, `sys`, `tempfile`, `time`, `pathlib`. There is no pytest. | Host 3.12.10; `cminor-verify:alpine` 3.14.11 |
| POSIX sh / Bash | `scripts/*.sh` (`build.sh`, `build_runner.sh`, `check_environment.sh`, `docker_verify.sh`, `full_verify_linux.sh`, `linux_demo.sh`, `run_demo.sh`, `studio_entrypoint.sh`, `ubuntu_asan_verify.sh`) | Linux builds, demos, verification in Docker, the container entrypoint | — |
| Windows PowerShell | `scripts/full_verify.ps1`, `scripts/build_runner.ps1` | One-command verification on the Windows host; building the runner image | Windows PowerShell 5.1 or later (header of `full_verify.ps1`) |
| GNU Make | `compiler/Makefile`, root `Makefile` | Build orchestration | GNU Make 4.4.1 |
| YAML | `docker-compose.yml`, `.github/workflows/cminor-linux.yml` | Container orchestration and CI | — |

### 3.3 Compiler-construction tools

| Tool | What it is | Why and where used | Responsibility | Version (observed) |
|---|---|---|---|---|
| **Flex** | Scanner generator | `compiler/Makefile` rule `flex -o $(GEN_DIR)/lex.yy.c $(SRC_DIR)/lexer.l`. Used only when `USE_FLEX_BISON=1`, which is the default on non-Windows systems and is forced in every Dockerfile and in CI. | Generates the C Minor scanner (`yylex`). `compiler/src/flex_tokenize.c` exposes it for `--dump-tokens`. | 2.6.4 (`cminor-verify:alpine`; host MSYS `C:\msys64\usr\bin\flex`) |
| **GNU Bison** | LALR(1) parser generator | `bison -d -o $(GEN_DIR)/parser.tab.c $(SRC_DIR)/parser.y`, called from `compiler/src/parse_fb.c` | Generates the C Minor parser (`yyparse`). CI checks that both symbols are linked: `nm ./cminorcc \| grep -E ' T yyparse$\| T yylex$'`. | 3.8.2 |
| Handwritten fallback front end | Recursive-descent parser and lexer support in C | `compiler/src/parser_rd.c`, `lexer_support.c`, `parser_bison_stubs.c`. Selected when `USE_FLEX_BISON=0`, the Windows/MinGW default. | Native Windows build only; this is not the SRS reference build | — |
| Extended C (C17) front end | Handwritten lexer, preprocessor and parser | `compiler/src/c17/c17_lex.c`, `c17_pp.c`, `c17_parse.c`, `c17_sema.c`, `c17_ir.c`, `c17_opt.c`, `c17_llvm.c`, `c17_driver.c`. Enabled with `--lang=c17`. | Optional extension. It does **not** use Flex/Bison: no `yylex`/`yyparse` references under `compiler/src/c17/`. | — |
| **LLVM `llc`** | LLVM static compiler (IR → assembly) | Called by `cminorcc` itself in `compiler/src/backend.c` with argv `{llc, "-O0", "-mtriple=" CMINOR_TARGET_TRIPLE, "-march=x86-64", "-filetype=asm", ll_path, "-o", tmp_s}`. The tool is found via `CMINOR_LLC`, then `llc`/`llc19` on `PATH`, then `/usr/lib/llvm19/bin/llc`. | Back end only: lowers the student-generated LLVM IR text to x86-64 GNU assembly | 20.1.8 in `cminor-runner:local`, `cminor-verify:alpine` and `cminor-studio:local` (Alpine `llvm20`); 22.1.8 on host; 18.1.3 on Ubuntu 24.04 (per docs) |
| **GCC** (with binutils `as`/`ld` and musl) | C toolchain driver | Never given C Minor or C17 source. The backend uses it only for `gcc -c output.s -o output.o` and `gcc -no-pie output.o -o program [-lm]` (`buildBackend` in `backend/src/services/compilerService.js`; `DockerExecutor.cc()` runs `gcc`; the runner agent maps `cc` to `/usr/bin/gcc`). It also builds `cminorcc` and `cmrun`. | Assemble and link the generated assembly; build the compiler | Runner image: gcc (Alpine 14.2.0), GNU ld 2.44 (Alpine 3.22.8). Verify image: gcc 15.2.0 on Alpine 3.25.0. Host: gcc 16.2.0 (MSYS2 UCRT64). |
| **clang** | C front end and assembler driver | On native Windows, `backend/src/config/index.js` sets `gccPath` to `clang`. The comment explains that GNU `as` cannot assemble newer LLVM's Windows SEH directives. `tests/run_c17_tests.py` also uses `clang` for linking on Windows. The verify image installs it only for the CM-VER-005 verification oracle. | Assembler/linker on Windows; test oracle | Host 22.1.8 (`x86_64-w64-windows-gnu`); `cminor-verify:alpine` 23.1.6 |
| AddressSanitizer / UBSan | Compiler instrumentation | `compiler/Makefile` target `sanitizer` (`-fsanitize=address,undefined`); `scripts/ubuntu_asan_verify.sh` | Memory-safety verification of the compiler | gcc 13.3.0 on Ubuntu 24.04 (per docs) |

### 3.4 Front end (Studio UI)

| Technology | Evidence | Role | Installed version (lock file) |
|---|---|---|---|
| **React** + React DOM | `frontend/src/main.tsx` (`ReactDOM.createRoot`, `React.StrictMode`) | Component UI | 18.3.1 |
| **Vite** + `@vitejs/plugin-react` | `frontend/vite.config.ts`; scripts `vite`, `vite build`, `vite preview` | Dev server on 127.0.0.1:5173 with `/api` proxy; production bundling; preview server in the Docker image | 6.4.6 / 4.7.0 |
| **Monaco Editor** via `@monaco-editor/react` | `frontend/src/features/editor/SourceEditor.tsx` | Source editor: custom `cminor-dark`/`cminor-light` themes, diagnostics as model markers (`setModelMarkers`), Ctrl/Cmd+Enter (Run) and Ctrl/Cmd+S (Save) commands, Format action through `utils/formatC.ts` | `@monaco-editor/react` 4.7.0, `@monaco-editor/loader` 1.7.0. `monaco-editor` 0.58.0 is installed only as a peer/type dependency (see note below). |
| CodeMirror | — | **Not used.** It does not appear in either `package.json`. | — |
| **React Router** (`react-router-dom`) | `main.tsx` (`BrowserRouter`), `App.tsx` (`Routes`/`Route` for `/`, `/language`, `/verification`, `/about`), `layouts/AppShell.tsx` (`NavLink`) | Client-side page routing | 7.18.7 |
| **TanStack Query** | `main.tsx` (`QueryClient` with `retry: 1, refetchOnWindowFocus: false`); `useQuery` in `App.tsx`, `WorkspacePage.tsx`, `VerificationPage.tsx` | Server-state cache for GET endpoints | 5.108.7 |
| State management | Local React `useState`/`useRef` in `pages/WorkspacePage.tsx`, plus `localStorage` keys `cminor-studio-draft`, `cminor-studio-stdin`, `cminor-studio-lang` | UI state | **No Redux, Zustand or other global store** |
| API client | `frontend/src/services/api.ts`: native `fetch` wrapped by `request<T>()`, with `AbortSignal` support | HTTP calls | **No axios** |
| **@xyflow/react** (React Flow) | `features/ast/AstViewer.tsx`, `features/cfg/CfgViewer.tsx` (lazy-loaded with `React.lazy`) | Graph rendering of the AST and the per-function CFG | 12.12.1 |
| **Tailwind CSS** + PostCSS + Autoprefixer | `frontend/tailwind.config.js` (`darkMode: 'class'`, theme mapped to CSS variables), `frontend/postcss.config.js`, `src/index.css` | Utility-first styling | 3.4.19 / 8.5.34 / 10.7.1 |
| lucide-react | Icons in `WorkspacePage.tsx`, `AppShell.tsx`, `ArtifactMenu.tsx` | Icon set | 0.474.0 |
| clsx | Declared in `package.json` | Class-name helper | 2.1.1 |
| Web fonts | `frontend/index.html` loads IBM Plex Sans and JetBrains Mono from `fonts.googleapis.com` | Typography | external CDN |

**Note on Monaco loading.** `@monaco-editor/react` uses `@monaco-editor/loader`. Its default configuration loads Monaco at run time from `https://cdn.jsdelivr.net/npm/monaco-editor@0.55.1/min/vs`. The project never calls `loader.config({ monaco })`, and the built bundle `frontend/dist/assets/index-*.js` contains that jsDelivr URL. Monaco is therefore **not bundled**: the browser needs Internet access to show the editor, and the editor version actually used is 0.55.1. The locally installed `monaco-editor` 0.58.0 serves only the `typeof import('monaco-editor')` type references.

**Note on syntax highlighting.** `utils/cminorLanguage.ts` registers a Monarch language `cminor`, but `SourceEditor.tsx` renders `<Editor language="c" …>`. The editor therefore uses Monaco's built-in C highlighting, and the registered `cminor` grammar is never applied to the model.

### 3.5 Back end (Studio API)

| Technology | Evidence | Role | Installed version |
|---|---|---|---|
| **Node.js** | `backend/src/server.js`; `node:child_process.spawn` in `backend/src/compiler/processAdapter.js` (always `shell: false`) | Runtime; process spawning for `cminorcc`, `gcc` and `docker` | See 3.2 |
| **Express** | `backend/src/app.js` (`createApp`), `routes/compiler.js` (`Router`) | HTTP server and routing; `express.json` body parsing with a computed size limit | 4.22.3 |
| **helmet** | `app.use(helmet({ contentSecurityPolicy: false }))` | Security headers; the live server returns `X-Content-Type-Options`, `X-Frame-Options: SAMEORIGIN`, `Strict-Transport-Security`, … | 8.3.1 |
| **cors** | Origin callback that allows only `config.corsOrigin` (default `http://127.0.0.1:5173,http://localhost:5173`, set by `CORS_ORIGIN`); `credentials: false` | Cross-origin policy | 2.8.6 |
| **express-rate-limit** | `rateLimit({ windowMs: RATE_LIMIT_WINDOW_MS (60 000), max: RATE_LIMIT_MAX (120), standardHeaders: true })` | Per-client request throttling; returns 429 `RATE_LIMITED` | 7.5.1 |
| **morgan** | `morgan(nodeEnv === 'production' ? 'combined' : 'dev')` | Access logging | 1.12.1 |
| **uuid** | `v4` in `services/compilerService.js` (`baseJob`) | Job identifiers | 11.1.1 |
| Validation | Handwritten checks in `controllers/compilerController.js` (`requireSource`) and `services/compilerService.js` (`validateSource`, `validateLang`, `validateStdin`) | Request validation | **No Joi, Zod or express-validator** |
| Persistence | In-memory `Map` in `services/jobStore.js` plus per-job directories under `backend/.jobs` (`JOBS_DIR`) | Job records and artifacts with a 5-minute TTL | **No database** |

### 3.6 Execution sandbox and container tools

| Technology | Evidence | Role | Version |
|---|---|---|---|
| **Docker Engine / Desktop** | `backend/src/compiler/sandbox.js` (`DockerExecutor`, `buildDockerRunArgs`, `runInFreshSandbox`); auto-detected by `dockerAvailable()` in `config/index.js` | Per-job throwaway containers (`CMINOR_EXECUTOR=docker`); verification images | Docker 29.9.2 |
| **Docker Compose** | `docker-compose.yml` (services `runner-image`, `runner`, `studio`; internal network `sandbox`) | Two-container deployment (`CMINOR_EXECUTOR=remote`) | Compose v5.6.1 |
| Alpine Linux images | `Dockerfile.runner` (`FROM alpine:3.22`, stages `build`, `runner`, `agent`); `Dockerfile` and `Dockerfile.web` (`FROM postgres:16-alpine`, used only as a locally available Alpine base) | Toolchain images: `cminor-runner:local`, `cminor-runner-agent:local`, `cminor-verify:alpine` (built from the root `Dockerfile`, per `docs/dependency_versions.md` and `scripts/docker_verify.sh`), `cminor-studio:local` | Alpine 3.22.8 (runner); 3.25.0 (verify, studio) |
| `cmrun` supervisor (C) | `scripts/sandbox/cmrun.c`, compiled in `Dockerfile.runner` | Wall-clock kill, rlimits, Landlock write restriction, exact exit/signal status | Built with Alpine gcc |
| Runner agent (Node) | `scripts/sandbox/runner_agent.mjs` | Internal HTTP job server inside the compose `runner` sidecar | Node v22.24.0 |
| tini (`init: true`) | `docker-compose.yml` `runner` service | Reaps orphaned processes inside the runner | Supplied by Docker |

### 3.7 Build, development and version-control tools

| Tool | Where | Responsibility | Version |
|---|---|---|---|
| GNU Make / `mingw32-make` | `compiler/Makefile` (targets `all`, `flex-bison`, `sanitizer`, `versions`, `clean`, `test`, `demo`, `verify`); root `Makefile` (`build`, `test`, `demo`, `studio-install`, `studio-test`, `studio-up`, `studio-down`) | Compiler and Studio builds | 4.4.1 |
| npm | `backend/package.json` (`start`, `dev` = `node --watch`, `test` = `node --test tests/**/*.test.js`); `frontend/package.json` (`dev`, `build`, `preview`, `test` = `vitest run`, `test:e2e` = `playwright test`) | Dependency management and scripts; lock files are `lockfileVersion` 3 | Host 11.6.2; studio image 12.2.3 |
| Git | Repository | Version control | 2.54.0.windows.1 |
| GitHub Actions | `.github/workflows/cminor-linux.yml`: job `verify` on `ubuntu-24.04`. Steps: apt install `build-essential flex bison llvm clang binutils make python3 file`; record versions; build with `USE_FLEX_BISON=1`; check the `yyparse`/`yylex` symbols; `tests/run_tests.py`; `scripts/run_demo.sh`; `scripts/ubuntu_asan_verify.sh`; upload artifacts | Continuous integration (compiler only: no Node or frontend steps) | `actions/checkout@v4`, `actions/upload-artifact@v4` |
| MSYS2 UCRT64 | `C:\msys64\ucrt64\bin`, which `backend/src/config/index.js` prepends to `PATH` on Windows (`MSYS2_BIN`) | Native Windows toolchain (gcc, clang, llc, mingw32-make) | See 3.3 |
| CMake | — | **Not used.** There is no `CMakeLists.txt`; the build is Make-only. | — |

### 3.8 Testing and verification tools

| Suite / tool | Path | What it does | Technology |
|---|---|---|---|
| Main CLI suite | `tests/run_tests.py` (+ `tests/cases.py`, `tests/cases_data.py`, `tests/fixtures/`) | "functional, robustness, boundary, native e2e" tests of `cminorcc`. The recorded summary served by the API reports PASS 275, FAIL 0 (positive 36, negative 36, malformed 100, native 37, boundary 8). | Python 3 stdlib |
| C17 suite | `tests/run_c17_tests.py`, `tests/c17/*.c` with `.out`/`.in`/`.exit`, `tests/c17/neg/`, `tests/c17/opt/` | Compiles with `cminorcc --lang=c17 prog.c -o prog.s` only. Links with `gcc -no-pie … -lm` (Linux) or `clang` (Windows), then compares stdout and exit code. Covers negative diagnostics and `--opt`. | Python 3 |
| C17 robustness | `tests/c17/run_robust.py`, `tests/c17/robust/` | Each malformed input must exit 1 with a categorised diagnostic within 5 s | Python 3 |
| SRS probe | `scripts/srs_probe.py` | "Independent SRS probe for cminorcc (read-only audit; runs on a copy)" | Python 3 |
| SRS conformance checks | `scripts/srs_conformance_checks.py` | Automated checks for EXT-005, EXT-009, CM-SEM-007, CM-VER-001/005, CM-DEL-001/002/003/005 | Python 3 stdlib |
| Golden tests | `tests/golden/cminor/` (180 files: `*.tokens.txt`, `*.ast.txt`, `*.symbols.txt`, `*.ir.txt`, `*.ll`) | `scripts/full_verify_linux.sh` requires the dumps to be byte-identical (`cmp -s`) | sh |
| C unit test | `tests/unit/ir_validate_test.c` | IR validation unit test | C |
| Backend unit/integration | `backend/tests/{api.integration,optimizer,parsers,runner,sandbox,validation}.test.js` | `node --test`: about 41 `test(`/`it(` cases (counted by grep) | Node built-in test runner |
| Frontend unit | `frontend/src/utils/{artifacts,formatC,hashStub,language,optIr}.test.ts` | Vitest in a `jsdom` environment (`vite.config.ts` `test`); `hashStub.test.ts` is a trivial smoke test | Vitest 3.2.7, jsdom 26.1.0 |
| Frontend end-to-end | `frontend/e2e/studio.spec.ts`, `frontend/playwright.config.ts` (`baseURL http://127.0.0.1:5173`) | Browser tests against a running Studio ("analyzes via real API") | @playwright/test 1.65.2 |
| API feature and stress tests | `scripts/api_feature_test.mjs` (every example against expected exits), `scripts/api_stress.mjs` (4 rounds × 8 concurrent runs; each must get its own result) | Black-box API verification | Node |
| API smoke | `backend/scripts/smoke_execution.py` | Execution-semantics smoke test | Python 3 |
| Full verification | `scripts/full_verify.ps1`. Sections: `linux` (runs `scripts/full_verify_linux.sh` inside `cminor-verify:alpine` with `--network none` and a read-only mount), `windows` (native MinGW build with `USE_FLEX_BISON=0`), `unit` (`npm test`, `tsc --noEmit`, `vitest run`, `vite build`), `api` (feature test, stress test, leftover `cminor-job-` container check) | One-command verification on the Windows host | PowerShell + Docker |
| Other verification scripts | `scripts/docker_verify.sh`, `scripts/ubuntu_asan_verify.sh`, `scripts/run_demo.sh`, `scripts/linux_demo.sh`, `scripts/check_environment.sh` | Docker verification, the sanitizer suite, demos, environment check | sh/bash |

### 3.9 Consolidated version table (observed with real commands)

| Component | Host (Windows 11) | `cminor-runner:local` | `cminor-verify:alpine` | `cminor-studio:local` |
|---|---|---|---|---|
| OS base | Windows + MSYS2 UCRT64 | Alpine 3.22.8 | Alpine 3.25.0 | Alpine 3.25.0 |
| cminorcc | built locally (`cminorcc.exe`) | `cminorcc 0.1.0` | built from source by the suite | built in image |
| LLVM `llc` | 22.1.8 | 20.1.8 | 20.1.8 | 20.1.8 |
| gcc | 16.2.0 | 14.2.0 | 15.2.0 | — |
| clang | 22.1.8 | — | 23.1.6 (oracle only) | — |
| GNU ld | — | 2.44 | — | — |
| flex / bison | 2.6.4 / 3.8.2 (MSYS `usr/bin`) | build stage only | 2.6.4 / 3.8.2 | installed |
| Python | 3.12.10 | — | 3.14.11 | installed |
| make | 4.4.1 | — | 4.4.1 | installed |
| Node / npm | v24.11.1 / 11.6.2 | — | — | v22.24.0 / 12.2.3 |
| Docker / Compose / Git | 29.9.2 / v5.6.1 / 2.54.0 | — | — | — |

Discrepancies found while cross-checking:

- `docs/dependency_versions.md` says flex/bison are "not installed on the Windows host". Flex 2.6.4 and Bison 3.8.2 are in fact present in `C:\msys64\usr\bin` (MSYS environment). They are not in `ucrt64\bin`, and the Windows build still uses `USE_FLEX_BISON=0` by default.
- `docs/implementation_status.md` still names "LLVM 19.1.7" for `cminor-verify:alpine`. The image now contains LLVM 20.1.8, as `docs/dependency_versions.md` correctly records.
- The sandbox image that actually runs Studio jobs (`cminor-runner:local`, Alpine 3.22) links with **gcc 14.2.0**. That is a different version from the verify image (gcc 15.2.0).

---

## Part 4: System Architecture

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

### 4.2 Execution environments: Request flow, executors and limits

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

## Part 5: Six Compiler Phases — Detailed Implementation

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

### 5.1 Lexical Analysis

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
| Arrays / bitwise / member | `"["\|"]"`, `"&"\|"\|"\|"^"\|"~"`, `"."\|":"` | `UNSUPPORTED_FEATURE` with a specific message ("arrays are not supported in C Minor", "bitwise operators …") |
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

### 5.2 Syntax Analysis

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

### 5.3 Semantic Analysis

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

### 5.4 Intermediate Code Generation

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

### 5.5 Code Optimization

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

### 5.6 Target Code Generation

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
| `call` | `call i32 @f(...)` or `call void @f(...)` |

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

## Part 6: Online Compiler Workflow

### 6.1 Overview

The Studio is a browser IDE that wraps the student compiler `cminorcc`. The React client (`frontend/src`) sends the source text to the Express API (`backend/src`). The API writes it to a per-job directory and calls `cminorcc` once per stage dump, through one of three executors (`docker`, `remote`, `local`) defined in `backend/src/compiler/sandbox.js`. It then parses the textual dumps into JSON (`backend/src/compiler/parsers/*.js`) and returns one result object, which the UI shows in tabs.

Every view comes from real compiler output; no mock data was found. A search for `mock`, `fake` and `dummy` in `frontend/src` and `backend/src` returns nothing, and the API's parsers only reformat `cminorcc` stdout/stderr. The only static content is the text of the Language and About pages, described in 6.6.

### 6.2 The user journey in the Workspace (`frontend/src/pages/WorkspacePage.tsx`)

1. **Open the Workspace.** Route `/` (`App.tsx`) renders `WorkspacePage` inside `AppShell`. On load, `App.tsx` polls `GET /api/health` every 30 s to drive the header pill ("Toolchain live", "Offline" or "Connecting"). It also fetches `GET /api/compiler/capabilities` and shows `capabilities.fields.compiler` (e.g. `cminorcc 0.1.0`) as the version badge.
2. **Write code.** The Monaco editor (`features/editor/SourceEditor.tsx`) is preloaded with the last draft from `localStorage['cminor-studio-draft']`, or with `DEFAULT_SOURCES[lang]` from `utils/language.ts`. Each edit is saved back to `localStorage`. The toolbar offers **New**, **Open** (reads a local `.cm`/`.c` file; `langFromFilename` switches the mode by extension), **Save** (downloads the editor text as a Blob) and **Format** (`utils/formatC.ts`; brace-based re-indent that keeps an undo stop).
3. **Choose the language mode.** A `<select aria-label="Language mode">` offers `cminor` → "C Minor (SRS)" and `c17` → "C17 (Extended)" (`LANG_LABELS`). The choice is stored in `localStorage['cminor-studio-lang']`, renames the file extension (`filenameForLang`) and clears the previous result. The mode is sent as `lang` in every compile request. The backend then adds `--lang=c17` to every `cminorcc` call (`langArgs`), stores the source as `input.c` instead of `input.cm`, raises the source limit from 32 KiB to 256 KiB, and links with `-lm`.
4. **Load an example.** The examples query (`useQuery(['examples'])` → `GET /api/compiler/examples`) fills a "Load example…" drop-down grouped by language (`<optgroup>` per `LANG_LABELS`). Only entries with `available: true` are shown, meaning the file exists under `EXAMPLES_DIR`. Choosing one calls `GET /api/compiler/examples/:id`, then sets the language, the source text and the sample stdin (e.g. `c17_sum_scanf` brings `stdin: '12 30\n'`). The catalogue is the fixed list `EXAMPLE_META` (16 C Minor files) plus `C17_EXAMPLE_META` (6 C17 files) in `compilerService.js`. The source text is read from disk.
5. **Check / Analyze / Compile / Run / Stop.** See 6.3. All four action buttons call `runAction(kind)`. This aborts any request still in flight, creates a new `AbortController`, calls `api.check|analyze|compile|run`, and stores `res.result`. Ctrl/Cmd+Enter triggers Run, both inside Monaco (`editor.addCommand`) and outside it (window `keydown` listener).
6. **Inspect results.** The pipeline chips, the nine result tabs, the Diagnostics panel and the Artifacts menu are described in 6.4–6.5. If the editor text changes after a request, `isStale` becomes true. The UI then shows a "Stale results" pill and blanks the views instead of showing outdated data.

### 6.3 Exactly what each action does

All four endpoints go through `withJob` in `backend/src/services/compilerService.js`:

1. Validate the source (`validateSource`) and, for Run, stdin (`validateStdin`).
2. Enter the concurrency gate (`withConcurrency`).
3. Create a job record (`baseJob`: UUID v4, SHA-256 of the source, all stages `pending`, `run` stage `skipped`).
4. Write `input.cm` or `input.c` into `JOBS_DIR/<jobId>`.
5. Create the executor (`createExecutor`), run the stages, and always call `ex.close()` in `finally`.

The `cminorcc` calls run with the job directory as the working directory and use job-relative file names.

| Action | Frontend call | `cminorcc` invocations (in order) | Assemble / link / run? | Default tab after success |
|---|---|---|---|---|
| **Check** | `api.check` → `POST /api/compiler/check` | `cminorcc [--lang=c17] --check input.*`. Only if that fails, `failByStageDumps` also runs `--dump-tokens` (and `--dump-ast` if tokens succeeded) to decide which stage failed: lexical, syntax or semantic. | No | unchanged; diagnostics are the main view |
| **Analyze** | `api.analyze` → `POST /api/compiler/analyze` | `analyzeSourceInner`: `--check`; `--dump-tokens`; then, if the check passed, `--dump-ast`, `--dump-symbols`, `--dump-ir`; in C17 mode also `--dump-opt-ir` | No. `llvm_ir`, `assembly`, `object` and `executable` are set to `skipped`. | `tokens` |
| **Compile** | `api.compile` → `POST /api/compiler/compile` | Everything Analyze does, then `buildBackend`: `--emit-backend-ir input.* -o output.ll` (LLVM IR stage); `cminorcc input.* -o output.s` (assembly stage — `cminorcc` itself runs `llc -O0 -mtriple=… -march=x86-64 -filetype=asm`, see `compiler/src/backend.c`) | Yes: `gcc -c output.s -o output.o`, then `gcc -no-pie output.o -o program` (plus `-lm` in C17 mode). Not run. | `llvm` (or `exec` if `compile_error`/`link_error`) |
| **Run** | `api.run(source, lang, lang === 'c17' ? stdin : '', signal)` → `POST /api/compiler/run` | Same as Compile (front end timed as `frontendMs`, then `llvmMs`, `assemblyMs`, `objectMs`, `linkMs`) | Yes, and then `ex.runProgram('program', { input: stdin, timeoutMs: RUN_TIMEOUT_MS = 5000 })` under `cmrun` | `exec` |

Points that matter for describing the behaviour precisely:

- **Real compilation only.** GCC/clang only assemble and link the `.s` that `cminorcc` produced. The source file is never passed to them.
- **C17 optimiser.** `--dump-opt-ir` is shown for comparison only. The executable is still built **without** `--opt` (comment in `analyzeSourceInner`). C Minor mode has no optimiser.
- **stdin handling.** In C Minor mode the UI sends an empty stdin; the Execution tab says "Standard input is not available in C Minor (SRS) mode". In C17 mode a textarea is sent as `stdin`. The client checks 64 KiB (`STDIN_MAX_BYTES`) and the server checks it again (`MAX_STDIN_BYTES`, `STDIN_TOO_LARGE`). `normalizeProgramInput` strips a leading UTF-8 BOM before the bytes are written to the program's stdin.
- **Program exit code is not an error.** A non-zero exit from a program that finished normally gives `status: 'ok'` and `stages.run: passed`. The code is reported in `runtimeExit`/`execution.exitCode`. Termination by a signal gives `run_error`, a timeout gives `run_timeout`, and cancellation gives `cancelled`.
- **Stop.** The Stop button calls `abortRef.current.abort()`. The `fetch` is aborted. In development, the Vite proxy's `configure` hook destroys the upstream request (`proxyReq.destroy()`) when the browser connection closes. For **Run only**, `attachRequestCancel` in `controllers/compilerController.js` listens for `res.on('close')` and calls `tracker.cancel('client_aborted')`. That SIGKILLs the job's tracked child processes and runs the `onCancel` hooks: `DockerExecutor.close()` → `docker rm -f cminor-job-<id>`, or `RemoteExecutor.close()` → abort the in-flight fetches to the runner. The **Check, Analyze and Compile handlers attach no tracker**, so aborting them only stops the browser from waiting; the server finishes that job, which is bounded by `COMPILE_TIMEOUT_MS = 15000` per step.

### 6.4 Pipeline stage chips (`features/compiler/PipelineBar.tsx`)

Ten chips map one-to-one onto `result.stages` keys set by the backend:

| Stage key | Chip label | Set by (`compilerService.js`) | Clicking opens tab |
|---|---|---|---|
| `source` | Source | always `passed` in `baseJob` | editor |
| `lexical` | Lexical | `--dump-tokens` exit code (`tokenCount` recorded) | Tokens |
| `syntax` | Syntax | `--dump-ast` exit code | AST |
| `semantic` | Semantic | `--dump-symbols` exit code, or `failFromDiagnostics` | Symbols |
| `student_ir` | Student IR | `--dump-ir` exit code | Student IR |
| `llvm_ir` | LLVM | `--emit-backend-ir` | LLVM IR |
| `assembly` | Assembly | `cminorcc … -o output.s` | Assembly |
| `object` | Object | `gcc -c` | Execution |
| `executable` | Executable | `gcc -no-pie` link | Execution |
| `run` | Run | `cmrun` result | Execution |

Status values are `pending | running | passed | failed | skipped` (the `STAGE` constant). Colours are assigned by `tone()`. After a failure, `failFromDiagnostics` and `skipBackend` mark every later stage `skipped`.

### 6.5 Result tabs and their data sources

| Tab (`WorkspacePage` `tabs`) | Component | JSON field | Real source |
|---|---|---|---|
| Tokens | `features/tokens/TokenViewer.tsx` (filter by kind, search, click → editor position) | `result.tokens[]` (`index, line, column, kind, lexeme, int_value?`) | `cminorcc --dump-tokens` stdout parsed by `parsers/tokens.js` (`line:col\tKIND\tlexeme`) |
| AST | `features/ast/AstViewer.tsx` (React Flow tree with a custom depth layout; lazy-loaded) | `result.ast` (`rootId, nodes, edges, text`) | `--dump-ast` indented text parsed by `parsers/ast.js` (`@line:col` spans, node categories) |
| Symbols | `features/symbols/SymbolViewer.tsx` (scope filter, search) | `result.symbols[]` | `--dump-symbols` parsed by `parsers/symbols.js` (`SYM_RE`) |
| Student IR | `features/ir/IrViewer.tsx` ("Student Three-Address Code (independent of LLVM IR)", Copy button) | `result.studentIr.text` (plus `functions`, `instructions`) | `--dump-ir` via `parseStudentIr` (`parsers/ir.js`) |
| Optimized IR | `features/ir/OptimizedIrViewer.tsx` | `result.optimizedIr` (`text, functions, instructions, stats{passes[], instructionsBefore, instructionsAfter, iterations}` or `{error}`) | C17 only: `--dump-opt-ir`, with the stats header parsed by `parseOptStats`. In C Minor mode it shows `CMINOR_NO_OPT_MESSAGE`. A live run reported 11 passes, instructions 12 → 11, 2 iterations. |
| CFG | `features/cfg/CfgViewer.tsx` (React Flow, per function; lazy-loaded) | `result.cfg[]` (`function, blocks, edges`) | Built in `parseStudentIr` from the labels and branch instructions of the real `--dump-ir` text (unconditional / true / false successors, plus fall-through edges) |
| LLVM IR | `features/ir/CodeArtifactViewer.tsx` (Copy, Download as `data:` URL) | `result.llvmIr` | Text of `output.ll` written by `--emit-backend-ir` |
| Assembly | `CodeArtifactViewer` ("x86-64 Assembly") | `result.assembly` | Text of `output.s` written by `cminorcc` via `llc` |
| Execution | `features/execution/ExecutionPanel.tsx`: I/O note, stdin textarea (C17), sandbox/limits pills, status cards (exit code, signal, timeout), stdout/stderr console, truncation warning, Copy Output, Clear | `result.execution`, `result.timings`, `result.languageNotes` | The actual process run under `cmrun`, captured by `runProcess`. A live C17 run returned `stdout: "Sum = 42\n"`, `exitCode: 3`, `outcome: "finished"`. |

**Diagnostics panel** (`features/diagnostics/DiagnosticsPanel.tsx`, split pane at the bottom). It lists `result.diagnostics[]`: `severity, category, path, line, column, message, raw`. These come from `cminorcc` stderr, parsed by `parsers/diagnostics.js` (`path:line:col: severity [CATEGORY]: message`) and deduplicated (`dedupeDiagnostics`). Clicking a diagnostic moves the editor to its position. The same diagnostics appear as Monaco markers. The header shows `exit <compilerExit> / runtime <runtimeExit>`, and the execution summary shows outcome, exit, signal, timedOut and duration.

**Artifacts menu** (`features/artifacts/ArtifactMenu.tsx` + `utils/artifacts.ts` `buildArtifactLinks`). It shows plain `<a href download>` links to `GET /api/compiler/artifacts/:jobId/:type`, in the order `source` (always offered), `llvm_ir`, `assembly`, `object`, `executable`. The last four appear only when they are listed with `available: true` in `result.artifacts[]`, which `fileMeta` builds by `stat`-ing the real files.

**Footer.** Language, back end (`capabilities.fields.backends` or `result.backend`), target triple, cursor position, the first 8 characters of the job ID, and the status.

### 6.6 Other pages

| Page | Route | Data source |
|---|---|---|
| Verification (`pages/VerificationPage.tsx`) | `/verification` | `GET /api/compiler/tests/summary`. This returns the recorded files in `VERIFICATION_DIR` (`outputs/verification/test_summary.json`, the tails of `test_results_linux.txt`, `test_results_asan_ubuntu.txt` and `asan_ubuntu_result.txt`). The API labels it "Historical verification artifacts from the CLI suite. Not a live re-run." The page shows the summary counters as cards plus the Linux and ASan log tails. |
| Language (`pages/LanguagePage.tsx`) | `/language` | **Static JSX**, with no API call: supported and unsupported features and the limits (32 KiB, 4000 tokens, 16 nesting levels, 6 params, 64 locals/block, 2048 chars/line). It points to `C_Minor_Compiler_SRS_v1_0.pdf` and describes C Minor only, not C17. |
| About (`pages/AboutPage.tsx`) | `/about` | **Static JSX**: pipeline string `Source → Flex → Bison/AST → Semantics → Student TAC → LLVM IR → llc → .s → gcc → ELF`, tool roles, and the security note "Trusted local demonstration on localhost. Docker alone is not a complete public sandbox." |

### 6.7 Execution sandbox and security mechanisms (as implemented)

**Executor selection** (`backend/src/config/index.js`). `CMINOR_EXECUTOR` may be `docker`, `remote` or `local`. The default is `auto`, which picks `docker` if `docker version` answers within 8 s and `local` otherwise. The running development backend reports `executor.kind = "docker"`, `setting = "auto"`. `runEnabled()` returns `allowNativeRun && (executor is docker or remote, or ALLOW_UNSANDBOXED_RUN=1)`.

**(a) Docker executor: one throwaway container per job.** The `DockerExecutor` class uses `buildDockerRunArgs`, which produces:

```
docker run -d --rm --name cminor-job-<jobId> --network none
  --memory 256m --memory-swap 256m --cpus 1 --pids-limit 64
  --read-only --tmpfs /tmp:rw,exec,nosuid,size=64m
  --cap-drop ALL --security-opt no-new-privileges --user 10001:10001
  --mount type=bind,src=<jobDir>,dst=/job   (or a volume sub-path when CMINOR_JOBS_VOLUME is set)
  -w /job --label cminor.sandbox=1 cminor-runner:local sleep 180
```

The limits come from `SANDBOX_MEMORY_MB`, `SANDBOX_CPUS`, `SANDBOX_PIDS`, `SANDBOX_TMPFS_MB` and `SANDBOX_CONTAINER_TTL_SEC`. Every toolchain step then runs as `docker exec -i cminor-job-<id> cminorcc|gcc …`. The program itself runs through `buildDockerExecProgramArgs`:

```
docker exec -i -e CMRUN_WRITABLE=/tmp -e CMRUN_WRITE_DEVS=1 -e TMPDIR=/tmp cminor-job-<id> cmrun <timeoutMs> /job/.cmrun-<random> ./program
```

The container is removed by `docker rm -f` in `close()`: at the end of the job, after a step timeout, or on cancellation. `Dockerfile.runner` creates the non-root user `runner` (uid 10001) and sets `USER 10001:10001`. Health and capabilities calls use `runInFreshSandbox` (`--network none --read-only --cap-drop ALL --security-opt no-new-privileges --memory 128m --pids-limit 32`).

**(b) The `cmrun` supervisor** (`scripts/sandbox/cmrun.c`). It forks the program into its own process group and applies these limits before `execv`:

- `RLIMIT_CPU` = timeout/1000 + 1 s (hard limit + 2)
- `RLIMIT_FSIZE` = 16 MiB
- `RLIMIT_CORE` = 0
- optional `RLIMIT_AS` (`CMRUN_AS_MB`) and `RLIMIT_NPROC` (`CMRUN_NPROC`)

When `CMRUN_WRITABLE` is set it installs a **Landlock** ruleset through raw syscalls 444–446, so the program can write only beneath `/tmp` (and existing `/dev` files if `CMRUN_WRITE_DEVS=1`). If Landlock is unavailable the run is **refused** ("never run the program without the restriction"). The parent polls `waitpid` every 5 ms. At the wall-clock deadline it sends `kill(-pid, SIGKILL)` and writes `timeout`; afterwards it also kills leftover group members. It writes exactly one status line (`exit N | signal N | timeout | error …`) to a status file. `applyCmrunStatus` in `sandbox.js` maps that line to `exitCode`/`signal`, so "return 139" and "killed by SIGSEGV" can be told apart.

**(c) Remote executor (docker-compose).** `RemoteExecutor.step()` POSTs `{cmd, args, exe, input(base64), timeoutMs, maxOutputBytes, files}` to `CMINOR_RUNNER_URL/exec`. The host-side timeout is `timeoutMs + RUNNER_SLACK_MS` (15 s). File names must match `JOB_FILE_RE`, and names written back are revalidated. The `runner` service in `docker-compose.yml` is configured with:

- network `sandbox` with `internal: true` (no egress) and no published port
- `read_only: true`
- tmpfs `/work` (256 MB) and `/tmp` (32 MB, noexec)
- `cap_drop: [ALL]` plus `cap_add: [SETUID, SETGID]`
- `no-new-privileges:true`
- `mem_limit: 1g`, `cpus: 2`, `pids_limit: 256`
- `init: true`

The agent (`scripts/sandbox/runner_agent.mjs`) handles each request as follows:

- creates a fresh random directory `/work/j-<hex>` and assigns a dedicated pool uid (`RUNNER_UID_BASE` 20000 + slot; `RUNNER_SLOTS` 4)
- runs only `cminorcc`, `cc` (= `/usr/bin/gcc`) or `run`, always under `cmrun`
- sets `RLIMIT_AS` to 256 MiB for programs and 1024 MiB for tools, and `RLIMIT_NPROC` to 32
- clamps the timeout to `RUNNER_MAX_TIMEOUT_MS` (60 s)
- caps the request body (24 MiB) and the output (1 MiB)
- refuses requests that come from its own addresses (403), so a user program cannot submit jobs
- kills every process of the uid (`kill -9 -1` run as that uid) and deletes the directory afterwards

The host Docker socket is not mounted.

**(d) Local executor refusal.** `LocalExecutor` runs `cminorcc`/`gcc` directly on the host. `runSource` throws `403 RUN_DISABLED` unless `ALLOW_UNSANDBOXED_RUN=1`, with the message "Running programs requires the Docker sandbox (Docker is unavailable)…". The health note then reads "UNSANDBOXED: user programs run directly on this host" if execution was enabled, or "running user programs is disabled".

**(e) Request-level protections** (`backend/src/app.js`, `config/index.js`, `compilerService.js`):

| Mechanism | Implementation | Default |
|---|---|---|
| Source size | `validateSource`: empty → 400 `EMPTY_SOURCE`; too large → 413 `SOURCE_TOO_LARGE` | `MAX_SOURCE_BYTES` 32 768 (C Minor), `MAX_C17_SOURCE_BYTES` 262 144 (C17) |
| JSON body size | `express.json({ limit })`; excess → 413 `PAYLOAD_TOO_LARGE` | max(max(src limits)·2 + stdin·2 + 4096, 64 KiB) = 659 456 bytes |
| Type validation | `requireSource` (400 `INVALID_REQUEST`), `validateLang` (400 `INVALID_LANG`), `validateStdin` (400 `INVALID_REQUEST` / `STDIN_TOO_LARGE`) | stdin ≤ 65 536 bytes |
| Rate limiting | `express-rate-limit` on all routes; 429 `RATE_LIMITED` with `RateLimit-*` headers (live: `RateLimit-Policy: 120;w=60`) | 120 requests / 60 s |
| Concurrency | `withConcurrency`: at most `MAX_CONCURRENT_JOBS` active jobs, at most `MAX_QUEUE` waiting, otherwise 503 `QUEUE_FULL` | 4 / 16 |
| Timeouts | `runProcess` SIGKILLs at `COMPILE_TIMEOUT_MS` per tool step; program `RUN_TIMEOUT_MS` (enforced by `cmrun`; host backstop +10 s) | 15 000 ms / 5 000 ms |
| Output truncation | `runProcess` `append()` keeps output up to the cap, keeps draining the pipe, and sets `truncated` | tools `MAX_OUTPUT_BYTES` 1 MiB; program `RUN_MAX_OUTPUT_BYTES` 64 KiB |
| No shell injection | `spawn(..., { shell: false })` with argv arrays and job-relative file names only | — |
| Path traversal | `jobDir` accepts only `^[A-Za-z0-9_-]+$` (`INVALID_JOB_ID`); `getExample` and `getArtifact` check that the resolved path stays inside the base directory (`PATH_TRAVERSAL`) | — |
| Cleanup | `startJobJanitor` deletes job records and directories older than `JOB_RETENTION_MS`; artifacts expire after `ARTIFACT_TTL_MS` (410 `ARTIFACT_EXPIRED`); sandbox containers removed per job | 5 min / 5 min |
| CORS / headers / logs | `cors` allow-list; `helmet` (CSP disabled); `morgan`; `x-powered-by` disabled | — |
| Error hiding | `toErrorResponse` replaces 5xx messages with "Internal server error" (a `debug` field is added only when `NODE_ENV !== 'production'`) | — |
| Exposure | Default bind `HOST=127.0.0.1`; compose publishes ports on `127.0.0.1` only; `TRUSTED_LOCAL_ONLY=true` is reported in `/` and `/api/health` | — |

---

## Part 7: API and Frontend–Backend Integration

### 7.1 Server composition

`backend/src/server.js` calls `ensureJobsRoot()` and `startJobJanitor()`, then listens on `config.host:config.port` (default `127.0.0.1:3001`). `createApp()` in `backend/src/app.js` installs the middleware in this order:

1. `helmet`
2. `cors`
3. `morgan`
4. `express.json`
5. `rateLimit`
6. `GET /` (an API banner: `name`, `version: '1.0.0'`, `trustedLocalOnly`, `docs: '/api/health'`)
7. the router `routes/compiler.js` mounted at `/api`
8. `notFound`
9. `errorHandler`

Every handler is wrapped in `asyncHandler`, so a rejected promise reaches `errorHandler`.

### 7.2 Endpoint catalogue (from `backend/src/routes/compiler.js`)

| Method | Path | Request | Success response | Handler → service |
|---|---|---|---|---|
| GET | `/api/health` | — | `200 {ok, status:'ready'\|'degraded', trustedLocalOnly, allowNativeRun, executor{kind, setting, image, runEnabled, limits, note}, languages:['cminor','c17'], activeJobs, queueDepth, toolchain{cminorcc, llc, gcc:{path, ok, output, error?}}}`; **503** with the same body when `cminorcc` is not usable | `health` → `getToolchainHealth`. In docker mode it runs one fresh sandbox (`cminorcc --version; llc --version; gcc --version`), cached for 60 s. |
| GET | `/api/compiler/capabilities?lang=cminor\|c17` | query `lang` (optional) | `{ok:true, capabilities:{ok, exitCode, text, fields{language, compiler, target, backends, frontend, 'llvm.llc', max_*…}, raw, lang, languages, executor}, languages, executor, languageNotes{stdoutSupported, stdinSupported, ioNote}}` | `capabilities` → `getCapabilities`: parses the `key: value` lines of `cminorcc [--lang=c17] --capabilities`. 503 `COMPILER_UNAVAILABLE` if the process cannot be spawned. |
| GET | `/api/compiler/examples` | — | `{ok:true, examples:[{id, file, title, tags[], lang, stdin?, available}]}` | `examples` → `listExamples` (fixed catalogue plus an `fs.access` check) |
| GET | `/api/compiler/examples/:id` | path `id` | `{ok:true, example:{id, file, title, tags, lang, stdin?, source}}` | `exampleById` → `getExample`. Errors: 404 `EXAMPLE_NOT_FOUND`, 404 `EXAMPLE_MISSING`, 400 `PATH_TRAVERSAL`. |
| POST | `/api/compiler/check` | `{source: string, lang?: 'cminor'\|'c17'}` | `200 {ok: status==='ok', result: <JobView>}` | `check` → `checkSource` |
| POST | `/api/compiler/analyze` | `{source, lang?}` | `200 {ok, result}` | `analyze` → `analyzeSource` |
| POST | `/api/compiler/compile` | `{source, lang?}` | `200 {ok, result}` | `compile` → `compileSource` |
| POST | `/api/compiler/run` | `{source, lang?, stdin?: string ≤ 64 KiB}` | `200 {ok, requestCompleted:true, cancelled:boolean, result}`. `ok` means the whole pipeline completed; the program's own exit code is in `result.runtimeExit` and `result.execution`. | `run` → `runSource` (with `createProcessTracker` + `attachRequestCancel`) |
| GET | `/api/compiler/artifacts/:jobId/:type` | `type` ∈ `source`, `llvm_ir`, `assembly`, `object`, `executable` | Raw file bytes with `Content-Type: text/plain; charset=utf-8` (or `application/octet-stream` for `object`/`executable`), `Content-Disposition: attachment; filename="<file>"`, `X-Job-Id` | `artifact` → `getArtifact`. Files are `input.cm`/`input.c`, `output.ll`, `output.s`, `output.o`, `program` (`program.exe` for native Windows). Errors: 404 `JOB_NOT_FOUND`, 410 `ARTIFACT_EXPIRED`, 400 `INVALID_ARTIFACT_TYPE`, 404 `ARTIFACT_MISSING`, 400 `PATH_TRAVERSAL`. |
| GET | `/api/compiler/tests/summary` | — | `{ok:true, verification:{recorded:true, note, summary (test_summary.json or null), evidence{test_summary (absolute path), linux_tail, asan_tail, asan_smoke}}}` | `testsSummary` → `getTestsSummary` |

The `JobView` returned by `publicJobView` has these fields, confirmed against a live response: `jobId, lang, sandbox, sourceHash, status, compilerVersion, backend ('llvm'), target ('x86_64-pc-linux-gnu', or 'x86_64-w64-windows-gnu' for the native local executor), durationMs, compilerExit, runtimeExit, timings{frontendMs, llvmMs, assemblyMs, objectMs, linkMs, runMs, totalMs}, stages{source…run}, tokens, ast, symbols, studentIr{text, functions, instructions}, optimizedIr, cfg, llvmIr, assembly, diagnostics, artifacts[{type, name, size, available}], execution, languageNotes, logs{stderr}`.

`status` takes one of these values: `ok`, `compile_error`, `link_error`, `run_error`, `run_timeout`, `cancelled`, `timeout` (check timeout), `infrastructure_error`.

The **execution object** (Run only, built in `runSource`) is:

```json
{ "exitCode": 3, "signal": null, "timedOut": false, "cancelled": false, "truncated": false,
  "durationMs": 210, "nativeExitCode": 0, "stdout": "Sum = 42\n", "stderr": "", "stdinBytes": 6,
  "sandbox": "docker",
  "limits": { "timeoutMs": 5000, "memoryMb": 256, "pids": 64, "cpus": 1, "network": "none",
              "readOnlyRoot": true, "user": "10001" },
  "outcome": "finished" }
```

This is a live response from the development backend. `outcome` is one of `finished`, `signaled`, `timeout`, `cancelled`, `spawn_error`.

### 7.3 Error model

All errors use the JSON envelope `{ ok: false, error: { code, message, details?, debug? } }`. It is produced by `toErrorResponse` (`backend/src/utils/errors.js`), by the rate limiter's `message`, and by `notFound`. Body-parser failures are translated by `BODY_PARSER_CODES` (`entity.too.large` → `PAYLOAD_TOO_LARGE`, `entity.parse.failed` → `INVALID_JSON`, `encoding.unsupported` → `UNSUPPORTED_ENCODING`).

| HTTP | Codes | Cause |
|---|---|---|
| 400 | `INVALID_REQUEST`, `EMPTY_SOURCE`, `INVALID_LANG`, `STDIN_TOO_LARGE` (with `details{bytes,max}`), `INVALID_JSON`, `INVALID_ARTIFACT_TYPE`, `INVALID_JOB_ID`, `PATH_TRAVERSAL` | Malformed input (verified live: `EMPTY_SOURCE`, `INVALID_LANG`, `INVALID_JSON`, `INVALID_ARTIFACT_TYPE`) |
| 403 | `RUN_DISABLED` | `/run` with the local executor and no `ALLOW_UNSANDBOXED_RUN` |
| 404 | `NOT_FOUND`, `EXAMPLE_NOT_FOUND`, `EXAMPLE_MISSING`, `JOB_NOT_FOUND`, `ARTIFACT_MISSING` | Unknown route or resource (verified live) |
| 410 | `ARTIFACT_EXPIRED` | Job older than `ARTIFACT_TTL_MS` |
| 413 | `SOURCE_TOO_LARGE` (with `details{bytes,max}`), `PAYLOAD_TOO_LARGE` | Size limits |
| 429 | `RATE_LIMITED` ("Too many requests") | More than 120 requests per 60 s |
| 500 | `INTERNAL_ERROR` (message masked) | Unexpected exception |
| 503 | `QUEUE_FULL`, `COMPILER_UNAVAILABLE`, `SANDBOX_UNAVAILABLE` (`details{jobId,error,stderr}`); also `/api/health` with `ok:false` | Infrastructure failures (`infrastructureError`) |

Compile errors are **not** HTTP errors. A program with syntax errors returns 200 with `ok:false`, `result.status:'compile_error'` and the parsed `diagnostics`.

### 7.4 Frontend client (`frontend/src/services/api.ts`)

- **Base URL:** `const API_BASE = import.meta.env.VITE_API_URL || ''`. In development this is empty, so the browser requests relative `/api/...` paths from the Vite origin. `Dockerfile.web` builds the frontend with `ARG VITE_API_URL=http://127.0.0.1:3001` and serves it with `vite preview`. In that deployment the browser calls the API directly, cross-origin.
- **Transport:** the native `fetch` inside `request<T>(path, init, signal)`. It sets `Content-Type: application/json` only when a body is present. A non-2xx response with an `error` envelope is turned into a thrown `Error` carrying `code` and `status`; any other non-2xx response becomes `HTTP <status>`.
- **Methods:** `api.health`, `capabilities`, `examples`, `example(id)`, `check`, `analyze`, `compile`, `run(source, lang, stdin)`, `testsSummary`, and `artifactUrl(jobId, type)`, which builds a URL rather than making a call.
- **Abort/cancel:** every method accepts an `AbortSignal`. `WorkspacePage.runAction` creates a new `AbortController` per action, aborts the previous one, and the Stop button calls `abortRef.current?.abort()`. An `AbortError` sets `clientCancelled`, and the Execution panel then shows "Execution cancelled.".
- **Caching:** the GET endpoints use TanStack Query: `['health']` (every 30 s), `['capabilities']`, `['examples']`, `['tests-summary']`. The POST actions are imperative calls and are not cached.

### 7.5 Vite development proxy and CORS

`frontend/vite.config.ts` configures `server.proxy['/api']` as follows:

- **target:** `process.env.STUDIO_API_TARGET || 'http://127.0.0.1:3001'`
- **changeOrigin:** `true`
- **configure hook:** `proxy.on('proxyReq', (proxyReq, _req, res) => res.on('close', () => { if (!res.writableEnded) proxyReq.destroy(); }))`. When the browser aborts, the hook destroys the upstream request, which makes Express emit `res 'close'` so the backend can kill the running job. Without the hook the proxy would keep the upstream request alive.

The proxy applies only to `vite` (dev), **not** to `vite preview` (the `preview` block has no proxy). This is why the Docker image bakes in `VITE_API_URL`. The live check confirmed that `http://127.0.0.1:5173/api/health` returns the backend's response through the proxy.

CORS is handled in `app.js`. Requests without an `Origin` header are allowed (curl or same-origin). Origins listed in `CORS_ORIGIN` receive `Access-Control-Allow-Origin` (verified: `Origin: http://127.0.0.1:5173` → header present). Any other origin receives no CORS header (verified with `http://evil.example`), so the browser blocks the response. The server itself does not answer such requests with an error. Credentials are disabled.

### 7.6 Sequence diagram: a Run request (development set-up, Docker executor)

```mermaid
sequenceDiagram
    autonumber
    actor U as User
    participant B as Browser (WorkspacePage / api.ts)
    participant V as Vite dev server :5173 (/api proxy)
    participant E as Express :3001 (app.js → compilerController.run)
    participant S as compilerService.runSource
    participant X as DockerExecutor (sandbox.js)
    participant C as Container cminor-job-<id> (cminor-runner:local)

    U->>B: Click Run (or Ctrl+Enter)
    B->>B: runAction('run'): new AbortController, check stdin ≤ 64 KiB
    B->>V: POST /api/compiler/run {source, lang, stdin}
    V->>E: proxy to STUDIO_API_TARGET (default 127.0.0.1:3001)
    E->>E: helmet, cors, morgan, express.json (size limit), rateLimit (120/min)
    E->>S: requireSource, validateLang, validateStdin; createProcessTracker; attachRequestCancel(res 'close')
    S->>S: runEnabled()? validateSource (32 KiB / 256 KiB) → withConcurrency (4 active, 16 queued)
    S->>S: baseJob (uuid v4, sha256), write .jobs/<id>/input.cm|input.c
    S->>X: createExecutor → start()
    X->>C: docker run -d --rm --network none --memory 256m --cpus 1 --pids-limit 64 --read-only --tmpfs /tmp --cap-drop ALL --security-opt no-new-privileges --user 10001:10001 -v jobDir:/job … sleep 180
    loop front end (analyzeSourceInner)
        S->>X: cminorcc [--lang=c17] --check / --dump-tokens / --dump-ast / --dump-symbols / --dump-ir [/ --dump-opt-ir]
        X->>C: docker exec -i cminor-job-<id> cminorcc …
        C-->>S: stdout (dumps) / stderr (diagnostics) → parsers/*.js
    end
    S->>X: cminorcc --emit-backend-ir input -o output.ll
    X->>C: docker exec … cminorcc
    S->>X: cminorcc input -o output.s
    X->>C: docker exec … cminorcc → (inside) llc -O0 -mtriple=x86_64-… -filetype=asm
    S->>X: gcc -c output.s -o output.o
    X->>C: docker exec … gcc (assemble)
    S->>X: gcc -no-pie output.o -o program [-lm]
    X->>C: docker exec … gcc (link)
    S->>X: runProgram('program', stdin, 5000 ms)
    X->>C: docker exec -i -e CMRUN_WRITABLE=/tmp … cmrun 5000 /job/.cmrun-<rand> ./program
    C->>C: cmrun: fork, setpgid, RLIMIT_CPU/FSIZE/CORE, Landlock (write only /tmp, /dev), execv; wall-clock kill
    C-->>X: stdout/stderr (capped 64 KiB) + status file "exit N" | "signal N" | "timeout"
    X->>X: applyCmrunStatus → exitCode / signal / timedOut
    S->>X: close() → docker rm -f cminor-job-<id>
    S-->>E: job (status, stages, timings, artifacts, execution …)
    E-->>V: 200 {ok, requestCompleted, cancelled, result: publicJobView(job)}
    V-->>B: JSON response
    B->>B: setResult, setTab('exec'); PipelineBar, tabs, Diagnostics, Artifacts update
    opt User presses Stop before the response
        B-->>V: fetch aborted (AbortController)
        V-->>E: proxyReq.destroy() → res 'close'
        E->>S: tracker.cancel('client_aborted') → SIGKILL children + docker rm -f
    end
```

In the compose deployment (`CMINOR_EXECUTOR=remote`) the request takes a different path. The browser calls `http://127.0.0.1:3001` directly, because `VITE_API_URL` is baked in and there is no proxy. From the `createExecutor` step onward (step 9 in the diagram), each toolchain step becomes `RemoteExecutor.step()` → `POST http://runner:8080/exec` over the internal `sandbox` network. There, `runner_agent.mjs` runs each step under `cmrun` with a per-request uid in a fresh `/work/j-<hex>` directory and sends back only new or changed files.

### 7.7 Observations relevant to integration (verified)

- `result.compilerVersion` is always `null`. `baseJob` initialises it and no code path assigns it; the UI takes the version from `/capabilities` instead.
- In Docker and remote mode, `execution.nativeExitCode` holds the exit status of the `docker exec`/`cmrun` supervisor, not the program's (live run: `exitCode: 3`, `nativeExitCode: 0`). `exitCode` is the authoritative field.
- `/api/compiler/tests/summary` returns the absolute host path of `test_summary.json` in `evidence.test_summary` (live: `C:\lab\CC-project\outputs\verification\test_summary.json`).
- `docs/api_reference.md` gives the `source` limit as "1 B – 32 KiB". That is the C Minor limit only; with `lang: "c17"` the code allows 256 KiB (`MAX_C17_SOURCE_BYTES`).
- Server-side cancellation on client abort exists only for `/run`. `/check`, `/analyze` and `/compile` run to completion even after the browser aborts.

## Part 8: SRS Requirement Implementation Mapping

This part maps each of the **98 compulsory SRS IDs** (list pinned in `tests/srs_ids.txt`) to its implementation and evidence. Two status columns are shown. *Ledger status* is copied unchanged from `docs/requirement_traceability.csv` and uses its meanings: `VERIFIED` (automated test passes), `VERIFIED_BY_INSPECTION` (review evidence only), `TEAM_PENDING` (team or course action required), `IMPLEMENTED`, `FAILED`, `BLOCKED`. *Independent review* is the stricter assessment from the companion document [`SRS_REQUIREMENTS_TRACEABILITY.md`](SRS_REQUIREMENTS_TRACEABILITY.md), which re-checked code and fresh evidence rather than trusting the ledger; full explanations for every row (what the SRS requires, how it is implemented, functions, tests) are in its Section 5.

| Requirement ID | Requirement | Technologies / tools | Implementation (files, functions) | Verification evidence | Ledger status | Independent review |
|---|---|---|---|---|---|---|
| CM-SCP-001 | Accept compulsory programs; reject invalid with useful diagnostics | C11, Make | compiler/src/driver.c; compiler/src/compiler.c; lexer.l; parser.y; semantic.c | pos_* 36/36, e2e_pos_* 36/36, neg_n_* 36/36, robust_000-099 100/100, srs_probe 226/226 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SCP-002 | Student-implemented compiler stages | C11, Make | lexer.l; parser.y; ast.c; semantic.c; ir_builder.c; ir.c; llvm_lowering.c | dump_* 5/5, reg_student_ir_distinct, ir_validate_unit, goldens 180/180 - PASS; personal authorship not automatable (17/23 commits AI co-authored, disclosed) | `VERIFIED` | IMPLEMENTED BUT NOT VERIFIED |
| CM-SCP-003 | Single self-contained source; no preprocessing | C11, Make | compiler/src/driver.c (driver_parse_args, valid_source_suffix); lexer.l (#, %:, splice rules) | probe CLI-001 two sources/.txt/.c, neg_n_include, neg_n_pct, neg_n_splice, probe EXT-006 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SCP-004 | Normal compile emits backend-generated x86-64 .s | C11, Make | compiler/src/backend.c (backend_llc_emit_asm); process.c; driver.c; scripts/run_demo.sh | e2e_pos_* + e2e_cg_long_identifiers 37/37, asm_deterministic, srs_conformance EXT-005 36/36, demo exit 0 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SCP-005 | C Minor teaching profile, not ISO C23 | C11, Make | lexer.l (cm_is_reserved_c23, unsupported rules); parser.y | reg_kw_* 7/7, probe LEX-001 reserved x21, neg_n_float/arr/char, reg_ptr_decl - PASS (wording verified by inspection) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SCP-006 | Source-to-executable trace with loop and call | C11, Make | scripts/run_demo.sh; examples/complete_demo.cm; outputs/demo/ | full_verify demo step exit 0, reg_dumps_deterministic - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SCP-007 | Approved public dependencies; reproducible build/test | C11, Make | compiler/Makefile; Dockerfile; scripts/full_verify_linux.sh; docs/dependency_versions.md | build PASS 0 warnings, srs_conformance CM-DEL-001 PASS, native e2e without runtime - PASS (llc 20.1.8 vs 23.1.3 documented under EXT-004) | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-001 | Default implementation languages | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/*.c; compiler/Makefile; tests/run_tests.py | build (Linux, 0 warnings); include grep (std/OS headers only) | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-002 | Permitted scanner/parser mechanisms; student-authored lexer/grammar | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/lexer.l; compiler/src/parser.y; compiler/src/parser_rd.c; compiler/Makefile | Linux suite 275/275; goldens 180/180; capabilities_linux.txt frontend: flex+bison | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-003 | Student semantics/IR/lowering; prohibited substitutes | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/semantic.c; compiler/src/ir_builder.c; compiler/src/llvm_lowering.c | ir_validate_unit; llvm_ir_verifier_all_positive; reg_student_ir_distinct; srs_conformance:EXT-005 static | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-004 | Approved backend family; one selected; version documented | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/backend.c; compiler/src/driver.c; docs/dependency_versions.md; docs/known_limitations.md | e2e_* (37); reg_backend_unknown_exit2; capabilities_linux.txt | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-005 | Backend limited to machine-level work | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/backend.c; compiler/src/process.c; scripts/srs_conformance_checks.py | srs_conformance:EXT-005 PASS (36/36) | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-006 | GCC only assembles/links; GCC/Clang never compile C Minor source | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/backend.c; tests/run_tests.py; scripts/run_demo.sh; scripts/srs_conformance_checks.py | e2e_* (37); demo; srs_conformance:EXT-005; srs_conformance:CM-VER-005 (oracle use) | `VERIFIED` | PARTIALLY IMPLEMENTED |
| EXT-007 | No preprocessing in C Minor source pipeline | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/lexer.l; compiler/src/lexer_support.c; compiler/src/driver.c | neg_n_include; neg_n_pct; reg_pp_*; srs_probe B.5; manual: --lang=c17 x.cm exit 2 | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-008 | Team reproducible build/test procedures with recorded results | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/Makefile; tests/run_tests.py; scripts/full_verify_linux.sh; scripts/full_verify.ps1; docs/dependency_versions.md | full_verify_linux 9/9; test_ledger.json 472 PASS; full_verify.ps1 PASS=23 | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-009 | Disclosure of third-party/generated/AI material; ownership | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | docs/ai_assistance_disclosure.md; docs/third_party_licenses.md; docs/viva_guide.md | srs_conformance:EXT-009 PASS; manual trailer cross-check | `VERIFIED` | FULLY IMPLEMENTED |
| EXT-010 | No project-specific runtime; same-file calls only | Flex, GNU Bison, LLVM llc, GCC/Clang (assemble/link only) | compiler/src/semantic.c; tests/run_tests.py; scripts/run_demo.sh | e2e_* (37); demo; srs_probe B.5 proto no def | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LANG-001 | int is the only value type; restricted void | Flex, GNU Bison, C11 | parser.y (type_spec, param_list_opt, param, local_decl); semantic.c (require_int) | neg_n_float, neg_n_typeassign, neg_n_voidarg, reg_ptr_decl, probe SYN void param named, SEM void as value - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LANG-002 | Compilation unit structure and int main(void) | Flex, GNU Bison, C11 | parser.y (program, external); semantic.c (declare_function, pass_collect_externals) | neg_n_nomain/badmain/mainargs/undefn/dupfn, probe LANG-002 global x2, SEM two mains, proto/def mismatch, SYN empty file - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LANG-003 | 0-6 int params, declare before call, recursion | Flex, GNU Bison, C11 | parser.y (param_list, arg_list); semantic.c (register_function, analyze_expr EXPR_CALL) | bound_params6, neg_n_7params, neg_n_call7, reg_call_before_decl, reg_call_after_proto_ok, reg_self_recursion_ok, e2e_pos_mutual, probe STM-004 mutual recursion - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LANG-004 | Scalar int locals, single declarator, shadowing, for-scope | Flex, GNU Bison, C11 | parser.y (local_decl); semantic.c (analyze_local, analyze_block, analyze_stmt STMT_FOR); scope.c | neg_n_redef, reg_loc_name, e2e_pos_shadow, probe LANG-004 multi-declarator, SEM for-var invisible after loop - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LANG-005 | Exit status is the only compulsory output | Flex, GNU Bison, C11 | llvm_lowering.c (lower_function); semantic.c | probe LANG-005 nonzero exit propagates (42), e2e_pos_* - PASS; non-reservation of print names manually verified (Windows build), no automated test | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LANG-006 | --capabilities documents exclusions/limits; extensions don't change baseline | Flex, GNU Bison, C11 | driver.c (driver_capabilities_text); compiler.h (CMINOR_MAX_*) | cli_capabilities, reg_capabilities_exclusions, probe CLI-004 caps x8, LANG-006 caps: exclusions, cminor_golden 180/180 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-001 | Identifiers, token locations, keywords and reserved words | Flex (Linux), handwritten C lexer (Windows) | lexer.l (cm_is_reserved_c23, cm_user_action, IDENT rule); lexer_support.c (is_reserved_c23, dump_tokens); token.h | reg_kw_* 7/7, probe reserved x21, reg_loc_name/undeclared/lexer_token_start (exact line:col), dump_tokens_flex_kinds, token goldens 36 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-002 | Decimal integer literal forms and range | Flex (Linux), handwritten C lexer (Windows) | lexer.l (literal rules 230-266); lexer_support.c | neg_n_hex/oct/big, reg_lit_4u/1_0/1e5/12abc, probe LEX-002 x6, B.5 literal rows - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-003 | Whitespace, comments and token boundaries | Flex (Linux), handwritten C lexer (Windows) | lexer.l (WS, LINE_COMMENT, BLOCK_COMMENT, unterminated rule); lexer_support.c (skip_ws_comments) | probe LEX-003 VT/FF, // to EOF, #/%: in comments, B.5 int/**/name, pos_b1/e2e_pos_b1, neg_n_untermin - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-004 | Required operators; unsupported operators diagnosed | Flex (Linux), handwritten C lexer (Windows) | lexer.l (UNSUPPORTED2/3, ?, bitwise, operator rules) | neg_n_pp/shift/ternary/bitand, reg_loc_lexer_token_start, probe LEX-004 ops x13 - PASS (edge: <% %> digraphs rejected as SYNTAX_ERROR) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-005 | Preprocessing directive position | Flex (Linux), handwritten C lexer (Windows) | lexer.l (cm_user_action, cm_keep_line_start, # and %: rules); lexer_support.c | neg_n_include, neg_n_pct, reg_pp_after_spaces/after_comment/tab_digraph, reg_hash_midline_still_lexical, probe DIA-003 x5 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-006 | Line splicing, CRLF locations, non-ASCII | Flex (Linux), handwritten C lexer (Windows) | lexer.l (splice rule, cm_user_action, default rule); lexer_support.c | neg_n_splice, probe LEX-006 splice LF/CRLF, reg_loc_crlf (exact 3:7), probe LEX-006 non-ASCII - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-LEX-007 | Controlled lexical errors; full Appendix A token coverage | Flex (Linux), handwritten C lexer (Windows) | lexer.l (string/char rules, default rule); lexer_support.c (lexer_handwritten_tokenize) | neg_n_str/char/untermin, probe LEX-007 x4, robust_000-099 100/100, token goldens - PASS (no dedicated unterminated-quote test) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SYN-001 | All Appendix A productions with precedence | GNU Bison (Linux), recursive-descent C parser (Windows) | parser.y (rules 262-899, %expect 0, %precedence); parser_rd.c | pos_*/e2e_pos_* 36+36, probe SYN x14, EXP-002 precedence/left assoc, neg_n_else/missing_semi/emptypar - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SYN-002 | Inspectable AST | GNU Bison (Linux), recursive-descent C parser (Windows) | compiler/include/ast.h; ast.c (ast_print_program etc.); parser.y actions | dump_--dump-ast, AST goldens 36 byte-identical (all node kinds) - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SYN-003 | AST source spans; stable precedence-revealing --dump-ast | GNU Bison (Linux), recursive-descent C parser (Windows) | parser.y (%locations, LOC_SPAN); ast.h (Span); ast.c (print_span_suffix) | reg_dumps_deterministic, probe NFR-004, cminor_golden 180/180 (Group nodes), probe SYN-003 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SYN-004 | Declaration placement and dangling else | GNU Bison (Linux), recursive-descent C parser (Windows) | parser.y (block_item, stmt, if_stmt %prec, for_init); parser_rd.c (parse_statement) | reg_syn004_if_bare_decl, reg_syn004_while_bare_decl, probe SYN-004 x2, probe SYN dangling else (run) - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SYN-005 | Syntax recovery; never accept invalid input | GNU Bison (Linux), recursive-descent C parser (Windows) | parser.y (error TOK_SEMI, %destructor, yyerror); parser_rd.c (synchronize_*); compiler.c (compile_source gate) | reg_syntax_recovery, probe SYN-005, DIA-004 bounded cascade, reg_sem005_no_asm_on_error, robust_* - PASS (no .s test for syntax-error input; casts/comma/globals reported as SYNTAX_ERROR) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SEM-001 | Scopes and name resolution | C11 | `compiler/src/semantic.c` — `pass_collect_externals` (527), `analyze_function` (489), `analyze_block` (448), `analyze_stmt` STMT_FOR (391-415), `analyze_expr` EXPR_VAR (201) / EXPR_CALL (256-300); `compiler/src/scope.c` — `scope_push` (35), `scope_lookup` (72), `scope_lookup_current` (85), `scope_declare` (92); `compiler/src/symbol_table.c` — `symbol_create` (28); `compiler/src/ir_builder.c` — `slot_for_key` (149), `new_local` (142): unique local identities | run_tests.py `pos_shadow` / `e2e_pos_shadow`: inner block shadows outer → --check rc=0, native exit 0 (PASS); srs_probe.py `SEM for-var invisible after loop`: expect NAME_ERROR → `undeclared identifier 'i'` rc=1 (PASS); `SEM for-var shadows outer` → runs, exit 0 (PASS); `SEM local shadows function name` → exit 0 (PASS); run_tests.py `pos_proto`, `pos_mutual` / `e2e_pos_mutual`: prototype lookup and mutual recursion (PASS); Windows (handwritten frontend) spot check: `--dump-ir` on a program with a shadowed `x` gives distinct slots `x.1` / `x.2`, and the inner assignment updates only `x.2` | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SEM-002 | Declaration rules and prototype compatibility | C11 | `compiler/src/semantic.c` — `declare_function` (85-135), `register_function` (75), `analyze_local` (328-360), `analyze_function` param loop (493-512), `pass_collect_externals` undefined check (551-558), EXPR_CALL ordering check (268-280) | run_tests.py negatives (--check, expect rc=1 + category): `neg_n_redef` NAME_ERROR, `neg_n_und` NAME_ERROR, `neg_n_undefn` NAME_ERROR (`function 'f' declared but not defined`), `neg_n_dupfn` NAME_ERROR, all PASS; run_tests.py `reg_call_before_decl` (expect NAME_ERROR) and `reg_call_after_proto_ok` (rc=0), both PASS; srs_probe.py: `SEM use before decl`, `SEM call before decl (def later)`, `SEM proto/def param mismatch` (TYPE_ERROR), `SEM proto/def return mismatch` (TYPE_ERROR), `SEM duplicate definition`, `SEM dup param`, `SEM param redeclared in body top block`, all PASS; Legal shadowing: `pos_shadow`, `SEM for-var shadows outer`, both PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SEM-003 | Expression typing, lvalues and void misuse | C11 | `compiler/include/ast.h` — Expr fields `inferred_type`, `is_lvalue`, `resolved_symbol` (191-193); `compiler/src/semantic.c` — `require_int` (137), `is_modifiable_lvalue` (152), `analyze_expr` (162-302), `analyze_local` void-initializer check (336-340) | srs_probe.py (all PASS, rc=1 with the expected category): `SEM undeclared var` NAME_ERROR, `SEM assign to function` TYPE_ERROR, `SEM assign to non-lvalue` TYPE_ERROR, `SEM assign to literal` TYPE_ERROR, `SEM void as value` TYPE_ERROR, `SEM return void call in int fn`, `SEM fn name as value`; positive `SEM (x) = 1 parenthesized lvalue` → exit 0; run_tests.py `neg_n_voidarg` (`return f();` where f is void → TYPE_ERROR `return value has void type`), PASS; Caveat: the CSV cites `neg_n_typeassign` and `neg_n_intvoid` for this ID, but those fixtures produce SYNTAX_ERROR (`int x = void;`) and RETURN_ERROR (`return;` in an int function). Neither exercises SEM-003 annotation. | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SEM-004 | Call, loop-jump, return-form and main checks | C11 | `compiler/src/semantic.c` — EXPR_CALL (256-300), `analyze_return` (304-326), STMT_BREAK/CONTINUE (421-433), `has_final_return` (477), `analyze_function` final-return check (517-521), `pass_collect_externals` main check (542-549), `declare_function` 6-param check (88-93); `compiler/src/parser_rd.c` (Windows) / `compiler/src/parser.y` (Linux reference) — 6-parameter/6-argument caps (parser_rd.c 313-321, 655; parser.y 377, 892) | run_tests.py (all PASS): `neg_n_argc` CALL_ERROR, `neg_n_call7` CALL_ERROR, `neg_n_7params` UNSUPPORTED_FEATURE, `neg_n_break`/`neg_n_cont` CONTROL_FLOW_ERROR, `neg_n_voidret`/`neg_n_intvoid`/`neg_n_nofinal` RETURN_ERROR, `neg_n_badmain`/`neg_n_mainargs` TYPE_ERROR, `neg_n_nomain` NAME_ERROR, `neg_n_voidarg` TYPE_ERROR; `pos_six`/`e2e_pos_six` 6-argument call runs; srs_probe.py (all PASS): `SEM too many args`, `SEM too few args`, `SEM 7 params`, `SEM 7 args`, `SEM call a variable`, `SEM no main`, `SEM two mains`, `SEM void main`, `SEM main(int)`, `SEM main() C23 spelling`, `SEM main prototype only`, `SEM continue outside loop`, `STM-006 final item is block`, `STM-006 final item ; after return`, `STM-006 int fn w/o final return`, `STM-005 int return;`; srs_conformance_checks.py `CM-SEM-007`: 4 final-return violations rejected with RETURN_ERROR (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SEM-005 | No .s from invalid source | C11 | `compiler/src/compiler.c` — `compile_source` (34-116); `compiler/src/driver.c` — `driver_run` (333-339 gating; backend call 417) | run_tests.py `reg_sem005_no_asm_on_error`: `return x;` with `-o reg_sem005_out.s` → rc=1 and the file is absent (PASS); srs_probe.py `SEM-005 no .s from invalid source` (PASS); srs_conformance_checks.py `CM-VER-005`: 36/36 negative cases give a nonzero exit (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-SEM-006 | --dump-symbols content | C11 | `compiler/src/semantic.c` — `semantic_dump_symbols` (578-605), `track_symbol` (40); `compiler/src/driver.c` — `driver_run` dump_symbols branch (349-355) | run_tests.py `dump_--dump-symbols`: complete_demo.cm → rc=0, non-empty stdout (PASS). This checks presence only, not content.; srs_probe.py `SEM-006 dump-symbols` (PASS; checks for a `# Symbols` header and line count); run_tests.py `reg_dumps_deterministic` and the golden comparison (180/180 byte-identical, includes `*.symbols.txt`) cover reproducibility (PASS); Windows spot check, 2026-12-15: a program that uses a shadowed `x` and a for-variable `i` gives lines like `local int x scope=3 @5:9`, with no use→declaration mapping and no scope parent chain | `VERIFIED` | PARTIALLY IMPLEMENTED |
| CM-SEM-007 | No proof obligations beyond the bounded rule | C11 | `compiler/src/semantic.c` — `has_final_return` (477), `analyze_function` (516-521); `scripts/srs_conformance_checks.py` — CM-SEM-007 check and CM-VER-005 oracle | srs_conformance_checks.py `CM-SEM-007`: 8 no-proof-needed programs accepted; 4 bounded-rule violations rejected with RETURN_ERROR (PASS, Linux 2026-12-15); srs_conformance_checks.py `CM-VER-005`: 81 execution cases → {OK: 81, UB: 0} (PASS); run_tests.py `neg_n_nofinal` (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-001 | Supported expression forms | C11, LLVM IR | parser.y (expression levels); ir_builder.c (gen_expr, binop_ir_name); llvm_lowering.c | pos_unary/parens/assign/call_chain/arith/relops/logic + e2e, probe EXP-001 unary chains - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-002 | Precedence, associativity and assignment lvalues | C11, LLVM IR | parser.y (assignment_expr..multiplicative_expr); semantic.c (is_modifiable_lvalue) | probe EXP-002 left assoc/precedence/a=b=3, SEM (x)=1, SEM assign to non-lvalue/literal/function, e2e_pos_b1 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-003 | int results and 0/1 truth values | C11, LLVM IR | llvm_lowering.c (icmp+zext, br); ir_builder.c (gen_short_circuit); semantic.c | probe EXP-003 bool 0/1, CG-003, pos_relops/logic, llvm_ir_verifier_all_positive 36/36 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-004 | Truncating signed division and remainder | C11, LLVM IR | ir_builder.c (binop_ir_name sdiv/srem); llvm_lowering.c | probe EXP-004 x2, pos_divrem/e2e_pos_divrem, srs_conformance CM-VER-005 81 OK/0 UB - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-005 | Short-circuit && and \|\| | C11, LLVM IR | ir_builder.c (gen_short_circuit) | pos_sc/e2e_pos_sc, pos_b3/e2e_pos_b3, probe B.3, EXP-005 short-circuit fn call - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-006 | Left-to-right operand/argument evaluation | C11, LLVM IR | ir_builder.c (gen_expr EXPR_BINARY/ASSIGN/CALL) | probe EXP-006 left-to-right args/binary/assignment value, pos_sidefx/e2e_pos_sidefx - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-007 | Sequencing preserved through IR and backend IL | C11, LLVM IR | ir_builder.c (gen_expr, gen_stmt); llvm_lowering.c (lower_function) | pos_call_chain/assign/sidefx + e2e, probe STM-001 expression statements, IR/LL goldens, srs_conformance EXT-005 & CM-VER-005 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-EXP-008 | Signed 32-bit results; i1 normalised to i32 0/1 | C11, LLVM IR | llvm_lowering.c (lower_function) | probe CG-003, EXP-008 i32 wrap-free large, llvm_ir_verifier_all_positive 36/36, LL goldens - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-STM-001 | Supported statement forms | C11, LLVM IR | parser.y (stmt, block_items); semantic.c (analyze_stmt); ir_builder.c (gen_stmt, gen_block) | pos_ifelse/while/for/nested_if/nested_loop/break/continue + e2e, probe SYN null statements, STM-001 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-STM-002 | for-loop forms and for-declaration scope | C11, LLVM IR | parser.y (for_init, for_cond_opt, for_update_opt, for_stmt); semantic.c; ir_builder.c (gen_stmt STMT_FOR) | pos_for/for_empty/for_cont + e2e, probe STM-002 x2, SEM for-var invisible after loop - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-STM-003 | break/continue semantics | C11, LLVM IR | ir_builder.c (push_loop, pop_loop, gen_stmt); semantic.c (loop_depth checks) | probe STM-003 x3, neg_n_break, neg_n_cont, B.5 break outside, pos_break/continue/while_break/for_cont + e2e - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-STM-004 | int/void functions, six args, early returns, recursion, exact main | C11, LLVM IR | parser.y (type_spec, func_proto, func_def); semantic.c; ir_builder.c (gen_function); llvm_lowering.c | pos_six/early/fact/mutual/void/proto/b2/b4 + e2e, probe STM-004 x5, neg_n_badmain/mainargs, SEM main() - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-STM-005 | Return forms match function type | C11, LLVM IR | semantic.c (analyze_return); llvm_lowering.c (implicit ret void) | neg_n_voidret, neg_n_intvoid, neg_n_voidarg, probe STM-005 x2, B.5 return rows, e2e_pos_void - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-STM-006 | Final top-level return in every int function | C11, LLVM IR | semantic.c (has_final_return, analyze_function) | neg_n_nofinal, probe STM-006 x3, B.5 missing final return, srs_conformance CM-SEM-007 - PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-IR-001 | Documented, distinct student IR | C11 (student IR) | `compiler/include/ir.h` — IR data model (IRValue/IRInstrKind/IRBlock/IRFunction/IRModule); `compiler/src/ir_builder.c` — `generate_ir` (746), `gen_function` (645), `gen_stmt` (446), `gen_expr` (321); `compiler/src/ir.c` — `ir_validate` (446), `ir_validate_function` (289); `compiler/src/ir_printer.c` — `ir_dump` (150); `docs/ir_specification.md` | run_tests.py `dump_--dump-ir` (PASS), `reg_student_ir_distinct` (IR ≠ .ll, no `define` in the IR; PASS), `ir_validate_unit` (`tests/unit/ir_validate_test.c`: 0 failures; PASS); srs_probe.py `IR-004 student IR differs from LLVM IL` (PASS); srs_conformance_checks.py `EXT-005`: for 36/36 examples, the IR handed to llc equals `--emit-backend-ir` output (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-IR-002 | IR content coverage | C11 (student IR) | `compiler/src/ir_builder.c` — `xname_with_id` (59), `new_local` (142), `slot_for_key` (149), `binop_ir_name` (206), `gen_short_circuit` (235), `gen_expr` (321), `gen_function` (645-745); `compiler/include/ir.h` — instruction kinds; `compiler/src/ir_printer.c` — `instr_dump` (47) | run_tests.py `dump_--dump-ir`, `e2e_cg_long_identifiers` (native exit 0), 37 native `e2e_*` programs (all PASS); Golden `tests/golden/cminor/*.ir.txt` byte-identical (Linux, 36 examples); Windows `--dump-ir` spot check: a function with `<`, `while`, `break`, `continue`, `&&`, `\|\|`, `!` and unary `-` shows every listed construct | `VERIFIED` | FULLY IMPLEMENTED |
| CM-IR-003 | Explicit, consistent IR control flow | C11 (student IR) | `compiler/src/ir_builder.c` — `push_loop` (176), `pop_loop` (191), `gen_short_circuit` (235), `gen_stmt` IF (464) / WHILE (498) / FOR (529) / BREAK (589) / CONTINUE (598) / RETURN (607); `compiler/src/ir.c` — `ir_check_use` (249), `ir_define_temp` (277), `ir_validate_function` (289-444); `compiler/src/compiler.c` — `ir_validate` call (86-95) | run_tests.py `ir_validate_unit`: hand-built malformed IR rejected, 0 failures (PASS); run_tests.py native runs (exit code compared): `e2e_pos_ifelse`, `e2e_pos_nested_if`, `e2e_pos_while_break`, `e2e_pos_break`, `e2e_pos_continue`, `e2e_pos_for_cont`, `e2e_pos_early`, `e2e_pos_fact`, `e2e_pos_mutual`, `e2e_pos_sc`, `e2e_pos_sidefx` (all PASS); srs_probe.py `STM-003 while continue rechecks`, `STM-003 for continue runs update`, `STM-003 nested break inner only`, `EXP-005 short-circuit fn call`, `STM-004 deep recursion fib(20)`, `STM-004 mutual recursion` (all PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-IR-004 | Deterministic --dump-ir, not renamed backend IL | C11 (student IR) | `compiler/src/ir_printer.c` — `ir_dump` (150), `function_dump` (115), `instr_dump` (47); `compiler/src/llvm_lowering.c` — `lower_function` (127) | run_tests.py `reg_dumps_deterministic` (two runs of all five dumps byte-identical; PASS), `reg_student_ir_distinct` (PASS); srs_probe.py `IR-004 student IR differs from LLVM IL` (no `define `, `alloca i32`, `target triple`, `icmp `, `%brcond` in the IR; PASS), `NFR-004 deterministic dumps/IR/.ll/.s` (PASS); linux_full.log `cminor_golden`: 180/180 dumps byte-identical to the committed golden files (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-001 | Student-written IR→LLVM lowering, valid IL | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/llvm_lowering.c` — `lower_ir_to_llvm` (291), `lower_function` (127-289), `mangle_dup` (68), `prefixed_dup` (82), `val_dup` (95) | run_tests.py `llvm_ir_verifier_all_positive`: `opt -passes=verify` accepts the `.ll` of 36/36 positive programs (PASS, Linux); srs_conformance_checks.py `EXT-005`: the IR handed to llc for 36/36 examples equals `--emit-backend-ir`, and the `.s` equals real llc output (PASS); 37 native `e2e_*` executions (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-002 | Lowering of identities, reads/writes, branches, calls, entry/exit | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/llvm_lowering.c` — `lower_function` IR_INSTR_ALLOC (156-160), STORE/LOAD (162-177), CALL (217-240), BR (247-257), RET (259-285); `compiler/src/ir_builder.c` — `slot_for_key` (149-174), `gen_short_circuit` alloca (238-241), `gen_block` local slot (632), for-init slot (537) | run_tests.py: 37 native `e2e_*` programs exit as expected (PASS). All of them are short-running.; srs_probe.py: 44 execution cases (e.g. `STM-004 six args runtime`, `EXP-006 left-to-right args`), all PASS; Independent reproduction, 2026-12-15, cminor-verify:alpine (reference image: LLVM 20.1.8, Flex/Bison build), `--network none`: `vA.cm` (block-local inside a 1,000,000-iteration while) → compile rc=0, executable exit 139 (SIGSEGV). `vB.cm` (`&&` inside the loop) → exit 139. Controls `vC.cm`/`vD.cm` (no local, no `&&`) → exit 0. `vE.cm` (100,000 iterations) → exit 0. Same results on cminor-asan:local (Ubuntu, LLVM 18.1.3). The `.s` shows `subq $16, %rsp` inside the loop body.; No test in run_tests.py or srs_probe.py runs a loop long enough to expose this. | `VERIFIED` | PARTIALLY IMPLEMENTED |
| CM-CG-003 | LLVM typing and C Minor semantics in IL | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/llvm_lowering.c` — UNARY (178-193: `sub i32 0,x`, `icmp eq`+`zext` for `!`), BINOP (194-216), BR (247-257), function signature (129-138) | srs_probe.py `CG-003 i32 + i1 branches + normalization` (PASS), `EXP-003 bool 0/1`, `EXP-004 div trunc`, `EXP-004 a==(a/b)*b+a%b`, `EXP-008 i32 wrap-free large` (PASS); run_tests.py `llvm_ir_verifier_all_positive` 36/36 (PASS); Counter-evidence: `vA.cm`/`vB.cm` reproduction (exit 139) under CM-CG-002 | `VERIFIED` | PARTIALLY IMPLEMENTED |
| CM-CG-004 | .s from backend, assembled and linked with GNU tools | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/backend.c` — `backend_llc_emit_asm` (182-372; argv 286-294); `tests/run_tests.py` — `native_compile_run` (207-240); `scripts/run_demo.sh` (gcc -c / gcc -no-pie, l.32-33) | run_tests.py: 37 `e2e_*` native tests (.cm → .s → .o → executable, exit compared): PASS; linux_full.log `demo`: complete_demo .s → .o → executable, exit status 0 (PASS); `ev/demo.log` shows the commands; srs_conformance_checks.py `EXT-005`: the `.s` equals real llc output for 36/36 examples (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-005 | Selected backend identified; --backend restricted | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/driver.c` — `compiler_options_init` (44), `driver_parse_args` (116-123), `driver_capabilities_text` (148-191), `driver_run` (372-380) | run_tests.py `cli_capabilities` (PASS), `cli_bad_backend` (`--backend=qbe` → rc=1 `QBE backend not implemented`; PASS), `reg_backend_unknown_exit2` (PASS); srs_probe.py `CG-005 --backend=qbe refused (not supported)`, `CLI-004 caps: qbe not listed as supported`, `CLI-002 --backend=llvm` (PASS); ev/verification/capabilities_linux.txt: `backends: llvm`, `llvm.llc: LLVM version 20.1.8` | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-006 | Baseline llc flags | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/backend.c` — llc argv (286-294); `compiler/include/compiler.h` — `CMINOR_TARGET_TRIPLE` (26/28) | srs_conformance_checks.py `EXT-005` (llc spy): argv == ['-O0', '-mtriple=x86_64-pc-linux-gnu', '-march=x86-64', '-filetype=asm'] for 36/36 examples (PASS, Linux 2026-12-15); srs_probe.py `CG-006 target triple linux` (PASS); run_tests.py `asm_deterministic` (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-007 | Backend failure propagation and atomic .s replacement | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/backend.c` — `backend_llc_emit_asm` (182-372): llc discovery (190-217), temp files (246-269), failure handling (296-309), atomic replace (337-357), cleanup (361-371) | run_tests.py `backend_preserve_on_llc_fail` (`CMINOR_LLC=/no/such/llc-binary`: rc=1 and existing `.s` kept; PASS), `backend_bad_outdir` (`-o <directory>` → IO_ERROR rc=1, unrelated file intact; PASS); srs_probe.py `CG-007 temp artifacts cleaned`, `CG-007 no .s.tmp left behind`, `DIA-001 backend error names tool/args/exit` (PASS); Windows spot check, 2026-12-15: `CMINOR_LLC=where.exe` (llc exits 2) → `BACKEND_ERROR: llc failed (exit 2)`, rc=1, and an existing `keep.s` still contains `PREVIOUS`. A nonexistent llc → exit -1, rc=1, file preserved. Alpine `CMINOR_LLC=/bin/false` → rc=1. | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-008 | Ordinary Linux startup/linking; main ABI | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/llvm_lowering.c` — `lower_function` signature (129-138); `tests/run_tests.py` — `native_compile_run` (225-226); `scripts/run_demo.sh` (33) | run_tests.py: 37 `e2e_*` native tests (PASS); linux_full.log `demo` exit 0 (PASS); srs_conformance_checks.py `CM-VER-005`: 81 execution cases agree with a clang oracle (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CG-009 | No third-party semantic/lowering substitutes | C11, LLVM IR, llc, GCC/Clang (assemble/link) | `compiler/src/llvm_lowering.c` — `gs_append` (20), `gs_appendf` (39), `mangle_dup` (68), `prefixed_dup` (82), `val_dup` (95), `find_func` (114); `compiler/Makefile` — LDFLAGS (5, 77) | run_tests.py `e2e_cg_long_identifiers` (130-character identifiers through helpers; native exit 0; PASS); srs_conformance_checks.py `EXT-005` static info (process creation only in process.c) and `EXT-009` (dependencies and generated files disclosed): PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CLI-001 | cminorcc command, one source, -o / default .s | C11 | `compiler/src/main.c` — `main` (7); `compiler/src/driver.c` — `driver_parse_args` (79-146), `valid_source_suffix` (193), `default_output_path` (204), `driver_run` output path (404-415), `driver_main` (431) | srs_probe.py `CLI-001 default output input.s`, `CLI-001 .c accepted`, `CLI-001 .txt rejected` (rc=2), `CLI-001 two sources -> 2` (all PASS); run_tests.py `cli_help`, `cli_version`, `cli_missing_src` (PASS); native tests use `-o` (PASS); Windows spot check: `cminorcc.exe --dump-tokens ok.cm ok.cm` → rc=2; no arguments → rc=2 | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CLI-002 | Required options | C11 | `compiler/src/driver.c` — `usage` (22), `driver_parse_args` (79-146), `driver_run` stage selection (318-331), check branch (357-362) | run_tests.py `cli_help`, `cli_version`, `cli_capabilities`, `dump_--dump-tokens`, `dump_--dump-ast`, `dump_--dump-symbols`, `dump_--dump-ir`, `dump_--emit-backend-ir`, `pos_*` (36 `--check` cases) (all PASS); srs_probe.py `CLI-002 --help`, `CLI-002 --version`, `CLI-002 --backend=llvm`, `CLI-003 --check creates no .s` (PASS); srs_conformance_checks.py `CM-DEL-002`: guide checked against live `--help` (17 flags) (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CLI-003 | Dump semantics and mutual exclusion | C11 | `compiler/src/driver.c` — `stage_flag_count` (53-77), parse check (137-139), dump branches (292-370), emit-backend-ir (382-402) | srs_probe.py `CLI-003 dumps mutually exclusive -> 2`, `CLI-003 emit-backend-ir stdout`, `CLI-003 emit-backend-ir -o`, `CLI-003 --dump-tokens/--dump-ast/--dump-symbols/--dump-ir/--check creates no .s` (all PASS); run_tests.py `cli_mutex`, `cli_diag_category` (`--check --dump-ast` → rc=2 COMMAND_ERROR), `reg_clean_stdout_--dump-tokens/--dump-ir/--emit-backend-ir`, `reg_dumps_deterministic` (PASS); Windows spot check: `--check --dump-ir` → 2; `--emit-backend-ir --check` → 2 | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CLI-004 | --capabilities content | C11 | `compiler/src/driver.c` — `driver_capabilities_text` (148-191); `compiler/src/backend.c` — `backend_llvm_version` (84) | srs_probe.py `CLI-004 caps: language version`, `target`, `backend + installed version` (['backends: llvm', 'llvm.llc:   LLVM version 20.1.8']), `qbe not listed as supported`, `limits`, `preprocessing disabled`, `optional extensions`, `accepted forms (.cm/.c)` (all PASS); run_tests.py `cli_capabilities`, `reg_capabilities_exclusions` (PASS); ev/verification/capabilities_linux.txt (refreshed in c4a0650) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CLI-005 | Exit codes and stream discipline | C11 | `compiler/include/driver.h` — exit enum (16-18); `compiler/src/driver.c` — `driver_main` (431-445), `driver_run` (all return paths); `compiler/src/diagnostics.c` — `diag_print_all` (196) | srs_probe.py `CLI-005 unknown flag -> 2`, `CLI-005 --backend=foo -> 2`, `CLI-005 missing file -> 1 IO_ERROR` (PASS); run_tests.py `cli_mutex` (2), `cli_missing_file` (1), `reg_backend_unknown_exit2` (2), `cli_bad_backend` (1), `cli_diag_category` (2), 36 `neg_*` (rc=1), `backend_preserve_on_llc_fail` (1) (all PASS); srs_conformance_checks.py `CM-DEL-002` checks driver.h exit codes [0, 1, 2] (PASS); Windows spot check: `--check ok.cm` → rc=0 with stdout and stderr both 0 bytes; missing file → rc=1 IO_ERROR | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DIA-001 | Diagnostic content and external-tool errors | C11 | `compiler/src/diagnostics.c` — `diag_print_one` (183-194), `diag_error_related` (161), `diag_category_name` (41); `compiler/src/semantic.c` — related-location callers (108, 118, 123, 274, 353); `compiler/src/backend.c` — llc failure message (296-302); `compiler/src/lexer.l`, `compiler/src/lexer_support.c` — line/column tracking | run_tests.py `reg_loc_name` (3:7), `reg_loc_undeclared`, `reg_loc_lexer_token_start`, `reg_loc_crlf`, `reg_loc_func_redef_note` (`:3:1` error + `:2:1` note) (all PASS); srs_probe.py `DIA-001 has severity+category+path:line:col`, `DIA-001 related decl location shown`, `DIA-001 location line:col` (PASS). `DIA-001 backend error names tool/args/exit` PASSes because it checks only for `llc` and `exit`; observed text `error [BACKEND_ERROR]: llc failed (exit -1)` has no arguments.; srs_conformance_checks.py `CM-VER-005`: 36/36 negatives carry an in-range path:line:col (PASS); Windows spot check: `CMINOR_LLC=where.exe` → `error [BACKEND_ERROR]: llc failed (exit 2): ERROR: Invalid pattern…`. Alpine `CMINOR_LLC=/bin/false` → `llc failed (exit 1)`. Neither shows the command line. | `VERIFIED` | PARTIALLY IMPLEMENTED |
| CM-DIA-002 | Required diagnostic categories | C11 | `compiler/include/diagnostics.h` — DiagnosticCategory; `compiler/src/diagnostics.c` — `diag_category_name` (41-74) | run_tests.py negatives (category asserted): LEXICAL_ERROR `neg_n_untermin`; SYNTAX_ERROR `neg_n_else`, `neg_n_missing_semi`; NAME_ERROR `neg_n_und`; TYPE_ERROR `neg_n_badmain`; CALL_ERROR `neg_n_argc`; RETURN_ERROR `neg_n_nofinal`; CONTROL_FLOW_ERROR `neg_n_break`; UNSUPPORTED_FEATURE `neg_n_hex`; UNSUPPORTED_PREPROCESSING_DIRECTIVE `neg_n_include`; UNSUPPORTED_LINE_SPLICING `neg_n_splice` (all PASS); IO_ERROR: srs_probe.py `CLI-005 missing file -> 1 IO_ERROR`, run_tests.py `backend_bad_outdir`. BACKEND_ERROR: `cli_bad_backend`, `backend_preserve_on_llc_fail`. COMMAND_ERROR: `cli_diag_category`. LIMIT_ERROR: `reg_nested17_rejected`. All PASS. | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DIA-003 | No preprocessing; C23 features reported as outside C Minor | C11 | `compiler/src/lexer.l` — directive and unsupported-token rules; `compiler/src/lexer_support.c` — handwritten lexer equivalents | run_tests.py `neg_n_include`, `neg_n_pct`, `reg_pp_after_spaces`, `reg_pp_after_comment`, `reg_pp_tab_digraph`, `reg_hash_midline_still_lexical`, `reg_kw__Bool`, `reg_kw_constexpr`, `reg_kw_alignas`, `reg_kw_typeof`, `reg_kw_thread_local`, `reg_kw_static_assert`, `reg_kw__Generic`, `reg_ptr_decl`, `neg_n_float`, `neg_n_arr`, `neg_n_ternary`, `neg_n_shift` (all PASS); srs_probe.py `DIA-003 #if 1`, `#ifdef X`, `#embed "x"`, `#pragma x`, `%:include <a>`, `LEX-005 directive after ws` (#define), `LEX-003 #/%: in comments ok`, `B.5 // #include comment ok` (all PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DIA-004 | Bounded recovery and controlled failure responses | C11 | `compiler/src/parser.y` — error productions, `%destructor` (240-249); `compiler/src/parser_rd.c` — recovery; `compiler/src/semantic.c` — depth guards (170-190, 392-397, 453-458); `compiler/src/source.c` — `source_load` (40-120); `compiler/src/backend.c` — `backend_llc_emit_asm` | run_tests.py `reg_syntax_recovery` (2 independent errors at :2: and :4:; PASS), `reg_unary_400_bounded` (LIMIT_ERROR, no crash; PASS), `robust_000`..`robust_099` (rc ∈ {0,1,2} within 5 s; 100/100 PASS); srs_probe.py `SYN-005 reports multiple independent errors`, `DIA-004 bounded cascade` (200 independent `x = ;` → 200 error lines, rc=1), `NFR-003 300-deep parens no crash`, `NFR-003 500-deep blocks no crash` (PASS); Sanitizer evidence: Sanitizer run 2026-12-15 (cminor-asan:local, Ubuntu 24.04 gcc, -fsanitize=address,undefined, detect_leaks=1), output only in the session scratchpad `asan/asanout/leak2/`: run_tests 303/303, C17 65/65, robust 30/30, srs_probe 226/0, 2,293-invocation dump sweep with 0 return codes >=128, and 0 sanitizer log files. The earlier `leak/` phase (before the parser.y `%destructor` fix in 972e128) wrote 482 LeakSanitizer logs (yyparse discarding `cm_strdup` values). The snapshot's C Minor sources are byte-identical to HEAD except for `driver.c` (where the `--opt` guard sits, plus the `.cm`-under-`--lang=c17` guard) and `c17/c17_pp.c`; Windows spot check, 2026-12-15: a file denied read access through an ACL → `…noperm.cm:0:0: error [IO_ERROR]: cannot open input file …: Permission denied`, rc=1. There is no automated permission test (the Linux containers run as root). | `VERIFIED` | FULLY IMPLEMENTED |
| CM-NFR-001 | Offline Linux x86-64 build and test | C11, Python test harness, Docker | `scripts/full_verify.ps1` (93: `--network none`); `scripts/full_verify_linux.sh`; `compiler/Makefile`; `Dockerfile`; `docs/dependency_versions.md` | ev/linux_full.log: all 9 STEPs PASS (build, suite 472/0, probe 226/0, demo, golden 180/180, C17 383/0, C17 robust 30/0, conformance 9/0); srs_conformance_checks.py `CM-DEL-001`: documented versions match the installed reference image (Alpine 3.25.0) (PASS); Windows full_verify.ps1: PASS=23 FAIL=0 (reported by the caller, not re-run here) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-NFR-002 | Quality minima and controlled LIMIT_ERROR | C11, Python test harness, Docker | `compiler/include/compiler.h` — limits (32-39); `compiler/src/semantic.c` — `CMINOR_MAX_EXPR_AST_DEPTH` (24), `analyze_expr` (170-190), `analyze_local` (330), block depth (392-397, 453-458), `register_function` (75-83); `compiler/src/source.c` — size/line checks (68-71, 104-107); `compiler/src/lexer.l` (110), `compiler/src/lexer_support.c` (55), `compiler/src/flex_tokenize.c` (167) — token cap; `compiler/src/driver.c` — size and token checks (285-310) | run_tests.py `bound_nest16`, `bound_expr16`, `bound_fn32` (31 + main), `bound_params6`, `bound_locals64`, `bound_tokens_ok`, `bound_longline`, `bound_32kib` (31,879 B), `reg_flat_chain_40_terms`, `reg_nested16_with_ops`, `reg_nested17_rejected` (all PASS; `--check` only); srs_probe.py runs natively: `NFR 16 nested blocks`, `NFR 16 expr nesting`, `NFR 16 mixed expr nesting`, `NFR 32 functions`, `NFR 64 locals`, `NFR long line (1991 chars code)`, `NFR ~3990 tokens`, `NFR 32KiB valid (32429 B)`; rejects: `NFR >4000 tokens controlled reject`, `NFR >32KiB controlled reject` (all PASS); Counter-evidence, 2026-12-15 (reference Alpine image and Windows): `flat256.cm` → rc=1 LIMIT_ERROR; `flat255.cm` → rc=0; `vA.cm`/`vB.cm` → executable exit 139 | `VERIFIED` | PARTIALLY IMPLEMENTED |
| CM-NFR-003 | No crash/hang/memory corruption; 100 malformed inputs with 5 s timeout | C11, Python test harness, Docker | `tests/run_tests.py` — `TIMEOUT` (17), `test_robustness_mutations` (115-140); `compiler/src/semantic.c` — depth guards; `compiler/src/parser.y` — `%destructor` (240-249) | run_tests.py `robust_000`..`robust_099`: 100/100 PASS (Linux, 2026-12-15; ledger category `malformed` = 100); srs_probe.py `NFR-003 300-deep parens no crash`, `NFR-003 500-deep blocks no crash` (PASS); Sanitizer run 2026-12-15 (cminor-asan:local, Ubuntu 24.04 gcc, -fsanitize=address,undefined, detect_leaks=1), output only in the session scratchpad `asan/asanout/leak2/`: run_tests 303/303, C17 65/65, robust 30/30, srs_probe 226/0, 2,293-invocation dump sweep with 0 return codes >=128, and 0 sanitizer log files. The earlier `leak/` phase (before the parser.y `%destructor` fix in 972e128) wrote 482 LeakSanitizer logs (yyparse discarding `cm_strdup` values). The snapshot's C Minor sources are byte-identical to HEAD except for `driver.c` (where the `--opt` guard sits, plus the `.cm`-under-`--lang=c17` guard) and `c17/c17_pp.c`; Note: the in-repo `outputs/verification/test_results_asan_ubuntu.txt` (copied to ev/verification) is stale, from an older 232-test suite. It predates the `%destructor` fix and should not be cited as current evidence. | `VERIFIED` | FULLY IMPLEMENTED |
| CM-NFR-004 | Reproducible dumps, IR, backend IL and .s | C11, Python test harness, Docker | `compiler/src/llvm_lowering.c` — header/`source_filename` (`lower_ir_to_llvm`, 291); `compiler/src/ir_builder.c` — counters; `compiler/src/ir_printer.c` — `ir_dump`; `tests/golden/cminor/` | run_tests.py `reg_dumps_deterministic`, `asm_deterministic` (PASS); srs_probe.py `NFR-004 deterministic dumps/IR/.ll/.s` (sha256 over 5 dumps + .s, two runs; PASS); linux_full.log `cminor_golden`: 180/180 byte-identical (PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-NFR-005 | Structured process arguments; no shell | C11, Python test harness, Docker | `compiler/src/process.c` — `process_run_posix` (77), `process_run_fork` (140), `process_run` POSIX (200) / Windows (312), `append_quoted_arg` (267); `compiler/src/backend.c` — argv construction (286-294); `backend/src/compiler/processAdapter.js` — `spawn` with `shell: false` (47-50); `backend/src/compiler/sandbox.js` — `exec` (164) | srs_probe.py `NFR-005 no shell interpolation`: source named `a b;$(touch PWNED).cm` compiles (rc=0) and no `PWNED` file appears (PASS); srs_conformance_checks.py `EXT-005` static info (process creation only in process.c; PASS) | `VERIFIED` | FULLY IMPLEMENTED |
| CM-VER-001 | Traceability record for every compulsory ID | Python, Docker, Node.js | docs/requirement_traceability.csv; tests/srs_ids.txt; scripts/srs_conformance_checks.py | srs_conformance:CM-VER-001 PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-VER-002 | >=50 positive/negative cases covering all constructs | Python, Docker, Node.js | tests/cases_data.py; tests/run_tests.py; scripts/srs_probe.py | suite 275/275; srs_probe 226/226; goldens 180/180 | `VERIFIED` | FULLY IMPLEMENTED |
| CM-VER-003 | Execution tests through student pipeline; no C compiled by GCC/Clang | Python, Docker, Node.js | tests/run_tests.py; scripts/srs_conformance_checks.py | e2e_* (37); srs_conformance:EXT-005 | `VERIFIED` | FULLY IMPLEMENTED |
| CM-VER-004 | Reproducible commands with tool versions and exit statuses | Python, Docker, Node.js | scripts/run_demo.sh; scripts/full_verify_linux.sh; outputs/demo/commands.log; docs/dependency_versions.md | demo PASS; srs_conformance:CM-DEL-001 | `VERIFIED` | FULLY IMPLEMENTED |
| CM-VER-005 | Execution cases avoid UB; negatives nonzero with locations | Python, Docker, Node.js | scripts/srs_conformance_checks.py; tests/cases_data.py | srs_conformance:CM-VER-005 PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-VER-006 | Baseline acceptance incl. student-owned walkthrough | Python, Docker, Node.js | scripts/full_verify_linux.sh; scripts/full_verify.ps1; outputs/demo/; docs/viva_guide.md | full_verify_linux 9/9; full_verify.ps1 PASS=23; walkthrough: none (pending) | `TEAM_PENDING` | PARTIALLY IMPLEMENTED |
| CM-DEL-001 | Source, runnable cminorcc, dependency list, build/test, examples, results | Markdown docs, Python checks | compiler/; README.md; docs/dependency_versions.md; examples/ | srs_conformance:CM-DEL-001 PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DEL-002 | User guide | Markdown docs, Python checks | docs/USER_GUIDE.md | srs_conformance:CM-DEL-002 PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DEL-003 | Developer report | Markdown docs, Python checks | docs/DEVELOPER_REPORT.md | srs_conformance:CM-DEL-003 PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DEL-004 | Output evidence for every stage plus failure diagnostics | Markdown docs, Python checks | scripts/run_demo.sh; outputs/demo/; outputs/diagnostics/break_outside_loop.txt | demo PASS; CM-VER-005 negatives (not archived) | `VERIFIED` | PARTIALLY IMPLEMENTED |
| CM-DEL-005 | Test results, ledger, packages/licenses, assistance | Markdown docs, Python checks | docs/test_results.md; docs/requirement_traceability.csv; docs/third_party_licenses.md; docs/ai_assistance_disclosure.md | srs_conformance:CM-DEL-005 PASS | `VERIFIED` | FULLY IMPLEMENTED |
| CM-DEL-006 | Self-contained submission | Markdown docs, Python checks | Dockerfile; scripts/full_verify_linux.sh; docs/docker_setup.md | full_verify_linux 9/9 | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CHG-001 | Change control via documented course-wide amendment | Process / Git | tests/srs_ids.txt; docs/requirement_traceability.csv | srs_conformance:CM-VER-001 | `TEAM_PENDING` | NOT APPLICABLE |
| CM-CHG-002 | Optional features preserve baseline; identified in capabilities/reports | Process / Git | compiler/src/driver.c; docs/USER_GUIDE.md; docs/c17_mode.md; docs/feature_matrix.md | goldens 180/180; suite 275/275; reg_capabilities_exclusions; optimizer.test.js; capabilities_linux.txt | `VERIFIED` | FULLY IMPLEMENTED |
| CM-CHG-003 | Automated regression case per corrected compulsory defect | Process / Git | tests/run_tests.py; tests/golden/cminor/; scripts/ubuntu_asan_verify.sh | reg_* 39 PASS; goldens 180/180 | `VERIFIED` | FULLY IMPLEMENTED |

**Optional requirements (SRS §9 and §14).** These have no ledger rows; independent review:

| Requirement ID | Requirement | Implementation | Evidence | Independent review |
|---|---|---|---|---|
| OPT-IR-001 | Optional student IR optimization with before/after and regression evidence | compiler/src/c17/c17_opt.c; compiler/src/c17/c17_driver.c; compiler/src/driver.c; tests/c17/opt/ | run_c17_tests.py 383/383 (run-O1, opt-ir checks); backend/tests/optimizer.test.js; manual: 5 -> 1 instructions | PARTIALLY IMPLEMENTED |
| OPT-EXT-001 | Optional extra types, arrays, globals, pointers, aggregates | compiler/src/c17/; docs/c17_mode.md; docs/feature_matrix.md | run_c17_tests 383/383; c17_* 197/197; C17 robust 30/30 | FULLY IMPLEMENTED |
| OPT-EXT-002 | Optional extra operators/literals/statements | compiler/src/c17/; compiler/src/driver.c; docs/feature_matrix.md | run_c17_tests 383/383; goldens 180/180; reg_capabilities_exclusions; neg_* | FULLY IMPLEMENTED |
| OPT-EXT-003 | Optional second approved backend | compiler/src/driver.c; docs/known_limitations.md | manual: --backend=qbe exit 1 | NOT IMPLEMENTED |
| OPT-EXT-004 | Optional student optimization and output/reporting mechanisms | compiler/src/c17/c17_opt.c; tests/run_c17_tests.py; backend/; frontend/ | run_c17_tests 383/383; backend unit 43/2 skipped; vitest 15/15; API 96/96; stress 32/32 | FULLY IMPLEMENTED |
| OPT-EXT-005 | Optional own toolchain/runtime or external library calls | compiler/src/c17/c17_headers.c; compiler/src/c17/c17_pp.c; compiler/src/driver.c; docs/c17_mode.md | run_c17_tests 383/383 (io_*, memory, mathlib); manual: --lang=c17 x.cm exit 2 | FULLY IMPLEMENTED |

## Part 9: Testing and Quality Assurance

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

## Part 10: Requirement Compliance Summary

### 10.1 Compulsory requirements — project ledger

The project ledger (`docs/requirement_traceability.csv`) was re-read for this report. For the 98 compulsory IDs it records:

| Ledger status | Count |
|---|---:|
| `TEAM_PENDING` | 2 |
| `VERIFIED` | 96 |

The ledger's two `TEAM_PENDING` items are **CM-VER-006** (live, student-owned walkthrough) and **CM-CHG-001** (course-approved change control). Its automated backing is real: `scripts/srs_conformance_checks.py` passes 9/9 and CM-VER-001 confirms that the ledger lists exactly the 98 IDs pinned to the SRS PDF and that every cited path, function and test resolves (`outputs/verification/srs_conformance_results.txt`). The CSV also holds two supplementary rows that are not SRS IDs (`CM-NFR-asan`, `WEB-CONTRACT`).

### 10.2 Compulsory requirements — independent review

A ledger status shows that a test exists and passes; it does not prove that the test covers the whole requirement. The independent review behind the companion traceability document re-checked every requirement against the code and the fresh evidence and is stricter:

| Independent review status | Count |
|---|---:|
| FULLY IMPLEMENTED | 88 |
| PARTIALLY IMPLEMENTED | 8 |
| IMPLEMENTED BUT NOT VERIFIED | 1 |
| NOT APPLICABLE | 1 |

Denominator: 97 applicable compulsory requirements (98 minus NOT APPLICABLE). **88 of 97 (90.7%) are fully implemented and verified.** The differences from the ledger come from:

- **A real code-generation defect** that no test catches. Block-local variables and `&&`/`||` results inside loops get a fresh stack slot on every iteration, so a valid 1,000,000-iteration loop crashes with SIGSEGV. This affects CM-CG-002, CM-CG-003 and CM-NFR-002.
- **EXT-006.** A test-only undefined-behaviour oracle in `scripts/srs_conformance_checks.py` compiles C Minor test programs with Clang as C, which the SRS literally forbids. The product itself never does this.
- **Output-detail and evidence gaps:**
  - CM-SEM-006: the symbol dump lacks resolution links.
  - CM-DIA-001: tool errors omit the command; file-level errors print `0:0`.
  - CM-DEL-004: there is only one stale failure-diagnostic evidence file.
- **Items only people can close:**
  - CM-SCP-002: personal implementation must be demonstrated.
  - CM-VER-006: the walkthrough must be held.
  - CM-CHG-001: not applicable while SRS v1.0 is used unchanged.

### 10.3 Optional extensions and supplementary features

The SRS defines six OPTIONAL requirements. Independent review:

| Status | Count |
|---|---:|
| FULLY IMPLEMENTED | 4 |
| PARTIALLY IMPLEMENTED | 1 |
| NOT IMPLEMENTED | 1 |

The Extended C17 mode (`--lang=c17`) is the project's main optional extension. It is off by default and reported by `--capabilities` (`optional_extensions: c17 …; c17-optimizer …`). It keeps C Minor input out of the C17 preprocessor: `.cm` files are refused under `--lang=c17`.

The student optimizer (OPT-IR-001) exists only for the C17 IR. The C Minor IR has no optimizer by design, and `--opt` exits with code 2 in C Minor mode. There is no QBE backend (OPT-EXT-003).

Supplementary features beyond the SRS are the web Studio, the Docker sandbox, the REST API, and the C17 runtime library support (`printf`, `scanf` and bundled headers).

## Part 11: Limitations and Future Improvements

### 11.1 Gaps against compulsory SRS requirements (must be fixed for full compliance)

The full list, with files and suggested tests, is in Section 11 of the companion document. In priority order:

1. **Critical — stack growth in loops (CM-CG-002/003, CM-NFR-002).** Hoist all `alloca`s to the function entry block (`compiler/src/ir_builder.c` `slot_for_key`, `gen_short_circuit`; `compiler/src/llvm_lowering.c` `lower_function`). Add a long-loop end-to-end test.
2. **Critical — EXT-006 test oracle.** Replace the Clang-based UB oracle with a check that never compiles the C Minor source as C, or record a course ruling.
3. **High — walkthrough and ownership (CM-VER-006, CM-SCP-002).** Hold the live session using `docs/viva_guide.md`.
4. **High — expression-depth limit (CM-NFR-002).** `CMINOR_MAX_EXPR_AST_DEPTH 256` in `compiler/src/semantic.c` rejects a 256-term flat sum that lies within the SRS minima. Programs with more than 32 functions get a misleading error.
5. **High — current sanitizer evidence (CM-NFR-003).** Re-run and commit the ASan/UBSan logs for the current commit.
6. **Medium.** The remaining items:
   - CM-DIA-001: put the tool command line in tool errors.
   - CM-SEM-006: add name-resolution links to `--dump-symbols`.
   - CM-DEL-004: save representative failure diagnostics.
   - Align the Windows handwritten frontend's diagnostics with the Flex/Bison reference build.

### 11.2 Language features outside the compulsory profile (correctly rejected)

The following are excluded from C Minor by SRS §3 and are rejected with diagnostics, as required: types other than `int`/`void`, pointers, arrays, structs/unions/enums, globals, string and character literals, `++`/`--`, compound assignment, bitwise operators and shifts, `?:`, casts, the comma operator, `do`/`switch`/`goto`, variadic functions, library calls and the preprocessor. These are **not** missing features. Users who need them can use the optional C17 mode.

### 11.3 Limitations of the optional C17 mode

No ISO C17 conformance is claimed. The C17 mode does not support:

- user-defined variadic functions (`<stdarg.h>`);
- passing or returning structs by value to or from library functions (`div`, `ldiv`);
- `long double`, which is treated as `double`;
- VLAs, compound literals, bit-fields, `_Generic`, `_Atomic`, `_Complex`, `_Thread_local` and `_Alignas`;
- wide and Unicode literals;
- user header files;
- compiler warnings.

`volatile` and `restrict` are accepted but ignored.

### 11.4 Backend, frontend and testing improvements (optional)

- **Backend:**
  - The compose runner sidecar is tested only against a stub agent, so it needs a full end-to-end test.
  - `execution.nativeExitCode` reports the `docker exec` status in docker mode.
  - Jobs in the sidecar share one container.
- **Frontend:**
  - The Verification page reads the committed, older `outputs/verification/test_summary.json` and shows only 5 of 11 categories.
  - The About and Language pages describe only C Minor.
  - The Vitest tests cover utility code only, not the viewer components.
- **Studio details found during this review:**
  - The Monaco editor loads its code from a CDN at run time, so the editor needs internet access; bundle it for offline use.
  - The custom C Minor syntax highlighter is registered but never applied: the editor uses `language="c"`.
  - **Stop** cancels server work only for Run. Check, Analyze and Compile continue until their 15 s step timeout.
  - `result.compilerVersion` is always `null`.
  - `/api/compiler/tests/summary` returns an absolute host path.
  - `docs/api_reference.md` states only the C Minor 32 KiB source limit; C17 allows 256 KiB.
- **Testing:**
  - Run the C Minor suite on the Windows build as well (today its regression section is Linux-only).
  - Add golden files for the CFG.
  - Add tests for unterminated quotes and for the `--lang=c17 x.cm` refusal.
- **Performance:** each Studio job starts a container, which takes about 0.5–1 s. A warm container pool would reduce latency.
- **Future work:** a QBE backend (OPT-EXT-003), an optimizer for the C Minor IR (OPT-IR-001), and wider C17 coverage.

## Part 12: Project Conclusion

The team developed a complete compiler for the C Minor language defined by SRS v1.0, together with an online Studio that makes every stage of that compiler visible and executable. The compiler follows the pipeline the SRS prescribes:

- a Flex lexer and a GNU Bison parser that implements all 30 productions of the normative Appendix A grammar with zero conflicts;
- a semantic analyser with scopes, declaration, type and return rules;
- a student intermediate representation with validation;
- student lowering to LLVM IR;
- native code generation by `llc -O0`.

GCC or Clang only assemble and link the student-generated assembly. The React/Vite Studio talks to an Express API, which runs every job in an isolated Docker container. The tokens, AST, symbols, student IR, CFG, LLVM IR, assembly, diagnostics and execution results shown in the browser all come from real compiler runs.

The supporting evidence is substantial and was regenerated for this report on 2026-12-15:

- 472/472 suite tests, of which 275 are C Minor;
- 226/226 SRS probe checks and 180/180 byte-identical golden outputs;
- 9/9 SRS conformance checks;
- 383/383 C17 tests and 30/30 robustness inputs;
- 0 build warnings on Linux and Windows;
- a full one-command verification of 23/23 steps, including API feature (96/96) and stress (32/32) tests.

The project ledger records 96 of the 98 compulsory requirements as verified and 2 as pending team action.

A stricter independent review finds **88 of 97 applicable compulsory requirements (90.7%) fully implemented and verified**. The project therefore **does not yet satisfy 100% of the SRS**:

- The decisive gap is a stack-growth defect in loops that breaks long-running valid programs.
- One verification script conflicts with the literal EXT-006 tool rule.
- Several smaller output-detail and evidence gaps remain.

For final academic acceptance, the team should:

- fix the Critical and High items in Part 11;
- re-run `scripts/full_verify.ps1`;
- hold the student-owned live walkthrough required by CM-VER-006, in which each member demonstrates the stage they implemented.

With those steps complete, every applicable compulsory requirement would have implementation and verification evidence.
