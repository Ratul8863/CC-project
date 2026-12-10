# Frontend guide

## Stack

React 18 + Vite + TypeScript + Tailwind + Monaco + React Flow + TanStack Query + Lucide.

## Pages

- `/` Workspace IDE
- `/language` C Minor reference (SRS summary)
- `/verification` Recorded CLI test artifacts via API
- `/about` Architecture and disclosure

## Dev

```powershell
cd project\frontend
npm install
npm run dev
```

Requires API at `http://127.0.0.1:3001` (or set `VITE_API_URL`). Vite proxies `/api` in dev.
