# Contributing to Open Water

1. Fork the repository and create a short-lived branch for one improvement.
2. Run `sh scripts/test.sh` at the project root. Report the result and your OS in the pull request.
3. For visual changes, attach matching before and after views from the helm looking aft and forward. Include the engine version, Mac model, resolution and frame times. Say which checks needed a real rig and which you ran.
4. For handling changes, add a repeatable case to `UnrealDock/Tests/`. Preserve the distinction between neutral, idle and added power. Describe any real measurement separately from your tuning estimates.
5. Open a pull request from your branch to `main`. Include the reason, steps to reproduce, test results and any remaining limitations.

## Good starting points

- Give the two neighboring boats different covers and hull finishes without moving their collision shapes.
- Add a toggle for the large HUD panels while keeping loss-of-input warnings visible.
- Add a labeled development replay so contributors can compare the same approach without owning the sensor rig.

## What belongs in a pull request

Submit work you have permission to share in source form under the [project terms](LICENSE). For new art, include its origin, creator and redistribution terms. Keep engine files, marketplace downloads, private recordings, calibration files, USB serials, personal paths, generated binaries and local configuration tokens out of Git. Review the staged diff, including `DefaultEngine.ini`, before committing. The editor may regenerate local settings in already tracked files.

Use [GitHub's contribution guide](https://docs.github.com/en/get-started/exploring-projects-on-github/contributing-to-a-project) if this is your first fork.
