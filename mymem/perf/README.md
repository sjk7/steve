# mystr benchmarks

Reports, each from its own program:

- [mystr_vs_std_string_mac_macros.md](mystr_vs_std_string_mac_macros.md) —
  mystr against `std::string`, from `bindings/cpp/perf/mystr_bench_test.cpp`
  (target `mystr_bench_test`). Mac clang, C++23, median of five runs.
- [mystr_vs_std_string_msvc_wine_64.md](mystr_vs_std_string_msvc_wine_64.md)
  and
  [mystr_vs_std_string_msvc_wine_8.md](mystr_vs_std_string_msvc_wine_8.md)
  — the same rows against **MSVC's** `std::string` (real cl 19.52 under
  Wine, no clang-cl), C++23, median of five runs, one page per piece size
  because MSVC's SSO is 15 bytes. Build tree `build/msvc-wine-release`.
- [mystr_vs_rapidstring_mac_macros.md](mystr_vs_rapidstring_mac_macros.md) —
  mystr against the rapidstring C library, from the separate, opt-in program
  `perf/rapidstring/rapidstring_bench.c` (target `rapidstring_bench`).
  Median of three runs.

Each page has a 64-byte table first, then an 8-byte one, each sorted worst
first, and lists the rows that are not yet a clear win and why. The two MSVC
pages split that: 64-byte pieces on one, 8-byte on the other. The harness
header in each program spells out the five rules that keep each row
like-for-like.

To rerun:

    build/bench-clang-release-23/bindings/cpp/mystr_bench_test --checks
    build/bench-clang-release-23/bindings/cpp/mystr_bench_test
    build/release/perf/rapidstring/rapidstring_bench

The MSVC Windows pages:

    build/msvc-wine-release/bindings/cpp/mystr_bench_test.exe --checks
    build/msvc-wine-release/bindings/cpp/mystr_bench_test.exe

run under Wine (`$HOME/wine-install/bin/wine`), five times.
