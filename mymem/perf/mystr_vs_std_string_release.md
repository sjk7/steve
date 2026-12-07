# mystr vs std::string — release

**Generated 2026-12-07 05:31:52 GMT to 2026-12-07 05:33:23 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, best of 5 timed runs after 4 warm-ups, in each of
5 process runs per configuration; the table shows the median. Times in
parentheses for clang, mystr/std.

**The number is the speedup ratio.** `2.00x` means the winner took half the
time. `tie` is under 3%. A `~` marks a ratio whose two sides moved more than
15% between runs, so treat the direction as indicative and the size as not.
MSVC and MinGW run under Wine: compare the ratio down a column, never raw ns
across columns.

`write file` is reported `unstable`, not measured: the same binary varied up
to 4x between runs. That is the filesystem, not either library.

Rows are like-for-like, which took some fixing:

- `new` and `push_str` keep every string alive on **both** sides. A
  `std::string` made and destroyed per iteration allocates nothing at all at
  8 bytes, so comparing it against an arena retaining 20,000 strings read as a
  7x loss that was not one.
- `concat` formats on both sides. The mystr side has no concat primitive -
  `mystr_fmt` is `vsnprintf` - so pairing it with `"item " + to_string(...)`
  compared formatting against concatenation.
- `sort` has two rows: `qsort`, which is what a C caller has, and
  `std::sort` with `mystr_cmp` on both sides, which isolates the strings from
  qsort's function-pointer indirection.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | tie~ | std 1.24x~ (4.6/3.7) | **mystr** 1.20x~ | tie~ | **mystr** 1.30x | **mystr** 1.26x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.05x~ (4.0/4.2) | std 1.34x~ (4.3/3.2) | **mystr** 1.08x~ | std 1.33x~ | **mystr** 1.15x | **mystr** 1.21x |
| new vs `std::string` | std 2.60x~ (5.2/2.0) | std 2.50x~ (5.0/2.0) | std 1.20x | std 1.39x | tie~ | std 1.17x |
| push_str vs `string()` | std 1.19x~ (7.0/5.9) | std 1.18x~ (7.1/6.0) | std 1.11x | std 1.22x | std 1.06x~ | std 1.06x |
| fmt (vsnprintf) vs `snprintf` | std 1.10x~ (74.0/67.0) | std 1.16x (76.3/65.7) | std 1.48x | std 1.45x | std 1.95x~ | std 2.16x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.39x (76.1/31.9) | n/a | tie | n/a | std 1.11x |
| concat vs `to_string` | std 1.22x (74.4/61.0) | std 1.23x (75.4/61.3) | std 1.57x | std 1.51x | std 2.27x~ | std 2.22x |
| eq vs `==` | **mystr** 1.14x (2.2/2.5) | **mystr** 1.25x (2.0/2.5) | std 1.25x | std 1.29x | std 1.07x | std 1.03x |
| cmp vs `compare` | **mystr** 1.09x (2.2/2.4) | **mystr** 1.09x (2.2/2.4) | std 1.11x | std 1.09x | std 1.09x | **mystr** 1.05x |
| hash (miss) | std 2.00x (6.6/3.3) | std 2.00x (6.6/3.3) | std 1.15x~ | std 1.39x | std 1.09x | std 1.17x |
| **hash cached (hit)** | **mystr** 4.75x (0.4/1.9) | **mystr** 4.75x (0.4/1.9) | **mystr** 1.76x | **mystr** 8.10x | std 1.07x | std 1.07x |
| sort (qsort) vs `std::sort` | tie | tie | std 1.47x | std 1.16x | std 1.15x~ | std 1.11x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.04x (49.4/51.3) | tie~ | std 1.24x | tie | **mystr** 1.07x~ | **mystr** 1.19x |
| intern vs `std::set` | tie | std 1.05x (111.4/106.1) | std 1.87x | std 1.55x | std 1.35x | std 1.33x |
| read file vs `std::string` | std 2.38x~ (1.123e+05/4.712e+04) | std 2.32x (1.093e+05/4.703e+04) | std 1.13x | std 1.18x | std 1.13x | std 1.21x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 2.03x~ (13.8/6.8) | std 2.27x~ (13.4/5.9) | **mystr** 1.22x~ | **mystr** 1.18x~ | std 1.11x | std 1.10x |
| builder (reserved) vs `+=` (reserved) | std 2.20x~ (10.1/4.6) | std 2.52x~ (10.1/4.0) | std 1.13x~ | std 1.13x~ | std 1.13x | std 1.19x |
| new vs `std::string` | **mystr** 2.02x~ (13.0/26.2) | **mystr** 1.87x~ (13.4/25.1) | **mystr** 1.74x | **mystr** 1.68x | std 1.23x | std 1.22x |
| push_str vs `string()` | **mystr** 1.72x (17.6/30.2) | **mystr** 1.79x (16.8/30.0) | **mystr** 1.73x | **mystr** 1.66x | std 1.10x~ | std 1.13x |
| fmt (vsnprintf) vs `snprintf` | std 1.13x (76.4/67.4) | std 1.15x (75.9/66.1) | std 1.50x | std 1.43x | std 1.92x | std 2.05x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.39x (75.6/31.6) | n/a | std 1.05x | n/a | std 1.11x |
| concat vs `to_string` | std 1.20x (74.7/62.0) | std 1.24x (75.5/61.0) | std 1.54x~ | std 1.56x | std 2.25x~ | std 2.29x |
| eq vs `==` | **mystr** 1.15x~ (2.0/2.3) | **mystr** 1.15x (2.0/2.3) | std 1.48x | std 1.35x | std 1.07x | std 1.05x |
| cmp vs `compare` | **mystr** 1.15x (2.0/2.3) | **mystr** 1.15x (2.0/2.3) | std 1.26x | std 1.31x | std 1.07x | **mystr** 1.04x |
| hash (miss) | tie~ | tie | **mystr** 1.94x~ | **mystr** 1.96x~ | std 1.24x | std 1.26x~ |
| **hash cached (hit)** | **mystr** 5.00x (0.8/4.0) | **mystr** 4.75x~ (0.8/3.8) | **mystr** 18.86x | **mystr** 61.91x | **mystr** 2.33x | **mystr** 2.36x |
| sort (qsort) vs `std::sort` | **mystr** 1.35x~ (64.6/87.2) | **mystr** 1.30x (62.6/81.6) | std 1.22x | tie | std 1.31x~ | std 1.43x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.28x~ (66.8/85.7) | **mystr** 1.23x (66.2/81.3) | tie | **mystr** 1.21x~ | std 1.17x | std 1.15x |
| intern vs `std::set` | std 1.29x (164.6/127.6) | std 1.29x (164.6/127.2) | std 1.77x | std 1.72x | std 1.79x | std 1.83x |
| read file vs `std::string` | std 2.34x (1.106e+05/4.730e+04) | std 2.18x (1.032e+05/4.729e+04) | std 1.07x | std 1.12x | std 1.15x~ | std 1.19x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
