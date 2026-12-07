# mystr vs std::string — release

50,000 calls per operation, best of 5 after 4 warm-ups. Every column is a
CMake build of `bindings/cpp/perf/mystr_bench_test.cpp` at release.

**The number is the speedup ratio**: `2.00x` means the winner took half the
time. `tie` is under 3%. `n/a` means the row does not exist at that standard
(`std::format` is C++20). Times in parentheses for clang, mystr/std. MSVC and
MinGW run under Wine, so their absolute times are not comparable to clang's
native arm64 — compare the ratio down a column, not raw ns across.

`write file` is reported `unstable`, not measured: the same binary varied up
to 4x between runs. That is the filesystem, not either library.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.17x (6.1/5.2) | std 1.25x (4.5/3.6) | **mystr** 1.23x | std 1.05x | **mystr** 1.40x | **mystr** 1.24x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.04x (4.5/4.7) | std 1.25x (4.0/3.2) | tie | std 1.20x | **mystr** 1.53x | **mystr** 1.18x |
| new vs `std::string` | std 7.18x (7.9/1.1) | std 6.80x (6.8/1.0) | std 9.59x | std 10.31x | std 3.45x | std 5.20x |
| push_str vs `string()` | std 1.77x (9.4/5.3) | std 1.80x (9.0/5.0) | std 2.65x | std 2.65x | std 2.08x | std 2.76x |
| fmt (vsnprintf) vs `snprintf` | std 1.11x (75.4/67.8) | std 1.11x (75.1/67.5) | std 1.47x | std 1.52x | std 1.94x | std 2.16x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.37x (73.8/31.2) | n/a | std 1.07x | n/a | std 1.09x |
| concat vs `to_string` | std 1.71x (74.7/43.6) | std 5.44x (74.5/13.7) | std 3.37x | std 3.50x | std 2.94x | std 5.50x |
| eq vs `==` | **mystr** 1.14x (2.2/2.5) | **mystr** 1.14x (2.2/2.5) | std 1.34x | std 1.18x | std 1.09x | std 1.10x |
| cmp vs `compare` | **mystr** 1.14x (2.2/2.5) | **mystr** 1.09x (2.2/2.4) | std 1.09x | std 1.05x | **mystr** 1.29x | tie |
| hash (miss) | std 4.22x (9.7/2.3) | std 4.30x (9.9/2.3) | std 4.51x | std 4.67x | std 1.86x | std 3.11x |
| **hash cached (hit)** | **mystr** 5.00x (0.4/2.0) | **mystr** 5.00x (0.4/2.0) | **mystr** 2.19x | **mystr** 1.84x | **mystr** 1.76x | **mystr** 1.81x |
| sort vs `std::sort` | tie | tie | std 1.40x | std 1.22x | std 1.20x | **mystr** 1.04x |
| intern vs `std::set` | tie | tie | std 1.76x | std 1.53x | std 1.41x | std 1.46x |
| read file vs `std::string` | std 2.48x (1.156e+05/4.659e+04) | std 2.66x (1.240e+05/4.668e+04) | std 1.17x | std 1.19x | std 1.22x | std 1.08x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 2.47x (16.8/6.8) | std 2.52x (14.6/5.8) | **mystr** 1.23x | **mystr** 1.23x | std 1.07x | std 1.11x |
| builder (reserved) vs `+=` (reserved) | std 2.47x (11.1/4.5) | std 2.23x (9.6/4.3) | std 1.14x | std 1.15x | std 1.10x | std 1.19x |
| new vs `std::string` | **mystr** 1.94x (15.0/29.1) | **mystr** 2.52x (12.8/32.3) | **mystr** 1.22x | **mystr** 1.16x | std 1.63x | std 1.64x |
| push_str vs `string()` | **mystr** 2.03x (17.3/35.2) | **mystr** 2.48x (16.5/41.0) | **mystr** 1.19x | **mystr** 1.21x | std 1.35x | std 1.45x |
| fmt (vsnprintf) vs `snprintf` | std 1.10x (74.3/67.3) | std 1.12x (73.9/66.2) | std 1.42x | std 1.46x | std 1.97x | std 2.15x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.36x (73.7/31.2) | n/a | tie | n/a | std 1.07x |
| concat vs `to_string` | std 1.67x (74.5/44.7) | std 5.40x (74.0/13.7) | std 3.40x | std 3.56x | std 2.79x | std 5.41x |
| eq vs `==` | **mystr** 1.20x (2.0/2.4) | **mystr** 1.15x (2.0/2.3) | std 1.45x | std 1.28x | std 1.07x | std 1.09x |
| cmp vs `compare` | **mystr** 1.20x (2.0/2.4) | **mystr** 1.15x (2.0/2.3) | std 1.19x | std 1.19x | tie | **mystr** 1.05x |
| hash (miss) | std 1.90x (58.5/30.8) | std 1.72x (58.7/34.1) | **mystr** 1.27x | **mystr** 1.25x | std 2.67x | std 2.79x |
| **hash cached (hit)** | **mystr** 4.88x (0.8/3.9) | **mystr** 4.75x (0.8/3.8) | **mystr** 26.00x | **mystr** 25.69x | **mystr** 4.59x | **mystr** 4.81x |
| sort vs `std::sort` | **mystr** 1.34x (62.5/83.9) | **mystr** 1.48x (62.4/92.2) | std 1.18x | std 1.07x | std 1.33x | std 1.20x |
| intern vs `std::set` | std 1.92x (257.6/134.3) | std 1.97x (256.6/130.5) | std 2.49x | std 2.45x | std 2.58x | std 2.44x |
| read file vs `std::string` | std 2.41x (1.172e+05/4.859e+04) | std 2.22x (1.025e+05/4.624e+04) | std 1.16x | std 1.16x | std 1.12x | std 1.17x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
