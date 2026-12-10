# Future web visualization readiness

Do **not** build React/Express in this phase.

Future shape:

```text
React+Vite → Express API → cminorcc CLI → C engine → LLVM/GCC
```

## Stable CLI contracts already available

| Artifact | Flag |
|----------|------|
| Tokens | `--dump-tokens` |
| AST | `--dump-ast` |
| Symbols | `--dump-symbols` |
| Student IR | `--dump-ir` |
| LLVM IR | `--emit-backend-ir` |
| Diagnostics | stderr with `[CATEGORY]` |
| Capabilities | `--capabilities` |

## Future JSON mode (optional later)

A non-breaking `--format=json` could emit structured tokens/AST/IR/diagnostics for the web UI. Keep default human-readable dumps unchanged.

## Security note for future online compilers

Untrusted execution needs isolation (namespaces/VMs), timeouts, memory/process limits, no network, and never relies on Docker alone as a security boundary.
