# Handoff

State at `d568d27` (2026-12-13). Read `AGENTS.md` first (repo rules), then
this file. Everything below is pushed to `main`; the tree was clean.

## Standing instructions from the user
- Do NOT run ctest. No full benchmark runs unless asked. `--checks` and small
  custom tests are fine; A/B only the rows you touched (`ab_rows.py`).
- Never ignore a compiler warning. Build MSVC and clang-cl clean (0 warnings),
  `--checks` green, then commit and push to `main` after every clean build.
- Push often; the user asks for it repeatedly.
- Keep replies short. No visible reasoning. One long step per command, and
  say what is starting and what came out (see "Always show progress" in
  AGENTS.md) - the user has complained more than once that this was missed.
- Open every generated `.md` in VS Code straight away: `code -r <file>`,
  not a browser.
- Commit trailer: `Co-authored-by: Copilot <223556219+Copilot@users.noreply.github.com>`.

## How to build and check (Windows, this machine)
- Source of truth: `e:\code\steve`. Build clone: `C:\code\steve`. Copy the
  changed files over, then build in the clone.
- `mymem/.claude/skills/benchmark-toolchains/scripts/windows/build_msvc.bat C:\code\steve\mymem`
  and `build_clang_cl.bat` (same argument). Keep LLVM off PATH for MSVC.
- After moving source files, re-run cmake configure in the clone:
  `cmake -S . -B build\win-release -G Ninja` (and the clang tree).
- Tests: `build\win-release\tests\mymem_test.exe` (17/17 expected).
  Checks: `build\win-release\mystr\bindings\cpp\mystr_bench_test.exe --checks`
  (prints nothing, exit 0).
- Bench binary path moved: it is now
  `build\win-release\mystr\bindings\cpp\mystr_bench_test.exe`.
- Timed runs: `scripts/bench.py <exe> <runs-dir> [runs] [--timeout s]` -
  it prints one flushed line per run (`run 3/5: ok, 39 s, 201 lines`).
  `scripts/run5.py <exe> <dir> <page.md> <title> <env>` calls it and then
  generates the page; set `MYMEM_SOURCE_REPO=E:\code\steve` so the page names
  the source commit, not the clone's stale one.
- A/B: `scripts/ab_rows.py <old.exe> <new.exe> "<row text>" <rounds>` with
  absolute Windows paths. Save the old exe before rebuilding.
- Format changed files: `C:\Program Files\LLVM\bin\clang-format.exe -i FILE`
  (not on PATH), then `python mymem/tools/blank_line_after_brace.py FILE`.
- Files are CRLF in git; when editing with scripts, handle `\r\n`.

## C++ bindings - the new layout (what was asked for and built)
- `mymem/bindings/cpp/` - the mymem wrapper only:
  `mymem.hpp` (Arena, Scratch, Temp, push<T>, push_zero<T>),
  `scratch_example.cpp`, `CMakeLists.txt` (also exports `mymem::cpp`, an
  INTERFACE target carrying this include folder).
- `mymem/mystr/bindings/cpp/` - the mystr wrapper only:
  `mystr.hpp` (`mystr::Str`, `Pos`, `View`, `concat`), `mystr_example.cpp`,
  `CMakeLists.txt`, `perf/mystr_bench_test.cpp`.
- `mystr.hpp` includes `"mymem.hpp"` (for `MyArena*`); the example and the
  bench link `mymem::cpp`. No relative `../../` include paths anywhere.
- `mystr::Str` is one pointer, `static_assert`-ed to be the size and
  alignment of `const MyStr*`, trivially copyable and destructible. The
  asserts live in `mystr_example.cpp`, which is the ctest
  `example_cpp_mystr`.
- CMake: top level adds `bindings/cpp` and `mystr/bindings/cpp` when
  `MYMEM_BUILD_CPP_BINDINGS` (ON). The format glob includes
  `mystr/bindings/cpp/*.{cpp,hpp}`.
- `.vscode/c_cpp_properties.json` (new) gives IntelliSense the include
  folders; `cmake.copyCompileCommands` was removed from `.vscode/settings.json`
  because the file it named never existed. The red squiggles were cpptools,
  not clangd (there is no clangd extension; `.clangd` points at a Mac-only
  `build/debug`).

## Done this session (all pushed)
- `type_safety_plan.md` retired: all 7 items done; its rules moved into the
  header rules blocks of `mymem.h` and `mystr.h`.
- `MyInterned`: `mystr_intern*` return it; `mystr_interned_eq` is the compare.
- `mystr_sort_desc` and `mystr_cmp_desc` added (descending without
  sort-then-reverse). Bench rows: `sort_desc`, `sort_by (custom cmp)`,
  `cmp_natural`, `sort (qsort)`.
- `to_i64` parses magnitude against the unsigned limit, sign folded in with
  no branch: `to_i64`/`slice_to_i64 vs from_chars` went 0.8x -> 1.2x on MSVC.
- `ends_with` compares 1-8 bytes with one 8-byte load per side, empty suffix
  answered first: 0.91x -> 1.1x at 8 bytes (MSVC), no change on clang-cl.
  Regression test sweeps lengths 1, 2, 7, 8, 9, 12 x every suffix length.
- Cached-hash row removed (`hash cached vs std::hash` was not like for like).
- `bench.py` reports one line per timed run; `run5.py` uses it. Pages record
  date and time and the source repo commit. A dagger legend appears under
  every table that uses it. A result within the 5-run noise is no longer a
  loss: `--losses` lists only rows under 1x in every run.
- `[Str]` bench rows: each wrapped `mystr::Str` call in the same loop as its
  C row, so "no cost" is measured: `len` identical (0.5 ns both), `eq`
  matches within noise; the C++ example passes `--checks`.

## Open work (next session, in order)
1. Produce the comparison page the user asked for: three columns per metric
   (C `mystr_*`, `mystr::Str`, `std::string`). The `[Str]` rows exist; a
   script or small table joining the three TSVs is the missing piece. Open
   it with `code -r` the moment it is written.
2. Clang-cl build + 17/17 tests + `--checks`, then a five-run page on both
   toolchains with the new rows, and the before/after comparisons
   (`compare_runs.py --page <title> <old.tsv> <new.tsv>`) for both.
3. The `[Str]` rows have not yet been in a five-run page (only the quick
   checks above).
4. `thread_local_plan.md` unchanged, none done. See that file (A1 `strerror`
   in `fail()`; A2-A4 scratch/intern leaks; B1-B3 threading docs).
5. Mac/Linux: still never built this session. Everything above is
   MSVC/clang-cl only.
6. Perf pages in `mymem/perf/` (the published ones) are stale: regenerate
   with `run5.py` only when the user asks for a full run.

## Gotchas
- The build clone (`C:\code\steve`) drifts: it can hold stale copies of files
  you already reverted in the repo. When a build result "turns red
  mysteriously", copy the current source over again before believing it. This
  bit us twice.
- Do not start a build while a timed run, or a background process, is using
  the exe: `LNK1104` (the exe is locked) is the usual symptom.
- `mymem_arena_push_fmt` takes the format as arg 2 and is declared
  `MYMEM_PRINTF_LIKE(2, 3)`; wrapping it in a variadic template with a
  non-literal format passed a warning under `/WX` and was dropped.
- `mystr.hpp`/`mymem.hpp` converter `NOLINT`s name their check
  (`NOLINTNEXTLINE(google-explicit-constructor)`), so a linter without that
  check does not flag the annotation itself.
- `mystr_pos` is `mystr::Pos` in C++; `pos_sum` has an overload for it.
