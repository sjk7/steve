# mystr vs std::string — release build

**Generated 2026-12-08 03:37:04 GMT to 2026-12-08 03:38:34 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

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
| `new`, 8 bytes | clang | 1.11x | `std::string` keeps 8 bytes inside itself (SSO) and allocates nothing. mystr writes a 12-byte header and moves the arena's top, through a call: the arena is an opaque handle, so making a string can't inline into the caller. MSVC C++11 ties; at 64 bytes, where std has to allocate, mystr wins 4.6-7.1x. |
| `hash (make + hash)`, 8 bytes | clang; MSVC C++11 | 1.12-1.18x | the row includes `new`, so it inherits the loss above. Hashing the same string again is 3.3-5.8x faster than std. |
| `intern`, 8 bytes | MSVC | 1.11-1.12x | new with this build: MSVC now compiles the library with `/GL`, which the opaque types need (below), and the intern loop came out about 3 ns slower (28.7 to 31.7 ns, same-session A/B). At 64 bytes mystr wins 2.6x. |
| `read file` | four columns | 1.05-1.18x~ | all marked `~`, and other columns go the other way. File I/O noise. |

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

## 8-byte pieces (SSO) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 3.38x~ (1.3/4.4) | **mystr** 2.31x (1.3/3.0) | **mystr** 2.71x~ | **mystr** 2.18x~ | **mystr** 4.73x | **mystr** 3.93x |
| builder (reserved) vs `+=` (reserved) | **mystr** 3.31x~ (1.3/4.3) | **mystr** 2.23x (1.3/2.9) | **mystr** 2.81x~ | **mystr** 2.25x~ | **mystr** 4.67x | **mystr** 3.93x |
| new vs `std::string` | std 1.11x (2.1/1.9) | std 1.11x (2.1/1.9) | tie | **mystr** 1.50x | **mystr** 1.78x~ | **mystr** 1.44x |
| push_str vs `string()` | **mystr** 1.50x (3.8/5.7) | **mystr** 1.54x (3.7/5.7) | **mystr** 1.34x~ | **mystr** 1.73x~ | **mystr** 1.56x | **mystr** 1.42x |
| fmt vs `snprintf` | **mystr** 3.07x (22.1/67.9) | **mystr** 2.99x~ (22.4/66.9) | **mystr** 1.78x~ | **mystr** 2.01x | **mystr** 1.35x | **mystr** 1.36x |
| fmt vs `std::format` | n/a | **mystr** 1.44x (22.2/31.9) | n/a | **mystr** 3.06x | n/a | **mystr** 2.49x~ |
| concat vs `+ to_string +` | **mystr** 4.20x (10.7/44.9) | **mystr** 1.39x~ (10.7/14.9) | **mystr** 2.19x | **mystr** 2.95x~ | **mystr** 2.82x | **mystr** 2.03x |
| from_i64 vs `to_string(long long)` | **mystr** 1.63x (8.2/13.4) | **mystr** 1.43x (8.0/11.4) | **mystr** 1.21x | **mystr** 1.57x | **mystr** 2.24x | **mystr** 1.57x~ |
| from_i32 vs `to_string(int)` | **mystr** 1.46x~ (7.0/10.2) | **mystr** 1.40x (7.0/9.8) | **mystr** 1.12x | **mystr** 1.50x | **mystr** 1.61x~ | **mystr** 1.61x~ |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.10x (8.3/9.1) | **mystr** 1.10x (8.3/9.1) | **mystr** 1.07x~ | **mystr** 1.66x | **mystr** 1.12x~ | **mystr** 1.33x |
| eq vs `==` | **mystr** 1.92x (1.3/2.5) | **mystr** 1.92x (1.3/2.5) | **mystr** 2.50x | **mystr** 2.50x | **mystr** 4.46x | **mystr** 4.92x~ |
| cmp vs `compare` | **mystr** 1.92x (1.3/2.5) | **mystr** 1.92x (1.3/2.5) | **mystr** 2.33x | **mystr** 2.33x | **mystr** 3.87x | **mystr** 4.27x~ |
| hash (make + hash) vs `std::hash` | std 1.18x (3.3/2.8) | std 1.14x (3.2/2.8) | std 1.12x | **mystr** 1.24x | **mystr** 2.20x | **mystr** 1.55x |
| **hash again (cached)** vs `std::hash` | **mystr** 3.33x~ (0.6/2.0) | **mystr** 3.50x (0.6/2.1) | **mystr** 5.00x | **mystr** 5.00x | **mystr** 5.80x | **mystr** 5.80x~ |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.16x (44.2/51.3) | **mystr** 1.14x (44.1/50.4) | **mystr** 1.35x | **mystr** 1.46x~ | **mystr** 2.85x | **mystr** 3.18x |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.50x (34.8/52.3) | **mystr** 1.46x (34.4/50.3) | **mystr** 1.57x | **mystr** 1.72x | **mystr** 2.97x | **mystr** 3.31x |
| intern vs `std::unordered_set` | **mystr** 1.60x (15.7/25.1) | **mystr** 1.63x (15.2/24.8) | std 1.12x | std 1.11x | **mystr** 2.15x | **mystr** 2.29x |
| read file vs `std::string` | tie | tie | std 1.07x~ | tie~ | std 1.18x~ | std 1.05x~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr** 1.30x~ (3.7/4.8) | **mystr** 1.17x~ (3.5/4.1) | **mystr** 2.00x | **mystr** 1.59x~ | **mystr** 2.68x~ | **mystr** 2.32x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.31x (3.6/4.7) | **mystr** 1.11x (3.6/4.0) | **mystr** 2.03x | **mystr** 1.77x~ | **mystr** 2.56x~ | **mystr** 2.50x |
| new vs `std::string` | **mystr** 5.48x (4.6/25.2) | **mystr** 5.67x (4.5/25.5) | **mystr** 6.16x | **mystr** 7.05x~ | **mystr** 4.84x | **mystr** 4.62x |
| push_str vs `string()` | **mystr** 3.89x (7.6/29.6) | **mystr** 3.87x (7.6/29.4) | **mystr** 4.31x | **mystr** 4.41x | **mystr** 2.23x | **mystr** 2.19x |
| fmt vs `snprintf` | **mystr** 3.03x (22.3/67.6) | **mystr** 3.00x (22.2/66.5) | **mystr** 1.82x~ | **mystr** 2.03x | **mystr** 1.39x | **mystr** 1.28x~ |
| fmt vs `std::format` | n/a | **mystr** 1.46x (22.2/32.4) | n/a | **mystr** 2.90x | n/a | **mystr** 2.38x |
| concat vs `+ to_string +` | **mystr** 4.20x (10.8/45.4) | **mystr** 1.33x (11.2/14.9) | **mystr** 2.17x | **mystr** 2.88x | **mystr** 2.83x | **mystr** 2.03x~ |
| from_i64 vs `to_string(long long)` | **mystr** 1.70x (8.1/13.8) | **mystr** 1.41x (8.0/11.3) | **mystr** 1.21x | **mystr** 1.53x | **mystr** 2.24x | **mystr** 1.57x |
| from_i32 vs `to_string(int)` | **mystr** 1.43x (7.2/10.3) | **mystr** 1.40x~ (7.0/9.8) | **mystr** 1.12x~ | **mystr** 1.50x~ | **mystr** 1.68x~ | **mystr** 1.58x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.12x (8.3/9.3) | **mystr** 1.03x (8.7/9.0) | **mystr** 1.12x~ | **mystr** 1.63x~ | tie~ | **mystr** 1.36x~ |
| eq vs `==` | **mystr** 1.50x (1.6/2.4) | **mystr** 1.50x~ (1.6/2.4) | **mystr** 2.07x | **mystr** 2.40x~ | **mystr** 4.21x | **mystr** 4.64x~ |
| cmp vs `compare` | **mystr** 1.05x (2.2/2.3) | tie | **mystr** 1.67x~ | **mystr** 1.67x | **mystr** 3.11x | **mystr** 3.42x~ |
| hash (make + hash) vs `std::hash` | **mystr** 3.66x~ (8.5/31.1) | **mystr** 3.38x (9.2/31.1) | **mystr** 8.82x | **mystr** 8.04x~ | **mystr** 3.56x | **mystr** 3.49x |
| **hash again (cached)** vs `std::hash` | **mystr** 4.75x (0.8/3.8) | **mystr** 4.88x (0.8/3.9) | **mystr** 46.00x | **mystr** 45.44x | **mystr** 9.62x | **mystr** 9.88x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.37x (61.1/84.0) | **mystr** 1.40x (60.4/84.4) | **mystr** 1.40x~ | **mystr** 1.57x~ | **mystr** 1.96x | **mystr** 1.91x |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.80x (48.7/87.6) | **mystr** 1.72x (49.0/84.5) | **mystr** 1.79x~ | **mystr** 1.93x~ | **mystr** 1.87x | **mystr** 1.87x |
| intern vs `std::unordered_set` | **mystr** 1.19x (29.0/34.6) | **mystr** 1.25x (29.0/36.3) | **mystr** 2.65x | **mystr** 2.62x~ | **mystr** 1.22x | **mystr** 1.26x |
| read file vs `std::string` | tie | tie~ | std 1.05x~ | tie~ | **mystr** 1.04x~ | tie~ |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std.
