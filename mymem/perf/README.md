# mystr benchmarks

Two reports, each from its own program:

- [mystr_vs_std_string_mac_macros.md](mystr_vs_std_string_mac_macros.md) —
  mystr against `std::string`, from `bindings/cpp/perf/mystr_bench_test.cpp`
  (target `mystr_bench_test`). Mac clang, C++23, median of five runs.
- [mystr_vs_rapidstring_mac_macros.md](mystr_vs_rapidstring_mac_macros.md) —
  mystr against the rapidstring C library, from the separate, opt-in program
  `perf/rapidstring/rapidstring_bench.c` (target `rapidstring_bench`).
  Median of three runs.

Each page has a 64-byte table first, then an 8-byte one, each sorted worst
first, and lists the rows that are not yet a clear win and why. The harness
header in each program spells out the five rules that keep each row
like-for-like.

To rerun:

    build/bench-clang-release-23/bindings/cpp/mystr_bench_test --checks
    build/bench-clang-release-23/bindings/cpp/mystr_bench_test
    build/release/perf/rapidstring/rapidstring_bench
