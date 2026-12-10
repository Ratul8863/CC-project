# User guide

## Accepted language (baseline)

See SRS §3 and Appendix A. Highlights: `int`/`void`, `if`/`else`, `while`, `for`, `break`/`continue`/`return`, arithmetic/logical/assignment, functions (0–6 `int` params), recursion. No preprocessor, pointers, arrays, floats, or `++`.

## Commands

```bash
cminorcc input.cm -o out.s          # default backend path (needs llc)
cminorcc --check input.cm
cminorcc --dump-tokens input.cm
cminorcc --dump-ast input.cm
cminorcc --dump-symbols input.cm
cminorcc --dump-ir input.cm
cminorcc --emit-backend-ir input.cm -o out.ll
cminorcc --capabilities
cminorcc --help | --version
```

## Exit codes

| Code | Meaning |
|------|---------|
| 0 | Success |
| 1 | Source / IO / backend error |
| 2 | Invalid command line |

## Troubleshooting

- `llc not found` → install LLVM on Linux; frontend dumps still work.
- Never compile `.cm` with `gcc` as C source.
- Use WSL2 Ubuntu for final demonstration.
