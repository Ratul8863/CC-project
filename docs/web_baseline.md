# Web integration baseline (pre–Phase 4)

Recorded: 2026-12-10

## Compiler baseline (do not regress)

| Item | Status |
|------|--------|
| Stack | C11 + Flex + Bison + TAC → LLVM IR → llc → GCC → ELF |
| Suite | PASS=232 FAIL=0 (Alpine clean + Ubuntu ASan) |
| Evidence | `outputs/verification/test_summary.json`, `test_results_linux.txt`, `test_results_asan_ubuntu.txt` |
| CLI | Independent `cminorcc`; web layer optional |

## Compulsory CLI (unchanged)

```text
--check, --dump-tokens, --dump-ast, --dump-symbols, --dump-ir,
--emit-backend-ir, -o, --capabilities, --help, --version
```

## Structured web data strategy

Parse existing human-readable dumps into JSON adapters. No grammar changes. No compulsory CLI behavior changes.
