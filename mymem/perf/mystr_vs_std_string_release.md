# mystr vs std::string — release

**Generated 2026-12-07 on Darwin arm64: 30 runs, median of 5 per configuration.**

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
| builder vs `+=` | tie | std 1.31x~ (4.7/3.6) | **mystr** 1.12x~ | tie~ | **mystr** 1.32x~ | **mystr** 1.03x~ |
| builder (reserved) vs `+=` (reserved) | tie | std 1.25x (4.0/3.2) | tie~ | std 1.30x~ | **mystr** 1.12x | **mystr** 1.23x |
| new vs `std::string` | std 3.45x (6.9/2.0) | std 3.40x (6.8/2.0) | std 1.30x | std 1.65x~ | std 1.29x~ | std 1.50x~ |
| push_str vs `string()` | std 1.53x (9.0/5.9) | std 1.54x (9.1/5.9) | std 1.23x | std 1.41x~ | std 1.27x | std 1.32x~ |
| fmt (vsnprintf) vs `snprintf` | std 1.12x (73.9/66.1) | std 1.11x (74.1/66.7) | std 1.54x | std 1.47x | std 1.88x | std 2.08x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.30x (74.2/32.2) | n/a | tie | n/a | std 1.11x |
| concat vs `to_string` | std 1.19x (74.3/62.3) | std 1.21x (74.2/61.2) | std 1.59x | std 1.53x | std 2.27x | std 2.26x |
| eq vs `==` | **mystr** 1.25x (2.0/2.5) | **mystr** 1.14x (2.2/2.5) | std 1.15x | std 1.29x | std 1.09x | std 1.07x |
| cmp vs `compare` | **mystr** 1.04x (2.3/2.4) | **mystr** 1.14x (2.2/2.5) | tie | std 1.06x | **mystr** 1.04x | **mystr** 1.05x |
| hash (miss) | std 2.33x (7.7/3.3) | std 2.27x (7.5/3.3) | std 1.29x | std 1.50x | std 1.37x | std 1.43x |
| **hash cached (hit)** | **mystr** 5.00x (0.4/2.0) | **mystr** 4.75x (0.4/1.9) | **mystr** 1.67x | **mystr** 8.10x | std 1.07x | std 1.07x~ |
| sort (qsort) vs `std::sort` | tie | tie | std 1.32x | std 1.19x | std 1.29x~ | tie~ |
| sort (std::sort+cmp) vs `std::sort` | tie | tie | std 1.14x | tie | **mystr** 1.12x | **mystr** 1.14x |
| intern vs `std::set` | tie | std 1.05x (109.9/104.5) | std 1.89x | std 1.54x | std 1.37x | std 1.37x |
| read file vs `std::string` | std 2.40x~ (1.128e+05/4.708e+04) | std 2.37x (1.113e+05/4.695e+04) | std 1.17x | std 1.19x | std 1.20x~ | std 1.20x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 2.00x~ (13.8/6.9) | std 2.28x~ (13.7/6.0) | **mystr** 1.25x~ | **mystr** 1.24x~ | std 1.08x~ | std 1.10x |
| builder (reserved) vs `+=` (reserved) | std 2.17x~ (10.0/4.6) | std 2.56x (10.0/3.9) | std 1.07x~ | std 1.12x | std 1.17x | std 1.20x~ |
| new vs `std::string` | **mystr** 1.87x~ (13.5/25.2) | **mystr** 1.95x (12.9/25.1) | **mystr** 1.68x | **mystr** 1.74x~ | std 1.18x | std 1.21x |
| push_str vs `string()` | **mystr** 1.85x~ (16.4/30.4) | **mystr** 1.83x (16.4/30.0) | **mystr** 1.77x~ | **mystr** 1.63x | std 1.10x | std 1.08x |
| fmt (vsnprintf) vs `snprintf` | std 1.13x (75.5/66.8) | std 1.13x (74.5/65.8) | std 1.53x | std 1.41x | std 1.86x | std 2.10x~ |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.29x (73.9/32.3) | n/a | tie | n/a | std 1.07x |
| concat vs `to_string` | std 1.21x (74.6/61.5) | std 1.18x (73.8/62.6) | std 1.61x | std 1.52x~ | std 2.21x | std 2.32x~ |
| eq vs `==` | **mystr** 1.20x (2.0/2.4) | **mystr** 1.15x (2.0/2.3) | std 1.45x | std 1.41x | std 1.07x | std 1.07x |
| cmp vs `compare` | **mystr** 1.20x~ (2.0/2.4) | **mystr** 1.15x~ (2.0/2.3) | std 1.27x | std 1.31x | **mystr** 1.05x~ | **mystr** 1.09x |
| hash (miss) | std 1.06x~ (29.6/28.0) | tie | **mystr** 1.93x | **mystr** 1.96x~ | std 1.27x~ | std 1.27x |
| **hash cached (hit)** | **mystr** 4.88x (0.8/3.9) | **mystr** 4.88x (0.8/3.9) | **mystr** 19.00x | **mystr** 61.82x | **mystr** 2.48x~ | **mystr** 2.36x |
| sort (qsort) vs `std::sort` | **mystr** 1.33x (63.0/84.1) | **mystr** 1.30x (62.8/81.9) | std 1.20x | **mystr** 1.05x | std 1.41x~ | std 1.29x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.30x~ (65.8/85.6) | **mystr** 1.24x (65.8/81.9) | tie | **mystr** 1.21x | std 1.09x | std 1.16x |
| intern vs `std::set` | std 1.31x (168.5/129.1) | std 1.39x (164.9/118.5) | std 1.82x | std 1.65x | std 1.77x | std 1.87x |
| read file vs `std::string` | std 2.40x (1.150e+05/4.789e+04) | std 2.42x (1.145e+05/4.730e+04) | std 1.13x~ | std 1.21x | std 1.12x~ | std 1.21x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
