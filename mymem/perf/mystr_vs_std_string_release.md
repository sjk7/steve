# mystr vs std::string — release

**Generated 2026-12-07 06:08:33 GMT to 2026-12-07 06:10:40 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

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
- `read file` clears one arena between reads instead of making and destroying
  it per call. A fresh `mmap` hands back pages never touched, so every byte
  `fread` writes faults; `malloc` recycles a 1 MiB block that stays faulted
  in, so the old row compared a faulting path against one that does not and
  lost 2.3x to that alone.

Two API notes, both from measuring rather than guessing:

- `mystr_new_exact` stores `n` bytes without scanning them for a NUL. Use it
  when the length is already the whole string (a `std::string`'s size, a slice
  just measured). It is what makes `new` competitive at 8 bytes: the scan it
  skips was 2.05 ns of a 3.95 ns call.
- The builder's `add` is still an out-of-line call. Inlining it measured 3.57
  -> 2.69 ns per append, but it needs `MyStrBuilder` (and, for the copy,
  `MyArena`) published in the public headers, which is an ABI change. Left
  alone deliberately; the 8-byte builder rows are the cost of that.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | tie~ | std 1.24x~ (4.6/3.7) | std 1.07x~ | std 1.20x~ | **mystr** 1.16x~ | **mystr** 1.22x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.07x~ (4.0/4.3) | std 1.24x~ (4.1/3.3) | std 1.19x~ | std 1.60x~ | **mystr** 1.28x | **mystr** 1.23x |
| new vs `std::string` | std 2.10x~ (4.2/2.0) | std 2.45x~ (4.9/2.0) | **mystr** 1.16x | **mystr** 1.08x | **mystr** 1.48x | **mystr** 1.30x |
| push_str vs `string()` | **mystr** 1.20x~ (4.9/5.9) | **mystr** 1.18x~ (5.1/6.0) | **mystr** 1.18x | **mystr** 1.19x~ | **mystr** 1.36x | **mystr** 1.32x |
| fmt (vsnprintf) vs `snprintf` | std 1.12x~ (75.5/67.2) | std 1.14x~ (76.1/66.7) | std 1.43x | std 1.42x | std 1.97x | std 2.11x~ |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.35x (75.3/32.1) | n/a | std 1.06x | n/a | std 1.06x |
| concat vs `to_string` | std 1.22x (75.5/62.1) | std 1.22x (74.2/61.0) | std 1.52x | std 1.57x | std 2.26x | std 2.30x~ |
| eq vs `==` | **mystr** 1.25x (2.0/2.5) | **mystr** 1.09x (2.3/2.5) | std 1.29x | std 1.29x | std 1.09x | std 1.07x~ |
| cmp vs `compare` | **mystr** 1.14x (2.2/2.5) | **mystr** 1.09x~ (2.2/2.4) | tie | std 1.06x | **mystr** 1.05x | **mystr** 1.07x~ |
| hash (miss) | std 1.50x (5.1/3.4) | std 1.53x (5.2/3.4) | **mystr** 1.06x~ | std 1.08x | **mystr** 1.18x~ | **mystr** 1.10x~ |
| **hash cached (hit)** | **mystr** 5.00x (0.4/2.0) | **mystr** 5.00x (0.4/2.0) | **mystr** 1.67x~ | **mystr** 8.10x | std 1.07x | std 1.07x |
| sort (qsort) vs `std::sort` | **mystr** 1.06x~ (48.6/51.3) | **mystr** 1.04x (48.1/50.2) | std 1.33x~ | std 1.12x~ | **mystr** 1.04x~ | **mystr** 1.13x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.06x (48.2/51.1) | **mystr** 1.05x (48.0/50.2) | std 1.13x | **mystr** 1.05x | **mystr** 1.17x | **mystr** 1.22x |
| intern vs `std::set` | std 1.04x (112.4/108.1) | tie | std 1.74x | std 1.56x | std 1.46x | std 1.40x |
| read file vs `std::string` | **mystr** 1.04x (4.530e+04/4.728e+04) | **mystr** 1.08x (4.381e+04/4.754e+04) | **mystr** 2.80x | **mystr** 2.91x | **mystr** 2.90x | **mystr** 2.95x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 2.08x~ (13.5/6.5) | std 2.24x~ (13.2/5.9) | **mystr** 1.17x | **mystr** 1.18x~ | std 1.09x~ | std 1.12x~ |
| builder (reserved) vs `+=` (reserved) | std 2.24x~ (10.1/4.5) | std 2.50x~ (10.0/4.0) | std 1.15x | std 1.19x | std 1.16x | std 1.23x |
| new vs `std::string` | **mystr** 2.40x (10.5/25.2) | **mystr** 2.47x~ (10.3/25.4) | **mystr** 2.06x | **mystr** 2.04x | **mystr** 1.82x | **mystr** 1.77x |
| push_str vs `string()` | **mystr** 2.23x~ (13.4/29.9) | **mystr** 2.32x (13.0/30.2) | **mystr** 1.87x | **mystr** 1.80x | **mystr** 1.48x | **mystr** 1.47x |
| fmt (vsnprintf) vs `snprintf` | std 1.15x (75.3/65.6) | std 1.11x (74.0/66.7) | std 1.45x | std 1.47x | std 1.89x | std 2.08x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.32x (74.0/31.9) | n/a | std 1.06x~ | n/a | std 1.08x |
| concat vs `to_string` | std 1.22x (75.5/61.7) | std 1.21x (74.0/61.0) | std 1.53x | std 1.57x | std 2.24x | std 2.28x~ |
| eq vs `==` | **mystr** 1.20x (2.0/2.4) | **mystr** 1.20x (2.0/2.4) | std 1.45x | std 1.36x | tie | std 1.07x~ |
| cmp vs `compare` | **mystr** 1.15x (2.0/2.3) | **mystr** 1.15x (2.0/2.3) | std 1.31x | std 1.31x | **mystr** 1.05x | **mystr** 1.07x~ |
| hash (miss) | **mystr** 1.15x (24.4/28.0) | **mystr** 1.15x (24.3/27.9) | **mystr** 2.38x | **mystr** 2.39x | **mystr** 1.28x | **mystr** 1.26x |
| **hash cached (hit)** | **mystr** 4.88x (0.8/3.9) | **mystr** 4.88x (0.8/3.9) | **mystr** 18.73x | **mystr** 61.91x | **mystr** 2.36x | **mystr** 2.36x |
| sort (qsort) vs `std::sort` | **mystr** 1.39x (60.2/83.5) | **mystr** 1.36x (60.0/81.8) | std 1.11x~ | tie~ | tie~ | tie~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.32x (63.6/83.8) | **mystr** 1.27x~ (64.0/81.6) | tie | **mystr** 1.20x | **mystr** 1.09x~ | **mystr** 1.03x |
| intern vs `std::set` | std 1.24x (166.9/134.4) | std 1.24x (163.5/132.0) | std 1.70x | std 1.72x | std 1.86x | std 1.80x |
| read file vs `std::string` | **mystr** 1.06x (4.456e+04/4.734e+04) | **mystr** 1.06x (4.444e+04/4.701e+04) | **mystr** 2.90x | **mystr** 2.71x | **mystr** 3.07x~ | **mystr** 2.53x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
