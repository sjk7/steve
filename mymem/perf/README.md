# mystr vs std::string benchmarks

See also [mystr_vs_rapidstring_release.md](mystr_vs_rapidstring_release.md):
mystr against the rapidstring C library, from the separate, opt-in program
`perf/rapidstring/rapidstring_bench.c`.

Two files, because the two builds answer different questions:

- [mystr_vs_std_string_release.md](mystr_vs_std_string_release.md) — what the
  library does when the optimiser is on. This is the performance that ships.
- [mystr_vs_std_string_debug.md](mystr_vs_std_string_debug.md) — what it does
  when it is not. Debug matters because it is where bugs are actually found,
  and these numbers show that the same rows stay in the same order: a session
  stepped through in a debugger is the same shape of program the release build
  runs, just slower on both sides.

Both come from `bindings/cpp/perf/mystr_bench_test.cpp`, run on
{clang, MSVC, MinGW} x {C++17, C++23}, with 8-byte (SSO) and 64-byte (heap)
pieces.

Each page states its build next to every table, lists the rows std still
wins and why, and spells out the five rules that keep each row
like-for-like.

To regenerate (five runs of each configuration, median taken):

    .claude/skills/benchmark-toolchains/scripts/bench.sh --release clang 20 out.txt
    .claude/skills/benchmark-toolchains/scripts/gen_tables.py --build release <dir of outputs>
    .claude/skills/benchmark-toolchains/scripts/md_to_html.py perf/X.md perf/X.html --title "..."
