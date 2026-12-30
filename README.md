# Open Water · Boat docking simulator

Practice a stern-first approach into Slip 07 at the helm of a 28-foot walkaround with twin 300 hp outboards. Work the port and starboard throttles independently, turn to look aft and stop between the finger piers without touching the neighboring boats.

![Stern view into Slip 07 from the current prototype](docs/helm-aft.jpg)

[Forward view](docs/helm-forward.jpg) · [Controls and calibration](UnrealDock/OPEN-WATER.md) · [Physics model](UnrealDock/PHYSICS.md) · [Visual roadmap](PHOTOREALISM.md) · [Contributing](CONTRIBUTING.md)

## What runs today

The default mode uses two physical throttle sensors and an Arduino. Its low-speed handling approximates a Grady-White Sailfish 282 with twin Suzuki 300s. The model uses estimated coefficients and has no sea-trial validation. Treat this as a game.

The Mac prototype runs through Unreal Editor in game mode. The source includes the procedural scene, a Python bridge, a browser dashboard and Arduino firmware. Install the engine separately. This repository has no packaged app or saved calibration. A keyboard alone can steer and change views, but cannot drive the engines in the default mode.

## Check the code without a throttle rig

From the repository root on macOS with a C++20 compiler and Python 3, run

```sh
sh scripts/test.sh
```

This checks thrust, neutral coasting, docking collisions, gear detents, synthetic marker tracking and sensor processing. It needs neither Unreal nor an Arduino. Recorded-camera fixtures are excluded.

## Build on macOS

Use Unreal Engine 5.8 (original development build 5.8.2), a [compatible Xcode version](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.8) and Python 3. The legacy camera implementation includes macOS frameworks. Other platforms remain unverified.

From the repository root, change `UE_ROOT` if the engine is installed elsewhere. Keep the same shell for launching.

```sh
export UE_ROOT="/Users/Shared/Epic Games/UE_5.8"
"$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" UnrealDockEditor Mac Development \
  -Project="$PWD/UnrealDock/UnrealDock.uproject" -WaitMutex -NoHotReload -NoUBA
```

## Connect the controls and play

1. Connect an UNO R4 WiFi via USB. Connect the Qwiic multiplexer to Wire1 and the two PIM745 sticks to channels 0 and 1. Flash [DockSensors.ino](sensor-dashboard/firmware/DockSensors/DockSensors.ino) using the UNO R4 WiFi target. Close Serial Monitor.
2. Check the board port in the Arduino IDE. If multiple USB modems are connected, set `export DOCK_PORT=/dev/cu.usbmodemYOURPORT` with the actual path. The bridge can automatically select a single matching device. See the [hardware guide](sensor-dashboard/README.md).
3. Run `zsh "UnrealDock/Start Open Water.command"`. It starts the bridge if needed and opens the editor in game mode. Check both streams on the [local dashboard](http://127.0.0.1:8766/). To control the server lifetime yourself, run `python3 sensor-dashboard/server.py` first in a separate terminal and stop it with Control-C after the game.
4. Follow all seven calibration prompts using **Space**. Return both levers to neutral to start. Press **H** to look aft, arrows to steer, **B** to center, **V** for camera views, **W** for conditions and **R** to reset.
5. Back in, align the boat and hold neutral at the target for just over two seconds. A lost sensor pauses practice. Reconnect and return both levers to neutral before restarting.

## Where to edit

| Area | Source |
| --- | --- |
| Boat, marina, lighting, water, camera and HUD | [OpenWaterGame.cpp](UnrealDock/Source/UnrealDock/OpenWaterGame.cpp) |
| Maneuvering, slip dimensions and contact | [DockingPhysics.h](UnrealDock/Source/UnrealDock/DockingPhysics.h) |
| Idle clicks, neutral and power curves | [ThrottleDetents.h](UnrealDock/Source/UnrealDock/ThrottleDetents.h) |
| Sensor ingestion and local API | [server.py](sensor-dashboard/server.py) |
| Engine configuration | [DefaultEngine.ini](UnrealDock/Config/DefaultEngine.ini) |

The scene starts in the engine Entry map and builds geometry in C++. An empty Content directory is expected. The older Desk View experiment is archived in `DockGame.*` and `CameraBridge/`. It is independent of the main sensor workflow.

## Community edits

Anyone can make a fork, edit their copy and propose changes through a pull request. Maintainers review changes to the shared branch. See [editing permissions](LICENSE) for scope. Unreal Engine and third-party assets are separate.
