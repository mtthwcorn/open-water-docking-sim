#!/bin/sh
# Hardware-free checks. Run from any directory.
set -eu
cd "$(dirname "$0")/.."
scratch=$(mktemp -d "${TMPDIR:-/tmp}/openwater-test.XXXXXX")
trap 'rm -rf "$scratch"' EXIT
for suite in DockingPhysicsTest ThrottleDetentsTest SlipScenarioTest markers; do
    printf '\n%s\n' "$suite"
    "${CXX:-c++}" -std=c++20 -O2 "UnrealDock/Tests/$suite.cpp" -o "$scratch/$suite"
    "$scratch/$suite"
done
(cd sensor-dashboard && python3 -B -m unittest -v test_bridge)
