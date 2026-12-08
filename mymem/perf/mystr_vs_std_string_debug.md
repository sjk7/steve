# mystr vs std::string — debug build

**Generated 2026-12-08 04:45:16 GMT to 2026-12-08 04:52:59 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, the median of 5 timed runs after 4 warm-ups, in
each of 5 process runs per configuration; the table shows the median of those.
The two file rows run the two sides alternately instead, 50 runs each (see
below). Debug builds: the harness unoptimised (`-DMYMEM_BENCH_UNOPTIMISED=ON`), the
library as a Debug build makes it: `-O1 -g` on gcc and clang (see
`MYMEM_OPTIMIZE_IN_DEBUG` below), `/Od` on MSVC. The standard library is its
prebuilt, optimised self, as in any real debug build.

**The number is the speedup ratio.** `2.00x` means the winner took half the
time. `tie` is under 3%. A `~` marks a ratio whose two sides moved more than
15% between runs: trust its direction, not its size. MSVC and MinGW run under
Wine, so compare ratios down a column and never compare raw ns across
columns. Absolute times drift with the machine's heat, which is why the
ratios are the result and the nanoseconds are not.

The file rows alternate mystr and std run by run, swapping which goes first,
and take the median of 50 runs a side. Timing all of one side and then all of
the other let the filesystem's state drift in between (dirty pages flushed on
one side's turn): `write file` varied from 0.19x to 4.40x in the same binary,
and earlier reports could only call it `unstable`. Interleaved, ten runs of
the whole bench agreed within 0.90-1.09x, so it is measured now.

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
5. **Same I/O calls.** `fopen`/`fread`/`fwrite`/`fclose` on both sides. Writes
   also flush and sync on both (`fsync`, `_commit` on Windows), because
   `mymem_arena_write_file` does: its 1 means the bytes are on disk. Earlier
   reports had the std side skip the sync.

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

| row | where | by | why |
|---|---|---|---|
| builder vs `+=`, 64 bytes | clang | 1.05-1.14x (a tie with `reserve`) | at 8 bytes mystr now wins 1.25-1.31x on clang. A program built in Debug calls the builder's add out of line (no LTO in Debug), and at 64 bytes that call is the difference. MSVC wins 1.6-2.1x, MinGW 3.2-4.6x. |
| `read file` | clang 1.26-1.27x; others up to 1.13x~ | | debug builds fill discarded arena memory with 0xDD to catch use-after-clear, so clearing the arena between reads writes the 1 MiB file's bytes a second time. Release builds don't, and the row ties. |
| `write file` | a few columns | 1.04-1.10x~ | file I/O noise: every such cell is marked `~`, and other columns go to mystr. A tie. |

The library is built at `-O1` in Debug on gcc and clang (`MYMEM_OPTIMIZE_IN_DEBUG`,
on by default), as libc++ and libstdc++ are optimised even in a debug program.
Built at `-O0`, mystr's debug builder ran at 0.96x of `+=`, because libc++'s
`append` is precompiled optimised code and mystr's was not; at `-O1` it runs
at 1.27x, and every other debug row about doubled. MSVC's Debug runtime checks
(`/RTC1`) cannot be combined with optimisation, so its library stays `/Od`; it
wins the builder anyway.

## What the library does now

These notes replace older ones that described code since rewritten:

- `mystr_fmt` formats the common conversions itself (`%d %i %u %x %X %s %c
  %%`, the `-` and `0` flags, width, and the `h hh l ll z j t` lengths) into a
  stack buffer, then stores the result with `mystr_new_exact`. Anything else
  (floats, precision, `%p`) falls back to `vsnprintf`. It is no longer
  `vsnprintf` underneath, which is why it now beats `snprintf`.
- `mystr_from_i64`, `_u64`, `_i32`, `_u32` write digits two at a time from a
  table; the 32-bit ones use 32-bit division.
- `mystr_new_exact` stores `n` bytes without scanning them for a NUL. A
  string of 16 bytes or fewer takes a path with no calls and no stack frame,
  which link-time optimisation inlines into the caller's loop; longer ones,
  and the rare cases (an unaligned top, uncommitted room), go to an
  out-of-line function. Both write the bytes, then the header, and move the
  arena's top last.
- Hashing is a wyhash-style 128-bit multiply-fold. A string of 16 bytes or
  fewer is hashed inline in the header; the result is cached in the string.
- intern is an open-addressing table of `{offset, hash}` slots, filled in
  place and doubled when full. It survives `pop` and `clear` on its arena.
- `eq` and `cmp` are inline and compare 8 bytes at a time in optimised
  builds; `cmp` byte-swaps to keep `memcmp` order.
- The builder's `add` is inline: only growing the room is a call.
- There is no `MyResult` any more. Everything in mymem and mystr that does
  something returns 1 or 0; pointer returns are NULL on failure; offsets are
  `MYMEM_NO_OFFSET`. `mymem_last_error()` says why, from a thread-local
  buffer written only on failure, so success costs nothing.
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
  built without LTO gets plain calls**: on clang C++20 that measured std
  1.67x ahead on 8-byte `new`, std 1.15x on the 64-byte builder, and mystr
  1.75x ahead on 8-byte `eq`, against a tie, mystr 1.12x and mystr 1.99x
  with LTO (same session).
- Debug builds compile mymem and mystr themselves at `-O1` (gcc and clang),
  as a C++ standard library ships optimised code even to a debug program.
  `-g`, asserts, the 0xCD/0xDD fills and ASan are all kept.
  `MYMEM_OPTIMIZE_IN_DEBUG=OFF` turns it off, to step through the library
  line by line.

## 8-byte pieces (SSO) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| fmt vs `std::format` | n/a | **mystr** 31.02x (28.2/874.7) | n/a | **mystr** 17.84x~ | n/a | **mystr** 13.26x |
| concat vs `+ to_string +` | **mystr** 10.08x (22.9/230.9) | **mystr** 10.01x (23.7/237.2) | **mystr** 20.12x~ | **mystr** 21.42x | **mystr** 14.68x | **mystr** 13.85x |
| from_i32 vs `to_string(int)` | **mystr** 9.58x (12.0/114.9) | **mystr** 9.85x (12.0/118.2) | **mystr** 18.62x | **mystr** 18.96x | **mystr** 9.90x | **mystr** 10.47x~ |
| from_i64 vs `to_string(long long)` | **mystr** 9.33x (12.2/113.8) | **mystr** 9.61x (12.2/117.2) | **mystr** 16.78x | **mystr** 17.59x | **mystr** 9.88x | **mystr** 10.12x~ |
| from_u32 vs `to_string(unsigned)` | **mystr** 7.88x (14.6/115.1) | **mystr** 8.12x (14.5/117.7) | **mystr** 14.87x | **mystr** 16.03x | **mystr** 10.14x~ | **mystr** 9.56x~ |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 7.21x (89.0/641.4) | **mystr** 8.50x (90.4/768.8) | **mystr** 5.76x | **mystr** 6.42x | **mystr** 16.17x | **mystr** 13.70x |
| push_str vs `string()` | **mystr** 4.67x (13.7/64.0) | **mystr** 4.72x (13.8/65.1) | **mystr** 16.87x | **mystr** 17.25x | **mystr** 5.67x | **mystr** 6.15x |
| cmp vs `compare` | **mystr** 11.58x (2.6/30.1) | **mystr** 12.00x~ (2.6/31.2) | **mystr** 2.39x | **mystr** 2.43x | **mystr** 12.50x | **mystr** 11.60x |
| **hash again (cached)** vs `std::hash` | **mystr** 13.52x (2.3/31.1) | **mystr** 13.52x (2.3/31.1) | **mystr** 6.39x | **mystr** 6.50x | **mystr** 3.46x | **mystr** 3.26x |
| hash (make + hash) vs `std::hash` | **mystr** 6.18x (13.0/80.4) | **mystr** 6.38x (12.4/79.1) | **mystr** 8.66x | **mystr** 8.55x | **mystr** 4.72x | **mystr** 5.44x |
| new vs `std::string` | **mystr** 3.11x~ (14.0/43.5) | **mystr** 3.22x~ (12.9/41.5) | **mystr** 16.11x | **mystr** 16.66x | **mystr** 4.26x | **mystr** 4.96x |
| eq vs `==` | **mystr** 7.33x (2.7/19.8) | **mystr** 7.07x~ (2.8/19.8) | **mystr** 2.41x | **mystr** 2.43x | **mystr** 14.29x | **mystr** 12.61x |
| sort (`std::sort`) vs `std::sort` | **mystr** 5.88x (111.3/654.2) | **mystr** 6.63x (114.3/757.7) | **mystr** 4.00x | **mystr** 4.90x | **mystr** 7.55x | **mystr** 6.45x |
| fmt vs `snprintf` | **mystr** 3.87x (28.8/111.4) | **mystr** 4.03x (28.1/113.2) | **mystr** 7.07x | **mystr** 7.18x~ | **mystr** 3.27x | **mystr** 3.60x |
| intern vs `std::unordered_set` | **mystr** 5.39x (46.8/252.3) | **mystr** 5.46x (46.0/251.3) | **mystr** 3.25x~ | **mystr** 3.30x | **mystr** 4.68x | **mystr** 4.65x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.31x~ (10.6/13.9) | **mystr** 1.27x~ (10.9/13.8) | **mystr** 2.08x~ | **mystr** 2.14x | **mystr** 4.56x | **mystr** 4.41x |
| builder vs `+=` | **mystr** 1.25x~ (11.0/13.8) | **mystr** 1.27x~ (10.9/13.8) | **mystr** 2.07x~ | **mystr** 2.12x | **mystr** 4.51x | **mystr** 4.33x |
| read file vs `std::string` | std 1.26x (5.221e+04/4.133e+04) | std 1.27x (5.233e+04/4.126e+04) | std 1.13x~ | tie | std 1.07x~ | std 1.09x~ |
| write file vs `std::string` | **mystr** 1.06x~ (5.253e+05/5.582e+05) | tie~ | tie~ | tie~ | std 1.04x~ | tie~ |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.

## 64-byte pieces (non-SSO / heap) — debug build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| fmt vs `std::format` | n/a | **mystr** 30.44x (28.9/879.7) | n/a | **mystr** 17.60x~ | n/a | **mystr** 13.35x~ |
| **hash again (cached)** vs `std::hash` | **mystr** 21.33x (2.4/51.2) | **mystr** 21.33x (2.4/51.2) | **mystr** 40.02x | **mystr** 40.84x | **mystr** 4.32x | **mystr** 4.23x |
| concat vs `+ to_string +` | **mystr** 10.25x (22.5/230.7) | **mystr** 10.40x (22.7/236.1) | **mystr** 20.10x | **mystr** 21.82x | **mystr** 14.76x | **mystr** 13.60x |
| from_i32 vs `to_string(int)` | **mystr** 9.57x (12.0/114.8) | **mystr** 9.82x (12.0/117.8) | **mystr** 18.22x | **mystr** 18.93x | **mystr** 10.48x | **mystr** 11.06x~ |
| from_i64 vs `to_string(long long)` | **mystr** 9.30x (12.2/113.4) | **mystr** 9.53x (12.2/116.3) | **mystr** 16.97x | **mystr** 17.65x | **mystr** 10.01x | **mystr** 9.79x~ |
| from_u32 vs `to_string(unsigned)` | **mystr** 7.94x (14.5/115.2) | **mystr** 8.08x~ (14.6/117.9) | **mystr** 15.06x | **mystr** 15.93x | **mystr** 10.17x | **mystr** 10.18x~ |
| new vs `std::string` | **mystr** 4.61x (16.8/77.4) | **mystr** 4.57x (16.7/76.3) | **mystr** 21.90x~ | **mystr** 21.64x | **mystr** 5.23x | **mystr** 5.74x |
| push_str vs `string()` | **mystr** 4.92x~ (18.5/91.1) | **mystr** 4.94x (18.5/91.4) | **mystr** 20.20x | **mystr** 21.12x | **mystr** 3.98x | **mystr** 4.15x |
| cmp vs `compare` | **mystr** 9.31x (3.2/29.8) | **mystr** 9.31x (3.2/29.8) | **mystr** 2.93x~ | **mystr** 2.78x~ | **mystr** 11.39x | **mystr** 10.52x |
| eq vs `==` | **mystr** 6.85x (2.7/18.5) | **mystr** 6.81x (2.7/18.4) | **mystr** 2.78x | **mystr** 2.81x~ | **mystr** 15.31x | **mystr** 13.83x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 5.10x (108.4/553.2) | **mystr** 5.79x (116.3/672.9) | **mystr** 5.78x | **mystr** 6.37x | **mystr** 8.56x | **mystr** 7.85x |
| hash (make + hash) vs `std::hash` | **mystr** 7.36x (18.5/136.2) | **mystr** 7.49x (18.7/140.1) | **mystr** 5.28x | **mystr** 5.29x | **mystr** 5.34x | **mystr** 5.63x |
| sort (`std::sort`) vs `std::sort` | **mystr** 4.34x (127.4/553.0) | **mystr** 5.22x (127.8/667.2) | **mystr** 4.19x | **mystr** 4.97x | **mystr** 5.17x | **mystr** 4.56x |
| fmt vs `snprintf` | **mystr** 3.87x (28.8/111.6) | **mystr** 4.00x (28.1/112.5) | **mystr** 7.17x~ | **mystr** 7.17x~ | **mystr** 3.21x | **mystr** 3.32x |
| intern vs `std::unordered_set` | **mystr** 4.90x (59.1/289.5) | **mystr** 4.98x (58.5/291.1) | **mystr** 2.28x | **mystr** 2.24x | **mystr** 3.48x | **mystr** 3.39x |
| builder (reserved) vs `+=` (reserved) | tie~ | tie | **mystr** 1.67x~ | **mystr** 1.70x | **mystr** 4.01x | **mystr** 3.80x |
| builder vs `+=` | std 1.14x~ (16.5/14.5) | std 1.05x (14.5/13.8) | **mystr** 1.61x~ | **mystr** 1.64x | **mystr** 3.32x | **mystr** 3.19x~ |
| read file vs `std::string` | std 1.27x (5.237e+04/4.129e+04) | std 1.27x (5.255e+04/4.151e+04) | std 1.08x | std 1.07x~ | std 1.06x~ | tie |
| write file vs `std::string` | std 1.10x~ (5.821e+05/5.275e+05) | **mystr** 1.05x (5.067e+05/5.327e+05) | tie~ | tie~ | tie~ | std 1.06x~ |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.
