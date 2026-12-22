#!/bin/zsh
set -euo pipefail
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
cd "${0:A:h}"
if ! command -v node >/dev/null; then
 echo 'Node.js 22 or newer is required: https://nodejs.org'; exit 1
fi
if [[ ! -d node_modules/ws ]]; then npm ci --no-audit --no-fund; fi
if curl --silent --fail http://localhost:8787/health >/dev/null 2>&1; then
 open http://localhost:8787; exit 0
fi
node --env-file-if-exists=.env server.mjs &
bridge_pid=$!
trap 'kill "$bridge_pid" 2>/dev/null || true' EXIT INT TERM
for attempt in {1..150}; do
 if curl --silent --fail http://localhost:8787/health >/dev/null 2>&1; then
  open http://localhost:8787; break
 fi
 if ! kill -0 "$bridge_pid" 2>/dev/null; then wait "$bridge_pid"; exit 1; fi
 sleep 0.2
done
wait "$bridge_pid"
