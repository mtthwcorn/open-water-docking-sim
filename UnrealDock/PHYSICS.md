# Sailfish docking model

The game uses the same engine-independent C++ model exercised by `Tests/DockingPhysicsTest.cpp`. `OpenWaterGame::Tick` passes calibrated gear, added power and helm into `DockPhysics::Simulator`; it renders that simulator's position, yaw and engine outputs. There is no second, separate gameplay physics formula.

## Basis and scope

- [Fossen's marine-craft equations](https://www.fossen.biz/html/marineCraftModel.html): a reduced surge/sway/yaw model with rigid-body and added inertia, Coriolis coupling, hydrodynamic damping and relative-water velocity. The equations provide the structure; the coefficients here are **not** an identified Sailfish data set.
- [Grady-White 2005 Sailfish 282 owner's manual, page 8-1](https://marketingmaterials.gradywhite.com/electronic-media/owners-manuals/?wpdf_download_file=L3Zhci93d3cvdmhvc3RzL2dyYWR5d2hpdGUuY29tL21hcmtldGluZ21hdGVyaWFscy93cC1jb250ZW50L3VwbG9hZHMvZG9jdW1lbnRzL21hbnVhbHMvMjAwMHMvMjAwNS8yMDA1LTI4Mi5wZGY%3D): 28 ft centerline, 9 ft 6 in beam, 5,800 lb listed dry weight, 18 in hull draft. The user's exact model year is not yet specified.
- [Suzuki DF300AP specifications](https://www.globalsuzuki.com/marine/lineup/df300ap/): a reference for the 300 hp engine class and 5,700–6,300 rpm full-throttle range. The user specified twin Suzuki 300s, not an exact Suzuki variant. Displayed RPM uses a 6,000 rpm nominal endpoint; this is not a recreation of an ECU.

This is a low-speed approximation for docking, not a validated digital twin or a planing-hull simulator. The useful practice envelope is roughly 0–6 kn. Full lever travel is accepted, but high-speed handling is not validated. There is no claim of exact stopping distance, turn radius or impact damage. The owner reported approximately **3 kn at twin-engine forward idle** on October 23, 2026. The model now fits its steady-speed balance to that estimate; this is not a sea-trial measurement or independent validation.

## Parameters that remain estimates

`DockingPhysics.h::Parameters` explicitly stores these in SI units:

| Parameter | Value | Status |
| --- | ---: | --- |
| Hull length / beam | 8.5344 m / 2.8956 m | Based on Sailfish 282 manual |
| Loaded mass | 4,300 kg | Estimate including engines, fuel, people and gear |
| Added surge / sway mass | 300 / 3,500 kg | Approximate |
| Yaw inertia | Mass × (length² + beam²) / 12 + 9,000 kg m² | Approximate distribution and added inertia |
| Engine center spacing | 0.8 m | Estimated installation; should be measured |
| Engine longitudinal station | −4.25 m from origin | Approximate transom/CG geometry |
| Idle static thrust / maximum envelope per engine | Approximately 379 / 8,500 N | Idle calculated from the estimated propeller curve; high-power cap is approximate |
| Propeller diameter / reduction | 16 in / 2.08:1 | Diameter assumed; reduction published for the reference DF300AP variant |
| Static thrust coefficient / zero-thrust advance ratio | 0.50 / 1.25 | Estimated open-water curve, not measured Suzuki data |
| Wake fraction | 0.10 | Estimated |
| Twin idle steady speed | 3 kn | Owner estimate; used to fit quadratic surge drag |
| Linear surge drag | 35 N per m/s | Estimated; coast-down measurements still needed |
| Reverse thrust fraction | 0.62 | Approximate; propeller-specific |
| Gear engagement / direction-change delay | 0.12 / 0.32 s | Approximate |
| Power response / thrust rise / neutral thrust decay | 0.35 / 0.18 / 0.045 s | Approximate |

Surge drag combines linear and quadratic terms. `FitTwinIdleSpeed` fits only the quadratic coefficient so the sum of both propeller thrusts equals hull and air drag at the owner’s approximate 3-kn reference. A single steady-speed observation cannot identify static thrust, mass, drag, or acceleration separately; the stronger short-pulse response remains an estimate pending a timed real-boat comparison. Sixteen hull strips each oppose their local lateral velocity, including rotation, so bow and stern resistance couple sway and yaw. Lower-unit drag gives limited coasting steerage. Thrust is applied at each engine's position using `moment = x * Fy - y * Fx`. Positive body Y is starboard and positive yaw turns the bow to starboard.

Gear and added throttle are independent. An engaged gear at zero added throttle gives idle thrust. Neutral rapidly removes thrust but leaves vessel velocity and yaw rate intact. The propeller-force calculation uses actual engine RPM divided by the reduction ratio, then `T = rho * n² * D⁴ * Kt(J)`, with water-relative advance ratio `J` at each engine. This replaces the earlier idle-plus-squared-added-lever formula, whose slope was flat just beyond idle. The bounded approximate Kt curve unloads the propeller as the hull moves with its thrust, increases braking load against existing motion, and permits windmilling drag above its no-thrust advance speed. Actual engine rotation, shaft torque, ventilation and cavitation are not solved; this remains a reduced low-speed model. A thrust cap bounds its unvalidated high-power envelope. Detailed prop walk is omitted until propeller rotation and installation are known.

Physics runs at fixed 120 Hz, with midpoint integration. Frames up to 0.25 s are subdivided; long OS stalls do not advance an unseen interval. Pause and sensor-loss are simulation pauses, distinct from selecting neutral. Helm position holds when arrow keys are released; B centers it.

Optional steady conditions are calm, an 8 kn crosswind across the slip, or that wind plus a 0.5 kn current out of the slip. Air loads use relative air velocity and a forward windage center. Water loads use velocity relative to current; a resting unpowered boat gradually drifts with the current. Waves are cosmetic small heave/roll/pitch, not a solved seakeeping model.

The active practice slip has a back dock, two finger piers and two fixed neighboring hulls. Contact uses convex footprints, including the outboards behind the player’s transom, with angular impulse, low restitution and limited tangential friction. The central berth is 4.4 m wide; its geometry drives the visible dock, collision boundaries and slip plan. Neighboring boats are static tied-up obstacles. The vertical visual bob is not part of collision. Mooring-line dynamics, fender compression curves, shallow-water effects and structural damage are not modeled.

## Verification

The standalone test exercises the production model, including:

- Rest in neutral; symmetric ahead and astern; weaker reverse.
- Left ahead/right neutral: positive yaw, bow right and stern left; mirrored starboard command.
- Opposed gears; forward and yaw momentum continuing after a gear bump returns to neutral.
- Reverse braking, helm signs in forward and reverse, and a neutral interval on direction reversal.
- Equivalent 30 fps and 144 fps trajectories.
- Current entrainment and crosswind drift.
- Energy decaying across a grid of unpowered surge/sway/yaw states.
- Dock contact preventing penetration and dissipating impact energy; no contact beyond dock ends.
- `SlipScenarioTest.cpp`: a clear aligned approach, outboard contact with the back dock, symmetric finger-pier contact, solid neighboring hulls, and completion only when aligned, nearly stopped, and in neutral inside the berth.

The separate throttle-detent test checks neutral, idle, full power, unequal ranges, monotonic added power, gear hysteresis and invalid calibration. These verify model behavior and integration mathematics, not agreement with sea trials.

For boat-specific tuning, measure loaded weight, engine spacing, neutral coast-down from a known low speed, idle ahead/astern speed, and heading change from a timed one-engine idle pulse. Tune on calm-water observations before assessing wind scenarios.

## October 23 propulsion refinement

- [MIT propeller performance notes](https://ocw.mit.edu/ans7870/16/16.unified/propulsionS04/UnifiedPropulsion7/UnifiedPropulsion7.htm) and [Texas A&M marine propeller model documentation](https://ocean-cfd.it.tamu.edu/doc/bodyforcesimple/) support the dimensional thrust/advance-ratio formulation, not the chosen propeller coefficients.
- [Suzuki DF300AP specifications](https://www.suzukimarine.com/outboard/200-300hp/df300ap/) give the reference 2.08:1 reduction. The user's exact 300-hp variant and propellers are still unknown.
- [Suzuki's 232CC test](https://www.suzukimarine.com/boat-tests/sailfish-boats/sailfish-boats-4/) uses a 16-by-20-inch propeller on a different manufacturer's Sailfish-branded boat. It only provides a plausible reference propeller size; it is **not** a Grady-White Sailfish test and is not used as validation of this boat.
- Model tests verify RPM-squared static thrust below the cap, shaft reduction units, inflow-dependent loading, braking, steady idle equilibrium, response just above idle, short pulses followed by neutral, and invariance when boat/current/air velocities are translated together.
- Native engine panels now distinguish gear engagement from disengagement, and speed displays hundredths of a knot to make small movements visible. Diagnostics report actual modeled RPM, engaged gear, body surge speed, and physics version 3.

To validate the remaining transient behavior, compare timed one- and two-engine idle pulses, subsequent coast-down, and reverse braking with observations from the real boat under known load and calm conditions. Increasing thrust arbitrarily until it feels stronger would not establish accuracy.
