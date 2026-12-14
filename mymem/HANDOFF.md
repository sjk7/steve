# Handoff

State at `94f2224` + the working commit below (2026-12-14), checked against
the repo, not remembered. Read `AGENTS.md` first (repo rules), then this file.

**The tree is clean** (scratch files deleted, sources formatted, 17/17 C tests
and 643 C++ checks green on clang-cl). Note the user's standing rule that
`ctest` is not to be run; the test *executables* were run directly instead.

## What is slow, and on which compiler (measured, current binary)

The losses are **clang-cl only**. On MSVC every one of these rows wins, and
several win big. Both columns are 8-byte pieces unless marked:

| row | clang-cl | MSVC |
|---|---|---|
| `ends_with (hit)` | **0.92x** (1.50 vs 1.38 ns) | 1.13x |
| `ends_with (miss)` | **0.91x** | 1.10x |
| `replace_first` | **0.91x** (17.7 vs 16.3) | 1.14x |
| `ends_with_nocase` | 0.95-0.96x | 1.24-1.32x |
| `starts_with_nocase` | 0.97x | 1.13-1.23x |
| `len vs size()` | 0.96-0.97x (0.33 vs 0.32 ns) | 1.02x |
| `to_i64 / to_u64 vs from_chars` | 0.97-1.01x | **1.23-1.60x** |

The cause is the baseline, not the library: clang-cl's `std::string` is much
better at these than MSVC's (16.3 vs 35.0 ns for `replace_first`, 10.2 vs
13.2 ns for `from_chars`), while mystr costs about the same on both. The
remaining clang-cl losses are out-of-line calls that `std::string` inlines;
fixing that would need C++ in the headers, which this repo forbids.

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
0. **Re-run the timed pages.** `perf/str_clangcli.md` in the repo was written
   by an interrupted run and does not describe the current binary; there is
   no MSVC five-run page at all. Run `run5.py` on both toolchains (clang-cl
   and MSVC), one at a time, on a free machine, then open both with `code -r`.
   Set `MYMEM_SOURCE_REPO=E:\code\steve` so the page names the source commit.
1. The clang-cl 8-byte `ends_with` (0.92x) and `replace_first` (0.91x). Both
   are out-of-line calls against a baseline that inlines. `slow_rows_ideas.md`
   has untested ideas; read the numbers above first, since only clang-cl is
   actually behind.
2. The three-column comparison page the user asked for (C `mystr_*`,
   `mystr::Str`, `std::string`). The `[Str]` rows exist; joining the TSVs into
   one table is the missing piece.
3. `thread_local_plan.md` unchanged, none done. See that file (A1 `strerror`
   in `fail()`; A2-A4 scratch/intern leaks; B1-B3 threading docs).
4. Mac/Linux: still never built. Everything above is MSVC/clang-cl only.
5. `perf/` published pages are stale; regenerate only when the user asks for
   a full run.

## Gotchas
- **Two trees.** Source of truth is `E:\code\steve` (this session's working
  copy); `C:\code\steve` is the build clone. Edit in `E:`, **byte-copy to
  `C:`**, then build. I edited `E:` and built `C:` for several steps and
  reported numbers for code I had not changed; the clone also goes stale and
  ninja will then say "no work to do" for an unchanged file.
- There are **two copies of `mystr_bench_test.cpp`**
  (`bindings/cpp/perf/` and `mystr/bindings/cpp/perf/`); some trees build one
  and some the other. Always sync both.
- Do not start a build while a timed run holds the exe: `LNK1104` is the
  symptom.
- `mymem_arena_push_fmt` takes the format as arg 2, declared
  `MYMEM_PRINTF_LIKE(2, 3)`; wrapping it in a variadic template with a
  non-literal format trips `/WX`.
- `mystr.hpp`/`mymem.hpp` converter `NOLINT`s name their check
  (`NOLINTNEXTLINE(google-explicit-constructor)`).
- `mystr_pos` is `mystr::Pos` in C++; `pos_sum` has an overload for it.
- Files are CRLF in git. Editing with PowerShell `Set-Content` rewrites line
  endings and once produced a 144-line bogus diff; use binary mode.
