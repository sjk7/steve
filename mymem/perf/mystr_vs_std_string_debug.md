# mystr vs std::string — debug numbers

Source: `bindings/cpp/perf/mystr_bench_test.cpp`. 20,000 calls per operation, best of 5 timed runs after 4 untimed warm-ups. AC power.

How the two sides are kept comparable, since a benchmark that
cheats is worse than none:

- both build their own destination and pay their own copy or allocation
  (`builder`, `new`, `push_str`, and `sort`, which copies on both sides);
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


**Winner** = faster side. **Margin** = how much faster than the loser, as a percentage of the loser's time: `(loser - winner) / loser x 100%`. A `tie` is a difference under 3% (8% for the file rows).

**Timer.** As for release: `timeBeginPeriod(1)` and a cached
QueryPerformanceFrequency on Windows, `steady_clock` on macOS.

**Build.** Debug everywhere: clang `-O0 -g`, MSVC `/Od /Zi /MTd`,
MinGW `-O0 -g`, all without link-time optimisation (Debug is for stepping
through code, and an LTO link neither helps that nor keeps `-flto` objects
around for a later plain link to trip over). MSVC and MinGW run under Wine, so
absolute nanoseconds are not comparable to clang's native arm64.

Debug matters because it is where bugs are actually found. The point of these
numbers is not that mystr is slower unoptimised - everything is - but that it
does not fall apart: the same rows stay in the same order, and the cached hash
and the builder still hold up, so stepping through a debugger shows the same
shape of program the release build runs.

**One reading to be careful of:** in the clang `builder` column the *std*
side differs between standards - about 7.1-8.0 ns at C++11 against 5.5 ns at
C++20 - while mystr stays at 6.8-7.0. That is libc++'s own `std::string`
growing differently between the two standards, not noise: it is stable across
repeated runs. It is why the clang `builder` row can read mystr-ahead at
C++11 and std-ahead at C++20 for the same code.

## 8-byte pieces (SSO)

Winner over the loser; ns in parentheses for clang, mystr/std.

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 47% (89.4/47.7) | std 34% (35/23) | std 49% | std 44% | **mystr 65%** | **mystr 64%** |
| new vs `std::string` | std 81% (249/47.6) | std 81% (106.8/19.9) | **mystr 45%** | **mystr 43%** | tie | **mystr 4.6%** |
| push_str vs `string()` | std 70% (287.7/86) | std 63% (119.3/43.7) | **mystr 46%** | **mystr 46%** | **mystr 11%** | **mystr 20%** |
| fmt (vsnprintf) vs `snprintf` | std 41% (263.8/155.9) | std 25% (181.4/135.9) | **mystr 15%** | **mystr 16%** | std 9.6% | std 3.0% |
| fmt (vsnprintf) vs `std::format` | n/a | **mystr 86%** (176.4/1264) | n/a | **mystr 55%** | n/a | **mystr 75%** |
| concat vs `to_string` | **mystr 20%** (202.1/251.8) | **mystr 26%** (184.2/247.6) | **mystr 28%** | **mystr 30%** | **mystr 76%** | **mystr 73%** |
| eq vs `==` | **mystr 77%** (7.2/31.8) | **mystr 77%** (7.2/31.7) | **mystr 64%** | **mystr 63%** | **mystr 82%** | **mystr 80%** |
| cmp vs `compare` | **mystr 83%** (8.2/48.2) | **mystr 83%** (8.2/48.4) | **mystr 61%** | **mystr 61%** | **mystr 79%** | **mystr 77%** |
| hash (miss) | std 62% (131.4/50) | std 59% (132.2/53.8) | **mystr 45%** | **mystr 44%** | std 11% | std 17% |
| **hash cached (hit)** | **mystr 91%** (4.4/49.8) | **mystr 91%** (4.4/50.6) | **mystr 83%** | **mystr 83%** | **mystr 70%** | **mystr 68%** |
| sort vs `std::sort` | **mystr 73%** (281.4/1034) | **mystr 77%** (282.7/1230) | **mystr 69%** | **mystr 71%** | **mystr 75%** | **mystr 75%** |
| intern vs `std::set` | std 32% (1728/1183) | std 28% (1719/1231) | std 74% | std 72% | std 22% | **mystr 5.8%** |
| read file vs `std::string` | std 57% (1.718e+05/7.397e+04) | std 53% (1.848e+05/8.658e+04) | tie | tie | std 12% | std 14% |
| write file vs `std::string` | std 29% (2.384e+06/1.682e+06) | **mystr 25%** (8.967e+05/1.196e+06) | **mystr 31%** | tie | tie | std 8.3% |

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 40% (42.8/25.8) | std 45% (48.4/26.5) | tie | std 5.3% | **mystr 44%** | **mystr 45%** |
| new vs `std::string` | std 63% (222.1/82.2) | std 64% (235.8/85.8) | **mystr 57%** | **mystr 58%** | **mystr 10%** | **mystr 7.0%** |
| push_str vs `string()` | std 56% (231.6/101.8) | std 56% (241.4/105.5) | **mystr 59%** | **mystr 58%** | **mystr 18%** | **mystr 12%** |
| fmt (vsnprintf) vs `snprintf` | std 25% (178.4/133.6) | std 24% (178.1/136) | **mystr 15%** | std 11% | **mystr 4.2%** | std 3.5% |
| fmt (vsnprintf) vs `std::format` | n/a | **mystr 86%** (179.7/1263) | n/a | **mystr 57%** | n/a | **mystr 74%** |
| concat vs `to_string` | **mystr 29%** (176/248.2) | **mystr 29%** (176.9/248.4) | **mystr 28%** | **mystr 20%** | **mystr 76%** | **mystr 73%** |
| eq vs `==` | **mystr 73%** (7.8/29.4) | **mystr 72%** (8.4/29.5) | **mystr 68%** | **mystr 68%** | **mystr 82%** | **mystr 80%** |
| cmp vs `compare` | **mystr 81%** (9.2/47.7) | **mystr 80%** (9.3/47.6) | **mystr 64%** | **mystr 64%** | **mystr 79%** | **mystr 77%** |
| hash (miss) | std 73% (530.3/145.7) | std 72% (533.4/148.3) | **mystr 45%** | **mystr 45%** | std 55% | std 57% |
| **hash cached (hit)** | **mystr 95%** (4.6/84.1) | **mystr 94%** (4.6/83.1) | **mystr 97%** | **mystr 97%** | **mystr 77%** | **mystr 76%** |
| sort vs `std::sort` | **mystr 53%** (409.3/871.7) | **mystr 62%** (412.8/1078) | **mystr 67%** | **mystr 69%** | **mystr 65%** | **mystr 67%** |
| intern vs `std::set` | std 55% (2708/1225) | std 54% (2669/1230) | std 63% | std 59% | std 26% | std 25% |
| read file vs `std::string` | std 55% (1.665e+05/7.452e+04) | std 53% (1.584e+05/7.372e+04) | tie | tie | std 11% | std 12% |
| write file vs `std::string` | std 15% (1.072e+06/9.137e+05) | std 40% (1.08e+06/6.498e+05) | **mystr 9.6%** | std 37% | **mystr 20%** | std 46% |
