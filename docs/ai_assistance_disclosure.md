# AI assistance disclosure

This project was developed with assistance from AI coding agents. The git history records them in
`Co-authored-by` commit trailers, and `scripts/srs_conformance_checks.py` (EXT-009) fails if a tool
named there is missing from this file:

- **Cursor** AI coding agent (Composer / Auto); trailer `Cursor`.
- **Grok Build**, run through the Cursor agent on one commit; trailer `Grok Build`.
- **Claude Code** (Anthropic CLI agent, model Claude Opus 5.5); trailer `Claude Opus 5.5`. Used from
  2026-12-15 for the SRS Milestone 1 gap fixes, the optional Extended C mode (`--lang=c17`) and its
  optimizer, the Studio Docker sandbox, one-command verification, golden outputs, documentation and
  the automated SRS conformance checks.

## What AI helped with

- Translating the SRS into a modular C11 architecture and header APIs.
- Drafting Flex (`lexer.l`) and Bison (`parser.y`) specifications.
- Implementing handwritten lexer/parser, semantic analysis, TAC IR, LLVM lowering, driver CLI, Makefiles, and Python test harnesses.
- Generating documentation drafts and requirement ledger structure.
- Debugging (e.g. 32-bit `long` overflow on large integer literals under MinGW; Flex CRLF/`#`/`0x` rules; Docker Alpine verification path).
- Phase 2 audit: Docker verification image, Flex/Bison canonical wiring, native e2e evidence, traceability updates.
- Phase 3: Flex `--dump-tokens` unification, LLVM lowering defects (name mangling, short-circuit alloca, arg temps), expanded functional/native/boundary tests, web contract doc.
- Phase 4–6: Express API wrapping `cminorcc`, React Studio UI (Monaco/React Flow), Docker Compose packaging, dump→JSON adapters, integration tests.

## What students must personally review and validate

Students remain responsible for understanding and being able to explain in viva:

1. Flex rules and longest-match / unsupported-token policy (`lexer.l`, `lexer_support.c`).
2. Bison grammar vs recursive-descent parser (`parser.y`, `parser_rd.c`) and AST shapes (`ast.h`).
3. Scope rules, `main`, returns, calls (`semantic.c`).
4. Why student TAC IR is distinct from LLVM IR (`ir_builder.c`, `llvm_lowering.c`).
5. Why GCC must never compile `.cm` as C; only assemble/link `.s`/`.o`.
6. Every acceptance example and failing diagnostic category.

## Reused material

- **Course labs** (read-only reference): Lab 02 file I/O / tokens; Lab 03 Flex style; Lab 04 Bison/AST/`tests.py` approach. Labs were not modified.
- **SRS** PDF: authoritative requirements (not modified).
- **Archived Python prototype** in `_archive_python_cminorcc/`: earlier exploration; superseded by the C compiler.

## Statement

AI-generated code is **not** claimed as purely hand-authored by students without review. Teams must disclose this document with the submission and demonstrate ownership of compulsory compiler logic.
