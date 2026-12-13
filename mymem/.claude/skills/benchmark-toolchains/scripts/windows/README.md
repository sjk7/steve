# Windows scripts

These drive the native Windows builds (MSVC `cl.exe` and `clang-cl`) from Git
Bash and cmd: `build_msvc.bat`, `build_clang_cl.bat`, `run5.sh` (five timed
runs and the page) and `make_page.sh` (the page from five runs).

**POSIX builds (Mac, Linux): make the same scripts over there.** Put them in a
`posix/` folder next to this one, with the same names and arguments:
`build_*.sh` for the toolchains you use, `run5.sh` (the same five runs, on
that machine's binary) and `make_page.sh` (it needs only `median_runs.py` and
`worst_first_table.py` from the folder above, so a copy with the Windows
console-encoding lines dropped will do). The shared parts (`median_runs.py`,
`worst_first_table.py`, `compare_runs.py`, `ab_rows.py`) are in `scripts/` and
run anywhere Python does.
