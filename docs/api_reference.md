# API reference

Base URL (local): `http://127.0.0.1:3001`

All JSON errors: `{ "ok": false, "error": { "code", "message" } }`.

| Method | Path | Body | Success |
|--------|------|------|---------|
| GET | `/api/health` | — | Toolchain readiness (`503` if cminorcc missing) |
| GET | `/api/compiler/capabilities` | — | Parsed `--capabilities` |
| GET | `/api/compiler/examples` | — | Example catalog |
| GET | `/api/compiler/examples/:id` | — | Example source |
| POST | `/api/compiler/check` | `{ "source": "..." }` | Validation job |
| POST | `/api/compiler/analyze` | `{ "source": "..." }` | Tokens/AST/symbols/IR/CFG |
| POST | `/api/compiler/compile` | `{ "source": "..." }` | + LLVM IR, assembly, object, exe |
| POST | `/api/compiler/run` | `{ "source": "..." }` | + native execution |
| GET | `/api/compiler/artifacts/:jobId/:type` | — | `llvm_ir` \| `assembly` \| `object` \| `executable` \| `source` |
| GET | `/api/compiler/tests/summary` | — | Recorded CLI verification JSON |

## Result object (selected fields)

`jobId`, `sourceHash`, `status`, `durationMs`, `compilerExit`, `runtimeExit`, `stages`, `tokens`, `ast`, `symbols`, `studentIr`, `cfg`, `llvmIr`, `assembly`, `diagnostics`, `artifacts`, `execution`.

Stage status values: `pending` | `running` | `passed` | `failed` | `skipped`.

HTTP `200` with `ok: false` means the compiler ran and reported a language/compile error. HTTP `503` means infrastructure failure (missing binary, spawn error).
