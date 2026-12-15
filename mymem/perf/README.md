# mystr benchmarks

Reports, each from its own program. File names are short on purpose:
`c_` is the C API (`mystr_*`) against `std::string`, `str_` is the C++
class (`mystr::Str`), and the suffix is the machine or toolchain.

- [c_mac.md](c_mac.md) — the C API against `std::string`, from
  `mystr/bindings/cpp/perf/mystr_bench_test.cpp` (target `mystr_bench_test`).
  Mac clang, C++23, median of five runs.
- [c_wine64.md](c_wine64.md) and [c_wine8.md](c_wine8.md) — the same rows
  against **MSVC's** `std::string` (real cl 19.52 under Wine, no clang-cl),
  C++23, median of five runs, one page per piece size because MSVC's SSO is
  15 bytes. Build tree `build/msvc-wine-release`.
- [c_msvc.md](c_msvc.md) and [c_clangcli.md](c_clangcli.md) — the full table
  on native Windows, MSVC and clang-cl, C++23, median of five runs.
- [map_mac.md](map_mac.md) — `mystr_map` against
  `std::unordered_map<std::string, uint64_t>`, native clang on the Mac,
  Release, C++23, median of five runs; the map rows live in
  `mystr/bindings/cpp/perf/mystr_bench_test.cpp` (`--only "map "`).
- [str_class.md](str_class.md) — `mystr::Str` against `std::string` (the
  `[Str]` rows plus the shakespeare split rows), clang-cl and MSVC as
  columns, losses first, from `str_vs_std_bench` (same harness, its own
  program, pinned to core 2), written by `two_toolchain_page.py`.
- [str_mac.md](str_mac.md) — `mystr::Str` against `std::string` on the Mac
  (the `[Str]` and shakespeare rows), from `str_vs_std_bench`, Mac clang,
  C++23, median of five runs, written by `str_page.py`.
- [c_gcc_mac.md](c_gcc_mac.md) and [str_gcc_mac.md](str_gcc_mac.md) — the
  same two pages for Homebrew GCC 16 (libstdc++) on the Mac, build tree
  `build/gcc16-Release-bench`.
- [c_gcc_linux.md](c_gcc_linux.md) and [str_gcc_linux.md](str_gcc_linux.md)
  — GCC on Ubuntu x86-64 (libstdc++), made by the CI's Linux Release job on a
  GitHub Actions runner: a shared VM, so noisier than the pages above. Every
  Release job in `.github/workflows/tests.yml` makes its pages as the
  artifact `perf-<toolchain>`; `perf-ab.yml` times one change there (A/B).

Each page has a 64-byte table first, then an 8-byte one, each sorted worst
first, and lists the rows that are not yet a clear win and why. The two MSVC
Wine pages split that: 64-byte pieces on one, 8-byte on the other. The harness
header in each program spells out the five rules that keep each row
like-for-like.

To rerun:

    build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test --checks
    build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test

The MSVC Windows pages:

    build/msvc-wine-release/mystr/bindings/cpp/mystr_bench_test.exe --checks
    build/msvc-wine-release/mystr/bindings/cpp/mystr_bench_test.exe

run under Wine (`$HOME/wine-install/bin/wine`), five times.
