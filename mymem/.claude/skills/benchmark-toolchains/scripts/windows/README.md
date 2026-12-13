# Windows scripts

`build_msvc.bat` and `build_clang_cl.bat` build the native Windows trees
(MSVC `cl.exe` and `clang-cl`) with the right environment: Visual Studio's
for MSVC, and LLVM first on PATH for clang-cl (each in its own cmd, so one
tree's PATH never leaks into the other's build). They are cmd files, so they
are Windows only.

Everything else is in `scripts/` and is plain Python 3, so it runs on Windows,
Mac and Linux alike: `run5.py` (five timed runs, then the page),
`median_runs.py`, `worst_first_table.py`, `compare_runs.py`, `ab_rows.py`.

**POSIX builds (Mac, Linux): make the same two build scripts** in a `posix/`
folder next to this one (`build_<toolchain>.sh`, same arguments: the repo's
`mymem` folder and an optional target). Nothing else is needed there.
