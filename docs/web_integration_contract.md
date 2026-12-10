# Web integration contract (Phase 3)

Additive machine-readable contract for a future React + Express host. **Do not** reimplement the compiler in JavaScript.

## Invocation

```text
cminorcc [--check|--dump-tokens|--dump-ast|--dump-symbols|--dump-ir|--emit-backend-ir] [-o path] source.cm
```

Compulsory human-readable dumps remain the default. A future non-breaking `--format=json` may wrap the same stage data.

## Stable artifact schema (logical)

| Field | Source | Notes |
|-------|--------|-------|
| `compiler_exit` | process status | 0 ok, 1 compile error, 2 usage |
| `runtime_exit` | generated ELF | separate from compiler exit |
| `tokens[]` | `--dump-tokens` | `{line,col,kind,lexeme,int_value?}` |
| `ast` | `--dump-ast` | nodes with stable spans; edges parent→child |
| `symbols[]` | `--dump-symbols` | name, type, scope_id, line/col |
| `student_ir` | `--dump-ir` | TAC text; CFG = IR blocks + br/jmp |
| `llvm_ir` | `--emit-backend-ir` | LLVM IR text |
| `assembly` | default `-o` | GNU asm from llc |
| `diagnostics[]` | stderr | `{category,message,path,line,col}` |
| `stages` | driver | which stage completed |
| `artifacts` | paths | `.ll`, `.s`, `.o`, exe |

Node/symbol identities: use AST node addresses or `name@line:col` consistently across dumps.

## Isolation requirements (future online runner)

- Time, memory, and process limits
- No network
- Never compile `.cm` with GCC/Clang as C
- Prefer VM/container isolation beyond Docker alone
