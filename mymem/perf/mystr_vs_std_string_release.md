# mystr vs std::string — release build

**Generated 2026-12-07 20:28:00 GMT to 2026-12-07 20:29:57 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, best of 5 timed runs after 4 warm-ups, in each of
5 process runs per configuration; the table shows the median. Optimised: the library and the harness are both Release builds.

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
   row. The two rows that deliberately differ say so in their label: `qsort`
   (the C API) and `hash again (cached)` (a feature std lacks).
5. **Same I/O calls.** `fopen`/`fread`/`fwrite`/`fclose` on both sides, with no
   flush or sync on either.

What each row pairs:

- `concat`: std's `"item " + std::to_string(i) + ";"` against a stack
  builder (`mystr_builder_init`) adding the text, the number and the `;`.
- `from_i64` / `from_i32` / `from_u32`: the matching `std::to_string`
  overload. `mystr_from_float` exists too, but is not timed: `to_string(double)`
  prints `%f`, and the two outputs are not the same.
- `hash (make + hash)`: making the string and hashing it once, so it pays
  `new`'s cost too. `hash again` hashes a string already hashed: mystr keeps
  the hash in the string and std recomputes it.

## Where std still wins (release)

mystr wins or ties every row except these:

| row | where | by | why |
|---|---|---|---|
| `new`, 8 bytes | clang; MSVC C++11 | 1.05-1.11x | `std::string` keeps 8 bytes inside itself (SSO) and allocates nothing. mystr writes a 12-byte header and moves the arena's top. At 64 bytes, where std has to allocate, mystr wins 4.8-6.0x. |
| `hash (make + hash)`, 8 bytes | clang; MSVC C++11 | 1.06-1.14x | the row includes `new`, so it inherits the loss above, plus storing the hash in the string. Hashing the same string again is 3-6x faster than std. |
| `sort (qsort)` | MSVC, 8 bytes | 1.15-1.21x~ | `qsort` calls the compare through a function pointer for every pair. With `std::sort` and the same compare, mystr wins 1.19-1.26x. |
| `read file` | MSVC C++20; MinGW, 8 bytes; MSVC C++11, 64 bytes | 1.07-1.18x~ | every one is marked `~`, and the same columns go the other way in the other table. File I/O noise. |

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
- The builder's `add` is inline: only growing the room is a call.

## 8-byte pieces (SSO) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 3.38x~ (1.3/4.4) | **mystr** 2.14x~ (1.4/3.0) | **mystr** 2.88x | **mystr** 2.47x~ | **mystr** 4.93x~ | **mystr** 3.93x |
| builder (reserved) vs `+=` (reserved) | **mystr** 3.07x~ (1.4/4.3) | **mystr** 2.23x (1.3/2.9) | **mystr** 2.88x | **mystr** 3.00x~ | **mystr** 4.73x | **mystr** 4.21x |
| new vs `std::string` | std 1.11x~ (2.1/1.9) | std 1.10x (2.2/2.0) | std 1.05x | **mystr** 1.39x | **mystr** 1.71x | **mystr** 1.41x |
| push_str vs `string()` | **mystr** 1.51x~ (3.7/5.6) | **mystr** 1.54x (3.7/5.7) | **mystr** 1.24x | **mystr** 1.58x | **mystr** 1.50x | **mystr** 1.38x |
| fmt vs `snprintf` | **mystr** 3.06x~ (21.9/67.0) | **mystr** 3.06x (22.3/68.3) | **mystr** 2.01x~ | **mystr** 1.71x | **mystr** 1.34x~ | **mystr** 1.15x |
| fmt vs `std::format` | n/a | **mystr** 1.47x~ (22.3/32.7) | n/a | **mystr** 2.61x~ | n/a | **mystr** 2.12x |
| concat vs `+ to_string +` | **mystr** 2.91x (14.9/43.3) | tie | **mystr** 1.52x | **mystr** 1.84x | **mystr** 2.28x~ | **mystr** 1.71x |
| from_i64 vs `to_string(long long)` | **mystr** 1.67x (8.1/13.5) | **mystr** 1.41x~ (8.1/11.4) | **mystr** 1.11x | **mystr** 1.47x | **mystr** 1.81x~ | **mystr** 1.42x |
| from_i32 vs `to_string(int)` | **mystr** 1.44x (7.0/10.1) | **mystr** 1.40x (7.0/9.8) | **mystr** 1.10x | **mystr** 1.51x | **mystr** 1.70x | **mystr** 1.51x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.10x (8.2/9.0) | **mystr** 1.08x (8.3/9.0) | **mystr** 1.17x~ | **mystr** 1.55x | **mystr** 1.66x~ | **mystr** 1.41x |
| eq vs `==` | **mystr** 2.08x (1.2/2.5) | **mystr** 2.08x~ (1.2/2.5) | **mystr** 2.50x | **mystr** 2.50x | **mystr** 4.46x~ | **mystr** 4.85x |
| cmp vs `compare` | **mystr** 1.85x (1.3/2.4) | **mystr** 1.92x~ (1.3/2.5) | **mystr** 2.33x | **mystr** 1.52x | **mystr** 4.07x~ | **mystr** 3.87x |
| hash (make + hash) vs `std::hash` | std 1.14x~ (3.2/2.8) | std 1.14x~ (3.2/2.8) | std 1.06x | **mystr** 1.17x | **mystr** 2.53x | **mystr** 1.75x |
| **hash again (cached)** vs `std::hash` | **mystr** 3.17x~ (0.6/1.9) | **mystr** 3.33x~ (0.6/2.0) | **mystr** 5.00x | **mystr** 5.00x | **mystr** 5.80x~ | **mystr** 5.80x~ |
| sort (`qsort`, C API) vs `std::sort` | **mystr** 1.29x (39.5/51.1) | **mystr** 1.30x (39.2/50.8) | std 1.21x~ | std 1.15x~ | **mystr** 1.59x~ | **mystr** 1.66x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.51x (33.9/51.2) | **mystr** 1.46x (34.3/50.0) | **mystr** 1.19x | **mystr** 1.26x | **mystr** 2.87x | **mystr** 2.32x |
| intern vs `std::unordered_set` | **mystr** 1.66x (15.1/25.1) | **mystr** 1.65x (15.3/25.2) | **mystr** 1.08x | **mystr** 1.07x | **mystr** 1.75x | **mystr** 1.77x |
| read file vs `std::string` | tie | tie | **mystr** 1.09x~ | std 1.18x~ | std 1.12x~ | std 1.07x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 1.38x (3.4/4.7) | **mystr** 1.18x~ (3.4/4.0) | **mystr** 2.17x~ | **mystr** 1.76x~ | **mystr** 2.58x~ | **mystr** 2.27x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.28x~ (3.6/4.6) | **mystr** 1.11x~ (3.6/4.0) | **mystr** 2.46x~ | **mystr** 1.86x~ | **mystr** 2.76x~ | **mystr** 2.34x~ |
| new vs `std::string` | **mystr** 5.71x (4.5/25.7) | **mystr** 5.56x~ (4.5/25.0) | **mystr** 4.80x~ | **mystr** 5.95x~ | **mystr** 4.76x~ | **mystr** 4.92x~ |
| push_str vs `string()` | **mystr** 3.88x (7.5/29.1) | **mystr** 3.89x~ (7.5/29.2) | **mystr** 3.85x | **mystr** 4.16x | **mystr** 2.18x | **mystr** 2.15x |
| fmt vs `snprintf` | **mystr** 3.02x (21.9/66.1) | **mystr** 3.01x (22.1/66.5) | **mystr** 2.03x~ | **mystr** 1.73x~ | **mystr** 1.30x | **mystr** 1.13x |
| fmt vs `std::format` | n/a | **mystr** 1.45x (22.2/32.2) | n/a | **mystr** 2.54x~ | n/a | **mystr** 2.13x |
| concat vs `+ to_string +` | **mystr** 2.90x (14.9/43.2) | tie | **mystr** 1.52x | **mystr** 1.91x | **mystr** 2.28x | **mystr** 1.71x |
| from_i64 vs `to_string(long long)` | **mystr** 1.66x (8.2/13.6) | **mystr** 1.41x (8.0/11.3) | **mystr** 1.12x | **mystr** 1.47x | **mystr** 2.04x~ | **mystr** 1.39x |
| from_i32 vs `to_string(int)` | **mystr** 1.44x (7.0/10.1) | **mystr** 1.42x (6.9/9.8) | **mystr** 1.13x | **mystr** 1.51x | **mystr** 1.71x | **mystr** 1.51x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.08x (8.3/9.0) | **mystr** 1.11x (8.2/9.1) | **mystr** 1.17x~ | **mystr** 1.53x | **mystr** 1.64x | **mystr** 1.41x |
| eq vs `==` | **mystr** 1.44x (1.6/2.3) | **mystr** 1.44x (1.6/2.3) | **mystr** 2.21x | **mystr** 2.36x | **mystr** 4.21x | **mystr** 4.64x |
| cmp vs `compare` | **mystr** 1.05x (2.2/2.3) | **mystr** 1.05x (2.2/2.3) | **mystr** 1.61x | **mystr** 1.25x | **mystr** 3.21x | **mystr** 3.11x |
| hash (make + hash) vs `std::hash` | **mystr** 3.37x (9.2/31.0) | **mystr** 3.37x (9.2/31.0) | **mystr** 8.65x | **mystr** 8.84x | **mystr** 3.55x | **mystr** 3.43x |
| **hash again (cached)** vs `std::hash` | **mystr** 4.75x (0.8/3.8) | **mystr** 4.75x (0.8/3.8) | **mystr** 45.67x | **mystr** 46.44x | **mystr** 8.56x | **mystr** 8.67x |
| sort (`qsort`, C API) vs `std::sort` | **mystr** 1.65x (50.6/83.3) | **mystr** 1.61x (50.3/81.2) | tie~ | **mystr** 1.13x~ | **mystr** 1.42x~ | **mystr** 1.28x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.70x (49.1/83.6) | **mystr** 1.67x (48.5/81.2) | **mystr** 1.41x | **mystr** 1.55x | **mystr** 1.85x | **mystr** 1.45x |
| intern vs `std::unordered_set` | **mystr** 1.21x (28.9/34.9) | **mystr** 1.20x (28.7/34.5) | **mystr** 2.69x | **mystr** 2.64x | **mystr** 1.19x~ | **mystr** 1.20x |
| read file vs `std::string` | tie | tie | std 1.09x~ | **mystr** 1.04x~ | **mystr** 1.05x~ | **mystr** 1.22x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std.
