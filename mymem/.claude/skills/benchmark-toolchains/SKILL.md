---
name: benchmark-toolchains
description: Run the mystr benchmarks (mystr vs std::string, C API and the mystr::Str class) on Mac clang and real MSVC under Wine, and turn the runs into the perf/*.md pages. Use for any benchmark rerun, table regeneration, or A/B timing of a mystr change.
---

# Benchmarking mystr

## Which timings count

On CI, strictly Intel x64; locally, the Apple M1 (AGENTS.md). `bench.yml`
and `perf-ab.yml` check the CPU first and send themselves again from any
other runner (10 tries), building nothing there. `scripts/ci_losses.py
[run-id]` lists every losing row of a bench.yml run's pages, worst first;
`scripts/ci_ab.py` reads A/B runs. Both skip non-Intel runs (`--all-cpus`
shows them). MSVC under Wine is the local MSVC check only.

## Before any timed run

- **Mains power and Low Power Mode off**: `pmset -g batt | head -1` must say
  `AC Power`, and `pmset -g | grep lowpowermode` must say `0`. On battery or
  in Low Power Mode, say so and ask the user before timing anything. Every
  page states the power state it was made in.
- Never build anything while a timed run is going: it steals the cores.
- Long runs go in the background (`run_in_background`), and you wait for the
  notification; never sleep or poll.

## Builds

- Mac clang, C++23: `cmake --build build/bench-clang-release-23`, binary
  `build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test`
  (and `str_vs_std_bench` beside it). Not `.../bindings/cpp/mystr_bench_test`:
  a stale binary from before the bench moved under mystr/ can still sit
  there, and timing or `--checks` on it tests old code.
- MSVC (real cl.exe, never clang-cl), C++23: only through the windows-build
  skill (`tools/build_windows.sh release ...`, one phase per command), tree
  `build/msvc-wine-release` with `MYMEM_BENCH_CXX_STANDARD=23`. Binary
  `build/msvc-wine-release/mystr/bindings/cpp/mystr_bench_test.exe` (check
  its date: a `bindings/cpp/` copy is from before the move, stale), run with
  `scripts/bench.sh`'s `run_exe` settings: `WINEPREFIX=$HOME/msvc/wine-prefix
  WINEDEBUG=-all wine <exe>` (a bare `wine` makes a second, slow server).
  These are x64 code emulated on the M1, which the MSVC pages say.
- `scripts/bench.sh [--release|--debug] <clang|msvc|mingw> <17|23>` builds and
  runs one configuration end to end.

## The bench program

- `mystr_bench_test --checks` first: both sides must make the same bytes.
- `mystr_bench_test --only TEXT` times just the rows whose label contains
  TEXT: use it for A/B work on one function (alternate old and new binaries,
  several runs each, and compare medians).
- `scripts/bench.py <exe> <runs-dir> [runs]` runs N timed passes one at a
  time and prints a flushed line per run (`run 3/5: ok, 39 s, 198 lines`).
  Use it, never a bare exe in a loop, so the user sees progress; `run5.py`
  calls it for its five runs.
- A full run prints, per piece size (8 B, then 64 B), one line per row:
  `label  mystr-ns  std-ns  speedup`.

## Making the pages

1. Five whole runs into a folder: `run1.txt` .. `run5.txt`.
2. `scripts/median_runs.py <folder> > runs.tsv`
3. `scripts/worst_first_table.py --losses runs.tsv std 5 64 8` gives the
   page's opening losses table (largest loss first, a size column when more
   than one size is named). Then for each size
   `scripts/worst_first_table.py runs.tsv std 5 64` (and `8`): 64-byte table
   first, then 8-byte, each worst first; losses bold, and a dagger on a loss
   some run won.
   Or all of it in one go, on any OS: `scripts/run5.py <exe> <runs-dir>
   <page.md> <title> <compiler and machine lines>` does `--checks`, the five
   runs and the page (`--page-only` rebuilds a page from runs already there).
   The page has the direct comparisons first, then the operations std has no
   single call for (trim, split, replace_all, cut, ...) as a section of their
   own (`worst_first_table.py --composed`). The Windows builds are
   `scripts/windows/build_*.bat`; POSIX builds make the same build scripts in
   `scripts/posix/` (see `scripts/windows/README.md`).
4. Update the page header (date, power state, compiler, library and harness
   commits) and its notes on every row that is not a clear win.
5. Open each page as a markdown preview tab (`code -r <file>`; the workspace
   maps perf/*.md to the preview editor).

6. To show what a change did, keep the earlier `runs.tsv` and run
   `scripts/compare_runs.py before.tsv after.tsv [size...]`: every row with
   its speedup before and after, worst first, FIXED / WORSE marked.

7. To judge one change on one row, copy the old binary aside, rebuild, then
   `scripts/ab_rows.py old.exe new.exe <row text> [rounds]`: the runs
   alternate old, new, old, new, and the table gives median and range of
   ns and speedup for each.

8. When a row moves and its source did not, look at the code before timing
   more: `scripts/fn_calls.py <symbol-text> old.exe new.exe` shows each
   binary's instruction count and calls for that function (a `bl` to a
   helper on every iteration means it stopped inlining), and
   `scripts/inline_remarks.py <build-dir> <target> <name>` relinks with
   LLVM's inliner remarks and prints why (`too costly to inline (cost=230,
   threshold=225)`). Both Mac clang; the relink leaves the build alone.

`scripts/gen_tables.py` is the older all-toolchains format (clang, MSVC and
MinGW at 17 and 23 side by side); `scripts/md_to_html.py` renders a page.

## On CI: platforms with no local machine (x86-64 Linux, native Windows)

- Every Release job in `.github/workflows/tests.yml` makes its two pages
  (artifact `perf-<toolchain>`). A runner is a shared VM and **its CPU
  differs from run to run** (Intel Xeon 6973P/6975P/8370C/8573C, AMD EPYC
  7763/9V74 seen in one day): a speedup means little without the CPU, which
  `scripts/cpu_name.py` prints and every CI page names.
- A/B a change there: `gh workflow run perf-ab.yml -f label=NAME -f rows='a|b'
  -f patch="$(git diff | gzip | base64)"` (diff from the repo root). Old and
  new are built and alternated on the same runner, on Intel only (the job
  sends itself again from any other CPU). `-f disasm='regex'` also prints the
  x86 code of the matching functions. Read the results with
  `scripts/ci_ab.py 'label-regex' [--asm]`.
- For a crash or hang of the MSVC bench on CI: `win-diag.yml` (deleted;
  `git show 37bfdf4:.github/workflows/win-diag.yml` brings it back) built it
  natively and ran it under a time limit with no crash dialog and
  `MYSTR_BENCH_TRACE=1`, which makes each part of `--checks` name itself.
- Rows whose two sides touch different amounts of memory (64 B `sub`: mystr
  must read each string's header in the arena, std only its 32-byte handle)
  lose on CPUs whose L2 cannot hold the 50,000 strings (4 MB): a layout
  cost, not code. Say so on the page rather than chase it.

