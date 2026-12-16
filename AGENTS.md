# Rules for AI agents working in this repo

These rules apply to every AI agent or LLM tool (Claude, Codex, Copilot,
Cursor, Gemini, DeepSeek, and others). Follow them without being asked.

## Read these first (before any edit, build or benchmark)

- `mymem/HANDOFF.md`: current state, standing instructions and how to build
  on this machine. Read "Timing methodology" before believing any number.
- `mymem/GOTCHAS.md`: every trap that has already cost time (the traps below
  are only the short list). Add new ones there.
- `mymem/.claude/skills/benchmark-toolchains/SKILL.md`: any benchmark rerun,
  A/B timing or perf page. Its scripts (`bench.py`, `run5.py`, `ab_rows.py`,
  `median_runs.py`, ...) are plain Python and run on Windows and POSIX.
- `mymem/.claude/skills/windows-build/SKILL.md`: any Windows/MSVC build.
- `mymem/slow_rows_ideas.md`: what was tried on the slow rows, and what lost.

Traps that have already cost time:

- A `MyStr*` is never NULL. A failed make returns the shared failed string;
  test with `mystr_ok(s)`, never `!= NULL`.
- Never build while a timed run is going (`LNK1104`, skewed numbers).
- Benches may run in parallel, but each on its own core, never two on one:
  cores 0 and 1 for the C and C++ tests, core 2 for Str-vs-std::string
  (`str_vs_std_bench`, one toolchain at a time), core 3 for the full
  clang-cl bench (`mystr_bench_test`), core 4 for the full MSVC bench. Pin
  with `MYMEM_BENCH_CORES=3` (or `bench.py --cores 3`); `bench.py` handles
  Linux and Windows. macOS has no affinity API, so run benches one at a time
  there.
  `MYMEM_BENCH_RUNS=N` raises the number of whole runs (default 5) for a
  tighter median. Do not build while any of them is timing.
- No scratch files: use inline heredocs, not helper scripts in the repo or
  the scratchpad.
- Do not `git add -A`; add files by name (test data such as
  `mystr/testdata/shakespeare.txt` is tracked on purpose, stray output is not).
- Do not use `robocopy /MIR` from Git Bash (silently copies nothing); use `cp`.
- Files are CRLF in git, but some working-tree files are LF-only; git warns.
- Do not run ctest here; run the test executables directly.

## CI runs the tests on every commit

`.github/workflows/tests.yml` builds and runs the CTest tests on MSVC
(VS 2026, real cl.exe: no Wine on CI), clang-cl, macOS and Linux GCC, Debug
and Release, on every push and pull request. Each Release job also makes
the benchmarks (bench.yml times them, on Intel runners only).
After a push, `gh run list --limit 1` and `gh run view <id>`; a red run is a
failure like any warning. No gcc or POSIX clang on the Windows machine, so
this is the only POSIX check: fix the cause, and push once per fix, not a
guess per push. CI is the one place `ctest` is run; locally still run the
executables.

## Which timings count

On CI, strictly Intel x64. GitHub hands out AMD or Intel runners at random,
so `bench.yml` (the pages, kept on the perf-latest release) and
`perf-ab.yml` (A/B) read the CPU first and, on anything else, build and
time nothing: they send themselves again (at most 10 tries). `tests.yml`
only builds and tests, on every runner. `ci_losses.py` (every losing row of
a bench.yml run's pages) and `ci_ab.py` (A/B runs) skip non-Intel runs.
Locally, the Apple M1 (this Mac).
MSVC under Wine on the Mac stays, as the local MSVC check (it is x64
emulated on the M1, so its numbers are for regressions, not targets); on
CI, MSVC runs natively.

## Never ignore a compiler error or warning

Treat every compiler error and warning as a failure, from every compiler
(clang, gcc, MSVC) and every config (debug, release, sanitizer, the
Windows build). Never move on with one left: not because it is "pre-existing",
"unrelated", "harmless", only a warning, or only in a test. Fix it at the
cause (or, if it is a deliberate, documented exception, make the exception
explicit and visible in the code/build). A clean build is part of "done";
`AGENTS.md`'s push rule only applies after a clean one.

## Keep replies short - no visible reasoning

- Do not narrate thinking, plans, or tool choices. No "let me...", no
  step-by-step commentary between tool calls, no speculation out loud.
- Report results only: what changed, what was verified, what is next.
- This matters most for DeepSeek models, which otherwise stream their
  whole reasoning into the chat.

## Always show progress

The user sees only the text messages between commands, never tool output,
and a command's output appears only when it finishes. A long command is
therefore indistinguishable from a hung one.

- Run long work (builds, benchmarks, test loops, anything under Wine) one
  step per command: one configuration, one preset, one benchmark run.
- Say what is starting before each step and what came out after it, e.g.
  "MSVC C++23 debug run 3/5: ok, 38 rows, 52 s".
- Never loop over several configurations inside one command.
- Put a timeout on every step that can hang.

## No dependencies outside this repo

mymem and mystr use nothing but the C standard library, the OS APIs they
must (mmap/VirtualAlloc), and each other. Never add a third-party library,
and never add pthreads or any other thread library: no locks, no mutexes.
Global state is guarded with a single atomic (compare-and-swap), or kept
per thread, or ordered by thread instead. If something seems to need a
lock, change the design.

## Push after every successful compile

After every build that compiles without errors, commit the changes and push
them to `origin main` straight away. Do not wait to be asked.

- "Successful" means the build finished with no errors. If tests were run
  as well, they must also pass. Never push a build that failed to compile.
- Commit only the work in progress: no build output, no files from `build/`,
  no secrets.
- Write a short commit message saying what changed.

## One branch: main

Commit and push straight to `main`. Do not create feature branches or pull
requests.

## No personal information in git

Never commit the computer's login name, home-folder paths (`/Users/...`,
`/home/...`, `C:\Users\...`) or anything else that identifies the owner.
Use `$HOME`, `~` or paths relative to the repo instead. The copyright
holder and commit author is `sjk7`; do not replace it with a real name.

## Naming convention (mymem)

- Functions, variables, parameters and struct fields: snake_case.
- Types (structs, typedefs): PascalCase.
- Macros: UPPER_CASE.
- Public functions start with `mymem_`, library types with `My`.

The rules are in `mymem/.clang-tidy`. The macOS/Linux builds run clang-tidy
on every file and fail on a violation, so follow them from the start.

## C style (mymem)

- C only: never add C++ files (.cpp, .cc, .hpp, ...), except the C++
  wrapper and its example in `mymem/bindings/cpp/`. The public C headers
  carry `extern "C"` guards; add no other C++ support to them.
- C99. Declare each variable where it first gets its value, never
  uninitialised at the top of a function; loop counters go in the `for`.
  clang-tidy (`cppcoreguidelines-init-variables`) fails the build otherwise.
- Formatting is `.clang-format` at the repo root: 4-space indent, 80
  columns, every `{` on the line it opens. Run `clang-format -i` on each
  file you change, then `mymem/tools/blank_line_after_brace.py` on it: a
  function body starts with one blank line after its `{`, which
  clang-format cannot add. VS Code does both on save; the `format` ctests
  fail on any file that is off.

## Windows builds from the Mac (mymem)

- Build and test the Windows versions (MSVC under Wine, presets
  `msvc-wine-debug` and `msvc-wine-release`) ONLY with
  `mymem/tools/build_windows.sh [debug|release] [all|check|configure|build|test] [--clean]`.
  Never run cmake or ctest on those presets by hand.
- Run one phase per command (check, configure, build, test) and tell the
  user what happened after each: they cannot see tool output.
- The script limits each phase's time and refuses to start if Wine has
  run away. Never debug the .exe under Wine (winedbg): build and test only.
