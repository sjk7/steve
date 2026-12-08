# mystr vs std::string — debug build

**Generated 2026-12-08 02:57:07 GMT to 2026-12-08 03:05:12 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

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
| builder vs `+=`, 64 bytes | clang only | 1.08-1.12x | unoptimised, each `add` is a call that checks the room and then calls `memcpy`; `+=` does the same work in fewer calls. At 8 bytes clang ties or mystr wins. MSVC wins 1.68-2.19x, MinGW 2.8-3.6x. |
| `read file` | clang (1.26-1.27x); others up to 1.25x~ | | debug builds fill discarded arena memory with a pattern to catch use-after-clear, so clearing the arena between reads writes the 1 MiB file's bytes a second time. Release builds don't, and the row ties. |

Two changes took the debug builder from losing everywhere but MinGW (MSVC by
2.1-2.6x) to this. Without optimisation the word-at-a-time copies and
compares fall back to one plain `memcpy` or `memcmp`, because each fixed-size
`memcpy` in the word path is a call of its own. And every builder add returns
a plain `int` instead of a 24-byte `MyResult`, which an unoptimised build
copied on every call. The first change also took MSVC `eq`/`cmp` from
1.6-2.5x behind to 2.3-2.8x ahead.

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

## 8-byte pieces (SSO) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | tie | **mystr** 1.03x (21.4/22.1) | **mystr** 1.75x~ | **mystr** 2.19x | **mystr** 3.61x~ | **mystr** 3.48x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.04x (21.3/22.1) | **mystr** 1.03x (21.3/22.0) | **mystr** 1.72x~ | **mystr** 1.99x~ | **mystr** 3.60x~ | **mystr** 3.53x |
| new vs `std::string` | **mystr** 1.97x (33.5/66.0) | **mystr** 2.01x (33.3/66.9) | **mystr** 15.81x~ | **mystr** 16.92x | **mystr** 2.65x~ | **mystr** 3.17x |
| push_str vs `string()` | **mystr** 2.96x (34.8/103.0) | **mystr** 3.02x (34.7/104.8) | **mystr** 16.55x~ | **mystr** 17.54x | **mystr** 3.44x~ | **mystr** 3.78x |
| fmt vs `snprintf` | **mystr** 1.65x (107.5/177.3) | **mystr** 1.69x (107.3/180.9) | **mystr** 7.25x~ | **mystr** 7.05x | **mystr** 2.31x | **mystr** 2.49x |
| fmt vs `std::format` | n/a | **mystr** 13.17x~ (107.3/1412.8) | n/a | **mystr** 17.43x~ | n/a | **mystr** 9.33x |
| concat vs `+ to_string +` | **mystr** 4.41x (84.1/370.5) | **mystr** 4.66x~ (83.8/390.6) | **mystr** 18.50x~ | **mystr** 19.73x~ | **mystr** 7.67x | **mystr** 7.34x |
| from_i64 vs `to_string(long long)` | **mystr** 3.46x (52.6/181.8) | **mystr** 3.53x~ (52.9/186.9) | **mystr** 17.68x~ | **mystr** 18.40x | **mystr** 5.19x | **mystr** 5.34x |
| from_i32 vs `to_string(int)` | **mystr** 4.04x (45.7/184.6) | **mystr** 4.14x~ (45.6/189.0) | **mystr** 17.89x~ | **mystr** 19.04x | **mystr** 5.71x | **mystr** 6.01x |
| from_u32 vs `to_string(unsigned)` | **mystr** 3.28x (56.2/184.5) | **mystr** 3.25x~ (57.6/187.0) | **mystr** 15.94x~ | **mystr** 15.28x | **mystr** 5.06x | **mystr** 5.14x |
| eq vs `==` | **mystr** 3.48x (9.3/32.4) | **mystr** 3.44x~ (9.3/32.0) | **mystr** 2.41x~ | **mystr** 2.35x | **mystr** 4.44x~ | **mystr** 4.02x |
| cmp vs `compare` | **mystr** 5.59x (8.7/48.6) | **mystr** 5.45x~ (8.9/48.5) | **mystr** 2.32x~ | **mystr** 2.35x | **mystr** 3.79x~ | **mystr** 3.47x |
| hash (make + hash) vs `std::hash` | **mystr** 2.38x (49.8/118.4) | **mystr** 2.38x~ (51.5/122.6) | **mystr** 8.71x~ | **mystr** 8.70x | **mystr** 2.34x | **mystr** 2.65x |
| **hash again (cached)** vs `std::hash` | **mystr** 10.85x (4.6/49.9) | **mystr** 10.89x~ (4.6/50.1) | **mystr** 6.47x~ | **mystr** 6.64x | **mystr** 3.40x | **mystr** 3.22x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 3.71x (275.3/1020.9) | **mystr** 4.42x~ (276.4/1221.9) | **mystr** 5.75x~ | **mystr** 6.44x | **mystr** 5.17x~ | **mystr** 4.70x |
| sort (`std::sort`) vs `std::sort` | **mystr** 3.96x (257.7/1019.3) | **mystr** 4.70x (259.1/1217.1) | **mystr** 4.08x~ | **mystr** 4.88x | **mystr** 4.21x~ | **mystr** 3.70x |
| intern vs `std::unordered_set` | **mystr** 2.34x (173.5/406.0) | **mystr** 2.33x (173.8/405.1) | **mystr** 3.54x~ | **mystr** 3.39x | **mystr** 2.36x | **mystr** 2.25x |
| read file vs `std::string` | std 1.27x (8.417e+04/6.610e+04) | std 1.26x (8.383e+04/6.645e+04) | std 1.07x~ | tie~ | tie~ | std 1.08x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.11x (24.7/22.2) | std 1.12x (24.8/22.2) | **mystr** 1.68x~ | **mystr** 1.75x | **mystr** 2.92x~ | **mystr** 2.81x |
| builder (reserved) vs `+=` (reserved) | std 1.08x (24.0/22.2) | std 1.08x (24.0/22.3) | **mystr** 1.87x~ | **mystr** 1.70x~ | **mystr** 3.13x | **mystr** 2.91x~ |
| new vs `std::string` | **mystr** 3.41x (36.1/123.1) | **mystr** 3.47x (36.2/125.6) | **mystr** 20.47x~ | **mystr** 24.02x~ | **mystr** 4.46x | **mystr** 4.84x |
| push_str vs `string()` | **mystr** 3.26x (44.3/144.5) | **mystr** 3.31x~ (44.8/148.4) | **mystr** 24.42x~ | **mystr** 23.59x | **mystr** 3.69x~ | **mystr** 3.82x~ |
| fmt vs `snprintf` | **mystr** 1.65x (107.5/177.7) | **mystr** 1.68x~ (107.5/180.6) | **mystr** 6.87x~ | **mystr** 7.06x | **mystr** 2.29x~ | **mystr** 2.46x~ |
| fmt vs `std::format` | n/a | **mystr** 13.18x (107.3/1414.3) | n/a | **mystr** 17.90x | n/a | **mystr** 9.30x |
| concat vs `+ to_string +` | **mystr** 4.37x (84.4/369.1) | **mystr** 4.51x (83.7/377.7) | **mystr** 18.21x~ | **mystr** 20.35x~ | **mystr** 7.69x | **mystr** 6.50x~ |
| from_i64 vs `to_string(long long)` | **mystr** 3.49x (52.5/183.2) | **mystr** 3.52x (52.8/185.9) | **mystr** 17.99x~ | **mystr** 18.78x | **mystr** 5.19x~ | **mystr** 5.35x~ |
| from_i32 vs `to_string(int)` | **mystr** 4.05x (45.7/184.9) | **mystr** 4.13x (45.7/188.8) | **mystr** 18.19x~ | **mystr** 18.93x | **mystr** 5.63x | **mystr** 5.94x |
| from_u32 vs `to_string(unsigned)` | **mystr** 3.29x~ (56.3/185.2) | **mystr** 3.24x~ (57.6/186.9) | **mystr** 14.94x~ | **mystr** 15.54x | **mystr** 5.09x | **mystr** 5.11x |
| eq vs `==` | **mystr** 2.93x~ (10.2/29.9) | **mystr** 2.91x~ (10.2/29.7) | **mystr** 2.77x~ | **mystr** 2.71x | **mystr** 4.42x~ | **mystr** 3.95x |
| cmp vs `compare` | **mystr** 5.07x~ (9.5/48.2) | **mystr** 5.13x~ (9.4/48.2) | **mystr** 2.66x~ | **mystr** 2.72x | **mystr** 3.77x~ | **mystr** 3.45x |
| hash (make + hash) vs `std::hash` | **mystr** 1.76x~ (124.5/219.3) | **mystr** 1.81x~ (123.5/223.4) | **mystr** 5.50x~ | **mystr** 5.61x~ | **mystr** 1.75x | **mystr** 1.90x |
| **hash again (cached)** vs `std::hash` | **mystr** 17.79x (4.7/83.6) | **mystr** 17.79x~ (4.7/83.6) | **mystr** 36.56x~ | **mystr** 41.63x | **mystr** 4.37x | **mystr** 4.16x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 2.90x (300.8/871.8) | **mystr** 3.61x~ (303.0/1095.2) | **mystr** 5.99x~ | **mystr** 6.68x~ | **mystr** 4.28x~ | **mystr** 4.02x |
| sort (`std::sort`) vs `std::sort` | **mystr** 3.02x (287.7/869.4) | **mystr** 3.75x~ (290.1/1087.6) | **mystr** 4.26x~ | **mystr** 5.11x | **mystr** 3.43x~ | **mystr** 3.22x |
| intern vs `std::unordered_set` | **mystr** 1.49x (313.7/468.0) | **mystr** 1.49x (313.2/465.4) | **mystr** 2.21x~ | **mystr** 2.32x | **mystr** 1.41x | **mystr** 1.35x |
| read file vs `std::string` | std 1.26x~ (8.467e+04/6.732e+04) | std 1.26x (8.419e+04/6.674e+04) | std 1.08x | std 1.08x~ | std 1.25x~ | std 1.05x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std.
