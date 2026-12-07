# mystr vs std::string — release numbers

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

**Timer.** QueryPerformanceCounter on Windows with the system timer
raised to 1 ms (`timeBeginPeriod(1)`) and the counter frequency read once;
`steady_clock` (nanoseconds) on macOS. MSVC and MinGW run under Wine, so their
absolute nanoseconds carry Wine's overhead and are not comparable to clang's
native arm64: use the winner and margin, not the absolutes.

**Build.** Release everywhere: clang `-O2 -DNDEBUG -flto`, MSVC
`/O2 /GL /LTCG`, MinGW `-O2 -DNDEBUG -flto`. Link-time optimisation is on
because it lets the optimiser inline across the mymem/mystr boundary.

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
| builder vs `+=` | **mystr 4.2%** (6.9/7.2) | std 46% (10.2/5.5) | **mystr 18%** | tie | **mystr 37%** | **mystr 20%** |
| new vs `std::string` | std 93% (20.9/1.5) | std 94% (23.7/1.5) | std 95% | std 94% | std 75% | std 84% |
| push_str vs `string()` | std 66% (24.4/8.3) | std 53% (24.5/11.6) | std 80% | std 81% | std 57% | std 68% |
| fmt (vsnprintf) vs `snprintf` | std 16% (124.5/105) | std 9.5% (118.6/107.3) | std 40% | std 32% | std 35% | std 46% |
| fmt (vsnprintf) vs `std::format` | n/a | std 67% (150/50.1) | n/a | std 7.4% | n/a | **mystr 4.2%** |
| concat vs `to_string` | std 46% (125.8/68.1) | std 83% (130.3/22) | std 71% | std 70% | std 59% | std 79% |
| eq vs `==` | **mystr 22%** (3.1/4) | **mystr 22%** (3.1/4) | std 20% | std 20% | **mystr 21%** | **mystr 22%** |
| cmp vs `compare` | **mystr 21%** (3.1/3.9) | **mystr 21%** (3.1/3.9) | std 24% | std 24% | **mystr 26%** | **mystr 23%** |
| hash (miss) | std 86% (25.3/3.6) | std 87% (29.2/3.7) | std 88% | std 88% | std 52% | std 69% |
| **hash cached (hit)** | **mystr 81%** (0.6/3.2) | **mystr 81%** (0.6/3.2) | **mystr 54%** | **mystr 54%** | **mystr 77%** | **mystr 77%** |
| sort vs `std::sort` | std 18% (100/82.2) | std 17% (103.6/86.4) | std 49% | std 38% | std 20% | std 9.1% |
| intern vs `std::set` | std 72% (628.4/177.8) | std 74% (657.7/170.8) | std 80% | std 78% | std 67% | std 67% |
| read file vs `std::string` | std 52% (1.603e+05/7.704e+04) | std 53% (1.651e+05/7.807e+04) | std 13% | std 12% | std 14% | std 19% |
| write file vs `std::string` | **mystr 30%** (1.716e+06/2.467e+06) | **mystr 61%** (5.699e+05/1.461e+06) | tie | **mystr 50%** | **mystr 8.5%** | **mystr 13%** |

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 49% (19.9/10.2) | std 51% (19.6/9.6) | **mystr 19%** | **mystr 15%** | **mystr 17%** | **mystr 4.7%** |
| new vs `std::string` | std 26% (62/46) | std 18% (55.5/45.5) | std 39% | std 42% | std 45% | std 38% |
| push_str vs `string()` | std 7.9% (62.4/57.5) | std 7.6% (60.5/55.9) | std 41% | std 41% | std 25% | std 26% |
| fmt (vsnprintf) vs `snprintf` | std 14% (123.9/106.2) | std 11% (118.3/105) | std 29% | std 33% | std 36% | std 46% |
| fmt (vsnprintf) vs `std::format` | n/a | std 59% (122.3/50.1) | n/a | std 8.9% | n/a | **mystr 7.1%** |
| concat vs `to_string` | std 44% (122.5/69.2) | std 82% (123.1/22) | std 69% | std 71% | std 58% | std 78% |
| eq vs `==` | **mystr 18%** (3.1/3.8) | **mystr 18%** (3.1/3.8) | std 32% | std 28% | **mystr 23%** | **mystr 23%** |
| cmp vs `compare` | **mystr 14%** (3.1/3.6) | **mystr 14%** (3.1/3.6) | std 37% | std 38% | **mystr 23%** | **mystr 23%** |
| hash (miss) | std 70% (166.4/49.6) | std 71% (166.7/48.6) | std 26% | std 24% | std 64% | std 66% |
| **hash cached (hit)** | **mystr 79%** (1.3/6.1) | **mystr 79%** (1.3/6.3) | **mystr 96%** | **mystr 96%** | **mystr 89%** | **mystr 89%** |
| sort vs `std::sort` | std 8.2% (145.7/133.7) | std 13% (147.9/128.8) | std 45% | std 35% | std 22% | std 28% |
| intern vs `std::set` | std 67% (661.2/217) | std 70% (660.5/198.1) | std 77% | std 79% | std 71% | std 71% |
| read file vs `std::string` | std 53% (1.549e+05/7.344e+04) | std 52% (1.543e+05/7.388e+04) | std 9.7% | std 17% | std 10% | std 9.5% |
| write file vs `std::string` | std 36% (9.345e+05/6.018e+05) | **mystr 56%** (6.333e+05/1.451e+06) | **mystr 59%** | **mystr 17%** | tie | std 13% |
