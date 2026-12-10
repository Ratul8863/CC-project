# Implementation status

Last updated: 2026-12-10 (Phase 2)

## Environment

| Item | Status |
|------|--------|
| Docker Desktop | Running (Linux engine) |
| Verification image | `cminor-verify:alpine` (gcc/flex/bison/llvm19) |
| Canonical frontend | **Flex + Bison** (`USE_FLEX_BISON=1`) |
| Native e2e | **VERIFIED** in container |

## Milestones

| Milestone | Status |
|-----------|--------|
| M1 environment/scope | **VERIFIED** (Docker Linux x86-64) |
| M2 lexer/parser | **VERIFIED** (Flex `lexer.l` + Bison `parser.y`) |
| M3 semantics | **VERIFIED** |
| M4 student IR | **VERIFIED** |
| M5 lowering/integration | **VERIFIED** (llc → .s → .o → ELF exe exit 0) |
| M6 release/docs/tests | **VERIFIED** (149 PASS / 0 FAIL) |

## Latest Linux test result

```
PASS=149 FAIL=0 BLOCKED=0
including PASS e2e_run
```

Evidence: `outputs/verification/test_results_linux.txt`, `outputs/demo/`

## Flex/Bison proof

- Build flag: `-DCMINOR_USE_FLEX_BISON=1`
- `parse_file` → `parse_file_flex_bison` → `yy_scan_bytes` + `yyparse`
- `--capabilities` reports `frontend: flex+bison`
- Handwritten lexer remains for `--dump-tokens` only; documented in `flex_bison_integration.md`
