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

## The wineserver must already be running

When no wineserver is up, several Wine programs starting at once (ninja
running cl.exe in parallel, or ctest -j) deadlock while racing to start one.
That deadlock is the "build hangs at [0/2]" failure.

A persistent server runs as the LaunchAgent `com.mymem.wineserver`, started at
login and restarted if it dies. Check it before building:

```
tools/wineserver-persistent.sh status    # is the server up, is the agent loaded
tools/wineserver-persistent.sh start     # load the agent (idempotent)
tools/wineserver-persistent.sh stop      # unload it
```

A warm server answers `cmake/toolchains/msvc-wine/cl` in ~0.45 s; a cold one
takes ~2.4 s and is when the race happens. If `status` says NOT running,
`start` it and confirm `pgrep -x wineserver` before building.

NEVER run two MSVC builds at once, and NEVER `wineserver -k`: killing it
orphans the prefix (the next wine says "a wine server seems to be running, but
I cannot connect to it") and CMake then cannot even identify the compiler.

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
