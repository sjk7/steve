# mystr vs std::string — release

**Generated 2026-12-07 06:15:50 GMT to 2026-12-07 06:18:04 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, best of 5 timed runs after 4 warm-ups, in each of
5 process runs per configuration; the table shows the median. Times in
parentheses for clang, mystr/std.

**The number is the speedup ratio.** `2.00x` means the winner took half the
time. `tie` is under 3%. A `~` marks a ratio whose two sides moved more than
15% between runs, so treat the direction as indicative and the size as not.
MSVC and MinGW run under Wine: compare the ratio down a column, never raw ns
across columns. Absolute times drift with the machine's thermal state, which
is why the ratios, not the nanoseconds, are the result.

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

API notes, all from measuring rather than guessing:

- `mystr_new_exact` stores `n` bytes without scanning them for a NUL. Use it
  when the length is already the whole string (a `std::string`'s size, a slice
  just measured). It is what makes `new` competitive at 8 bytes: the scan it
  skips was 2.05 ns of a 3.95 ns call.
- `mystr_fmt` formats straight into the arena and then gives back the unused
  tail, instead of formatting into a stack buffer and copying. One pass over
  the bytes fewer; the row went from 1.12x behind to a tie on clang.
- The builder's `add` is still an out-of-line call. Inlining it measured 3.57
  -> 2.69 ns per append, but it needs `MyStrBuilder` and `MyArena` published
  in the public headers, which is an ABI change. Left alone deliberately; the
  8-byte builder rows on clang and MSVC are the cost of that.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 1.04x (6.9/7.2) | std 1.23x~ (6.9/5.6) | std 1.10x~ | std 1.22x | **mystr** 1.29x~ | **mystr** 1.26x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.05x (6.4/6.7) | std 1.25x~ (6.4/5.1) | std 1.26x~ | std 1.65x | **mystr** 1.16x | **mystr** 1.24x |
| new vs `std::string` | std 1.97x~ (6.3/3.2) | std 2.00x~ (6.4/3.2) | **mystr** 1.19x | **mystr** 1.09x | **mystr** 1.49x | **mystr** 1.32x |
| push_str vs `string()` | **mystr** 1.25x (7.6/9.5) | **mystr** 1.22x~ (7.8/9.5) | **mystr** 1.16x | **mystr** 1.16x | **mystr** 1.37x | **mystr** 1.32x |
| fmt (vsnprintf) vs `snprintf` | std 1.03x (109.5/105.9) | tie | std 1.43x | std 1.38x | std 1.66x~ | std 1.85x~ |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.18x (111.3/51.0) | n/a | std 1.03x | n/a | tie |
| concat vs `to_string` | std 1.14x (110.8/97.5) | std 1.13x (110.1/97.7) | std 1.51x | std 1.49x | std 1.97x~ | std 2.01x |
| eq vs `==` | **mystr** 1.29x (3.1/4.0) | **mystr** 1.11x (3.6/4.0) | std 1.26x | std 1.26x | std 1.10x~ | std 1.08x |
| cmp vs `compare` | **mystr** 1.08x (3.6/3.9) | **mystr** 1.08x (3.6/3.9) | std 1.05x | std 1.05x | **mystr** 1.06x~ | **mystr** 1.06x |
| hash (miss) | std 1.44x (7.8/5.4) | std 1.46x (7.9/5.4) | **mystr** 1.06x | std 1.07x | **mystr** 1.19x | **mystr** 1.10x |
| **hash cached (hit)** | **mystr** 5.50x (0.6/3.3) | **mystr** 5.50x (0.6/3.3) | **mystr** 1.68x | **mystr** 8.03x | std 1.06x | std 1.06x |
| sort (qsort) vs `std::sort` | **mystr** 1.07x (77.4/82.6) | **mystr** 1.04x (77.4/80.4) | std 1.33x~ | std 1.19x~ | **mystr** 1.04x~ | **mystr** 1.07x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.06x (77.2/81.9) | **mystr** 1.05x (76.8/80.7) | std 1.12x | **mystr** 1.07x | **mystr** 1.15x~ | **mystr** 1.21x |
| intern vs `std::set` | tie | tie | std 1.75x | std 1.55x~ | std 1.45x~ | std 1.39x |
| read file vs `std::string` | **mystr** 1.08x (7.052e+04/7.619e+04) | **mystr** 1.05x (7.176e+04/7.544e+04) | **mystr** 2.92x~ | **mystr** 2.68x~ | **mystr** 2.78x | **mystr** 2.75x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 2.14x~ (20.1/9.4) | std 2.31x (20.1/8.7) | **mystr** 1.18x~ | **mystr** 1.18x | std 1.06x~ | std 1.09x |
| builder (reserved) vs `+=` (reserved) | std 2.14x~ (15.4/7.2) | std 2.38x (15.0/6.3) | std 1.16x~ | std 1.24x | std 1.18x~ | std 1.19x |
| new vs `std::string` | **mystr** 2.59x~ (16.1/41.7) | **mystr** 2.59x (15.5/40.1) | **mystr** 2.04x | **mystr** 2.08x | **mystr** 1.88x | **mystr** 1.78x |
| push_str vs `string()` | **mystr** 2.46x~ (19.9/48.9) | **mystr** 2.49x~ (19.2/47.9) | **mystr** 1.94x | **mystr** 1.90x | **mystr** 1.52x | **mystr** 1.48x |
| fmt (vsnprintf) vs `snprintf` | tie~ | std 1.05x (111.2/105.7) | std 1.43x | std 1.40x | std 1.66x~ | std 1.82x~ |
| fmt (vsnprintf) vs `std::format` | n/a | std 2.15x (110.1/51.1) | n/a | tie | n/a | **mystr** 1.03x |
| concat vs `to_string` | std 1.11x~ (109.1/98.0) | std 1.13x (110.0/97.6) | std 1.48x | std 1.49x | std 1.93x~ | std 2.01x~ |
| eq vs `==` | **mystr** 1.19x~ (3.2/3.8) | **mystr** 1.19x (3.2/3.8) | std 1.49x | std 1.36x | std 1.05x~ | std 1.07x |
| cmp vs `compare` | **mystr** 1.19x~ (3.1/3.7) | **mystr** 1.19x (3.1/3.7) | std 1.22x~ | std 1.30x | **mystr** 1.08x~ | **mystr** 1.06x |
| hash (miss) | **mystr** 1.19x~ (38.1/45.4) | **mystr** 1.18x (37.8/44.6) | **mystr** 2.34x | **mystr** 2.42x | **mystr** 1.31x | **mystr** 1.25x |
| **hash cached (hit)** | **mystr** 4.69x (1.3/6.1) | **mystr** 4.69x (1.3/6.1) | **mystr** 18.94x | **mystr** 62.37x | **mystr** 2.36x | **mystr** 2.36x |
| sort (qsort) vs `std::sort` | **mystr** 1.42x~ (95.9/135.9) | **mystr** 1.37x (96.0/131.3) | std 1.13x~ | tie~ | **mystr** 1.07x~ | std 1.05x~ |
| sort (std::sort+cmp) vs `std::sort` | **mystr** 1.34x~ (101.3/136.1) | **mystr** 1.31x~ (100.4/131.8) | tie | **mystr** 1.23x | **mystr** 1.10x~ | tie |
| intern vs `std::set` | std 1.21x~ (265.2/218.6) | std 1.25x~ (261.9/209.5) | std 1.70x | std 1.74x | std 1.84x~ | std 1.87x |
| read file vs `std::string` | **mystr** 1.09x~ (7.128e+04/7.740e+04) | tie~ | **mystr** 2.71x | **mystr** 2.69x | **mystr** 2.68x | **mystr** 2.72x |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
