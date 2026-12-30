# Photorealism plan for Slip 07

Start with the [view over the stern](docs/helm-aft.jpg). During the last few meters, a player needs to judge the gap between each engine and the pier. A high-quality still is useful only if the gap remains readable when the boat moves, the water reflects the sky and the captain turns around.

## 1. Establish the same approach for every review

- First restore the UE 5.8.2 editor build on a target Mac. Record the hardware, actual render resolution, quality preset and warm frame times. The launcher requests 1440 × 900 and the config caps the game at 60 fps.
- Add an opt-in replay of fixed helm and throttle commands, separate from live input. Keep sensor-loss pause in live mode. Capture the reset pose, slip entrance, final meter and a split-gear correction. Include the return to neutral.
- Keep the 120 Hz physics, gear calibration, steering and completion rules unchanged. Use `DockingPhysics.h` as the authority for `SlipLayout` and `CollisionHull`. Display both outlines in a debug view. Centered, the nominal clearance to each inner pier is (4.400 − 2.8956) / 2 ≈ 0.752 m at the beam. At the target, the centered straight-ahead outboard clearance is 7.00 − 1.20 − 4.94 = 0.86 m.
- Collect matching eye-level reference photos, engine spacing and transom measurements from the actual boat if available. Note the camera height and lens. Keep registration numbers, people and location metadata out of published material.

## 2. Rebuild just the stern and berth first

`OpenWaterGame.cpp` constructs the scene in `CreateScene()` and `CreateDock()` using blocks, rods and low-sided shells. Separate the view from the simulation. Import a measured model from Blender in centimeters, with a fixed boat origin, two independent engine pivots and a helm eye point. Keep the procedural version as a fallback. Disable duplicate mesh collisions.

- Model the transom, gunwales, access panels, hinges, drains, non-skid deck, cushions, cowling vents, brackets, hoses and lower units. Bevel edges that catch the sun. Maintain the existing steering sign and outboard centers.
- Use reusable physically based materials with independent base color, roughness, metallic and normal inputs. Break up the white gelcoat with restrained roughness variation. Keep steel, vinyl, black rubber and tinted glass visually distinct.
- Give each neighboring hull a different silhouette and canvas. Add cleats, secured lines, fenders, worn timber, fasteners, water stains and a legible berth number. Add a simple shoreline, masts and marina structures for scale and parallax. Keep decorative objects clear of the playable gap.

**Review:** In the same aft view, hide the slip map. A reviewer should be able to identify the tighter side during a deliberately off-center approach. Compare the visible closest points to the collision overlay within 5 cm at the modeled contact zones.

## 3. Make water respond to the boat

`UpdateSea()` currently refreshes a 121 × 121 mesh at intervals over 50 ms, with 2 m near-grid spacing. `OceanSurface()` supplies moving normals. The wash is drawn with strips. Retain the low-frequency wave field for visual hull motion and use the same phase for the water surface.

1. Prototype [Single Layer Water](https://dev.epicgames.com/documentation/en-us/unreal-engine/single-layer-water-shading-model-in-unreal-engine) over a simple bathymetry mesh. Tune reflection, absorption, depth color and small wind ripples using calm-marina references. Keep the original material as a fallback.
2. Drive finer ripples in the shader. Add a local disturbance field for the hull and pilings plus two short-lived foam emitters at the propellers. Use signed thrust and actual steering for the two jets. Use water-relative boat speed for hull wake, separate from engine wash.
3. Let old foam drift and decay after a shift into neutral. A drifting boat should still disturb the water. Check ahead, astern, opposed gears, a single idle pulse and calm neutral. Check reflections during the entire head turn.

## 4. Light the cockpit and reduce the overlay

- Start with sun, sky, fog, stable exposure and contact shadows under rails and fenders. Compare the current fixed EV100 13 daylight exposure with one tuned to a real reference. Keep detail on white hulls and dark instrumentation.
- Test software Lumen after the static meshes have distance fields. Compare against the current screen-space reflection path with local reflection captures on the intended Mac. Use the faster option if reflections flicker, thin rails disappear or latency rises. Avoid relying on experimental features for the baseline.
- Match the [forward view](docs/helm-forward.jpg) from the starboard eye location. Start at the current 88-degree horizontal field of view and calibrate against the windshield, bow rail and horizon. Preserve the H turn and outside views.
- Put live RPM, gear and heading on the blank helm displays. Make the map and button strip optional. Keep a compact aft readout for both gears and stern clearance. Always show disconnect and calibration warnings.

## 5. Prove it in motion

Compare a warmed 60-second run on the same hardware at the same resolution. Target a 16.7 ms frame budget for 60 fps, with a clearly labeled 30 fps quality fallback if needed. Report median and 95th-percentile frame times, steering response and dropped sensor updates. Reduce reflection cost, distant detail and foam density before compromising near-field clearance cues. Run `sh scripts/test.sh`, then verify the physical rig, including disconnect, neutral restart and both gear directions. Confirm that identical controls still produce the same contacts, trajectory and docking result.

**Estimated effort:** 1–2 days for references and replay, 4–7 for the stern and berth, 3–5 for water, 2–4 for lighting and helm, and 2–3 for testing. Total 12–21 working days for one experienced Unreal generalist with usable reference material. Reassess after the first aft-view comparison. Full custom boat reconstruction and additional marinas can take longer.

### Engine references

- [Epic · Mac requirements for UE 5.8](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.8)
- [Epic · Physically based materials](https://dev.epicgames.com/documentation/en-us/unreal-engine/physically-based-materials-in-unreal-engine)
- [Epic · Lumen technical details](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine)
