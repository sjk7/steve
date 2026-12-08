# mystr vs std::string — debug build

**Generated 2026-12-08 14:47:49 GMT to 2026-12-08 15:01:34 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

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
| `read file` | clang 1.26-1.27x; MSVC and MinGW 1.04-1.08x | | debug builds fill discarded arena memory with 0xDD to catch use-after-clear, so clearing the arena between reads writes the 1 MiB file's bytes a second time. Release builds don't, and the row ties. |

The 64-byte builder, std 1.05-1.14x on clang in the previous report, is now
mystr 1.03-1.04x (a tie unreserved on C++23); at 8 bytes mystr wins 1.3x on
clang, 2.0x on MSVC and 4.4-4.6x on MinGW. `write file` ties everywhere.

The library is built at `-O1` in Debug on gcc and clang (`MYMEM_OPTIMIZE_IN_DEBUG`,
on by default), as libc++ and libstdc++ are optimised even in a debug program.
Built at `-O0`, mystr's debug builder ran at 0.96x of `+=`, because libc++'s
`append` is precompiled optimised code and mystr's was not; at `-O1` it runs
at 1.3x, and every other debug row about doubled. MSVC's Debug runtime checks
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
- mystr claims arena space inline whenever the room is already committed:
  in `new`, `fmt`'s fallback, `builder_begin`, `builder_init` and a builder's
  growth. Only a commit, a failure or a rare move calls `mymem_arena_push`.
  Without LTO that took `builder_begin` + add + end from 23.1 to 16.6 ns and
  a builder grown to 1 KB from 128 to 113 ns (clang, same session).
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
  built without LTO gets plain calls**: on clang C++20 (an earlier
  report) that measured std
  1.67x ahead on 8-byte `new`, std 1.15x on the 64-byte builder, and mystr
  1.75x ahead on 8-byte `eq`, against a tie, mystr 1.12x and mystr 1.99x
  with LTO (same session).
- Debug builds compile mymem and mystr themselves at `-O1` (gcc and clang),
  as a C++ standard library ships optimised code even to a debug program.
  `-g`, asserts, the 0xCD/0xDD fills and ASan are all kept.
  `MYMEM_OPTIMIZE_IN_DEBUG=OFF` turns it off, to step through the library
  line by line.

## 8-byte pieces (SSO) — debug build

| operation | clang C++17 | clang C++23 | MSVC C++17 | MSVC C++23 | MinGW C++17 | MinGW C++23 |
|---|---|---|---|---|---|---|
| fmt vs `std::format` | n/a | **mystr** 30.64x (45.6/1397.3) | n/a | **mystr** 18.37x | n/a | **mystr** 21.82x |
| concat vs `+ to_string +` | **mystr** 8.92x (41.5/370.0) | **mystr** 9.14x (41.6/380.4) | **mystr** 20.50x | **mystr** 20.30x | **mystr** 14.82x | **mystr** 12.73x~ |
| from_i32 vs `to_string(int)` | **mystr** 9.59x (19.3/185.1) | **mystr** 9.97x (19.2/191.5) | **mystr** 18.00x | **mystr** 19.24x | **mystr** 11.11x~ | **mystr** 10.60x~ |
| from_i64 vs `to_string(long long)` | **mystr** 9.37x (19.5/182.7) | **mystr** 9.49x (19.7/186.9) | **mystr** 17.01x | **mystr** 17.03x | **mystr** 10.78x | **mystr** 10.62x |
| from_u32 vs `to_string(unsigned)` | **mystr** 7.88x (23.4/184.3) | **mystr** 8.12x (23.6/191.6) | **mystr** 15.31x | **mystr** 15.76x | **mystr** 10.92x~ | **mystr** 10.66x~ |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 7.16x (143.9/1030.9) | **mystr** 8.71x (139.5/1215.0) | **mystr** 5.87x | **mystr** 6.49x~ | **mystr** 13.91x | **mystr** 13.73x |
| push_str vs `string()` | **mystr** 4.65x (22.3/103.8) | **mystr** 4.80x (22.0/105.5) | **mystr** 16.57x | **mystr** 18.10x | **mystr** 6.55x | **mystr** 6.13x |
| cmp vs `compare` | **mystr** 11.83x (4.1/48.5) | **mystr** 11.80x (4.1/48.4) | **mystr** 2.39x | **mystr** 2.39x | **mystr** 12.48x | **mystr** 11.65x~ |
| **hash again (cached)** vs `std::hash` | **mystr** 13.43x (3.7/49.7) | **mystr** 13.46x (3.7/49.8) | **mystr** 6.66x | **mystr** 6.09x | **mystr** 3.43x | **mystr** 3.25x |
| hash (make + hash) vs `std::hash` | **mystr** 6.16x (19.4/119.6) | **mystr** 6.19x (19.7/121.9) | **mystr** 8.38x | **mystr** 8.61x | **mystr** 5.29x | **mystr** 5.48x~ |
| new vs `std::string` | **mystr** 3.19x (20.6/65.8) | **mystr** 3.19x (20.9/66.6) | **mystr** 16.03x | **mystr** 17.22x | **mystr** 4.83x | **mystr** 4.93x |
| eq vs `==` | **mystr** 7.20x (4.4/31.7) | **mystr** 7.68x (4.4/33.8) | **mystr** 2.45x | **mystr** 2.39x | **mystr** 14.45x | **mystr** 12.84x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 5.54x~ (183.9/1019.2) | **mystr** 6.94x (178.0/1235.6) | **mystr** 4.04x | **mystr** 4.97x~ | **mystr** 7.17x | **mystr** 6.47x |
| fmt vs `snprintf` | **mystr** 3.94x (45.6/179.7) | **mystr** 3.99x~ (45.7/182.2) | **mystr** 7.10x | **mystr** 7.33x | **mystr** 3.72x | **mystr** 3.49x |
| intern vs `std::unordered_set` | **mystr** 5.42x~ (75.0/406.3) | **mystr** 5.43x~ (75.2/408.2) | **mystr** 3.28x | **mystr** 3.28x~ | **mystr** 4.71x | **mystr** 4.72x |
| builder vs `+=` | **mystr** 1.30x (16.9/22.0) | **mystr** 1.30x (16.9/22.0) | **mystr** 2.00x | **mystr** 2.03x~ | **mystr** 4.59x | **mystr** 4.42x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.31x (16.8/22.0) | **mystr** 1.28x (17.2/22.0) | **mystr** 1.99x | **mystr** 2.01x | **mystr** 4.64x | **mystr** 4.44x |
| read file vs `std::string` | std 1.27x~ (8.408e+04/6.626e+04) | std 1.27x (8.409e+04/6.631e+04) | tie~ | std 1.08x | std 1.08x~ | std 1.07x~ |
| write file vs `std::string` | tie | tie | tie | tie~ | tie | tie |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.

## 64-byte pieces (non-SSO / heap) — debug build

| operation | clang C++17 | clang C++23 | MSVC C++17 | MSVC C++23 | MinGW C++17 | MinGW C++23 |
|---|---|---|---|---|---|---|
| fmt vs `std::format` | n/a | **mystr** 30.69x (45.6/1399.6) | n/a | **mystr** 18.81x~ | n/a | **mystr** 21.87x~ |
| **hash again (cached)** vs `std::hash` | **mystr** 21.05x (3.9/82.1) | **mystr** 21.41x (3.9/83.5) | **mystr** 40.97x | **mystr** 38.59x | **mystr** 4.44x | **mystr** 4.27x |
| concat vs `+ to_string +` | **mystr** 8.94x (41.8/373.9) | **mystr** 9.20x (41.4/381.0) | **mystr** 20.24x | **mystr** 21.45x~ | **mystr** 14.81x | **mystr** 13.50x~ |
| from_i32 vs `to_string(int)` | **mystr** 9.56x (19.3/184.6) | **mystr** 9.98x (19.2/191.6) | **mystr** 18.15x | **mystr** 16.21x~ | **mystr** 10.97x~ | **mystr** 10.85x |
| from_i64 vs `to_string(long long)` | **mystr** 9.30x~ (19.8/184.2) | **mystr** 9.60x (19.6/188.2) | **mystr** 17.10x | **mystr** 17.62x~ | **mystr** 10.20x | **mystr** 10.42x |
| from_u32 vs `to_string(unsigned)` | **mystr** 7.89x (23.4/184.6) | **mystr** 8.12x (23.5/190.9) | **mystr** 15.39x | **mystr** 15.79x~ | **mystr** 9.51x~ | **mystr** 10.48x~ |
| new vs `std::string` | **mystr** 4.51x (27.5/123.9) | **mystr** 4.58x (26.7/122.4) | **mystr** 22.31x | **mystr** 21.39x | **mystr** 5.38x | **mystr** 5.77x |
| push_str vs `string()` | **mystr** 4.82x (29.9/144.1) | **mystr** 4.83x (30.1/145.3) | **mystr** 20.29x | **mystr** 20.91x | **mystr** 4.20x | **mystr** 4.03x |
| cmp vs `compare` | **mystr** 9.33x (5.1/47.6) | **mystr** 9.41x (5.1/48.0) | **mystr** 2.74x | **mystr** 2.89x | **mystr** 11.36x | **mystr** 10.51x |
| eq vs `==` | **mystr** 6.88x (4.3/29.6) | **mystr** 7.28x (4.3/31.3) | **mystr** 2.76x | **mystr** 2.88x | **mystr** 15.11x | **mystr** 13.68x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 4.90x (175.3/858.5) | **mystr** 6.14x (175.6/1078.5) | **mystr** 5.94x | **mystr** 6.38x | **mystr** 7.85x | **mystr** 7.83x |
| hash (make + hash) vs `std::hash` | **mystr** 7.31x (29.8/217.9) | **mystr** 7.49x (29.4/220.3) | **mystr** 5.18x | **mystr** 5.30x | **mystr** 5.26x | **mystr** 5.63x |
| fmt vs `snprintf` | **mystr** 4.07x (45.6/185.4) | **mystr** 3.98x~ (45.7/181.7) | **mystr** 7.00x | **mystr** 7.47x | **mystr** 3.77x | **mystr** 3.49x |
| sort (`std::sort`) vs `std::sort` | **mystr** 4.20x (203.6/855.1) | **mystr** 5.21x (205.8/1072.9) | **mystr** 4.24x | **mystr** 4.99x | **mystr** 4.87x | **mystr** 4.56x |
| intern vs `std::unordered_set` | **mystr** 5.00x (93.0/464.8) | **mystr** 4.98x (94.1/468.7) | **mystr** 2.26x | **mystr** 2.27x | **mystr** 3.54x | **mystr** 3.47x |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.04x (21.2/22.1) | **mystr** 1.03x (21.4/22.1) | **mystr** 1.89x | **mystr** 1.82x | **mystr** 4.22x | **mystr** 4.11x |
| builder vs `+=` | **mystr** 1.04x (21.8/22.7) | tie | **mystr** 1.86x | **mystr** 1.78x | **mystr** 4.19x | **mystr** 4.00x |
| read file vs `std::string` | std 1.27x (8.408e+04/6.632e+04) | std 1.26x (8.373e+04/6.628e+04) | std 1.04x | std 1.07x~ | std 1.05x | std 1.05x |
| write file vs `std::string` | tie | tie | tie | tie~ | tie | tie |

Debug build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.
