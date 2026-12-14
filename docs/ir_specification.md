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

## Validation

`ir_validate()` (`compiler/src/ir.c`) runs on every compilation between IR generation and lowering
(`compile_source` in `compiler/src/compiler.c`). It rejects, with an internal-error diagnostic, any module where:

- a block label is missing or duplicated, or a `jmp`/`br` targets an undefined label;
- a terminator (`jmp`, `br`, `ret`) is not the last instruction of its block;
- a temporary is read before it is defined, or defined more than once;
- a local slot is loaded or stored before its `alloca`, or allocated twice;
- an operator is outside the documented set;
- a call names an unknown function, passes the wrong argument count, or binds a result to a void call;
- `ret` carries a value in a void function or none in an int function.

A block may end without a terminator only where control cannot meaningfully continue (end of a void body,
or an unreachable `deadN` block after `return`/`break`/`continue`); lowering closes it with an implicit return.
Unit cases: `tests/unit/ir_validate_test.c` (run by `tests/run_tests.py`).

## Lowering

`llvm_lowering.c` consumes this IR only (not the original source) and emits LLVM `i32` / `i1` IR for `llc`.
Names are emitted at full length (identifiers are not truncated), and the module carries
`source_filename = "cminor"` so the `.file` directive in the emitted `.s` does not depend on the random
temporary `.ll` path; identical input therefore yields byte-identical assembly (CM-NFR-004).
Every emitted module passes `opt -passes=verify` for all positive test programs.
