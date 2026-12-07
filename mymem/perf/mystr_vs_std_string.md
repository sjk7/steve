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

**Timer resolution.** On Windows the benchmark calls `timeBeginPeriod(1)`
before timing and `timeEndPeriod(1)` after. At the default granularity the
scheduler rounds a sub-millisecond measurement, which is precisely the noise
this must not have. The counter frequency is read once, not on every reading.
macOS needs no equivalent: `steady_clock` is `mach_absolute_time`, already
nanoseconds.

## Release — 8-byte pieces (SSO)

Winner and margin over the loser; ns in parentheses as clang mystr/std.
Six configurations: {clang, MSVC, MinGW} x {C++11, C++20}.

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | **mystr 18%** (5.8/7.1) | **mystr 3.3%** (5.9/6.1) | **mystr 10%** | **mystr 10%** | **mystr 25%** | **mystr 19%** |
| new vs `std::string` | std 94% (26.2/1.5) | std 94% (25.9/1.5) | std 95% | std 95% | std 82% | std 88% |
| push_str vs `string()` | std 72% (28.6/7.9) | std 73% (28.9/7.9) | std 81% | std 81% | std 70% | std 76% |
| fmt (vsnprintf) vs `snprintf` | std 14% (123.7/105.8) | std 14% (122.3/105.6) | std 33% | std 32% | std 47% | std 52% |
| fmt (vsnprintf) vs `std::format` | n/a | std 56% (122.6/53.5) | n/a | std 5.7% | n/a | tie |
| concat vs `to_string` | std 43% (123.1/70.2) | std 68% (123.6/39.2) | std 69% | std 73% | std 62% | std 82% |
| eq vs `==` | tie | tie | std 14% | std 21% | std 3.0% | std 5.6% |
| cmp vs `compare` | std 4.9% (4.1/3.9) | std 4.9% (4.1/3.9) | std 25% | std 24% | std 8.0% | tie |
| hash (miss) | std 88% (31.8/3.8) | std 88% (31.8/3.8) | std 87% | std 88% | std 66% | std 74% |
| **hash cached (hit)** | **mystr 56%** (1.5/3.4) | **mystr 56%** (1.5/3.4) | **mystr 54%** | **mystr 54%** | **mystr 46%** | **mystr 45%** |
| sort vs `std::sort` | std 22% (104.9/82.2) | std 23% (105.2/81.4) | std 36% | std 38% | std 18% | std 18% |
| intern vs `std::set` | std 77% (766.4/177.9) | std 77% (779.5/177.7) | std 77% | std 77% | std 72% | std 70% |
| read file vs `std::string` | std 53% (1.56e5/7.33e4) | std 54% (1.61e5/7.45e4) | std 16% | std 12% | std 17% | std 9.1% |
| write file vs `std::string` | mystr 51% | std 39% | std 21% | tie | std 50% | mystr 21% |

## Release — 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 48% (20.1/10.5) | std 54% (20.9/9.6) | **mystr 11%** | **mystr 13%** | **mystr 6.6%** | tie |
| new vs `std::string` | std 23% (61/46.7) | std 20% (60.4/48.6) | std 39% | std 42% | std 44% | std 40% |
| push_str vs `string()` | std 21% (70.9/55.9) | std 19% (68.9/55.5) | std 42% | std 44% | std 28% | std 30% |
| fmt (vsnprintf) vs `snprintf` | std 16% (126.2/106.3) | std 15% (127.4/108.6) | std 34% | std 35% | std 48% | std 51% |
| fmt (vsnprintf) vs `std::format` | n/a | std 57% (123.4/52.6) | n/a | std 7.9% | n/a | mystr 3.4% |
| concat vs `to_string` | std 43% (122.3/70) | std 69% (127.9/39.1) | std 69% | std 73% | std 62% | std 81% |
| eq vs `==` | **mystr 5.3%** (3.6/3.8) | **mystr 5.3%** (3.6/3.8) | std 31% | std 27% | tie | std 4.6% |
| cmp vs `compare` | tie | std 5.3% (3.8/3.6) | std 38% | std 38% | std 6.9% | std 11% |
| hash (miss) | std 71% (168.4/49.3) | std 70% (167.4/50) | std 22% | std 25% | std 64% | std 66% |
| **hash cached (hit)** | **mystr 77%** (1.5/6.4) | **mystr 77%** (1.5/6.4) | **mystr 96%** | **mystr 96%** | **mystr 80%** | **mystr 79%** |
| sort vs `std::sort` | std 9.1% (148/134.6) | std 14% (150.1/129.5) | std 26% | std 33% | std 31% | std 34% |
| intern vs `std::set` | std 76% (840.3/198.7) | std 76% (844.2/205.6) | std 77% | std 77% | std 74% | std 73% |
| read file vs `std::string` | std 54% (1.61e5/7.42e4) | std 56% (1.68e5/7.45e4) | std 8.4% | std 12% | std 12% | std 12% |
| write file vs `std::string` | tie | std 22% | **mystr 61%** | std 8.3% | std 33% | tie |

**`write file` is not a result.** Its direction flips across the six
configurations (mystr 51%, std 39%, std 21%, tie, std 50%, mystr 21% at SSO).
The time is `write()`+`fsync`, which dwarfs the buffer difference and varies
with OS writeback, so read it as "the buffer does not matter", not as a
winner.

`n/a` marks `std::format`, which only exists in the C++20 columns.
A `tie` is a difference under 3% (8% for the file rows).

## What the SSO split reveals

- **`new` / `push_str` are much closer to std when strings are large.** SSO:
  std builds an 8-byte string with no allocation at all, so it wins by 82–95%.
  Non-SSO: both heap-allocate, and the gap falls to 19–44% — the arena's copy
  is competitive once std stops dodging the heap.
- **`builder` now wins at SSO on every compiler** (mystr 3.3–25%) and wins or
  ties at 64 B on MSVC and MinGW, losing only on clang (std 48–54%). See "The
  builder" below: the per-add copy is inlined now, and the out-of-line memcpy
  call it used to pay on every append was most of mystr's disadvantage.
- **The cached-hash win grows sharply with size** (2.2x at 8 B -> 4x at 64 B
  on clang; up to 25x on MSVC under Wine). Recomputing a 64-byte hash is real
  work; a cached load is ~1 ns. This is where memoization pays.
- **`fmt` trails `snprintf`** by 14–52% across the six configurations. The
  double `vsnprintf` is gone (see below), but one `vsnprintf` plus an arena
  copy is still more than `snprintf` plus a short `std::string`.
- **eq/cmp/sort are within a few ns**; eq is at or near parity (tie or mystr
  ahead on clang, up to std 31% on MSVC).

## Reading the numbers

- **mystr wins the cached hash everywhere** (45–96%), and **the builder at
  SSO everywhere** (3.3–25%). `eq` edges ahead on clang at 64 B (5.3%), but
  that is inside a few ns and should be read as parity.
- `write file` has no winner: its direction flips across the six
  configurations, so it says "the buffer does not matter", not who won.
- The remaining losses are std's, and the causes are specific, not general
  call overhead: **copy/allocation** (arena vs SSO/heap) in `new`/`push_str`,
  **`vsnprintf` plus a copy** in fmt, and the **table copy** in intern.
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
| **mystr_fmt** (1 `vsnprintf` into stack, then copy) | 124 | 122 | 198 | 176 | 124 | 124 |
| `snprintf` into buffer + `std::string` | 106 | 106 | 133 | 117 | 66 | 60 |
| `std::format` (C++20) | — | 54 | — | 166 | — | 127 |
| `"item " + to_string + ";"` (concat) | 70 | 39 | 62 | 47 | 49 | 24 |

| comparison (mystr vs) | clang 11 | clang 20 | MSVC 11 | MSVC 20 | MinGW 11 | MinGW 20 |
|---|---|---|---|---|---|---|
| vs `snprintf` | std 14% | std 14% | std 33% | std 32% | std 47% | std 52% |
| vs `std::format` | — | std 56% | — | std 5.7% | — | tie |
| vs concat | std 43% | std 68% | std 69% | std 73% | std 62% | std 82% |

`std::format` speed is very stdlib-dependent: fast on libc++ (54 ns, beating
`mystr_fmt` by 56%), a little ahead of `mystr_fmt` on MSVC (166 vs 176), and
**level with it on MinGW** (127 vs 124 — a tie). Concatenation is fastest
everywhere for this simple template, which is the honest baseline for a
fixed-shape string.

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
| 8 B (SSO) | std 53% | std 54% | std 16% | std 12% | std 17% | std 9.1% |
| 64 B (non-SSO) | std 54% | std 56% | std 8.4% | std 12% | std 12% | std 12% |

mystr loses in all six. On clang (native, no Wine) it loses by about half the
time — 156 us vs 73 us; under Wine the gap narrows to 8–17% because the
virtualised file I/O dominates both sides. The honest summary is: a
whole-arena read is not faster than a size-then-read `std::string`, and one
commit of the full length is not cheaper than one `resize`.

**Write a 1 MiB file:** ~equal, and dominated by the `write()`+`fsync`
syscalls, which are identical on both sides — so the arena buffer vs
`std::string` makes no measurable difference. Absolute times jitter several-
fold run to run (OS writeback), and even the *direction* flips between the
six configurations (tie, mystr 15%, std 12%, mystr 48%, tie, tie at SSO), so
it is reported as a tie, not a winner.

### One deliberate asymmetry, in std's favour

Kept, and noted rather than "fixed", because removing it would make the
comparison less honest rather than more:

- **`sort_mystr` uses `qsort`; `sort_std` uses `std::sort`.** There is no C
  equivalent to `std::sort` without writing one, and this is the call a C
  user would actually make. The comparator-function-pointer overhead is real
  and is part of the gap.

`mymem_arena_read_file` used to carry a "file grew while reading" check, which
charged mystr an extra byte read for behaviour no caller wants and std does
not have. It was removed: reading `length` bytes returns those bytes. The
remaining `fgetc` tests are unrelated to this - `mymem_arena_load` checks a
save file against the length in its own header (a truncated or over-long file
is corrupt), and `append_raw_file` tests whether more file remains after the
arena filled, which is how it reports "does not fit" without sizing first.

## The builder: two bugs, both fixed

The builder row used to show mystr losing every configuration. Two separate
defects caused that, and finding the first one discredited most of the earlier
numbers in this document.

**1. The benchmark charged mystr a full-string hash the std side never did.**
`sum_of()` — the helper every row used to keep results observable — returned
`mystr_len(s) + mystr_hash(s)`. On the builder that hashed the whole 160 KB
result, a full FNV pass, so `builder` read 27.5 ns at 8 B instead of 7.8. The
same inflation hit `new`, `push_str`, `fmt` and `intern`, which is why mystr
looked two to four times slower there than it is. `sum_of()` now returns the
length only, the exact analogue of `s.size()`; the hash rows do their own
hashing explicitly. **Every number in this document was re-measured after this
fix.**

**2. Every `mystr_builder_add` made an out-of-line `memcpy` call.** With a
runtime `size`, the compiler cannot inline the copy, so an eight-byte append
paid a full function call with its prologue and epilogue — measured at 8.1 ns
per add, against 0.56 ns for a straight-line eight-byte copy. Two changes:

- `mymem_arena_write_fast` copies short pieces (16 bytes or fewer) with word
  loads and stores instead of calling `memcpy`.
- `mystr_builder_add` keeps its failure path in a separate out-of-line helper,
  so the success path is straight-line.

Per-add: **8.1 ns -> 5.6 ns** on clang release (a 31% cut); the theoretical
floor, a bare inlined eight-byte copy, is 0.56 ns.

The table row is ns per *call* to `appends_*`, and a call builds one string by
appending all `n` pieces, so it is ns per append. After both fixes the builder
wins at 8 B on all three compilers (5.8 vs 7.1 ns on clang) and wins or ties
at 64 B on MSVC and MinGW. It still loses at 64 B on clang (20.1 vs 10.5 ns):
at that size std reallocates but copies with a vectorised block move, and the
per-append call overhead shows.

## Why every MyStr carries a hash

`MyStr` is `len, hash, arena, bytes[]` — 12 bytes before the text. Most
strings never need a hash, so the field looks like waste. It is there for two
reasons, and both are measured:

- **The intern table needs it.** `table_put`/lookup probe by hash; without a
  stored hash every intern operation would recompute it, and interning is
  already the slowest row (std 76% ahead).
- **When it is used, it is the one thing mystr wins outright.** A cached hit
  is a 1.5 ns load at any size, while `std::hash` recomputes and scales with
  the bytes (3.4 ns at 8 B, 6.4 ns at 64 B, 66.9 ns at 64 B on MSVC). That is
  mystr 45-96% ahead, the most robust win in the table, and it grows with
  string size.

The cost is 4 bytes per string that a hash-free design would not pay. Whether
that trade is right is a design question, not a benchmark one: it is a good
deal for a table-backed workload and pure overhead for a workload that only
builds strings and never hashes them.

`mystr_eq` and `mystr_cmp` do **not** use the hash, so equality and ordering
work on any string, interned or not.

## Where the per-append time goes

Bisecting one `mystr_builder_add` of an 8-byte piece (clang release, `-O3`):

| what runs | ns per append |
|---|---|
| `mymem_arena_write_fast(a, ...)`, arena pointer hoisted | 2.6 |
| the same through `b->arena` on each iteration | 4.4 |
| `+ b->len += n` | 4.9 |
| the whole `mystr_builder_add` | 5.4 |
| a bare inlined 8-byte copy (the floor) | 0.56 |

Two things stand out and neither is what it looks like:

- **The null checks are not the cost.** Both are in the release build (two
  `cbz` instructions), and removing them changes nothing measurable.
- **`MyResult` is not the cost either.** Returning a 24-byte struct did not
  move the figure; a version with an `int` return measured the same.

The 1.8 ns between rows 1 and 2 is load-after-store aliasing: the compiler
cannot hoist `b->arena` out of the loop because `write_fast` may write through
`b`. Hoisting it by hand in the test loop recovers the whole 1.8 ns. A caller
appending in a tight loop should hoist the arena pointer; that is a caller
pattern, not something the library can do inside a per-call function.

### Why there is no `restrict` on the write path

`restrict` on `write_fast`'s `data` would be a lie, and a dangerous one:
`mystr_builder_add_str` appends a string's bytes *that are already in the same
arena*, so source and destination legitimately alias, and a self-append is a
supported operation. `restrict` there is undefined behaviour that would
corrupt real programs.

**`memmove` is not the way out either, but not because it is slow.** It was
measured on every toolchain this project targets, not just the Mac, because
the CRT's `memmove` is a different implementation from its `memcpy` on
Windows and "free on Apple silicon" proves nothing there:

| size | Clang/arm64 (macOS) | MinGW/GCC | MSVC | clang-cl |
|---|---|---|---|---|
| 8 B | 0.93x | 1.00x | 1.00x | 1.00x |
| 16 B | — | 1.04x | 0.99x | 1.00x |
| 64 B | 1.00x | 0.96x | 0.99x | 0.99x |
| 256 B | — | 1.02x | 1.00x | 1.00x |
| 1 KiB | 0.94x | 0.87x | 0.97x | 0.99x |
| 64 KiB | 1.00x | 1.03x | 1.09x | 1.07x |

`memmove / memcpy`, same pointers, forward-overlap included, and every loop
keeps its result live so nothing is elided (the first attempt at this
measured 0.000 ns - clang-cl had hoisted the whole loop out). So `memmove` is
free on all four: 0.87x to 1.09x, which is run-to-run noise. Windows figures
are Wine, so the absolute numbers carry Wine's overhead; the *ratio* of two
CRT functions measured the same way is what matters, and it is 1.0.

This mattered to check rather than assume: MSVC's `memmove` and `memcpy` are
separate implementations in `ucrtbase`, and clang-cl mixes LLVM's optimiser
with the MSVC CRT, so "free on Apple silicon" said nothing about either.

Swapping it into `write_fast` was measured too: 7.0 vs 6.8 ns, no change. It
buys nothing because the code is **already correct**: an arena append always
writes *above* `used_bytes` while the source is *below* it, so any overlap is
a forward overlap (`dst > src`), and a forward copy is safe for that case by
definition. `memcpy` stays, because it states the intended non-overlap in the
code.

`restrict` is applied where it is provably safe - the whole-file functions,
where the arena and the file name are separate objects and nothing is written
through the name.

Two library-level changes measured here were **not** worth making:

- **`MyStr` accessors (`mystr_len`, `mystr_cstr`) cost 1.53 ns as cross-unit
  calls**, against ~0 inlined. But inlining them means publishing the `MyStr`
  layout, and "all types are opaque" is a stated invariant of this header
  (the layout is part of the save/load contract). Left opaque on purpose.
- **Merging `mystr` and `mymem` into one static library changes nothing** - a
  static archive's members are compiled independently either way. **LTO is
  the real lever**: 5.5 -> 5.1 ns per append, about 8%. Worth having, because
  it is free, but not the fix.

## Debug

Debug flips many rows to mystr because unoptimised `std::string` is large
while mystr's calls stay small — a debug artifact, not real. Judge by Release.
Not reproduced here per-size to keep this readable; the full run prints both.

## Caveats

- MSVC/MinGW absolutes are Wine-inflated; use winner/margin only.
- Margins rounded to whole percent.
- `concat vs to_string` is an idiomatic-std comparison, not printf-vs-printf;
  it is labelled separately from `fmt (vsnprintf) vs snprintf`.
