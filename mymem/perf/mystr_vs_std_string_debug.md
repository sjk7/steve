# mystr vs std::string — debug

50,000 calls per operation, best of 5 after 4 warm-ups. Both sides are
unoptimised: a Debug library and a harness built to match
(`-DMYMEM_BENCH_UNOPTIMISED=ON`).

**The number is the speedup ratio**: `2.00x` means the winner took half the
time. `tie` is under 3%. Times in parentheses for clang, mystr/std. MSVC and
MinGW run under Wine and are not comparable to clang's native arm64.

`write file` is reported `unstable`, not measured: it varied up to 4x between
runs.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.38x (19.8/14.3) | std 1.46x (19.7/13.5) | std 1.80x | std 11.26x | **mystr** 2.86x | **mystr** 2.77x |
| builder (reserved) vs `+=` (reserved) | std 1.46x (19.4/13.3) | std 1.40x (18.6/13.3) | std 1.91x | std 1.86x | **mystr** 3.39x | **mystr** 3.00x |
| new vs `std::string` | std 2.15x (23.4/10.9) | std 2.13x (22.4/10.5) | **mystr** 8.79x | **mystr** 9.19x | **mystr** 1.61x | **mystr** 1.57x |
| push_str vs `string()` | tie | tie | **mystr** 8.06x | **mystr** 9.10x | **mystr** 1.96x | **mystr** 1.79x |
| fmt (vsnprintf) vs `snprintf` | std 1.28x (106.3/83.3) | std 1.32x (108.8/82.4) | **mystr** 1.30x | **mystr** 1.30x | **mystr** 1.04x | std 1.09x |
| fmt (vsnprintf) vs `std::format` | n/a | **mystr** 7.15x (103.9/742.7) | n/a | **mystr** 3.15x | n/a | **mystr** 3.84x |
| concat vs `to_string` | **mystr** 1.43x (108.0/154.8) | **mystr** 1.53x (104.3/159.6) | **mystr** 1.66x | **mystr** 1.78x | **mystr** 4.14x | **mystr** 3.72x |
| eq vs `==` | **mystr** 3.12x (5.6/17.5) | **mystr** 3.53x (4.9/17.3) | **mystr** 2.81x | **mystr** 2.77x | **mystr** 5.59x | **mystr** 4.96x |
| cmp vs `compare` | **mystr** 5.28x (5.3/28.0) | **mystr** 5.38x (4.8/25.8) | **mystr** 2.73x | **mystr** 2.72x | **mystr** 4.59x | **mystr** 4.21x |
| hash (miss) | std 1.96x (56.6/28.9) | std 1.77x (50.9/28.7) | **mystr** 7.14x | **mystr** 6.56x | **mystr** 1.25x | **mystr** 1.20x |
| **hash cached (hit)** | **mystr** 9.13x (3.1/28.3) | **mystr** 8.84x (3.1/27.4) | **mystr** 6.17x | **mystr** 6.40x | **mystr** 3.36x | **mystr** 3.16x |
| sort vs `std::sort` | **mystr** 4.26x (132.3/564.0) | **mystr** 5.45x (125.1/681.4) | **mystr** 5.18x | **mystr** 5.87x | **mystr** 4.01x | **mystr** 4.72x |
| intern vs `std::set` | std 1.18x (788.0/667.8) | std 1.20x (791.1/657.8) | std 1.05x | **mystr** 1.06x | **mystr** 1.89x | **mystr** 1.95x |
| read file vs `std::string` | std 2.15x (1.031e+05/4.790e+04) | std 2.28x (1.110e+05/4.872e+04) | std 1.04x | std 1.14x | std 1.13x | std 1.11x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.68x (25.0/14.9) | std 1.76x (26.1/14.8) | std 1.07x | tie | **mystr** 1.82x | **mystr** 1.78x |
| builder (reserved) vs `+=` (reserved) | std 1.54x (19.7/12.8) | std 1.56x (20.3/13.0) | std 1.31x | std 1.23x | **mystr** 2.46x | **mystr** 2.09x |
| new vs `std::string` | **mystr** 1.47x (33.7/49.7) | **mystr** 1.59x (31.3/49.8) | **mystr** 9.95x | **mystr** 9.98x | **mystr** 1.33x | **mystr** 1.22x |
| push_str vs `string()` | **mystr** 1.73x (35.7/61.9) | **mystr** 1.68x (36.5/61.3) | **mystr** 9.02x | **mystr** 9.35x | **mystr** 1.31x | **mystr** 1.44x |
| fmt (vsnprintf) vs `snprintf` | std 1.29x (104.9/81.4) | std 1.60x (134.2/83.8) | **mystr** 1.30x | **mystr** 1.30x | tie | std 1.05x |
| fmt (vsnprintf) vs `std::format` | n/a | **mystr** 7.05x (105.2/741.9) | n/a | **mystr** 2.81x | n/a | **mystr** 3.62x |
| concat vs `to_string` | **mystr** 1.45x (104.3/151.4) | **mystr** 1.44x (107.1/154.2) | **mystr** 1.57x | **mystr** 1.73x | **mystr** 3.97x | **mystr** 3.39x |
| eq vs `==` | **mystr** 2.82x (5.6/15.8) | **mystr** 2.75x (5.7/15.7) | **mystr** 3.25x | **mystr** 3.24x | **mystr** 5.46x | **mystr** 4.86x |
| cmp vs `compare` | **mystr** 4.50x (5.6/25.2) | **mystr** 4.00x (6.3/25.2) | **mystr** 3.20x | **mystr** 3.17x | **mystr** 4.63x | **mystr** 4.15x |
| hash (miss) | std 3.56x (338.2/94.9) | std 3.63x (339.7/93.5) | **mystr** 3.45x | **mystr** 3.39x | std 1.88x | std 2.08x |
| **hash cached (hit)** | **mystr** 16.03x (3.2/51.3) | **mystr** 15.72x (3.2/50.3) | **mystr** 38.31x | **mystr** 39.17x | **mystr** 4.26x | **mystr** 4.01x |
| sort vs `std::sort` | **mystr** 3.52x (143.3/504.3) | **mystr** 4.68x (131.9/617.8) | **mystr** 5.03x | **mystr** 5.88x | **mystr** 2.91x | **mystr** 3.40x |
| intern vs `std::set` | std 2.04x (1410.8/691.3) | std 2.08x (1435.8/689.3) | std 1.22x | std 1.07x | **mystr** 1.18x | **mystr** 1.15x |
| read file vs `std::string` | std 2.09x (1.032e+05/4.932e+04) | std 2.09x (1.104e+05/5.278e+04) | std 1.06x | std 1.27x | std 1.19x | std 1.26x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
