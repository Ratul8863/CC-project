# Web architecture — C Minor Compiler Studio

```text
React (Vite)  →  Express REST API  →  process adapter  →  cminorcc → llc → gcc
```

The web layer never implements C Minor language analysis. All tokens, AST, symbols, IR, diagnostics, assembly, and execution results originate from the existing CLI compiler and toolchain.

## Components

| Component | Path | Role |
|-----------|------|------|
| Frontend | `frontend/` | IDE UI, Monaco, React Flow visualizations |
| Backend | `backend/` | Job isolation, CLI orchestration, dump→JSON adapters |
| Compiler | `compiler/` | Unchanged academic C11 Flex/Bison pipeline |

## Job lifecycle

1. Validate source size
2. Create UUID job directory under `backend/.jobs/`
3. Invoke `cminorcc` with structured argv (`shell: false`)
4. Parse stdout dumps; collect stderr diagnostics
5. Optionally `gcc -c` / `gcc -no-pie` / execute binary
6. Expire artifacts after TTL

## Trusted local boundary

Bind to `127.0.0.1`. Not a public multi-tenant sandbox. See `security_model.md`.
