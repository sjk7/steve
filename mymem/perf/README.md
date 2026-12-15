# mystr benchmarks

Reports, each from its own program. File names are short on purpose:
`c_` is the C API (`mystr_*`) against `std::string`, `str_` is the C++
class (`mystr::Str`), and the suffix is the machine or toolchain.

- [c_mac.md](c_mac.md) — the C API against `std::string`, from
  `bindings/cpp/perf/mystr_bench_test.cpp` (target `mystr_bench_test`).
  Mac clang, C++23, median of five runs.
- [c_wine64.md](c_wine64.md) and [c_wine8.md](c_wine8.md) — the same rows
  against **MSVC's** `std::string` (real cl 19.52 under Wine, no clang-cl),
  C++23, median of five runs, one page per piece size because MSVC's SSO is
  15 bytes. Build tree `build/msvc-wine-release`.
- [c_msvc.md](c_msvc.md) and [c_clangcli.md](c_clangcli.md) — the full table
  on native Windows, MSVC and clang-cl, C++23, median of five runs.
- [str_class.md](str_class.md) — `mystr::Str` against `std::string` (the
  `[Str]` rows plus the shakespeare split rows), clang-cl and MSVC as
  columns, losses first, from `str_vs_std_bench` (same harness, its own
  program, pinned to core 2), written by `two_toolchain_page.py`.
- [str_mac.md](str_mac.md) — `mystr::Str` against `std::string` on the Mac
  (the `[Str]` and shakespeare rows), from `str_vs_std_bench`, Mac clang,
  C++23, median of five runs, written by `str_page.py`.
- [rapid_mac.md](rapid_mac.md) — mystr against the rapidstring C library,
  from the separate, opt-in program `perf/rapidstring/rapidstring_bench.c`
  (target `rapidstring_bench`). Median of three runs.

Each page has a 64-byte table first, then an 8-byte one, each sorted worst
first, and lists the rows that are not yet a clear win and why. The two MSVC
Wine pages split that: 64-byte pieces on one, 8-byte on the other. The harness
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
