# mystr vs std::string — debug build

**Generated 2026-12-07 20:38:58 GMT to 2026-12-07 20:46:38 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, best of 5 timed runs after 4 warm-ups, in each of
5 process runs per configuration; the table shows the median. Unoptimised on both sides: a Debug library and a harness built to match
(`-DMYMEM_BENCH_UNOPTIMISED=ON`).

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

## Where std still wins (debug)

With the optimiser off, mystr wins every row except these:

| row | where | by | why |
|---|---|---|---|
| builder vs `+=` | clang, 64 bytes; MSVC, both sizes | 1.04-1.36x | unoptimised, each `add` is a call that checks the room, calls `memcpy` and returns a result struct; `+=` does about the same work through fewer calls. Clang at 8 bytes is a tie, and MinGW wins 2.8-3.6x. |
| `read file` | clang (1.26-1.27x); others 1.03-1.12x | | debug builds fill discarded arena memory with a pattern to catch use-after-clear, so clearing the arena between reads writes the 1 MiB file's bytes a second time. Release builds don't, and the row ties. |

In debug builds the word-at-a-time copies and compares fall back to one plain
`memcpy` or `memcmp`, and the builder's `add` calls `memcpy` directly. Without
inlining, each fixed-size `memcpy` in the word path is a call of its own: a
16-byte copy became four calls, and the MSVC builder lost 2.1-2.6x before
this change. The same change moved MSVC `eq`/`cmp` from 1.6-2.5x behind to
2.3-2.8x ahead.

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

## 8-byte pieces (SSO) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | tie | tie | std 1.28x | std 1.16x~ | **mystr** 3.56x | **mystr** 3.45x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.03x (21.5/22.2) | **mystr** 1.04x (21.2/22.0) | std 1.29x | std 1.16x~ | **mystr** 3.59x | **mystr** 3.46x |
| new vs `std::string` | **mystr** 1.98x (33.3/65.8) | **mystr** 1.96x (33.9/66.5) | **mystr** 16.01x | **mystr** 16.85x | **mystr** 2.76x | **mystr** 3.16x |
| push_str vs `string()` | **mystr** 2.97x (34.8/103.4) | **mystr** 3.03x (35.0/106.0) | **mystr** 16.57x | **mystr** 17.23x | **mystr** 3.46x | **mystr** 3.75x |
| fmt vs `snprintf` | **mystr** 1.66x (106.5/176.9) | **mystr** 1.63x (109.1/178.3) | **mystr** 7.15x | **mystr** 7.14x | **mystr** 2.25x | **mystr** 2.40x |
| fmt vs `std::format` | n/a | **mystr** 12.99x (109.1/1416.7) | n/a | **mystr** 17.74x | n/a | **mystr** 9.04x |
| concat vs `+ to_string +` | **mystr** 4.29x (86.2/370.2) | **mystr** 4.43x (86.6/383.3) | **mystr** 9.30x | **mystr** 10.99x | **mystr** 7.34x | **mystr** 6.89x |
| from_i64 vs `to_string(long long)` | **mystr** 3.48x (52.6/183.1) | **mystr** 3.54x (52.8/186.7) | **mystr** 17.71x | **mystr** 19.05x | **mystr** 5.12x | **mystr** 5.28x |
| from_i32 vs `to_string(int)` | **mystr** 4.10x (45.5/186.5) | **mystr** 4.10x (46.2/189.4) | **mystr** 16.17x~ | **mystr** 18.69x | **mystr** 5.59x | **mystr** 5.85x |
| from_u32 vs `to_string(unsigned)` | **mystr** 3.21x (57.8/185.3) | **mystr** 3.32x (56.8/188.5) | **mystr** 14.72x | **mystr** 15.35x | **mystr** 5.10x | **mystr** 5.06x |
| eq vs `==` | **mystr** 3.46x (9.3/32.2) | **mystr** 3.42x (9.3/31.8) | **mystr** 2.44x | **mystr** 2.41x | **mystr** 4.51x | **mystr** 3.94x |
| cmp vs `compare` | **mystr** 5.51x (8.8/48.5) | **mystr** 5.49x (8.8/48.3) | **mystr** 2.30x | **mystr** 2.34x | **mystr** 3.84x | **mystr** 3.48x |
| hash (make + hash) vs `std::hash` | **mystr** 2.39x (49.3/117.9) | **mystr** 2.46x (49.4/121.7) | **mystr** 8.44x | **mystr** 8.68x | **mystr** 2.33x | **mystr** 2.64x |
| **hash again (cached)** vs `std::hash` | **mystr** 10.80x (4.6/49.7) | **mystr** 10.83x (4.6/49.8) | **mystr** 6.49x | **mystr** 6.64x | **mystr** 3.37x | **mystr** 3.21x |
| sort (`qsort`, C API) vs `std::sort` | **mystr** 5.11x (200.2/1022.2) | **mystr** 6.02x (201.5/1212.1) | **mystr** 4.97x | **mystr** 5.53x | **mystr** 4.81x~ | **mystr** 4.32x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 4.01x (255.1/1022.2) | **mystr** 4.72x (257.8/1216.4) | **mystr** 3.99x | **mystr** 4.86x | **mystr** 4.21x | **mystr** 3.74x |
| intern vs `std::unordered_set` | **mystr** 2.32x (173.6/402.1) | **mystr** 2.33x (172.9/403.5) | **mystr** 3.24x | **mystr** 3.34x | **mystr** 2.38x | **mystr** 2.22x |
| read file vs `std::string` | std 1.26x (8.311e+04/6.581e+04) | std 1.27x (8.394e+04/6.595e+04) | tie | std 1.05x~ | std 1.03x~ | std 1.12x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 1.24x (27.5/22.2) | std 1.23x (27.2/22.2) | std 1.36x | std 1.04x | **mystr** 2.89x | **mystr** 2.75x |
| builder (reserved) vs `+=` (reserved) | std 1.12x (24.9/22.2) | std 1.13x (25.0/22.1) | std 1.34x | std 1.05x | **mystr** 2.94x | **mystr** 2.81x |
| new vs `std::string` | **mystr** 3.39x (35.9/121.8) | **mystr** 3.39x (36.1/122.3) | **mystr** 23.31x | **mystr** 22.01x | **mystr** 4.36x | **mystr** 4.79x |
| push_str vs `string()` | **mystr** 3.22x (44.9/144.4) | **mystr** 3.28x (44.3/145.5) | **mystr** 21.46x | **mystr** 21.54x | **mystr** 3.63x~ | **mystr** 3.80x |
| fmt vs `snprintf` | **mystr** 1.67x (106.4/177.3) | **mystr** 1.64x (109.0/178.5) | **mystr** 7.13x | **mystr** 7.17x | **mystr** 2.22x~ | **mystr** 2.46x |
| fmt vs `std::format` | n/a | **mystr** 12.99x (109.0/1415.5) | n/a | **mystr** 17.77x | n/a | **mystr** 9.06x |
| concat vs `+ to_string +` | **mystr** 4.28x (86.5/370.2) | **mystr** 4.42x (86.6/382.5) | **mystr** 9.45x | **mystr** 11.08x | **mystr** 7.40x | **mystr** 6.91x |
| from_i64 vs `to_string(long long)` | **mystr** 3.48x (52.5/182.7) | **mystr** 3.54x (52.4/185.4) | **mystr** 17.64x | **mystr** 18.99x | **mystr** 5.13x | **mystr** 5.31x |
| from_i32 vs `to_string(int)` | **mystr** 4.07x (45.5/185.2) | **mystr** 4.07x (46.1/187.5) | **mystr** 16.29x | **mystr** 18.67x | **mystr** 5.62x | **mystr** 5.86x |
| from_u32 vs `to_string(unsigned)` | **mystr** 3.23x (57.4/185.2) | **mystr** 3.32x (56.8/188.8) | **mystr** 14.79x~ | **mystr** 15.49x | **mystr** 5.05x | **mystr** 5.09x |
| eq vs `==` | **mystr** 2.92x (10.2/29.8) | **mystr** 2.87x (10.3/29.6) | **mystr** 2.75x | **mystr** 2.76x | **mystr** 4.38x | **mystr** 3.90x~ |
| cmp vs `compare` | **mystr** 5.09x (9.4/47.8) | **mystr** 5.07x (9.4/47.7) | **mystr** 2.67x | **mystr** 2.68x | **mystr** 3.74x | **mystr** 3.46x~ |
| hash (make + hash) vs `std::hash` | **mystr** 1.75x (124.0/216.6) | **mystr** 1.80x (122.3/220.6) | **mystr** 5.32x | **mystr** 5.35x | **mystr** 1.75x | **mystr** 1.91x |
| **hash again (cached)** vs `std::hash` | **mystr** 17.49x (4.7/82.2) | **mystr** 17.47x (4.7/82.1) | **mystr** 40.65x | **mystr** 41.41x | **mystr** 4.33x | **mystr** 4.14x |
| sort (`qsort`, C API) vs `std::sort` | **mystr** 3.99x (214.6/857.3) | **mystr** 4.97x (215.1/1068.9) | **mystr** 5.12x | **mystr** 5.58x | **mystr** 4.09x~ | **mystr** 3.76x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 3.00x (285.5/857.8) | **mystr** 3.74x (286.7/1071.0) | **mystr** 4.18x | **mystr** 5.03x | **mystr** 3.50x | **mystr** 3.23x |
| intern vs `std::unordered_set` | **mystr** 1.49x (310.5/463.6) | **mystr** 1.49x (309.6/462.8) | **mystr** 2.28x | **mystr** 2.31x | **mystr** 1.42x | **mystr** 1.33x |
| read file vs `std::string` | std 1.26x~ (8.367e+04/6.652e+04) | std 1.27x (8.365e+04/6.609e+04) | std 1.04x~ | std 1.10x | std 1.07x | std 1.12x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std.
