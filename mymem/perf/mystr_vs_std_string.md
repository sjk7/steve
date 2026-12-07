# mystr vs std::string — wall-clock comparison

Source: `bindings/cpp/perf/mystr_bench_test.cpp` (C++ lives under
`bindings/`). 20,000 calls per operation, best of 5 timed runs, one untimed
warm-up. AC power.

**Winner** = faster side. **Margin** = how much faster than the loser, as a
percentage of the loser's time: `(loser - winner) / loser x 100%`. "std 241%"
means std ran in ~29% of mystr's time.

## Small and large strings (SSO vs heap)

Every size-sensitive row is run **twice**: with 8-byte pieces (fits every
stdlib's small-string buffer — libc++ up to 22 chars, libstdc++/MSVC up to 15,
so 8 is SSO everywhere) and with 64-byte pieces (past all of them, so both
sides heap-allocate). This is where a single "9-byte string" benchmark hides
the real cost: SSO lets `std::string` build a short string with **no
allocation**, while mystr always writes a header and bytes into the arena.

## Apples to apples

Both sides do the same work, on the same precomputed input:

- both build their own destination and pay their own copy/alloc
  (`builder`, `new`, `push_str`, `sort` copies the strings on both sides);
- `fmt (vsnprintf) vs snprintf` — **both use printf** (`vsnprintf` into the
  arena vs `snprintf` into a stack buffer then `std::string`). This is the
  fair "format" row. `concat vs to_string` is a second, separately labelled
  row (mystr printf vs `"a"+to_string()+"b"`), not the same operation;
- both compare/hash the same prebuilt strings (`eq`, `cmp`, `hash`);
- `hash cached` = a second hash of an already-hashed string on both sides
  (mystr caches, `std::hash` recomputes);
- interning is compared with **`std::set`** (insert all, find all). The old
  linear one-of-each (O(n²)) straw man was dropped;
- **file rows**: both size the file with `fseek`/`ftell`, then make **one**
  allocation and **one** `fread` — and both make and free their own container
  per call (mystr an arena, std a `std::string`). See the file I/O section.

std results are kept observable (a byte is read) so constructions are not
optimised away.

Two asymmetries were found and removed during an audit of this benchmark:

- **The file-read row reused one arena across iterations** (`clear`) while
  std constructed a `std::string` per call, which handed mystr a free
  allocation and produced a large, false mystr win. Both now construct per
  call.
- **`eq`/`cmp` charged mystr two `NULL` tests per pair that the std side did
  not**, and the std loops carried a per-iteration `if (i > 0)` branch that
  mystr's `for (i = 1; ...)` avoided. The loop shapes are now identical, and
  the generated code was checked to inline `operator==`/`compare` with no
  temporary.

## Builds

| Build | Compiler | Notes |
|---|---|---|
| clang release | Apple clang 21, `-O2 -DNDEBUG` | native arm64 (real absolute ns) |
| clang debug   | Apple clang 21, `-O0 -g` | native arm64 |
| MSVC release  | real `cl.exe` under Wine (`msvc-wine`), `/O2 -MT` | Windows PE, ns inflated by Wine |
| MSVC debug    | real `cl.exe` under Wine (`msvc-wine`), `/Od -MTd` | Windows PE, ns inflated by Wine |
| MinGW release | `x86_64-w64-mingw32-g++` (GCC 16.2), `-O2 -static` | Windows PE, ns inflated by Wine |
| MinGW debug   | `x86_64-w64-mingw32-g++` (GCC 16.2), `-O0 -static` | Windows PE, ns inflated by Wine |

All three compilers also build the benchmark at **C++20** (`-std=c++20` /
`/std:c++20`); the library itself stays C. C++20 adds `std::format` as a
third formatting baseline. At C++11 the `std::format` row is simply absent
(guarded on the feature).

MSVC and MinGW binaries are Windows PE under Wine: compare their
winner/margin, not absolute ns, to clang's native arm64.

## Release — 8-byte pieces (SSO)

Winner and margin over the loser; ns in parentheses as clang mystr/std.
Six configurations: {clang, MSVC, MinGW} x {C++11, C++20}.

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 77% (36.2/8.2) | std 78% (26.4/5.8) | std 54% | std 55% | std 51% | std 56% |
| new vs `std::string` | std 96% (33.9/1.5) | std 95% (52.8/2.7) | std 96% | std 95% | std 84% | std 91% |
| push_str vs `string()` | std 79% (37.3/7.9) | std 78% (37.7/8.3) | std 82% | std 83% | std 73% | std 81% |
| fmt (vsnprintf) vs `snprintf` | std 24% (149.6/114.3) | std 20% (133.3/106.7) | std 36% | std 33% | std 49% | std 53% |
| fmt (vsnprintf) vs `std::format` | n/a | std 60% (132.9/53) | n/a | std 8.1% | n/a | std 7.1% |
| concat vs `to_string` | std 48% (135.3/70.8) | std 71% (134/39.1) | std 71% | std 74% | std 63% | std 82% |
| eq vs `==` | tie | tie | std 23% | std 20% | std 8.0% | std 5.6% |
| cmp vs `compare` | std 4.9% (4.1/3.9) | std 4.9% (4.1/3.9) | std 25% | std 24% | std 8.9% | std 6.4% |
| hash (miss) | std 88% (31/3.8) | std 88% (30.9/3.8) | std 88% | std 88% | std 65% | std 78% |
| **hash cached (hit)** | **mystr 56%** (1.5/3.4) | **mystr 56%** (1.5/3.4) | **mystr 53%** | **mystr 54%** | **mystr 46%** | **mystr 45%** |
| sort vs `std::sort` | std 20% (105.9/84.3) | std 23% (105/80.6) | std 54% | std 57% | std 15% | std 14% |
| intern vs `std::set` | std 77% (765.5/173.8) | std 76% (758.7/185.1) | std 78% | std 77% | std 71% | std 68% |
| read file vs `std::string` | std 54% (1.66e5/7.67e4) | std 54% (1.59e5/7.36e4) | std 13% | std 20% | std 11% | std 14% |
| write file vs `std::string` | tie | mystr 15% | std 12% | mystr 48% | tie | tie |

## Release — 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 93% (155.5/10.5) | std 90% (152.6/14.7) | std 62% | std 63% | std 64% | std 67% |
| new vs `std::string` | std 73% (168.3/45.5) | std 73% (169.5/45.9) | std 74% | std 73% | std 72% | std 74% |
| push_str vs `string()` | std 67% (171.4/55.8) | std 67% (171.5/56.1) | std 71% | std 70% | std 63% | std 65% |
| fmt (vsnprintf) vs `snprintf` | std 18% (129.6/106.1) | std 20% (131.6/105.4) | std 37% | std 35% | std 50% | std 53% |
| fmt (vsnprintf) vs `std::format` | n/a | std 60% (131.6/53.1) | n/a | std 10% | n/a | std 6.8% |
| concat vs `to_string` | std 46% (131.4/70.3) | std 71% (136.4/39.7) | std 73% | std 73% | std 63% | std 81% |
| eq vs `==` | mystr 5.3% (3.6/3.8) | mystr 5.3% (3.6/3.8) | std 33% | std 28% | std 4.0% | std 4.6% |
| cmp vs `compare` | tie | tie | std 38% | std 38% | std 6.9% | std 5.5% |
| hash (miss) | std 70% (166.3/50.1) | std 70% (167.6/50.3) | std 27% | std 28% | std 64% | std 69% |
| **hash cached (hit)** | **mystr 77%** (1.5/6.4) | **mystr 77%** (1.5/6.4) | **mystr 96%** | **mystr 96%** | **mystr 79%** | **mystr 79%** |
| sort vs `std::sort` | std 8.8% (148.8/135.7) | std 12% (148.4/130.8) | std 43% | std 52% | std 30% | std 39% |
| intern vs `std::set` | std 75% (836/206.9) | std 75% (836.6/209.7) | std 77% | std 77% | std 73% | std 71% |
| read file vs `std::string` | std 53% (1.58e5/7.44e4) | std 56% (1.68e5/7.33e4) | std 15% | std 14% | std 14% | std 14% |
| write file vs `std::string` | mystr 42% | tie | mystr 27% | mystr 31% | tie | tie |

**`write file` is not a result.** It is the one row whose direction flips
across the six configurations (tie, mystr 15%, std 12%, mystr 48%, tie, tie
at SSO; and mystr 42%, tie, mystr 27%, mystr 31%, tie, tie at non-SSO). The
time is `write()`+`fsync`, which dwarfs the buffer difference and varies with
OS writeback, so read it as "the buffer does not matter", not as a winner.

`n/a` marks `std::format`, which only exists in the C++20 columns.

## What the SSO split reveals

- **`new` / `push_str` get much closer to std when strings are large.** SSO:
  std builds an 8-byte string with no allocation, mystr ~20x slower. Non-SSO:
  both heap-allocate, and mystr is ~3x slower — the arena's copy is
  competitive once std stops dodging the heap.
- **`builder` is the exception: mystr's loss grows with size** (clang 0.29x at
  8B -> 0.08x at 64B). With SSO, std's `+=` reuses the in-place buffer; at
  64B it reallocates, but mystr still copies each piece through the
  non-inlined `mymem_arena_write`, which dominates for bigger copies.
- **The cached-hash win grows sharply with size** (2.2x at 8B -> 4x at 64B on
  clang; up to ~25x on MSVC under Wine). Recomputing a 64-byte hash is real
  work; a cached load is ~1 ns. This is where memoization pays.
- **`fmt` still trails `snprintf`** by 20–53% across all six configurations.
  The double `vsnprintf` is gone (see below), but one `vsnprintf` plus an
  arena copy is still more than `snprintf` plus a short `std::string`.
- **eq/cmp/sort are within a few ns**; eq is at or near parity (a tie on
  clang, up to std 23% on MSVC, and mystr ahead by 5.3% on clang at 64 B).

## Reading the numbers

- **The one robust release win is the cached hash**, across all three
  compilers and both sizes (mystr 45–96%). `eq` also edges ahead on clang at
  64 B (mystr 5.3%), but that is inside a few ns and should be read as parity.
- `write file` has no winner: its direction flips across the six
  configurations, so it says "the buffer does not matter", not who won.
- Everything else is std, and the causes are: **copy/allocation** (arena vs
  SSO/heap), **`vsnprintf` plus a copy** in fmt, and the **table copy** in
  intern — not general call overhead.
- Thin accessors (`mystr_len`, `cstr`, a hash hit) are ~1 ns.

## Formatting: fixed (one vsnprintf, not two)

`mystr_fmt` used to call `vsnprintf` twice — once to measure, once to write.
It now formats once into a 256-byte stack buffer and copies into the arena
when the result fits (the common case); only output of 256+ bytes takes the
old measure-then-write path. `mystr_builder_add_fmt` got the same fix. That
removed the second `vsnprintf`, but it did **not** make `mystr_fmt` the
winner: it is still a full `vsnprintf` plus a copy into the arena, against
`snprintf` into a buffer plus one `std::string` construction.

Per-call ns, release. `fmt` output is size-independent, so one figure per
method per configuration.

| method | clang 11 | clang 20 | MSVC 11 | MSVC 20 | MinGW 11 | MinGW 20 |
|---|---|---|---|---|---|---|
| **mystr_fmt** (1 `vsnprintf` into stack, then copy) | 150 | 133 | 210 | 176 | 130 | 129 |
| `snprintf` into buffer + `std::string` | 114 | 107 | 134 | 119 | 67 | 61 |
| `std::format` (C++20) | — | 53 | — | 164 | — | 120 |
| `"item " + to_string + ";"` (concat) | 71 | 39 | 61 | 48 | 49 | 24 |

| comparison (mystr vs) | clang 11 | clang 20 | MSVC 11 | MSVC 20 | MinGW 11 | MinGW 20 |
|---|---|---|---|---|---|---|
| vs `snprintf` | std 24% | std 20% | std 36% | std 33% | std 49% | std 53% |
| vs `std::format` | — | std 60% | — | std 8.1% | — | std 7.1% |
| vs concat | std 48% | std 71% | std 71% | std 74% | std 63% | std 82% |

`std::format` speed is very stdlib-dependent: fast on libc++ (53 ns, beating
`mystr_fmt` by 60%), but only a little ahead of `mystr_fmt` on MSVC (164 vs
176) and MinGW (120 vs 129). Concatenation is fastest everywhere for this
simple template, which is the honest baseline for a fixed-shape string.

## Whole-file I/O: mymem_arena_read_file / write_file

New pair: `mymem_arena_read_file` reads a whole file's raw bytes into the
arena, and `mymem_arena_write_file` writes the arena's used bytes to a file
with no header (the missing complement; `mymem_arena_save` is the framed
form). Both sides use the same C stdio `FILE` API on the same 1 MiB binary
file, so it compares arena-vs-owning-buffer, not one I/O library vs another.
`write` flushes with `fflush`+`fsync` (`_commit` on Windows) on both sides,
so the cost is real.

**Both sides do the same thing, by construction.** Each sizes the file first
(`fseek` to END, `ftell`), then takes it in *one* read:

| step | std side | mystr side |
|---|---|---|
| open | `fopen(.., "rb")` | `fopen(.., "rb")` |
| size | `fseek`+`ftell` | `fseek`+`ftell` |
| allocate | one `resize` | one `commit_to`+`mark_used` |
| read | one `fread(size)` | one `fread(size)` |
| close | `fclose` | `fclose` |

No 64 KiB `append` loop, and no syscall per chunk, on either side. An earlier
draft of this document reported a large mystr win here; that was an artifact
of a *different* asymmetry, since removed: mystr reused one arena across all
iterations (`clear`), while std constructed a fresh `std::string` per call.
With both sides paying their own construction per call, **the win does not
survive contact**.

**Read a 1 MiB file**, across all six configurations:

| pieces | clang 11 | clang 20 | MSVC 11 | MSVC 20 | MinGW 11 | MinGW 20 |
|---|---|---|---|---|---|---|
| 8 B (SSO) | std 54% | std 54% | std 13% | std 20% | std 11% | std 14% |
| 64 B (non-SSO) | std 53% | std 56% | std 15% | std 14% | std 14% | std 14% |

mystr loses in all six. On clang (native, no Wine) it loses by about half the
time — 166 us vs 77 us; under Wine the gap narrows to 11–20% because the
virtualised file I/O dominates both sides. The honest summary is: a
whole-arena read is not faster than a size-then-read `std::string`, and one
commit of the full length is not cheaper than one `resize`.

**Write a 1 MiB file:** ~equal, and dominated by the `write()`+`fsync`
syscalls, which are identical on both sides — so the arena buffer vs
`std::string` makes no measurable difference. Absolute times jitter several-
fold run to run (OS writeback), and even the *direction* flips between the
six configurations (tie, mystr 15%, std 12%, mystr 48%, tie, tie at SSO), so
it is reported as a tie, not a winner.

### Two deliberate asymmetries, in std's favour

Kept, and noted rather than "fixed", because removing them would make the
benchmark less honest rather than more:

- **`mymem_arena_read_file` adds a "file grew while reading" `fgetc` guard**
  that the std side has no equivalent of. That is one extra read on mystr — a
  small handicap, so a mystr win could never be an artifact of it.
- **`sort_mystr` uses `qsort`; `sort_std` uses `std::sort`.** There is no C
  equivalent to `std::sort` without writing one, and this is the call a C
  user would actually make. The comparator-function-pointer overhead is real
  and is part of the gap.

## The builder: per-call overhead (reduced)

Two different numbers, and it matters which is which:

- **The table row** (`builder vs +=`) is ns per *call* to `appends_*`, and a
  call builds one string by appending all `n` pieces. clang release is 36 ns
  at 8 B and 155 ns at 64 B — i.e. the whole build, not one append.
- **The per-append cost** is a separate measurement: one builder round of
  1,000 pieces has the add loop as ~95% of the time, `end` ~250 ns, raw
  `memcpy` 432 ns. Per `mystr_builder_add` it was 6.3 ns; the inline
  `mymem_arena_write_fast` for the committed-space case cut it to ~3.9 ns.

The fix is real but not enough to beat std's SSO `+=`, which is a single
inlined append into an existing buffer. The loss is per-append copy overhead,
not the algorithm.

## Debug

Debug flips many rows to mystr because unoptimised `std::string` is large
while mystr's calls stay small — a debug artifact, not real. Judge by Release.
Not reproduced here per-size to keep this readable; the full run prints both.

## Caveats

- MSVC/MinGW absolutes are Wine-inflated; use winner/margin only.
- Margins rounded to whole percent.
- `concat vs to_string` is an idiomatic-std comparison, not printf-vs-printf;
  it is labelled separately from `fmt (vsnprintf) vs snprintf`.
