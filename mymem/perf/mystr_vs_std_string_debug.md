# mystr vs std::string — debug build

**Generated 2026-12-08 03:38:44 GMT to 2026-12-08 03:43:47 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, best of 5 timed runs after 4 warm-ups, in each of
5 process runs per configuration; the table shows the median. Unoptimised on both sides: a Debug library and a harness built to match
(`-DMYMEM_BENCH_UNOPTIMISED=ON`). The standard library itself is still the
prebuilt, optimised one, as it is in any real debug build.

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

## Where std still wins (debug)

With the optimiser off, mystr wins every row except these:

| row | where | by | why |
|---|---|---|---|
| builder vs `+=` | clang only | 1.04-1.16x | unoptimised, each `add` is a call that checks the room and then calls `memcpy`; `+=` does the same work in fewer calls. MSVC wins 1.7-2.2x, MinGW 2.8-3.7x. |
| `read file` | clang (1.25-1.29x); others up to 1.21x~ | | debug builds fill discarded arena memory with a pattern to catch use-after-clear, so clearing the arena between reads writes the 1 MiB file's bytes a second time. Release builds don't, and the row ties. |

Without optimisation the word-at-a-time copies and compares fall back to one
plain `memcpy` or `memcmp`, because each fixed-size `memcpy` in the word path
is a call of its own there; and every builder add returns a plain `int`, not a
24-byte `MyResult` an unoptimised build would copy on every call. Those two
changes took the MSVC builder from 2.1-2.6x behind to 1.7-2.2x ahead.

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
- `MyArena`, `MyStr` and `MyStrBuilder` are all opaque: their layouts are in
  the libraries' private headers, so they can change without touching the
  public ones. A stack builder is declared as `MyStrBuilderStorage` (plain
  storage) and `mystr_builder_init` returns the builder inside it.
- So `mystr_len`, `mystr_eq`, `mystr_cmp`, `mystr_hash` and the builder adds
  are library functions. They are marked for forced inlining, and link-time
  optimisation inlines them into the caller's loops: `-flto` on clang and
  gcc (MinGW included, archived with `gcc-ar`), `/GL` and `/LTCG` on MSVC.
  These release tables are built that way. A same-session A/B against the
  old header-inline version found it level on almost every row. **A program
  built without LTO gets plain calls**: on clang that measured std 2.2x
  ahead on 8-byte `new` and mystr only 1.74x ahead on `eq`, against 1.11x
  and 1.92x in these tables.

## 8-byte pieces (SSO) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.05x~ (14.4/13.7) | std 1.05x~ (14.4/13.7) | **mystr** 1.81x~ | **mystr** 2.18x~ | **mystr** 3.62x | **mystr** 3.44x |
| builder (reserved) vs `+=` (reserved) | tie~ | std 1.04x~ (14.3/13.8) | **mystr** 1.71x~ | **mystr** 2.18x | **mystr** 3.67x | **mystr** 3.57x |
| new vs `std::string` | **mystr** 1.97x~ (20.9/41.2) | **mystr** 1.99x~ (21.1/42.0) | **mystr** 15.79x | **mystr** 16.05x~ | **mystr** 2.74x | **mystr** 3.11x |
| push_str vs `string()` | **mystr** 2.97x (21.7/64.5) | **mystr** 3.00x (22.0/66.0) | **mystr** 16.22x | **mystr** 17.47x~ | **mystr** 3.50x | **mystr** 3.71x |
| fmt vs `snprintf` | **mystr** 1.65x (66.7/110.0) | **mystr** 1.70x (66.8/113.5) | **mystr** 6.87x | **mystr** 6.92x~ | **mystr** 2.36x~ | **mystr** 2.51x~ |
| fmt vs `std::format` | n/a | **mystr** 13.33x (67.3/897.2) | n/a | **mystr** 17.22x | n/a | **mystr** 8.95x |
| concat vs `+ to_string +` | **mystr** 4.48x (52.8/236.6) | **mystr** 4.45x~ (53.2/236.8) | **mystr** 18.71x | **mystr** 20.68x | **mystr** 7.42x | **mystr** 7.39x |
| from_i64 vs `to_string(long long)` | **mystr** 3.55x (32.7/116.1) | **mystr** 3.56x~ (33.2/118.1) | **mystr** 17.40x | **mystr** 18.33x | **mystr** 5.17x | **mystr** 5.35x |
| from_i32 vs `to_string(int)` | **mystr** 4.00x (28.8/115.3) | **mystr** 4.07x (29.3/119.2) | **mystr** 17.47x | **mystr** 19.10x | **mystr** 5.72x | **mystr** 6.12x |
| from_u32 vs `to_string(unsigned)` | **mystr** 3.20x (35.8/114.6) | **mystr** 3.21x~ (36.7/117.9) | **mystr** 15.03x | **mystr** 15.90x | **mystr** 5.13x | **mystr** 5.13x |
| eq vs `==` | **mystr** 3.74x (5.4/20.2) | **mystr** 3.62x~ (5.5/19.9) | **mystr** 2.37x | **mystr** 2.37x | **mystr** 5.15x | **mystr** 4.52x |
| cmp vs `compare` | **mystr** 5.72x (5.4/30.9) | **mystr** 5.53x~ (5.5/30.4) | **mystr** 2.38x | **mystr** 2.34x | **mystr** 3.79x | **mystr** 3.42x~ |
| hash (make + hash) vs `std::hash` | **mystr** 2.35x~ (31.4/73.9) | **mystr** 2.49x~ (32.7/81.4) | **mystr** 8.44x | **mystr** 8.44x | **mystr** 2.32x | **mystr** 2.63x |
| **hash again (cached)** vs `std::hash` | **mystr** 10.69x (2.9/31.0) | **mystr** 10.61x (3.1/32.9) | **mystr** 6.24x~ | **mystr** 6.68x | **mystr** 3.56x | **mystr** 3.09x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 4.00x (164.9/658.9) | **mystr** 4.51x (170.8/769.9) | **mystr** 5.70x | **mystr** 6.40x | **mystr** 5.51x | **mystr** 5.19x |
| sort (`std::sort`) vs `std::sort` | **mystr** 3.89x (170.2/661.3) | **mystr** 4.73x (161.8/765.1) | **mystr** 3.96x | **mystr** 4.90x | **mystr** 4.25x | **mystr** 3.81x |
| intern vs `std::unordered_set` | **mystr** 2.39x (106.7/254.9) | **mystr** 2.36x (108.0/254.9) | **mystr** 3.30x | **mystr** 3.38x | **mystr** 2.47x | **mystr** 2.29x~ |
| read file vs `std::string` | std 1.28x (5.231e+04/4.098e+04) | std 1.25x (5.260e+04/4.197e+04) | tie~ | tie~ | std 1.05x~ | std 1.09x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.16x (16.1/13.9) | std 1.14x~ (15.9/14.0) | **mystr** 1.71x | **mystr** 1.83x~ | **mystr** 2.95x | **mystr** 2.76x~ |
| builder (reserved) vs `+=` (reserved) | std 1.12x (15.4/13.8) | std 1.10x (15.3/13.9) | **mystr** 1.69x | **mystr** 1.87x~ | **mystr** 3.08x | **mystr** 2.89x |
| new vs `std::string` | **mystr** 3.42x (22.6/77.2) | **mystr** 3.39x (22.9/77.6) | **mystr** 23.54x | **mystr** 22.97x | **mystr** 4.44x~ | **mystr** 4.95x |
| push_str vs `string()` | **mystr** 3.23x (27.7/89.6) | **mystr** 3.16x (29.2/92.2) | **mystr** 21.34x | **mystr** 22.63x | **mystr** 3.65x~ | **mystr** 3.86x |
| fmt vs `snprintf` | **mystr** 1.68x (66.5/111.6) | **mystr** 1.68x (67.2/112.8) | **mystr** 6.96x | **mystr** 6.92x | **mystr** 2.25x~ | **mystr** 2.57x |
| fmt vs `std::format` | n/a | **mystr** 13.30x (67.0/891.0) | n/a | **mystr** 17.60x | n/a | **mystr** 9.26x |
| concat vs `+ to_string +` | **mystr** 4.51x (52.9/238.5) | **mystr** 4.56x (53.3/243.1) | **mystr** 18.16x~ | **mystr** 20.84x | **mystr** 7.61x~ | **mystr** 7.07x |
| from_i64 vs `to_string(long long)` | **mystr** 3.45x (33.0/113.9) | **mystr** 3.53x (33.0/116.6) | **mystr** 17.45x~ | **mystr** 18.59x | **mystr** 5.17x | **mystr** 5.62x |
| from_i32 vs `to_string(int)` | **mystr** 3.99x (28.9/115.2) | **mystr** 4.07x (28.9/117.6) | **mystr** 17.63x~ | **mystr** 18.91x | **mystr** 5.73x | **mystr** 5.88x |
| from_u32 vs `to_string(unsigned)` | **mystr** 3.19x (36.0/114.7) | **mystr** 3.26x (36.2/118.1) | **mystr** 15.12x | **mystr** 15.93x | **mystr** 5.03x | **mystr** 5.14x |
| eq vs `==` | **mystr** 2.91x (6.4/18.6) | **mystr** 2.89x (6.4/18.5) | **mystr** 2.77x | **mystr** 2.75x | **mystr** 5.08x~ | **mystr** 4.54x |
| cmp vs `compare` | **mystr** 5.07x (5.9/29.9) | **mystr** 5.21x (6.1/31.8) | **mystr** 2.75x | **mystr** 2.78x | **mystr** 3.87x~ | **mystr** 3.48x |
| hash (make + hash) vs `std::hash` | **mystr** 1.75x (78.0/136.5) | **mystr** 1.77x~ (81.4/144.3) | **mystr** 5.48x | **mystr** 5.63x | **mystr** 1.82x~ | **mystr** 1.90x |
| **hash again (cached)** vs `std::hash` | **mystr** 17.97x (2.9/52.1) | **mystr** 18.14x (2.9/52.6) | **mystr** 40.71x | **mystr** 40.35x | **mystr** 4.46x~ | **mystr** 4.09x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 3.02x (187.5/566.3) | **mystr** 3.57x (190.5/681.0) | **mystr** 5.93x | **mystr** 6.45x | **mystr** 4.43x | **mystr** 4.38x |
| sort (`std::sort`) vs `std::sort` | **mystr** 3.07x (183.4/562.3) | **mystr** 3.71x (182.1/675.4) | **mystr** 4.44x~ | **mystr** 5.12x | **mystr** 3.40x | **mystr** 3.25x |
| intern vs `std::unordered_set` | **mystr** 1.48x (198.0/293.1) | **mystr** 1.48x (197.0/291.5) | **mystr** 2.22x | **mystr** 2.31x | **mystr** 1.45x~ | **mystr** 1.38x |
| read file vs `std::string` | std 1.29x (5.282e+04/4.107e+04) | std 1.26x (5.228e+04/4.155e+04) | std 1.21x~ | std 1.09x~ | tie~ | tie~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std.
