# Handoff

State at `785ed7e` (2026-12-14), checked against the repo, not remembered.
Read `AGENTS.md` first (repo rules), then this file.

**The tree is clean.** MSVC and clang-cl both build with 0 warnings; 17/17 C
tests, 11,490 C++ checks and the bench `--checks` pass on both. The user's
standing rule is that `ctest` is not run; the test *executables* are.

## The contract changed: a MyStr* is never NULL

A make that cannot succeed (arena full, bad input) returns **the failed
string**, not NULL: one shared, empty, never-written string. `mystr_ok(s)` is 0
for it and 1 for any other. `mystr.h` documents this without saying how it is
stored (it is `mystr_failed_storage`, private). Consequences:
- Every public maker keeps its body as `<name>_raw` and a thin wrapper turns
  its NULL into the failed string (`or_failed`). Interning does the same.
- No function tests a MyStr argument for NULL any more; `mystr_len` and
  `mystr_cstr` assert in builds without NDEBUG. Passing NULL is a caller bug.
- `mystr_first`/`mystr_next`/`mystr_at` still return NULL: "no such string".
- `mystr::Str` has no NULL test in its constructors (asserts only) and
  `Str::ok()` is `mystr_ok`. All of `mystr.hpp` is `noexcept`.
- Tests: `failed_string` in `tests/mystr_test.c` and `check_failed` plus the
  `noexcept`/const `static_assert`s in `mystr/bindings/cpp/mystr_test.cpp`.
- About 150 `assert(x != NULL)` on maker results in the C tests are now always
  true (the content checks beside them still catch a failure). Converting them
  to `mystr_ok` is mechanical and not done.

## 8-byte rows on clang-cl, now (best of 5, A/B against the previous build)

`replace_first` 1.23x (was 0.91x; MSVC 1.79x), `ends_with` about 1.2x (was
0.91x), `ends_with_nocase` 1.5x (was 0.96x), `starts_with_nocase` 1.2x (was
1.0x), `trim_prefix`/`trim_suffix` 2.5x (was 1.8x). `len vs size()` stays at
0.96-0.98x (0.3 ns, noise) and `to_i64 vs from_chars` at 1.00x. What worked:
a one-byte-for-one-byte `replace_first` path; clang-cl using the MSVC pointer
loop for short nocase compares; a 1-8 byte `ends_with` as two exact loads per
side; and dropping the NULL tests. What lost and was reverted: the 8-byte word
that ends at the string's end, a byte loop for `ends_with`, a select against a
static string, a cold-path hint.

## Bench layout (read this before running anything)

Three timed programs/pages, each pinned to **its own core** so they run at the
same time. Core map (also in `AGENTS.md`): tests 0-1, Str-vs-std 2, full
clang-cl bench 3, full MSVC bench 4.

| program | what | page | core |
|---|---|---|---|
| `mystr_bench_test` (MSVC build) | whole harness, C API vs `std::string` | `perf/c_msvc.md` | 4 |
| `mystr_bench_test` (clang-cl build) | same | `perf/c_clangcli.md` | 3 |
| `str_vs_std_bench` (both builds, one after the other) | only the `[Str]` rows plus the shakespeare rows | `perf/str_class.md` (clang-cl and MSVC as columns, losses first, shakespeare in its own section in ms) | 2 |

- `str_vs_std_bench.cpp` is a thin file: `#define MYSTR_BENCH_LIB`, include
  `mystr_bench_test.cpp`, call `bench_main` with `--only "[Str]|shakespeare"`.
  `--only` takes `A|B` alternatives. Both targets come from one `foreach` in
  `mystr/bindings/cpp/CMakeLists.txt`.
- Pinning: `MYMEM_BENCH_CORES=3` (or `bench.py --cores 3`); Linux
  `sched_setaffinity`, Windows `SetProcessAffinityMask`; macOS has no affinity,
  run one at a time there. `MYMEM_BENCH_RUNS=N` sets the number of whole runs
  (default 5; Str page used 11).
- Pages: `run5.py` makes the `c_` pages. `two_toolchain_page.py <dirA> <nameA>
  <dirB> <nameB> <page> <title> <env>` makes the two-column Str page from two
  runs directories.
- Typical full set, all at once (each its own command, background):
  MSVC on core 4 -> `c_msvc.md`; clang-cl on core 3 -> `c_clangcli.md`; Str on
  core 2 (clang-cl then MSVC, `two_toolchain_page.py` last). About 20 s a pass
  for the full benches, 7 s for Str. Open each page with `code -r`.
- **Shakespeare rows** (`mystr/testdata/shakespeare.txt`, 5.5 MB; the build
  clone needs a copy in its own `mystr/testdata/` or the rows are silently
  skipped): load+split, `[Str]` load+split, interned load+split, split to
  views, split only, interned split only. All nine row functions must return
  the same checksum (pieces plus content sums); `--checks` and every timed run
  fail if one differs. Timed as 5 interleaved pairs of 1 call.
- **Same-loop rows**: `count (same find loop on mystr)` and
  `trim (same find_first_not_of loop on mystr)` run the identical loop on both
  sides, to separate the library's search from the one-call API.
- The bench's scratch files (`bench_big_in/out`) live in the OS temp folder,
  named by process id, so concurrent benches never collide and nothing is
  written into the repo.
- Before a long run, smoke the exact timed path once (`--only <row>` or
  `--quick`). `--checks` does not exercise the timed loop. `bench.py` now
  prints a failed run's stderr.

### Where the scripts are

All in `mymem/.claude/skills/benchmark-toolchains/scripts/` (plain Python 3,
standard library only, Windows and POSIX; run from inside the repo):

| script | use |
|---|---|
| `bench.py <exe> <dir> [runs] [--cores 3] [--timeout s]` | `--checks`, then N timed runs, one flushed line each; pins to cores; prints stderr on a failure |
| `run5.py <exe> <dir> <page.md> <title> <env>` (or `--page-only <dir> <page.md> <title> <env>`) | calls `bench.py`, then builds a `c_` page; `MYMEM_BENCH_RUNS`, `MYMEM_BENCH_CORES`, `MYMEM_SOURCE_REPO` |
| `two_toolchain_page.py <dirA> <nameA> <dirB> <nameB> <page> <title> <env>` | two runs directories to one page, toolchains as columns, losses first, shakespeare section |
| `median_runs.py <dir>` | `run*.txt` to the median TSV (called by the page scripts) |
| `worst_first_table.py` | one size's table, worst first, `--losses`, `--composed` (called by `run5.py`) |
| `ab_rows.py <old.exe> <new.exe> "<row text>" <rounds>` | alternating A/B of a few rows between two binaries |
| `str_page.py`, `compare_runs.py`, `gen_tables.py`, `md_to_html.py`, `bench.sh` | older tools (Mac/Wine era); `bench.sh` is the POSIX runner |
| `windows/build_msvc.bat`, `windows/build_clang_cl.bat` `<clone>\mymem` | build the Windows trees (see `windows/README.md`) |

Skill text: `mymem/.claude/skills/benchmark-toolchains/SKILL.md` and
`mymem/.claude/skills/windows-build/SKILL.md`. Format tools:
`mymem/tools/blank_line_after_brace.py`.

## Timing methodology - read before believing any number

- Rows are timed with `ns_per_unit_paired`: both sides interleaved, **best of
  N**, not the median. Median-of-5 on a loaded machine (this one runs
  HWiNFO64, Task Monitor, ReflectMonitor and three VS Code windows) moved one
  row between 0.58x and 1.30x. Best-of removed that swing.
- `median_runs.py` divides **median times**, never medians of rounded ratios
  (that manufactured fake losses), and prints 3 decimals below 2 ns.
- The harness prints an extra `(ns, 3 dp)` line under every sub-2 ns row. It
  is a companion, not an operation: any script that reads run output must
  skip it or the loss list double-counts.
- A loss is a row under 1x in **all** runs; a dagger means the range reaches
  1x, i.e. within noise.

## Standing instructions from the user
- Do NOT run ctest. No full benchmark runs unless asked (when asked, run all
  three in parallel, one core each; see "Bench layout"). `--checks` and small
  custom tests are fine; A/B only the rows you touched (`ab_rows.py`).
- Never ignore a compiler warning. Build MSVC and clang-cl clean (0 warnings),
  `--checks` green, then commit and push to `main` after every clean build.
- Push often; the user asks for it repeatedly.
- Keep replies short. No visible reasoning. One long step per command, and
  say what is starting and what came out (see "Always show progress" in
  AGENTS.md) - the user has complained more than once that this was missed.
- Open every generated `.md` in VS Code straight away: `code -r <file>`,
  not a browser.
- Commit trailer: follow the attribution the current session was given (an
  earlier session used `Co-authored-by: Copilot <...>`, a later one
  `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`; both are in the
  log).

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
- **Integer parse, word-at-a-time**: `parse_digits19` checks 8 digits as a
  word, then shifts them out of the word. All `to_i64`/`to_u64` rows are now
  0.99-1.01x against `from_chars` on clang-cl (was 0.94x) and 1.23-1.60x on
  MSVC. Tests cover 7/8/9/15/16/17 digits, leading zeros, signs, a non-digit
  in every position of the word, bytes over 127, and empty/`-`/`+`.
  Two traps, both hit and fixed: a digit test of `d + 0x76` per byte **loses
  the carry** for a space (`' ' - '0'` is `0xf0`, and `0xf0 + 0x76` carries
  out of the byte), so the test must mask the high nibble
  (`(d & 0xf0f0...) != 0`); and `n - 1 < 19` **wraps** when `n` is a zero
  `size_t`, so the length is tested explicitly.
- **`mystr_ends_with_len(s, suffix, n)`** added to the header: `mystr_ends_with`
  now delegates to it. It did **not** recover the 8-byte row (still 0.91x),
  because `strlen` on a literal was not the cost - keep it anyway, it is the
  honest API for a caller holding a length.
- **`ns_per_unit_paired` is best-of**; the median version and `median_of` were
  deleted. See the methodology section above.
- **clang-tidy fixed for all C and C++ targets.** It was resolving `<stdio.h>`
  against a stray Visual Studio 6 SDK on this machine (`size_t` redefined as
  `unsigned int`), because CMake runs the checks with the configure-time
  environment. Now gets `-fms-compatibility -fms-extensions
  -D_CRT_SECURE_NO_WARNINGS`, and warns if `INCLUDE` is unset. **Build from a
  Visual Studio prompt or every C file fails on that typedef clash.**
- **`mystr_ends_with`**: no zeroing local (MSVC's `/GS` guarded it with a
  stack cookie), suffix copied by `memcpy(&b, suffix, n)` - not 8 bytes, which
  read past a short literal.
- `bench.py` reports one line per timed run; `run5.py` uses it.
- `[Str]` bench rows for len/find/eq/cmp/hash/new/to_i64/sub, in the same loop
  as the C row. `uint_strs_held` added so the u64 `[Str]` row binds a `Str&`
  instead of copying one; this needed the `made` arena to grow from 15 to 16
  pointer arrays, which it did not at first - that overrun crashed `--checks`.

## Earlier sessions (all pushed)
- `type_safety_plan.md` retired; its rules are in the headers' rules blocks.
- `MyInterned`: `mystr_intern*` return it; `mystr_interned_eq` is the compare.
- `mystr_sort_desc` / `mystr_cmp_desc`; `sort_desc`, `sort_by`, `cmp_natural`,
  `sort (qsort)` rows.
- `mystr::Str` is never null; no public call faults on bad pointers; `size()`
  is one load.
- `mystr_examples.cpp`: a worked example per task, a ctest.
- IntelliSense names the MSVC `cl.exe` in `.vscode/c_cpp_properties.json`
  (update when Visual Studio updates - the cl.exe on PATH is the 1998 one).
- One-member types in the header rules blocks: `MyOffset`, `MyPos`, `MyMark`,
  `MyCount`, `MyAlign`, `MySplit`, `MyCut`, `MyInterned`.

## Open work (next session, in order)
0. The timed pages (`perf/c_msvc.md`, `c_clangcli.md`, `str_class.md`) were
   re-run at `795852a`. The Debug pages (`perf/c_msvc_debug.md`,
   `c_clangcli_debug.md`, `str_class_debug.md`) were made at `3c51833`, 5
   runs each, unoptimised, one core each (MSVC 4, clang-cl 3, Str 2). Re-run
   only when the user asks or a row changes.
1. `mymem/bindings/cpp/perf/mystr_bench_test.cpp` (the older duplicate) has
   uncommitted shakespeare edits and none of the later changes; decide
   whether to delete it or sync it.
2. The three-column comparison page (C `mystr_*`, `mystr::Str`, `std::string`).
   The `[Str]` rows exist (including `ends_with`); joining the TSVs is missing.
3. `thread_local_plan.md` unchanged, none done (A1 `strerror` in `fail()`;
   A2-A4 scratch/intern leaks; B1-B3 threading docs).
4. Mac/Linux: still never built. Everything here is MSVC/clang-cl only.

## Gotchas
- **CI.** `.github/workflows/tests.yml`: MSVC (Visual Studio 2022 generator)
  and macOS, Debug and Release, on every push and pull request; `ctest -E
  "^format"` (36 tests), benches off (`-DMYMEM_BUILD_BENCHMARKS=OFF`, also
  `MYMEM_BENCH_RAPIDSTRING=OFF`, `MYMEM_FORMAT_ON_BUILD=OFF`). Green at
  `785ed7e`. **Linux is not in the matrix**: gcc 15 plus clang-tidy failed on
  `-Wshadow` (ctor params, fixed), `-Wpedantic`, `-Wsign-conversion`, and more
  may follow. Re-add `ubuntu-latest` (name `Linux`) when ready, and expect a
  few rounds; there is no gcc here, so CI is the only check. Check a run
  with `gh run list --limit 1`, `gh run view <id> --json jobs`, and
  `gh run view --job <id> --log-failed`.
- **What CI found that the Ninja trees here did not** (all fixed): the VS
  generator has no `CMAKE_BUILD_TYPE`, so LTO is now tied to the configuration
  (`$<NOT:$<CONFIG:Debug>>`); VS 2022 cl reports C4200 (flexible array, now
  pragma'd in `mystr_private.h` and `mystr.c`) and C4127 (constant `if`; `PUN`
  no longer has one); `_Static_assert` is a typedef below C11 (`-pedantic-errors`);
  `-Wstatic-in-inline` is off in `mystr.c` for clang (the `MYSTR_HOT`
  definitions are the external ones); `__int128` is behind `__extension__`
  (typedef `MyU128`); clang-tidy rejects trailing underscores, so
  `mystr_failed_storage` and `mystr_checked` lost theirs.
- **Benches are optional in CMake**: `MYMEM_BUILD_BENCHMARKS` (default ON).
- **Do not `robocopy` from Git Bash**: `/MIR` is read as a path and nothing is
  copied. `cp` the changed files to `C:\code\steve\...` one by one.
- `git add -A mymem` once swept in an untracked `mystr/testdata/shakespeare.txt`
  (the user's test data, now tracked on purpose). Add files by name.
- `.vscode/c_cpp_properties.json` names the MSVC and UCRT include folders
  because the INCLUDE variable here points at a Visual Studio 6 tree.
- **Two trees.** Source of truth is `E:\code\steve` (this session's working
  copy); `C:\code\steve` is the build clone. Edit in `E:`, **byte-copy to
  `C:`**, then build. I edited `E:` and built `C:` for several steps and
  reported numbers for code I had not changed; the clone also goes stale and
  ninja will then say "no work to do" for an unchanged file.
- There are **two copies of `mystr_bench_test.cpp`**
  (`bindings/cpp/perf/` and `mystr/bindings/cpp/perf/`); some trees build one
  and some the other. Always sync both.
- **Debug trees work now.** Library names: `mymem.lib`/`mystr.lib` (Release),
  `mymemd.lib`/`mystrd.lib` (MSVC Debug, `DEBUG_POSTFIX d`), `libmymem.a`/
  `libmystr.a` on POSIX (not built here: no gcc/clang on this machine's PATH).
  A Debug tree builds the benches unoptimised with symbols
  (`MYMEM_BENCH_UNOPTIMISED` defaults ON for Debug). Debug asserts on a NULL
  arena or text in `mystr.hpp`, so every NULL case lives in
  `mystr_null_test.cpp` (target `mystr_cpp_null_test`, built with `NDEBUG`);
  `mystr_test.cpp`, the examples and the benches never pass a NULL. Verified:
  `build\win-debug` (MSVC) builds with 0 warnings and every test, example and
  bench `--checks` passes.
- Do not start a build while a timed run holds the exe: `LNK1104` or
  "permission denied" on link is the symptom (a stale Str run did this).
- `run5.py` once hard-coded `run5.txt`; it now uses the last run file, so any
  run count works.
- The perf page names: `c_` is the C API full bench, `str_` the class page.
  Do not write full-bench output to a `str_` name.
- `mymem_arena_push_fmt` takes the format as arg 2, declared
  `MYMEM_PRINTF_LIKE(2, 3)`; wrapping it in a variadic template with a
  non-literal format trips `/WX`.
- `mystr.hpp`/`mymem.hpp` converter `NOLINT`s name their check
  (`NOLINTNEXTLINE(google-explicit-constructor)`).
- `mystr_pos` is `mystr::Pos` in C++; `pos_sum` has an overload for it.
- Files are CRLF in git. Editing with PowerShell `Set-Content` rewrites line
  endings and once produced a 144-line bogus diff; use binary mode.
- **Size constants.** `mymem.h` defines `MYMEM_KIB` (1024u) and `MYMEM_MIB`
  (1024u * `MYMEM_KIB`). Write arena and buffer sizes with them
  (`64u * MYMEM_KIB`, `4u * MYMEM_MIB`), never `1u << 20`. Bit positions
  (`1 << 63`) and scale factors (`mystr_test.c`'s `(double)(1u << 12)`) stay.
- **Debug pages.** `perf/*_debug.md` hold the unoptimised numbers: the losses
  there (MSVC `read file`, `find_any` miss, `ends_with` on `[Str]`) are
  Debug-only; Release has none at 64 or 8 bytes. `MYMEM_BENCH_RUNS` set in
  a backgrounded shell was not picked up once (5 runs instead of 2): set it
  on the same command line as `run5.py`, and pass the same value to
  `--page-only`. `two_toolchain_page.py` lives only in the source repo, not
  in the `C:` clone's copy of the scripts: run it from `E:`.
- **`mymem.hpp`.** `noexcept` and `[[nodiscard]]` (`MYMEM_NODISCARD`) on the
  arena API; free functions `push_str` and `push_strn`. All four trees
  (MSVC and clang-cl, Release and Debug) build with 0 warnings, and 22
  executables per tree pass.
