# mystr vs std::string — release build

**Generated 2026-12-08 04:40:24 GMT to 2026-12-08 04:44:55 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

50,000 calls per operation, the median of 5 timed runs after 4 warm-ups, in
each of 5 process runs per configuration; the table shows the median of those.
The two file rows run the two sides alternately instead, 50 runs each (see
below). Optimised: the library and harness both built Release (`-O3` on clang and MinGW, `/O2` on MSVC).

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

## Where std still wins (release)

mystr wins or ties every row except these:

| row | where | by | why |
|---|---|---|---|
| `new`, 8 bytes | clang C++20 | 1.05x~ (2.0 / 1.9 ns) | `std::string` keeps 8 bytes inside itself (SSO); mystr writes a 12-byte header and the bytes into the arena. This was std 1.11x before short strings got a call-free path that inlines into the caller; it is now a tie on C++11, and mystr wins 1.3-3.7x on MSVC and MinGW. At 64 bytes, where std allocates, mystr wins 4.2-6.9x. |
| `intern`, 8 bytes | MSVC | 1.05-1.07x | MSVC's `/GL` build of the intern loop is about 3 ns slower than its plain build was. clang and MinGW win 1.6-2.0x; at 64 bytes mystr wins 2.7x on MSVC. |
| `read file`, `write file` | some columns | 1.03-1.22x~ | file I/O: the same operation goes the other way in the next column or at the other size, and nearly every such cell is marked `~`. These rows are a tie. |

The 8-byte `hash (make + hash)` row, which inherited `new`'s loss, is now a
mystr win on every column (1.04x on clang).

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

## 8-byte pieces (SSO) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| **hash again (cached)** vs `std::hash` | **mystr** 3.17x (0.6/1.9) | **mystr** 3.17x (0.6/1.9) | **mystr** 5.00x | **mystr** 5.00x | **mystr** 5.80x | **mystr** 5.80x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 3.23x~ (1.3/4.2) | **mystr** 2.31x~ (1.3/3.0) | **mystr** 2.88x~ | **mystr** 2.82x~ | **mystr** 4.73x | **mystr** 3.93x |
| eq vs `==` | **mystr** 2.17x~ (1.2/2.6) | **mystr** 2.08x (1.2/2.5) | **mystr** 2.71x | **mystr** 2.50x | **mystr** 4.46x | **mystr** 4.54x |
| builder vs `+=` | **mystr** 3.31x~ (1.3/4.3) | **mystr** 2.23x~ (1.3/2.9) | **mystr** 1.81x~ | **mystr** 2.35x~ | **mystr** 4.44x | **mystr** 4.00x |
| cmp vs `compare` | **mystr** 1.85x (1.3/2.4) | **mystr** 1.85x (1.3/2.4) | **mystr** 2.33x | **mystr** 2.13x | **mystr** 3.93x | **mystr** 3.87x~ |
| concat vs `+ to_string +` | **mystr** 4.07x (10.9/44.4) | **mystr** 1.38x (10.9/15.0) | **mystr** 2.20x | **mystr** 2.75x~ | **mystr** 2.82x | **mystr** 2.14x~ |
| fmt vs `std::format` | n/a | **mystr** 1.45x (22.2/32.2) | n/a | **mystr** 2.73x | n/a | **mystr** 2.43x |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.49x (34.2/51.1) | **mystr** 1.50x (33.5/50.4) | **mystr** 1.69x | **mystr** 1.78x | **mystr** 3.06x | **mystr** 3.21x |
| fmt vs `snprintf` | **mystr** 3.02x~ (22.2/67.0) | **mystr** 3.02x~ (22.2/67.1) | **mystr** 1.86x | **mystr** 1.84x~ | **mystr** 1.49x | **mystr** 1.28x |
| push_str vs `string()` | **mystr** 1.65x~ (3.4/5.6) | **mystr** 1.65x~ (3.4/5.6) | **mystr** 1.64x | **mystr** 2.00x | **mystr** 1.95x | **mystr** 1.80x |
| new vs `std::string` | tie~ | std 1.05x~ (2.0/1.9) | **mystr** 1.33x | **mystr** 1.91x | **mystr** 3.65x | **mystr** 3.04x |
| from_i64 vs `to_string(long long)` | **mystr** 1.97x (6.9/13.6) | **mystr** 1.62x (6.9/11.2) | **mystr** 1.34x | **mystr** 1.76x | **mystr** 2.33x | **mystr** 1.67x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.18x (43.3/51.2) | **mystr** 1.15x (43.3/49.9) | **mystr** 1.40x | **mystr** 1.51x | **mystr** 3.06x | **mystr** 3.06x |
| from_i32 vs `to_string(int)` | **mystr** 1.56x (6.3/9.8) | **mystr** 1.60x (6.3/10.1) | **mystr** 1.17x | **mystr** 1.56x~ | **mystr** 1.82x | **mystr** 1.65x |
| hash (make + hash) vs `std::hash` | **mystr** 1.04x (2.7/2.8) | **mystr** 1.04x (2.7/2.8) | **mystr** 1.14x | **mystr** 1.49x | **mystr** 3.12x | **mystr** 2.16x~ |
| intern vs `std::unordered_set` | **mystr** 1.61x (15.5/25.0) | **mystr** 1.64x (15.2/24.9) | std 1.05x | std 1.07x | **mystr** 2.04x | **mystr** 1.63x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.29x (7.0/9.0) | **mystr** 1.27x (7.1/9.0) | **mystr** 1.19x | **mystr** 1.73x | **mystr** 1.75x | **mystr** 1.46x |
| write file vs `std::string` | std 1.22x~ (7.549e+05/6.172e+05) | tie | std 1.10x~ | tie~ | **mystr** 1.03x | tie |
| read file vs `std::string` | tie | tie | std 1.05x~ | std 1.03x~ | tie~ | tie~ |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.

## 64-byte pieces (non-SSO / heap) — release build

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| **hash again (cached)** vs `std::hash` | **mystr** 4.75x (0.8/3.8) | **mystr** 4.88x~ (0.8/3.9) | **mystr** 45.67x | **mystr** 45.11x | **mystr** 9.62x | **mystr** 9.62x |
| new vs `std::string` | **mystr** 4.42x~ (5.7/25.2) | **mystr** 4.17x~ (6.3/26.3) | **mystr** 5.46x~ | **mystr** 6.89x | **mystr** 4.88x | **mystr** 4.78x~ |
| hash (make + hash) vs `std::hash` | **mystr** 3.33x (9.3/31.0) | **mystr** 3.15x~ (9.8/30.9) | **mystr** 8.55x | **mystr** 8.98x | **mystr** 3.55x | **mystr** 3.39x |
| push_str vs `string()` | **mystr** 3.52x (8.3/29.2) | **mystr** 3.46x (8.4/29.1) | **mystr** 3.76x~ | **mystr** 3.91x | **mystr** 2.15x | **mystr** 1.99x~ |
| concat vs `+ to_string +` | **mystr** 4.12x (10.8/44.5) | **mystr** 1.40x (10.9/15.3) | **mystr** 2.20x | **mystr** 2.95x~ | **mystr** 2.84x | **mystr** 2.11x |
| eq vs `==` | **mystr** 1.44x (1.6/2.3) | **mystr** 1.44x (1.6/2.3) | **mystr** 2.36x~ | **mystr** 2.29x | **mystr** 4.21x | **mystr** 4.14x |
| fmt vs `std::format` | n/a | **mystr** 1.46x (22.1/32.2) | n/a | **mystr** 2.69x | n/a | **mystr** 2.44x~ |
| fmt vs `snprintf` | **mystr** 2.98x (22.2/66.2) | **mystr** 2.97x (22.3/66.3) | **mystr** 1.89x | **mystr** 1.81x | **mystr** 1.47x | **mystr** 1.27x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.25x~ (3.6/4.5) | tie~ | **mystr** 2.10x~ | **mystr** 2.00x | **mystr** 2.72x | **mystr** 2.45x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.70x (49.2/83.4) | **mystr** 1.64x (49.5/81.2) | **mystr** 1.74x | **mystr** 1.89x | **mystr** 1.89x | **mystr** 1.76x |
| from_i64 vs `to_string(long long)` | **mystr** 1.96x (6.9/13.5) | **mystr** 1.59x (6.9/11.0) | **mystr** 1.35x | **mystr** 1.77x | **mystr** 2.35x | **mystr** 1.66x |
| builder vs `+=` | **mystr** 1.22x~ (3.7/4.5) | **mystr** 1.12x~ (4.2/4.7) | **mystr** 1.81x~ | **mystr** 1.78x | **mystr** 2.74x | **mystr** 2.36x~ |
| cmp vs `compare` | **mystr** 1.05x (2.2/2.3) | tie | **mystr** 1.61x~ | **mystr** 1.61x | **mystr** 3.11x | **mystr** 3.11x~ |
| intern vs `std::unordered_set` | **mystr** 1.22x (28.4/34.7) | **mystr** 1.22x (28.3/34.6) | **mystr** 2.75x | **mystr** 2.72x | **mystr** 1.19x | **mystr** 1.17x |
| from_i32 vs `to_string(int)` | **mystr** 1.57x (6.3/9.9) | **mystr** 1.60x (6.3/10.1) | **mystr** 1.15x | **mystr** 1.55x | **mystr** 1.83x | **mystr** 1.64x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.37x (61.0/83.4) | **mystr** 1.32x (61.2/81.0) | **mystr** 1.34x | **mystr** 1.54x | **mystr** 1.95x | **mystr** 1.77x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.30x~ (7.0/9.1) | **mystr** 1.27x~ (7.1/9.0) | **mystr** 1.18x | **mystr** 1.73x | **mystr** 1.77x | **mystr** 1.46x |
| write file vs `std::string` | **mystr** 1.16x~ (7.608e+05/8.833e+05) | std 1.06x (5.586e+05/5.247e+05) | tie~ | tie~ | tie~ | tie~ |
| read file vs `std::string` | tie | tie | std 1.05x~ | **mystr** 1.05x | tie~ | tie~ |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.
