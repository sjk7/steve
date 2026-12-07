# mystr vs std::string benchmarks

Two files, because the two builds answer different questions:

- [mystr_vs_std_string_release.md](mystr_vs_std_string_release.md) — what the
  library does when the optimiser is on. This is the performance that ships.
- [mystr_vs_std_string_debug.md](mystr_vs_std_string_debug.md) — what it does
  when it is not. Debug matters because it is where bugs are actually found,
  and these numbers show that the same rows stay in the same order: a session
  stepped through in a debugger is the same shape of program the release build
  runs, just slower on both sides.

Both come from `bindings/cpp/perf/mystr_bench_test.cpp`, run on
{clang, MSVC, MinGW} x {C++11, C++20}, with 8-byte (SSO) and 64-byte (heap)
pieces.
