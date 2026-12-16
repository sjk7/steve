# Gotchas

Traps that have already cost time, newest knowledge included. Add a new one
here (not in `HANDOFF.md`) the moment it bites; fix the cause if you can and
keep the note short. `AGENTS.md` has the shortest list; this is the full one.

- **A never-NULL wrapper can stop a maker inlining (Mac clang LTO).**
  `or_failed(new_exact(...))` put a NULL test after the fast path too; clang
  merged it into the slow path's return, `mystr_new_exact` cost 230 against
  LTO's threshold of 225, and every 8-byte string paid a call (new 2.0 to
  2.7 ns). The Apple build now tests only the slow path
  (`new_exact_or_failed`) and inlines at cost 220: five units of slack, so
  re-check with `inline_remarks.py` after touching that path.
- **The bench harness can time the memory, not the call.** Pieces made in
  the same loop as a dozen other strings sat scattered on the heap, and the
  64 B builder rows read them from far cache (mystr 15.9 ns, 0.70x); made in
  a loop of their own, 3.1 ns (1.14x). The pair timer also ran mystr first
  every time, which handed std the warm cache (0.58x vs 0.73x alternating).
  A row 2-4x slower than a standalone loop of the same calls is the harness.
- **Ubuntu's warnings without Ubuntu.** `tools/linux_headers_check.py` reruns a
  Homebrew-GCC tree's compile commands (`CC=gcc-13 CXX=g++-13`, what
  ubuntu-latest ships) with `-fsyntax-only` against noble's own glibc,
  libstdc++ and GCC headers, `__APPLE__` undefined, Linux's macros defined, and
  `_GNU_SOURCE` for C++ (g++ on Linux always sets it). Its docstring says which
  four arm64 packages to fetch and unpack. Clean at `aa9e507`; it reproduces
  the lambda `v` shadow that `a57189e` fixed. Run it before touching CI.
- **CI.** `.github/workflows/tests.yml`: MSVC (Visual Studio 2022 generator)
  and macOS, Debug and Release, on every push and pull request; `ctest -E
  "^format"` (36 tests), benches off (`-DMYMEM_BUILD_BENCHMARKS=OFF`, also
  `MYMEM_FORMAT_ON_BUILD=OFF`). Green at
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
  - **Size constants.** `mymem.h` defines `MYMEM_KIB` (1024u), `MYMEM_MIB`
  (1048576, 1 MiB) and `MYMEM_GIB` (1073741824, 1 GiB). Write arena and buffer sizes with them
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
- **Visual Studio moves.** The Windows build scripts hard-coded
  `...\Visual Studio\18\BuildTools`; that folder was emptied (VS now lives in
  `E:\VS2026`) and every Ninja build then failed at "Re-running CMake" with no
  `cl.exe`. The scripts now ask `vswhere` for the install. A tree configured
  against an old compiler path cannot be reconfigured: delete the tree and run
  the configure line in the script's header. A build command that prints
  nothing may be failing silently: check the exit code and the library
  timestamps, not just a count of warning lines.
- **IntelliSense `cannot open source file` in this repo.** The C/C++ extension
  reads only the repo-root `.vscode/c_cpp_properties.json` (there is no nearer
  one, and `compileCommands` must stay empty or that file wins). Two bugs
  there, both fixed. Its `compilerPath`/MSVC include folder named
  `...\Visual Studio\18\BuildTools`, which is now empty, so `vcruntime.h` and
  `vcruntime_string.h` were missing: it now names `E:\VS2026`, which is what
  `vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64
  -property installationPath` returns; take the path from there when VS moves
  or updates, never the old folder. And its includePath lacked the
  `include/private` and `mystr/include/private` folders and `mystr/src`, so
  `#include "mymem_private.h"`, `"mystr_private.h"` and
  `"mystr_sort_impl.h"` failed. Every folder that holds a header is now on
  it; adding a header in a new folder means adding that folder too.
- **PVS-Studio triage (reports so far).** Fixed: self-comparisons in tests and
  examples (V501/V678), always-true/false terms (V547/V560), `n - skip <= 19`
  (V658), identical printf cases merged (V1037). **Not bugs, do not chase:**
  V1031 on `_Alignof` (a C11 keyword, `MYMEM_ALIGNOF`; PVS does not know it),
  V614 on `va_start`/`va_copy`, V782 on `end - d` (`d` points into the same
  `digits` array), V773 on the `VirtualAlloc` in `mymem_os_commit` (the result
  is compared), V614 on `local` in `to_double` (filled by memcpy and a NUL),
  V560 `n == 0` in `starts_with_nocase` (dead only on the MSVC path), V677 on
  `vcruntime.h`. `mypun_test.c`, `mymem_bounds_test.c`, `mymem_failure_test.c`
  and `mystr_test.c` (`%hd` with 70000, the sorted loops) do the odd things
  on purpose: they test the edge, so their V5xx/V1086/V575/V576 stay.
- **PVS-Studio suppressions are in the source** (`//-Vnnn` at the end of the
  line, `//-V:MACRO:nnn` for a macro such as `MYMEM_ALIGNOF` and `PUN`), so the
  known false positives above are not reported again. Add one the same way
  when a warning is judged harmless, and keep the line within 80 columns
  (clang-format would move a longer comment). `.PVS-Studio/` is git-ignored.
  Still reported: V677 on `vcruntime.h` (a system header, outside the repo).
- **`.pvsconfig` (repo root)** turns V550 off for the whole repo (exact
  float compares are deliberate in the tests and examples) and excludes
  compiler/OS headers (`//V_EXCLUDE_PATH`: Visual Studio, VS2026, Windows
  Kits, `/usr/include`, mingw). Per-line `//-Vnnn` and `//-V:MACRO:nnn`
  markers cover the rest. The V658 markers on the `len - i >= 8` SWAR loops
  were checked: `i <= len` holds on entry to every one (callers pass `i + 1`
  with `i < len`; `find_byte`'s `from` is guarded at each caller).

- **clangd/clang-tidy on the mystr C++ wrapper.** The root `.clang-tidy`
  demands the `My` prefix for structs and `mymem_`/`mystr_` prefixes for
  global functions, which is wrong for the C++ wrappers whose types and
  functions live in a namespace. `bindings/.clang-tidy` overrides this for
  the mymem wrapper; `mystr/bindings/cpp/` had no `.clang-tidy`, so clangd
  flagged `Str`, `Pos`, `View`, and `concat`, and the include-cleaner flagged
  `mymem.hpp` in `mystr.hpp`. The fix: a `mystr/bindings/cpp/.clang-tidy`
  that inherits the root config and drops the prefixes (plus `ClassCase:
  CamelCase`), and `mystr.hpp` includes `mymem.h`, not `mymem.hpp`, because
  it only needs the C declarations. Any new C++ wrapper directory needs its
  own `.clang-tidy` the same way.

- **A stale CMake cache can hide a configure-order bug.** `MYMEM_SANITIZE_FLAGS`
  was set (`CACHE INTERNAL`) after `add_subdirectory(mystr)`, so a fresh
  configure built mystr without ASan: it never unpoisoned the arena bytes
  mymem poisons, and CI's ASan job hit use-after-poison in every test. The
  local `build/debug-asan` passed only because its cache already held the
  flag from an earlier configure. The fix (`1b9fca7`) sets it as a plain
  variable, ON or OFF, before any `add_subdirectory`. Before trusting a
  build-system change, configure a new, empty build directory, as CI does.
