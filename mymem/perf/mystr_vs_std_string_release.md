# mystr vs std::string — release build

**Generated 2026-12-08 14:42:13 GMT to 2026-12-08 14:47:33 GMT on Darwin arm64: 30 runs, median of 5 per configuration.**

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
| `new`, 8 bytes | clang C++23 | 1.03x (3.2 / 3.1 ns) | `std::string` keeps 8 bytes inside itself (SSO); mystr writes a 12-byte header and the bytes into the arena. A tie on clang C++17; mystr wins 1.3-3.8x on MSVC and MinGW, and 4.4-6.8x at 64 bytes, where std allocates. |
| `cmp`, 64 bytes | clang C++23 | 1.11x (4.1 / 3.7 ns) | mystr's `cmp` compares 8 bytes at a time and byte-swaps the first difference; at 64 bytes libc++'s `compare` is 0.4 ns quicker on C++23. A tie on C++17, and mystr wins 1.7-1.8x on MSVC and 3.1-3.2x on MinGW. At 8 bytes mystr wins everywhere. |
| `intern`, 8 bytes | MSVC | 1.06-1.07x | MSVC's `/GL` build of the intern loop is about 3 ns slower than its plain build was. clang and MinGW win 1.6-2.3x; at 64 bytes mystr wins 2.6-2.7x on MSVC. |

Both file rows are a tie or a mystr win in every column.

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

## 8-byte pieces (SSO) — release build

| operation | clang C++17 | clang C++23 | MSVC C++17 | MSVC C++23 | MinGW C++17 | MinGW C++23 |
|---|---|---|---|---|---|---|
| **hash again (cached)** vs `std::hash` | **mystr** 3.10x (1.0/3.1) | **mystr** 3.10x~ (1.0/3.1) | **mystr** 5.18x | **mystr** 3.56x | **mystr** 5.88x | **mystr** 5.88x~ |
| builder vs `+=` | **mystr** 3.19x (2.1/6.7) | **mystr** 2.19x~ (2.1/4.6) | **mystr** 3.63x~ | **mystr** 2.15x~ | **mystr** 4.71x | **mystr** 4.08x |
| builder (reserved) vs `+=` (reserved) | **mystr** 3.35x (2.0/6.7) | **mystr** 2.30x~ (2.0/4.6) | **mystr** 3.77x~ | **mystr** 2.15x~ | **mystr** 4.71x | **mystr** 3.27x |
| eq vs `==` | **mystr** 2.00x (2.0/4.0) | **mystr** 2.00x (2.0/4.0) | **mystr** 2.48x | **mystr** 2.48x | **mystr** 5.10x~ | **mystr** 4.43x |
| cmp vs `compare` | **mystr** 1.86x (2.1/3.9) | **mystr** 1.50x~ (2.6/3.9) | **mystr** 2.28x | **mystr** 2.28x | **mystr** 4.29x~ | **mystr** 3.83x |
| concat vs `+ to_string +` | **mystr** 4.09x (17.4/71.1) | **mystr** 1.38x~ (17.5/24.2) | **mystr** 2.04x~ | **mystr** 2.68x | **mystr** 2.91x | **mystr** 1.96x~ |
| fmt vs `std::format` | n/a | **mystr** 1.47x~ (35.0/51.6) | n/a | **mystr** 2.58x~ | n/a | **mystr** 2.32x~ |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.50x (54.9/82.4) | **mystr** 1.49x (53.8/80.4) | **mystr** 1.60x~ | **mystr** 1.77x | **mystr** 3.10x | **mystr** 2.82x |
| fmt vs `snprintf` | **mystr** 2.99x (35.5/106.2) | **mystr** 3.03x~ (35.0/106.1) | **mystr** 1.78x~ | **mystr** 1.83x~ | **mystr** 1.39x | **mystr** 1.32x~ |
| new vs `std::string` | tie | std 1.03x (3.2/3.1) | **mystr** 1.31x | **mystr** 1.90x | **mystr** 3.81x | **mystr** 3.22x |
| push_str vs `string()` | **mystr** 1.67x (5.4/9.0) | **mystr** 1.67x~ (5.4/9.0) | **mystr** 1.69x | **mystr** 1.84x~ | **mystr** 1.96x~ | **mystr** 1.80x~ |
| from_i64 vs `to_string(long long)` | **mystr** 1.94x (11.2/21.7) | **mystr** 1.65x~ (11.1/18.3) | **mystr** 1.33x | **mystr** 1.75x | **mystr** 2.30x | **mystr** 1.40x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.18x (69.3/82.0) | **mystr** 1.15x~ (69.9/80.4) | **mystr** 1.18x | **mystr** 1.47x | **mystr** 3.20x~ | **mystr** 2.43x |
| intern vs `std::unordered_set` | **mystr** 1.61x (25.0/40.2) | **mystr** 1.62x (24.5/39.8) | std 1.07x | std 1.06x | **mystr** 2.08x | **mystr** 2.32x |
| from_i32 vs `to_string(int)` | **mystr** 1.56x (10.1/15.8) | **mystr** 1.56x~ (10.1/15.8) | **mystr** 1.15x | **mystr** 1.56x | **mystr** 1.82x | **mystr** 1.43x~ |
| hash (make + hash) vs `std::hash` | tie | tie~ | **mystr** 1.15x | **mystr** 1.48x | **mystr** 3.09x | **mystr** 1.76x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.29x (11.3/14.6) | **mystr** 1.27x (11.3/14.4) | **mystr** 1.23x | **mystr** 1.73x | **mystr** 1.78x | **mystr** 1.31x |
| read file vs `std::string` | tie | tie | tie~ | tie | tie | tie |
| write file vs `std::string` | tie | tie | tie | tie | tie | tie |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.

## 64-byte pieces (non-SSO / heap) — release build

| operation | clang C++17 | clang C++23 | MSVC C++17 | MSVC C++23 | MinGW C++17 | MinGW C++23 |
|---|---|---|---|---|---|---|
| **hash again (cached)** vs `std::hash` | **mystr** 4.77x (1.3/6.2) | **mystr** 4.77x (1.3/6.2) | **mystr** 46.21x | **mystr** 40.81x | **mystr** 9.46x | **mystr** 9.46x~ |
| new vs `std::string` | **mystr** 4.62x~ (9.0/41.6) | **mystr** 4.44x (9.0/40.0) | **mystr** 5.41x~ | **mystr** 6.75x~ | **mystr** 5.16x | **mystr** 4.87x |
| hash (make + hash) vs `std::hash` | **mystr** 3.19x~ (15.5/49.4) | **mystr** 3.20x (15.5/49.6) | **mystr** 7.93x~ | **mystr** 8.80x | **mystr** 3.57x | **mystr** 3.62x |
| push_str vs `string()` | **mystr** 3.59x~ (13.0/46.7) | **mystr** 3.58x (13.0/46.6) | **mystr** 4.09x~ | **mystr** 4.33x | **mystr** 2.28x | **mystr** 2.21x |
| concat vs `+ to_string +` | **mystr** 4.11x (17.5/72.0) | **mystr** 1.39x (17.4/24.1) | **mystr** 2.33x~ | **mystr** 2.75x | **mystr** 2.98x | **mystr** 1.96x~ |
| eq vs `==` | **mystr** 1.42x (2.6/3.7) | **mystr** 1.42x~ (2.6/3.7) | **mystr** 2.36x~ | **mystr** 2.35x | **mystr** 4.39x | **mystr** 4.09x~ |
| fmt vs `std::format` | n/a | **mystr** 1.47x (35.0/51.6) | n/a | **mystr** 2.52x | n/a | **mystr** 2.33x~ |
| fmt vs `snprintf` | **mystr** 2.88x~ (37.4/107.6) | **mystr** 3.04x (35.0/106.3) | **mystr** 1.79x~ | **mystr** 1.90x~ | **mystr** 1.39x | **mystr** 1.29x~ |
| builder vs `+=` | **mystr** 1.43x~ (5.8/8.3) | **mystr** 1.11x (5.7/6.3) | **mystr** 2.27x~ | **mystr** 1.92x~ | **mystr** 2.74x | **mystr** 2.49x |
| cmp vs `compare` | tie | std 1.11x (4.1/3.7) | **mystr** 1.68x | **mystr** 1.79x | **mystr** 3.20x | **mystr** 3.13x~ |
| builder (reserved) vs `+=` (reserved) | **mystr** 1.26x~ (5.8/7.3) | **mystr** 1.11x (5.7/6.3) | **mystr** 2.27x~ | **mystr** 1.71x~ | **mystr** 2.74x | **mystr** 2.27x |
| sort (`std::sort`) vs `std::sort` | **mystr** 1.70x (79.2/134.8) | **mystr** 1.66x (79.1/131.6) | **mystr** 1.72x~ | **mystr** 1.88x | **mystr** 1.87x | **mystr** 1.77x |
| from_i64 vs `to_string(long long)` | **mystr** 1.94x (11.1/21.5) | **mystr** 1.64x (11.1/18.2) | **mystr** 1.37x | **mystr** 1.75x | **mystr** 2.32x | **mystr** 1.41x~ |
| intern vs `std::unordered_set` | **mystr** 1.22x (45.6/55.6) | **mystr** 1.21x (45.9/55.5) | **mystr** 2.67x | **mystr** 2.63x | **mystr** 1.16x | **mystr** 1.25x |
| sort (`mystr_sort`, C API) vs `std::sort` | **mystr** 1.38x (97.6/134.2) | **mystr** 1.34x (97.5/130.4) | **mystr** 1.27x | **mystr** 1.50x | **mystr** 1.97x | **mystr** 1.68x |
| from_i32 vs `to_string(int)` | **mystr** 1.55x (10.1/15.7) | **mystr** 1.56x (10.1/15.8) | **mystr** 1.15x | **mystr** 1.56x | **mystr** 1.83x | **mystr** 1.40x |
| from_u32 vs `to_string(unsigned)` | **mystr** 1.28x (11.3/14.5) | **mystr** 1.27x (11.3/14.4) | **mystr** 1.24x~ | **mystr** 1.73x | **mystr** 1.77x | **mystr** 1.31x |
| read file vs `std::string` | tie | tie | tie | tie | **mystr** 1.05x~ | **mystr** 1.07x |
| write file vs `std::string` | tie | tie | tie | tie | tie | tie |

Release build. Winner over the loser; ns in parentheses for clang, mystr/std. Rows are sorted by the size of the difference, averaged over the columns, largest first, whichever side wins.
