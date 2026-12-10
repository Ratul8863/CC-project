#!/usr/bin/env bash
set -euo pipefail
cd /app

export PATH="/usr/lib/llvm19/bin:${PATH}"
export CMINORCC_PATH="${CMINORCC_PATH:-/app/cminorcc}"

MODE="${STUDIO_MODE:-all}"

start_backend() {
  echo "Starting API on ${HOST:-0.0.0.0}:${PORT:-3001}"
  node backend/src/server.js &
  BACK_PID=$!
}

start_frontend() {
  echo "Starting frontend preview on 127.0.0.1:5173 (container 0.0.0.0:5173)"
  (cd frontend && npx vite preview --host 0.0.0.0 --port 5173) &
  FRONT_PID=$!
}

if [[ "$MODE" == "backend" ]]; then
  exec node backend/src/server.js
fi

if [[ "$MODE" == "frontend" ]]; then
  cd frontend && exec npx vite preview --host 0.0.0.0 --port 5173
fi

start_backend
start_frontend

term() {
  kill "$BACK_PID" "$FRONT_PID" 2>/dev/null || true
}
trap term SIGINT SIGTERM

wait -n "$BACK_PID" "$FRONT_PID" || true
term
wait || true
