#!/bin/zsh
set -eu
DOCK_ROOT="${0:A:h}"
DOCK_NODE=/opt/homebrew/opt/node@22/bin/node
if [[ ! -x "$DOCK_NODE" ]]; then DOCK_NODE="$(command -v node || true)"; fi
if [[ -z "$DOCK_NODE" ]]; then print 'Node.js is needed for the local Desk View feed.'; read; exit 1; fi
if ! curl --silent --fail --max-time 2 http://127.0.0.1:8765/status >/dev/null; then
 mkdir -p "$DOCK_ROOT/Saved"
 nohup "$DOCK_NODE" "$DOCK_ROOT/CameraBridge/server.mjs" >"$DOCK_ROOT/Saved/CameraBridge.log" 2>&1 </dev/null &
 for DOCK_RETRY in {1..20}; do
  if curl --silent --fail --max-time 1 http://127.0.0.1:8765/status >/dev/null; then break; fi
  sleep 0.2
 done
fi
open http://127.0.0.1:8765/
print 'Select Connect Desk View window, then Open Unreal app. Keep this feed page and Desk View open.'
