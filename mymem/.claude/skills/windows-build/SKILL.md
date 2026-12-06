---
name: windows-build
description: Build and test mymem for Windows (MSVC under Wine) on the Mac, with visible progress. Use for ANY Windows, MSVC or msvc-wine build or test of mymem (msvc-wine-debug, msvc-wine-release presets), instead of running cmake or ctest by hand.
---

# Windows build (MSVC under Wine)

Always use `tools/build_windows.sh` (from the mymem folder). Never run
`cmake --preset msvc-wine-*`, `cmake --build build/msvc-wine-*` or `ctest`
on those folders by hand: the script checks the tools, limits every phase's
time so a hung cl.exe or Wine cannot hang the session, and prints a
timestamped line for every step.

```
tools/build_windows.sh [debug|release] [all|check|configure|build|test] [--clean]
```

## The user must see progress

The user does not see tool output. So run ONE phase per command, and send a
short text message before and after each one saying what is happening and
what came out (e.g. "Build: 17 steps, 0 warnings, 28 s. Running tests...").
Never run the whole thing silently.

1. `tools/build_windows.sh debug check`      tools present, Wine not runaway
2. `tools/build_windows.sh debug configure`  add `--clean` for a clean build
3. `tools/build_windows.sh debug build`      one `[n/N]` line per compile/link
4. `tools/build_windows.sh debug test`       one `ok`/`FAIL` line per test

Use `release` instead of `debug` for msvc-wine-release. Give each command a
Bash timeout above the phase's own limit: configure 400000 ms, build
960000 ms, test 660000 ms.

## When it fails

- Exit status is non-zero; the last lines say which phase and why. The full
  log is `build/windows-<config>.log` (also `build/live.log`).
- `timed out`: a cl.exe or Wine process hung. Report it; do not retry in a
  loop. `check` refuses to start with more than 30 Wine processes running.
- Never start a Windows debugger (winedbg) or attach to the .exe: a crash
  under Wine once started a loop of hundreds of debugger processes. Build
  and test only.
- After a successful build, commit and push to main (see AGENTS.md).
