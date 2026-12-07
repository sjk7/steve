# mystr vs std::string — release numbers

Source: `bindings/cpp/perf/mystr_bench_test.cpp`. 50,000 calls per operation,
best of 5 timed runs after 4 untimed warm-ups. AC power, idle machine.

Every column here comes from a **CMake build of this target**, not a
hand-compiled binary, so each one links the library with the same flags it was
built with: same optimisation, same LTO where it is available. Two earlier
tables in this repo were built from ad-hoc `cl.exe` / `g++` command lines and
did not match the library's flags; those numbers are superseded.

How the two sides are kept comparable, since a benchmark that
cheats is worse than none:

- both build their own destination and pay their own copy or allocation
  (`builder`, `new`, `push_str`, and `sort`, which copies on both sides);
- `builder` is measured twice: once plain, and once with the final size
  reserved on **both** sides (`builder (reserved)` vs `+=` with `reserve()`).
  Reserving only the mystr side would compare an arena that never reallocates
  against a `std::string` that copies its whole buffer about 16 times;
- both read the same precomputed input; nothing is formatted inside a timed
  loop unless formatting *is* the operation (`fmt` rows);
- std results are read (a byte is kept) so constructions are not optimised
  away, and the mystr side reads only the length - no hidden hashing, which
  an earlier version of this benchmark did and which inflated every row that
  used it;
- `eq`/`cmp` walk the same pairs with the same loop shape on both sides;
- interning is compared with `std::set` (insert all, then find all), not a
  linear scan;
- the file rows size the file first (`fseek`/`ftell`) then take it in one
  allocation and one `fread`, on both sides, and each side makes and frees its
  own container per call;
- the only deliberate asymmetry is `qsort` vs `std::sort` in the sort row:
  there is no C equivalent to `std::sort` without writing one, and `qsort` is
  what a C caller would use.


**Winner** = faster side. **Margin** = how much faster than the loser, as a
percentage of the loser's time: `(loser - winner) / loser x 100%`. A `tie` is
a difference under 3% (8% for the file rows). `n/a` means the row does not
exist at that standard - `std::format` is C++20 only.

**Timer.** `QueryPerformanceCounter` on Windows with the system timer raised to
1 ms (`timeBeginPeriod(1)`) and the counter frequency read once;
`steady_clock` (nanoseconds) on macOS.

**Build.** Three toolchains, two standards each, all Release:

| column | compiler | flags |
|---|---|---|
| clang | Apple clang, native arm64 | `-O2 -DNDEBUG -flto` |
| MSVC | `cl.exe` 14.52 under Wine | `/O2 /DNDEBUG /GL /LTCG /Zc:__cplusplus` |
| MinGW | `x86_64-w64-mingw32-g++` 14.2 under Wine | `-O2 -DNDEBUG`, **no LTO** |

Link-time optimisation is on because it lets the optimiser inline across the
mymem/mystr boundary. MinGW is the exception: with `-flto` its gcc leaves only
`.gnu.lto_*` IR in each archive member and GNU ld for PE/COFF then resolves no
symbols out of the archive, so that column is built without LTO (see
`cmake/toolchains/mingw-x64.cmake`). Its numbers are therefore mildly
pessimistic against the other two.

**C++20 and MSVC.** The benchmark target is built at the standard selected by
`-DMYMEM_BENCH_CXX_STANDARD` (11 or 20). MSVC also needs `/Zc:__cplusplus`,
without which `__cplusplus` stays `199711` and the `std::format` rows vanish
silently rather than being reported as missing.

**Two readings to be careful of:**

- **Wine absolutes.** MSVC and MinGW run under Wine, so their absolute
  nanoseconds carry Wine's overhead and are not comparable to clang's native
  arm64. Compare winner and margin down a row, not the raw ns across rows.
- **`write file` is reported as `unstable`, not measured.** Across repeated
  runs the same binary on the same machine varied by up to 4x (520 us to
  2.18 ms for the clang C++11 build). That is the filesystem flushing, not
  either library, and no single number would be honest.

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 6% (5.2/4.9) | std 29% (5.0/3.6) | **mystr 19%** | std 4% | **mystr 28%** | **mystr 36%** |
| builder (reserved) vs `+=` (reserved) | tie | std 19% (4.0/3.3) | tie | std 17% | **mystr 33%** | **mystr 54%** |
| new vs `std::string` | std 86% (7.3/1.0) | std 85% (6.8/1.0) | std 90% | std 90% | std 71% | std 80% |
| push_str vs `string()` | std 44% (9.1/5.1) | std 45% (9.2/5.1) | std 62% | std 62% | std 51% | std 53% |
| fmt (vsnprintf) vs `snprintf` | std 11% (74.9/66.8) | std 10% (75.7/67.8) | std 32% | std 34% | std 49% | std 58% |
| fmt (vsnprintf) vs `std::format` | n/a | std 57% (74.0/31.5) | n/a | std 6% | n/a | std 11% |
| concat vs `to_string` | std 41% (74.9/43.9) | std 83% (80.8/14.1) | std 70% | std 71% | std 65% | std 82% |
| eq vs `==` | **mystr 12%** (2.2/2.5) | **mystr 10%** (2.2/2.5) | std 26% | std 16% | std 7% | std 9% |
| cmp vs `compare` | **mystr 10%** (2.2/2.5) | **mystr 14%** (2.2/2.5) | std 8% | std 5% | **mystr 12%** | **mystr 3%** |
| hash (miss) | std 76% (9.7/2.3) | std 77% (9.9/2.3) | std 78% | std 79% | std 46% | std 66% |
| **hash cached (hit)** | **mystr 79%** (0.4/1.9) | **mystr 80%** (0.4/2.0) | **mystr 54%** | **mystr 46%** | **mystr 44%** | **mystr 46%** |
| sort vs `std::sort` | tie | tie | std 29% | std 18% | std 11% | std 11% |
| intern vs `std::set` | tie | tie | std 43% | std 35% | std 32% | std 33% |
| read file vs `std::string` | std 57% (1.127e+05/4.806e+04) | std 61% (1.188e+05/4.665e+04) | std 15% | std 16% | std 7% | std 12% |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 57% (15.4/6.6) | std 59% (14.1/5.8) | **mystr 19%** | **mystr 18%** | std 5% | std 14% |
| builder (reserved) vs `+=` (reserved) | std 58% (10.8/4.5) | std 65% (11.8/4.2) | std 12% | std 13% | std 11% | std 16% |
| new vs `std::string` | **mystr 52%** (14.3/29.6) | **mystr 58%** (12.8/30.6) | **mystr 18%** | **mystr 14%** | std 37% | std 41% |
| push_str vs `string()` | **mystr 51%** (17.6/35.7) | **mystr 56%** (16.6/38.1) | **mystr 16%** | **mystr 17%** | std 25% | std 30% |
| fmt (vsnprintf) vs `snprintf` | std 9% (75.4/68.7) | std 10% (74.3/67.0) | std 30% | std 32% | std 50% | std 53% |
| fmt (vsnprintf) vs `std::format` | n/a | std 57% (74.0/32.0) | n/a | tie | n/a | std 10% |
| concat vs `to_string` | std 40% (74.8/44.8) | std 81% (74.5/14.2) | std 71% | std 72% | std 64% | std 82% |
| eq vs `==` | **mystr 17%** (2.0/2.4) | **mystr 15%** (2.0/2.3) | std 31% | std 22% | std 6% | std 10% |
| cmp vs `compare` | **mystr 15%** (2.0/2.3) | **mystr 13%** (2.0/2.3) | std 16% | std 16% | std 7% | **mystr 6%** |
| hash (miss) | std 48% (59.0/31.0) | std 46% (59.8/32.5) | **mystr 21%** | **mystr 20%** | std 62% | std 65% |
| **hash cached (hit)** | **mystr 79%** (0.8/3.9) | **mystr 79%** (0.8/3.8) | **mystr 96%** | **mystr 96%** | **mystr 79%** | **mystr 80%** |
| sort vs `std::sort` | **mystr 28%** (63.2/87.6) | **mystr 26%** (64.0/86.7) | std 15% | std 6% | std 19% | std 25% |
| intern vs `std::set` | std 51% (278.4/136.7) | std 49% (257.1/130.0) | std 60% | std 59% | std 61% | std 59% |
| read file vs `std::string` | std 59% (1.202e+05/4.969e+04) | std 57% (1.089e+05/4.657e+04) | std 14% | std 14% | std 13% | std 16% |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
