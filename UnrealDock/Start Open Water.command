#!/bin/zsh
set -eu
DOCK_ROOT="${0:A:h}"
DOCK_BRIDGE="$DOCK_ROOT/../sensor-dashboard"
UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.8}"
DOCK_ENGINE="$UE_ROOT/Engine/Binaries/Mac/UnrealEditor.app"
if [[ ! -d "$DOCK_ENGINE" ]]; then
  print -u2 "Unreal Editor missing at $DOCK_ENGINE. Set UE_ROOT to the Unreal 5.8 installation folder."
  exit 1
fi
if ! /usr/bin/curl -fsS --max-time 2 http://127.0.0.1:8766/api/state >/dev/null 2>&1; then
  /usr/bin/nohup python3 "$DOCK_BRIDGE/server.py" > "$DOCK_BRIDGE/bridge.log" 2>&1 &
fi
/usr/bin/open -n -a "$DOCK_ENGINE" --args "$DOCK_ROOT/UnrealDock.uproject" -game -windowed -ResX=1440 -ResY=900 -NoSplash -NoSound
