# Sailfish docking practice

After the [source build](../README.md), run **Start Open Water.command** with zsh. This opens the compiled Unreal Engine game and starts the local sensor bridge if needed. The browser dashboard can stay open at http://127.0.0.1:8766/.

The game uses the actual PIM745 motion readings on mux ports **0 and 1**, connected through the UNO R4 Qwiic socket. Port 0 initially drives the left/port engine; port 1 drives the right/starboard engine. **X** swaps engine assignments. No camera is used by this game mode.

## Captain’s view and backing into the slip

The game starts at the starboard helm, looking forward, with empty slip 07 behind the stern. Click **Look backward** or press **H** to turn your head aft; the same button/key turns forward again. Your eye position stays at the helm and the engine/steering assignments stay unchanged.

Back between the two neighboring boats and finger piers. The slip plan marks the target berth; the stern-clearance display includes the outboards. Stop squarely near the target with both controls neutral to show **Docked in slip 07** after two seconds. The neighboring hulls and dock surfaces have collision boundaries. Neighboring boats are treated as fixed, tied-up obstacles.

## Seven steps: learn gear clicks and full throttle

Keep each sensor fixed to its handle throughout calibration and use. Both handles must be in the requested position before each capture. Press **Space** or click the on-screen capture button once at every stop:

1. **Neutral** — center click.
2. **Forward gear / idle** — first forward click, with more travel remaining.
3. **Full forward** — normal forward end stop.
4. **Forward gear / idle again** — learns the return position. The interval between the two idle readings stays at idle power, accommodating a small difference when approaching the click from opposite directions.
5. **Neutral again** — checks the center position.
6. **Reverse gear / idle** — first reverse click, with more travel remaining.
7. **Full reverse** — normal reverse end stop.

Then return both handles to neutral and press **Space** to start. The two return captures verify the original positions rather than overwriting them. Invalid or insufficient travel leaves the current step active with a correction prompt. Press **N** to restart if you accidentally captured full travel as a gear click.

The HUD distinguishes **NEUTRAL**, **FORWARD IDLE**, **REVERSE IDLE**, and power above idle. Both gear clicks produce idle thrust; further travel increases power to 100%. Each handle has its own forward and reverse ranges. Small angle margins reduce flicker around the clicks; the exact mechanical gear engagement point between stops is approximated.

For loose-sensor testing, tilt through the same sequence around a consistent axis, using distinct intermediate idle and end positions. These readings measure rotation, not sideways movement. Recalibrate once attached to the handles, or after moving a sensor on its handle. Gear clicks must differ from neutral by at least 4 degrees of sensed tilt, with at least 5 more degrees to each full-throttle stop.

## Controls

- **Space**: capture the current calibration step, then start/pause.
- **N**: restart sensor calibration.
- **Left/right arrows**: turn the helm. It holds its position when released. **B** centers it.
- **W**: cycle calm, 8 kn crosswind across the slip, and crosswind plus 0.5 kn current out of the slip. Changing conditions resets the approach and pauses.
- **H** or **Look backward / Look forward**: turn your head at the helm.
- **V**: cycle helm, outside, and overhead views.
- **R**: reset the approach outside the slip, facing forward at the helm; return both sticks to neutral before resuming.
- **X**: swap the two engine assignments; pauses the game.

The boat now approximates a **28 ft Grady-White Sailfish 282 with twin Suzuki 300 hp outboards**: a walkaround cabin, hardtop, 9 ft 6 in beam, and estimated 4,300 kg loaded displacement. The model applies each engine's force at its own transom location. With centered steering, left forward/right neutral swings the bow right and stern left. The opposite command mirrors it. Opposed gears turn more strongly, with some translation because reverse thrust is weaker.

Short gear bumps supply a finite thrust impulse. **Neutral disengages propulsion; it does not brake or freeze the boat.** Forward motion and turning momentum decay through hull and lower-unit resistance. Reverse provides active braking before the boat starts backing. Gear changes have short modeled engagement/reversal delays. RPM and thrust response are estimates, not recorded Suzuki performance.

The practice scene has a back dock, two finger piers, and two neighboring 28-foot boats. Collision uses convex footprints, including the outboards at the stern, and an impulse/friction response. The fixed slip plan shows the boats, pier outlines and target berth. Contact does not model flexible mooring lines, fender compression, or structural damage.

This is a **low-speed docking model**, strongest as a test below about 6 kn. It does not model planing, trim-tab dynamics, propeller ventilation or detailed prop walk. The loaded mass, engine spacing, drag, idle thrust, reverse efficiency and wind coefficients are estimates awaiting measurements from your boat. See `PHYSICS.md` for sources, assumptions and verification.

A lost sensor stream pauses the simulation and requires an explicit neutral restart after recovery. Every accepted calibration step is saved in `Saved/OpenWaterCalibrationProgress.json`, so closing during setup resumes at the next uncaptured stop. Completed calibration and engine assignments are saved in `Saved/OpenWaterCalibration.json` and restored paused on the next launch. Press **N** after moving either sensor on its handle. The sensors measure tilt relative to gravity, not position from rotation about vertical.

## Implementation

`OpenWaterGame.h/.cpp` are the new game mode and HUD. The legacy camera game remains in `DockGame.*`. `Config/DefaultEngine.ini` selects the open-water game. The local bridge exposes `/api/state` to Unreal; it owns the USB device, allowing the game and browser dashboard to use it at once. `Saved/OpenWaterState.json` contains a small current-state diagnostic, overwritten about ten times per second.

This runs using the installed Unreal 5.8 editor executable in game mode; it is not a packaged standalone application. Build with the command in the main README.

## Visual update

The native scene now uses opaque reflective water with moving surface normals, a higher white hull with a defined cockpit, molded cabin and outboard shapes, helm instruments, forward rails, Suzuki engine labels, wood-grain dock planks, cleats and berth numbers. The default camera is at the helm; the head-turn button rotates through 180 degrees to look over the cockpit and stern. Outside and overhead views remain available for checking the approach. Independent propeller wash follows each engine’s actual thrust; neutral removes propulsion while hull momentum persists. The distant horizon is scenery only.

Neutral’s return capture learns its observed resting interval, bounded to preserve separation from the gear clicks. The model remains an estimated low-speed docking approximation; these rendering changes do not constitute validation against measured boat performance.
