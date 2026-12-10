# Flex / Bison integration

## Canonical Linux build (`USE_FLEX_BISON=1`, default on Linux)

| Component | Artifact | Role |
|-----------|----------|------|
| Scanner | `src/lexer.l` → `generated/lex.yy.c` | GNU Flex tokenizes source for `yyparse` |
| Parser | `src/parser.y` → `generated/parser.tab.c` | GNU Bison builds AST via semantic actions |
| Glue | `src/parse_fb.c` | `parse_file()` → `yy_scan_bytes` + `yyparse` |
| Switch | `-DCMINOR_USE_FLEX_BISON=1` | `parser_rd.c` routes `parse_file` to Flex/Bison |

Student-authored: Flex rules/actions, Bison grammar, AST construction in `%{ %}` / actions.

## Handwritten fallback (`USE_FLEX_BISON=0`, Windows MinGW default)

| Component | File |
|-----------|------|
| Lexer | `lexer_support.c` |
| Parser | `parser_rd.c` (`parse_tokens` / `parse_file`) |
| Stubs | `parser_bison_stubs.c` |

`--dump-tokens` always uses the handwritten lexer for a stable dump path on all hosts. Parse/compile on Linux uses Flex+Bison.

## Verify Flex/Bison is linked

```bash
make -C compiler USE_FLEX_BISON=1
nm cminorcc | grep yyparse
# Expect strong T yyparse from generated parser
./cminorcc --capabilities   # should mention flex-bison when implemented
```
