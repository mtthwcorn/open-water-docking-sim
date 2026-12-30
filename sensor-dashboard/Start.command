#!/bin/zsh
cd "${0:A:h}"
if /usr/bin/curl -fsS --max-time 2 http://127.0.0.1:8766/api/state >/dev/null 2>&1; then
  /usr/bin/open http://127.0.0.1:8766/
  exit 0
fi
/usr/bin/python3 server.py > bridge.log 2>&1 &
bridge_pid=$!
for attempt in {1..20}; do
  if /usr/bin/curl -fsS --max-time 1 http://127.0.0.1:8766/api/state >/dev/null 2>&1; then
    /usr/bin/open http://127.0.0.1:8766/
    echo 'Dashboard running. Keep this window open; Control-C stops the bridge.'
    trap 'kill "$bridge_pid" 2>/dev/null' INT TERM EXIT
    wait "$bridge_pid"
    exit 0
  fi
  sleep 0.25
done
echo 'The dashboard could not start. Details:'
cat bridge.log
read -r '?Press Return to close.'
