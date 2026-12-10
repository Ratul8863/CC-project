# Docker setup (Windows)

Requires Docker Desktop. Uses the Alpine + LLVM 19 toolchain family already verified for `cminorcc`.

## Start Studio

```powershell
cd project
docker compose build
docker compose up
```

URLs (localhost only):

- Frontend: http://127.0.0.1:5173
- API: http://127.0.0.1:3001/api/health

Stop:

```powershell
docker compose down
```

## Notes

- Does not install WSL or change host packages.
- If Docker Hub pulls fail, the build uses the local `postgres:16-alpine` base (same family as `cminor-verify:alpine`).
- Native execution runs **inside** the Linux container, not on Windows MinGW.
