# mystr vs std::string — release build

**Generated 2026-12-08 02:54:27 GMT to 2026-12-08 02:56:56 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, best of 5 timed runs after 4 warm-ups, in each of
5 process runs per configuration; the table shows the median. Optimised: the library and harness both built Release (`-O2`/`/O2`).

**The number is the speedup ratio.** `2.00x` means the winner took half the
time. `tie` is under 3%. A `~` marks a ratio whose two sides moved more than
15% between runs: trust its direction, not its size. MSVC and MinGW run under
Wine, so compare ratios down a column and never compare raw ns across
columns. Absolute times drift with the machine's heat, which is why the
ratios are the result and the nanoseconds are not.

`write file` is reported `unstable`, not measured: the same binary varied up
to 4x between runs. That is the filesystem, not either library.

## How the rows are kept fair

Every row follows the same five rules on both sides. They are written out at
the top of `bindings/cpp/perf/mystr_bench_test.cpp`:

1. **Same output.** Both sides make the same bytes and keep every result alive
   until the next call: mystr's in its arena, std's in a container.
   `--checks` verifies the bytes match, the number conversions included.
2. **Same storage reuse.** mystr clears one arena per row; std clears one
   container per row, which keeps its capacity. Neither side gets fresh pages
   inside the timed loop. Destroying the previous call's `std::string`s
   happens in `clear()` and is timed, because that is what owning strings
   costs, against an arena's O(1) clear.
3. **Same loop and checksum.** One pass, adding each result's length plus its
   first byte.
4. **Same algorithm class.** intern is a hash table on both sides
   (`std::unordered_set`), and sort is `std::sort` on both sides in its own
   row. The two rows that deliberately differ say so in their label:
   `mystr_sort` (the C API) and `hash again (cached)` (a feature std lacks).
5. **Same I/O calls.** `fopen`/`fread`/`fwrite`/`fclose` on both sides, with no
   flush or sync on either.

What each row pairs:

- `concat`: std's `"item " + std::to_string(i) + ";"` against a stack
  builder (`mystr_builder_init`) adding the text, the number and the `;`.
- `from_i64` / `from_i32` / `from_u32`: the matching `std::to_string`
  overload. `mystr_from_float` exists too, but is not timed: `to_string(double)`
  prints `%f`, and the two outputs are not the same.
- `sort (mystr_sort)`: what a C caller has, `mystr_sort`, against
  `std::sort`. `sort (std::sort)` uses `std::sort` with `mystr_cmp` on the
  mystr side, so that row compares the strings alone.
- `hash (make + hash)`: making the string and hashing it once, so it pays
  `new`'s cost too. `hash again` hashes a string already hashed: mystr keeps
  the hash in the string and std recomputes it.

## Where std still wins (release)

mystr wins or ties every row except these, all of them small:

| row | where | by | why |
|---|---|---|---|
| `new`, 8 bytes | clang; MSVC C++11 | 1.04-1.10x | `std::string` keeps 8 bytes inside itself (SSO) and allocates nothing. mystr writes a 12-byte header and moves the arena's top, and the call into the library can't be inlined, because the arena is an opaque handle outside the library (deliberately). At 64 bytes, where std has to allocate, mystr wins 4.9-6.2x. |
| `hash (make + hash)`, 8 bytes | clang; MSVC C++11 | 1.07-1.13x | the row includes `new`, so it inherits the loss above. Hashing the same string again is 3-7x faster than std. |
| `read file` | three columns | 1.05-1.11x~ | all marked `~`, and other columns go the other way. File I/O noise. |

`mystr_sort` replaced `qsort` in the C-API sort row. `qsort` calls the compare
through a function pointer on every step and was 1.15-1.21x behind `std::sort`
on MSVC; `mystr_sort` is now ahead of `std::sort` on every column (1.16-3.11x).

## What the library does now

These notes replace older ones that described code since rewritten:

- `mystr_fmt` formats the common conversions itself (`%d %i %u %x %X %s %c
  %%`, the `-` and `0` flags, width, and the `h hh l ll z j t` lengths) into a
  stack buffer, then stores the result with `mystr_new_exact`. Anything else
  (floats, precision, `%p`) falls back to `vsnprintf`. It is no longer
  `vsnprintf` underneath, which is why it now beats `snprintf`.
- `mystr_from_i64`, `_u64`, `_i32`, `_u32` write digits two at a time from a
  table; the 32-bit ones use 32-bit division.
- `mystr_new_exact` stores `n` bytes without scanning them for a NUL. It
  writes the bytes, then the header, and moves the arena's top last.
- Hashing is a wyhash-style 128-bit multiply-fold. A string of 16 bytes or
  fewer is hashed inline in the header; the result is cached in the string.
- intern is an open-addressing table of `{offset, hash}` slots, filled in
  place and doubled when full. It survives `pop` and `clear` on its arena.
- `eq` and `cmp` are inline and compare 8 bytes at a time in optimised
  builds; `cmp` byte-swaps to keep `memcmp` order.
- The builder's `add` is inline: only growing the room is a call. Every add
  returns 1 or 0 (`mymem_last_error()` says why), not a `MyResult`.
- `mystr_sort(strs, n)` is an introsort with `mystr_cmp` inline.
  `mystr_sort_by(strs, n, cmp)` is the same sort in any order the caller
  passes (case-insensitive, locale, a field): one call per compare, as with
  `qsort`, but typed.
- `MyArena` stays an opaque handle outside the library, so nothing in the
  public headers reads the arena's fields.

## 8-byte pieces (SSO) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 3.24x (2.1/6.8) | **mystr** 2.19x (2.1/4.6) | **mystr** 2.85x~ | **mystr** 2.50x~ | **mystr** 4.96x | **mystr** 4.09x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 3.19x (2.1/6.7) | **mystr** 2.19x (2.1/4.6) | **mystr** 3.00x~ | **mystr** 2.77x~ | **mystr** 4.91x | **mystr** 4.09x~ |
| new vs `std::string` | std 1.06x (3.3/3.1) | std 1.10x (3.4/3.1) | std 1.04x | **mystr** 1.39x | **mystr** 1.79x~ | **mystr** 1.41x~ |
| push_str vs `string()` | **mystr** 1.53x (5.9/9.0) | **mystr** 1.53x (5.9/9.0) | **mystr** 1.28x~ | **mystr** 1.64x~ | **mystr** 1.58x~ | **mystr** 1.44x~ |
| fmt vs `snprintf` | **mystr** 3.05x (35.0/106.8) | **mystr** 3.03x (35.3/107.1) | **mystr** 2.09x~ | **mystr** 2.10x~ | **mystr** 1.19x~ | **mystr** 1.28x |
| fmt vs `std::format` | n/a | **mystr** 1.49x (35.3/52.7) | n/a | **mystr** 2.91x~ | n/a | **mystr** 2.29x~ |
| concat vs `+ to_string +` | **mystr** 2.97x (24.1/71.6) | tie | **mystr** 1.64x~ | **mystr** 2.06x~ | **mystr** 2.40x~ | **mystr** 1.73x |
| from_i64 vs `to_string(long long)` | **mystr** 1.70x (12.7/21.6) | **mystr** 1.44x~ (12.8/18.4) | **mystr** 1.12x~ | **mystr** 1.44x | **mystr** 2.02x | **mystr** 1.41x |
| from_i32 vs `to_string(int)` | **mystr** 1.43x (11.4/16.3) | **mystr** 1.43x~ (11.1/15.9) | **mystr** 1.11x | **mystr** 1.51x~ | **mystr** 1.65x~ | **mystr** 1.51x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.10x (13.2/14.5) | **mystr** 1.10x~ (13.1/14.4) | **mystr** 1.14x~ | **mystr** 1.55x | **mystr** 1.58x~ | **mystr** 1.41x~ |
| eq vs `==` | **mystr** 2.11x~ (1.9/4.0) | **mystr** 2.11x~ (1.9/4.0) | **mystr** 2.70x~ | **mystr** 2.48x | **mystr** 4.43x | **mystr** 4.90x~ |
| cmp vs `compare` | **mystr** 1.86x (2.1/3.9) | **mystr** 1.86x~ (2.1/3.9) | **mystr** 2.48x~ | **mystr** 1.54x | **mystr** 3.83x~ | **mystr** 4.29x |
| hash (make + hash) vs `std::hash` | std 1.13x (5.1/4.5) | std 1.13x~ (5.1/4.5) | std 1.07x~ | **mystr** 1.20x | **mystr** 2.44x~ | **mystr** 1.90x~ |
| **hash again (cached)** vs `std::hash` | **mystr** 3.10x (1.0/3.1) | **mystr** 3.10x~ (1.0/3.1) | **mystr** 5.18x | **mystr** 5.18x | **mystr** 5.67x | **mystr** 6.89x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.17x (70.1/82.2) | **mystr** 1.16x~ (69.7/80.6) | **mystr** 1.45x | **mystr** 1.45x | **mystr** 2.86x | **mystr** 3.11x |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.50x (55.0/82.5) | **mystr** 1.48x~ (54.1/80.3) | **mystr** 1.26x | **mystr** 1.25x~ | **mystr** 2.86x | **mystr** 2.36x |
| intern vs `std::unordered_set` | **mystr** 1.65x (24.5/40.4) | **mystr** 1.64x (24.4/40.0) | **mystr** 1.10x | **mystr** 1.06x~ | **mystr** 1.75x | **mystr** 1.93x |
| read file vs `std::string` | tie | tie | **mystr** 1.07x~ | std 1.05x~ | **mystr** 1.04x~ | **mystr** 1.08x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 1.24x~ (5.9/7.3) | **mystr** 1.19x (5.4/6.4) | **mystr** 2.25x | **mystr** 1.71x~ | **mystr** 2.74x | **mystr** 2.46x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.26x~ (5.8/7.3) | **mystr** 1.10x~ (5.9/6.5) | **mystr** 2.29x | **mystr** 1.98x~ | **mystr** 2.78x | **mystr** 2.46x |
| new vs `std::string` | **mystr** 5.65x (7.1/40.1) | **mystr** 5.71x (7.0/40.0) | **mystr** 5.96x | **mystr** 6.21x~ | **mystr** 5.16x | **mystr** 4.87x~ |
| push_str vs `string()` | **mystr** 4.08x (12.0/48.9) | **mystr** 3.84x (12.2/46.8) | **mystr** 4.27x | **mystr** 4.45x~ | **mystr** 2.27x | **mystr** 2.20x |
| fmt vs `snprintf` | **mystr** 3.04x (35.4/107.7) | **mystr** 3.08x (35.3/108.8) | **mystr** 2.07x~ | **mystr** 2.11x~ | **mystr** 1.24x~ | **mystr** 1.26x |
| fmt vs `std::format` | n/a | **mystr** 1.48x (35.0/51.8) | n/a | **mystr** 2.94x~ | n/a | **mystr** 2.37x |
| concat vs `+ to_string +` | **mystr** 2.97x (24.1/71.6) | tie | **mystr** 1.61x | **mystr** 2.17x~ | **mystr** 2.26x | **mystr** 1.73x |
| from_i64 vs `to_string(long long)` | **mystr** 1.71x (12.8/21.9) | **mystr** 1.42x (12.8/18.2) | **mystr** 1.11x | **mystr** 1.45x~ | **mystr** 2.02x | **mystr** 1.40x |
| from_i32 vs `to_string(int)` | **mystr** 1.46x (11.2/16.3) | **mystr** 1.42x (11.1/15.8) | **mystr** 1.10x | **mystr** 1.49x~ | **mystr** 1.64x | **mystr** 1.51x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.09x (13.4/14.6) | **mystr** 1.07x (13.4/14.4) | **mystr** 1.15x | **mystr** 1.56x~ | **mystr** 1.61x | **mystr** 1.41x |
| eq vs `==` | **mystr** 1.46x (2.6/3.8) | **mystr** 1.46x (2.6/3.8) | **mystr** 2.23x | **mystr** 2.35x | **mystr** 4.27x | **mystr** 4.26x |
| cmp vs `compare` | tie | tie | **mystr** 1.68x | **mystr** 1.04x | **mystr** 3.17x | **mystr** 3.17x |
| hash (make + hash) vs `std::hash` | **mystr** 3.40x~ (14.6/49.7) | **mystr** 3.38x (14.6/49.4) | **mystr** 8.61x | **mystr** 8.84x~ | **mystr** 3.56x | **mystr** 3.60x |
| **hash again (cached)** vs `std::hash` | **mystr** 4.77x (1.3/6.2) | **mystr** 4.69x (1.3/6.1) | **mystr** 47.29x | **mystr** 46.71x | **mystr** 8.86x | **mystr** 10.00x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.41x (96.3/136.1) | **mystr** 1.38x (96.8/133.5) | **mystr** 1.44x | **mystr** 1.55x~ | **mystr** 1.94x | **mystr** 1.79x |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.73x (78.5/135.7) | **mystr** 1.68x (78.5/132.1) | **mystr** 1.44x | **mystr** 1.54x~ | **mystr** 1.88x~ | **mystr** 1.44x |
| intern vs `std::unordered_set` | **mystr** 1.21x (46.1/55.8) | **mystr** 1.22x (45.7/55.9) | **mystr** 2.67x~ | **mystr** 2.69x~ | **mystr** 1.18x | **mystr** 1.22x |
| read file vs `std::string` | tie | tie | std 1.06x~ | tie~ | std 1.11x~ | **mystr** 1.10x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std.
