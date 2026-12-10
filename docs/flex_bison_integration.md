# Flex / Bison integration

## Canonical Linux build (`USE_FLEX_BISON=1`)

| Component | Artifact | Role |
|-----------|----------|------|
| Scanner | `src/lexer.l` → `generated/lex.yy.c` | Tokenizes for `yyparse` **and** `--dump-tokens` |
| Token dump | `src/flex_tokenize.c` | Calls `yylex` loop; maps Bison codes → `TokenKind` |
| Parser | `src/parser.y` → `generated/parser.tab.c` | AST via semantic actions |
| Glue | `src/parse_fb.c` | `parse_file()` → `yy_scan_bytes` + `yyparse` |

Do **not** keep a second language definition for dumps on Linux.

## Handwritten fallback (`USE_FLEX_BISON=0`, Windows MinGW)

| Component | File |
|-----------|------|
| Lexer | `lexer_support.c` (`lexer_handwritten_tokenize`) |
| Parser | `parser_rd.c` |
| Stubs | `parser_bison_stubs.c` |

## Verify

```bash
make -C compiler USE_FLEX_BISON=1
./cminorcc --capabilities   # frontend: flex+bison
nm cminorcc | grep -E 'T yyparse$|T yylex$'
./cminorcc --dump-tokens examples/basic.cm   # TOK_INT / IDENT via Flex
```

Final release evidence (2026-12-10): `outputs/verification/capabilities_linux.txt`, `flex_symbols.txt`, `dump_tokens_basic.txt`.
