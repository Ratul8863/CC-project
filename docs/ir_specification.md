# Student Intermediate Representation (Three-Address Code)

## Design goals

- Independent of AST and of LLVM IR.
- Explicit control flow (labels, `jmp`, `br`).
- Memory slots for locals/parameters (`alloca` / `load` / `store`).
- Temporaries for expression results.

## Instructions

| Kind | Form |
|------|------|
| ALLOC | `alloca %name` |
| STORE | `store VALUE -> %name` |
| LOAD | `t = load %name` |
| BINOP | `t = op a, b` (`add/sub/mul/sdiv/srem/slt/.../eq/ne`) |
| UNARY | `t = pos/neg/not x` |
| CALL | `t = call @f(args)` or `call @f(args)` |
| JMP | `jmp L` |
| BR | `br cond, Lthen, Lelse` (cond nonzero = true) |
| RET | `ret v` / `ret void` |

## Control-flow lowering

- **if/else**, **while**, **for** → condition blocks + body + join/exit.
- **break** → jump to loop exit; **continue** → while cond / for step.
- **&& / \|\|** → short-circuit branches; result normalized to 0/1.

## Dump

```bash
./cminorcc --dump-ir examples/complete_demo.cm
```

## Lowering

`llvm_lowering.c` consumes this IR only (not the original source) and emits LLVM `i32` / `i1` IR for `llc`.
