# mystr vs std::string — release

**Generated 2026-12-07 05:42:15 GMT to 2026-12-07 05:44:00 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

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
  it per call. A fresh `mmap` hands back pages that have never been touched,
  so every byte `fread` writes faults; `malloc` recycles a 1 MiB block that
  stays faulted in, so the old row compared the one faulting path against one
  that does not and lost 2.3x to that alone.

Remaining losses are the 8-byte SSO rows: a `std::string` of 8 bytes copies
into its own inline buffer and never allocates, so `new` costs it ~2 ns while
any arena must do bookkeeping. At 64 bytes, where both sides allocate, `new`
and `push_str` are wins.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | tie~ | std 1.25x~ (4.5/3.6) | **mystr** 1.14x~ | std 1.04x~ | **mystr** 1.30x~ | **mystr** 1.28x |
| builder (reserved) vs `+=` (reserved) | tie~ | std 1.25x~ (4.0/3.2) | std 1.03x~ | std 1.33x~ | **mystr** 1.17x~ | **mystr** 1.25x |
| new vs `std::string` | std 2.70x~ (5.4/2.0) | std 2.45x~ (4.9/2.0) | std 1.22x~ | std 1.35x~ | tie | std 1.09x |
| push_str vs `string()` | std 1.20x~ (7.1/5.9) | std 1.17x~ (7.0/6.0) | std 1.10x | std 1.19x~ | std 1.05x~ | std 1.12x~ |
| fmt (vsnprintf) vs `snprintf` | std 1.14x~ (76.7/67.3) | std 1.12x~ (73.8/65.6) | std 1.47x~ | std 1.42x~ | std 1.82x~ | std 2.04x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.39x (75.4/31.6) | n/a | tie | n/a | std 1.08x |
| concat vs `to_string` | std 1.24x (75.6/60.8) | std 1.21x (73.8/60.8) | std 1.53x | std 1.52x | std 2.23x~ | std 2.30x |
| eq vs `==` | **mystr** 1.14x (2.2/2.5) | **mystr** 1.25x (2.0/2.5) | std 1.31x | std 1.25x | std 1.09x | std 1.07x |
| cmp vs `compare` | **mystr** 1.09x (2.3/2.5) | **mystr** 1.09x (2.2/2.4) | std 1.06x | std 1.09x | tie | **mystr** 1.05x |
| hash (miss) | std 1.97x~ (6.7/3.4) | std 1.94x (6.6/3.4) | std 1.19x~ | std 1.35x | std 1.09x~ | std 1.19x |
| **hash cached (hit)** | **mystr** 5.25x~ (0.4/2.1) | **mystr** 5.00x (0.4/2.0) | **mystr** 1.67x | **mystr** 8.14x | std 1.07x | std 1.07x |
| sort (qsort) vs `std::sort` | **mystr** 1.03x~ (49.8/51.4) | tie | std 1.39x~ | std 1.51x~ | std 1.39x~ | **mystr** 1.04x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.03x~ (49.6/51.2) | tie | std 1.17x | tie~ | **mystr** 1.07x | **mystr** 1.18x |
| intern vs `std::set` | tie~ | tie | std 1.80x | std 1.52x | std 1.33x | std 1.34x |
| read file vs `std::string` | tie~ | **mystr** 1.07x (4.402e+04/4.731e+04) | **mystr** 2.80x | **mystr** 2.79x~ | **mystr** 3.05x~ | **mystr** 2.91x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 2.20x~ (15.2/6.9) | std 2.24x~ (13.2/5.9) | **mystr** 1.25x~ | **mystr** 1.19x~ | std 1.04x~ | std 1.12x |
| builder (reserved) vs `+=` (reserved) | std 2.33x~ (10.7/4.6) | std 2.52x~ (10.1/4.0) | std 1.06x~ | std 1.20x | std 1.15x~ | std 1.22x |
| new vs `std::string` | **mystr** 1.95x (12.9/25.1) | **mystr** 1.98x (12.6/25.0) | **mystr** 1.69x~ | **mystr** 1.69x~ | std 1.22x | std 1.23x |
| push_str vs `string()` | **mystr** 1.77x~ (16.9/29.9) | **mystr** 1.82x (16.4/29.9) | **mystr** 1.65x~ | **mystr** 1.65x~ | std 1.11x | std 1.13x |
| fmt (vsnprintf) vs `snprintf` | std 1.14x~ (76.6/67.4) | std 1.12x (73.8/65.9) | std 1.49x | std 1.44x~ | std 1.99x | std 2.09x |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.33x (74.0/31.7) | n/a | std 1.03x~ | n/a | std 1.10x |
| concat vs `to_string` | std 1.24x (75.6/60.9) | std 1.21x (73.9/61.1) | std 1.53x | std 1.54x | std 2.31x~ | std 2.28x |
| eq vs `==` | **mystr** 1.15x (2.0/2.3) | **mystr** 1.15x (2.0/2.3) | std 1.48x | std 1.39x~ | std 1.09x | std 1.09x |
| cmp vs `compare` | **mystr** 1.15x (2.0/2.3) | **mystr** 1.15x (2.0/2.3) | std 1.31x | std 1.27x~ | tie | **mystr** 1.05x |
| hash (miss) | tie | tie | **mystr** 1.96x | **mystr** 1.96x~ | std 1.26x | std 1.30x |
| **hash cached (hit)** | **mystr** 4.75x (0.8/3.8) | **mystr** 4.75x (0.8/3.8) | **mystr** 18.73x | **mystr** 62.18x~ | **mystr** 2.39x~ | **mystr** 2.33x |
| sort (qsort) vs `std::sort` | **mystr** 1.32x (63.5/84.1) | **mystr** 1.31x (62.2/81.3) | std 1.21x~ | std 1.24x~ | std 1.30x~ | std 1.27x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.28x (66.1/84.3) | **mystr** 1.26x (66.8/83.9) | std 1.05x | **mystr** 1.21x~ | std 1.15x | std 1.20x |
| intern vs `std::set` | std 1.32x (166.8/126.4) | std 1.28x (162.4/127.2) | std 1.75x | std 1.65x~ | std 1.78x | std 1.75x |
| read file vs `std::string` | **mystr** 1.06x~ (4.529e+04/4.790e+04) | **mystr** 1.06x (4.442e+04/4.692e+04) | **mystr** 2.87x~ | **mystr** 2.81x | **mystr** 2.87x | **mystr** 2.83x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
