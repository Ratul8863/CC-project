# Viva guide (talking points)

1. **What does our compiler do?** Translates C Minor → student IR → LLVM IR → assembly → executable exit status.
2. **Flex vs handwritten lexer:** Both enforce SRS token rules; default binary uses handwritten C for portability; `lexer.l` is the Flex artifact.
3. **Bison vs RD parser:** Same grammar; RD is linked by default; `parser.y` is the Bison artifact.
4. **AST vs CST:** We build an AST (operators as nodes, not every punctuation retained).
5. **Symbol table:** Nested scopes; functions at file scope; for-init scope.
6. **Why student IR?** Separates language semantics from LLVM; required by SRS; inspect with `--dump-ir`.
7. **Short-circuit:** `&&`/`||` become branches so RHS side effects are skipped.
8. **GCC’s role:** Compile *our* C compiler; assemble/link *generated* `.s`/`.o` only — never compile `.cm` as C.
9. **Tests:** Python only drives `cminorcc`; 50+ functional + 100 robustness cases.
10. Point to files: `lexer_support.c`, `parser_rd.c`, `semantic.c`, `ir_builder.c`, `llvm_lowering.c`, `driver.c`.
