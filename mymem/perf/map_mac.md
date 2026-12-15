# String map vs std::unordered_map - Mac clang, native Release

Date 2026-12-15 05:35. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang (`/usr/bin/c++`), C++23, Release with LTO. Library and harness commit `b11f2a8` plus the map rows in `mystr_bench_test.cpp`. Median of 5 whole runs of `mystr_bench_test --only "map "`.

The map rows compare `mystr_map` (the C API) against `std::unordered_map<std::string, uint64_t>` with the same keys. The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the shakespeare rows use the 86,196 distinct words of `shakespeare.txt`. Both maps and all keys are built before the timed operation; the operation itself is what is timed. A row under 1x whose range reaches 1x is within noise and carries a dagger (†). Losses in bold.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std::unordered_map ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 57.8 | 61.0 | 1.06x | 1.03-1.06x |
| map find (miss) vs unordered_map find | 59.3 | 72.8 | 1.23x | 1.22-1.26x |
| map iterate vs unordered_map iterate | 39.4 | 54.5 | 1.38x | 1.37-1.39x |
| map remove vs unordered_map erase | 41.1 | 56.9 | 1.38x | 1.36-1.40x |
| map insert vs unordered_map | 29.6 | 44.2 | 1.49x | 1.49-1.50x |

## 8-byte pieces (SSO)

| operation | mystr ns | std::unordered_map ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| shakespeare map iterate vs unordered_map | 4,661,541 | 5,049,916 | 1.08x | 1.07-1.14x |
| map find (hit) vs unordered_map find | 58.0 | 64.3 | 1.11x | 1.05-1.13x |
| shakespeare map find (miss) vs unordered_map | 5,891,125 | 6,884,125 | 1.17x | 1.13-1.19x |
| shakespeare map insert vs unordered_map | 3,570,959 | 4,238,500 | 1.19x | 1.17-1.23x |
| map find (miss) vs unordered_map find | 59.3 | 73.6 | 1.24x | 1.20-1.28x |
| shakespeare map find (hit) vs unordered_map | 4,984,291 | 6,265,375 | 1.26x | 1.25-1.32x |
| map remove vs unordered_map erase | 41.0 | 57.3 | 1.40x | 1.38-1.45x |
| map iterate vs unordered_map iterate | 39.0 | 54.7 | 1.40x | 1.37-1.41x |
| map insert vs unordered_map | 29.6 | 44.2 | 1.49x | 1.48-1.51x |

## What the numbers say

Every map operation is now at or ahead of `std::unordered_map` on both the synthetic and the Shakespeare rows. The 80% load factor halves the final table from 131,072 to 65,536 slots at 50,000 entries, so iteration (the previous 0.88x loss) is now 1.38-1.40x, while find/probe and insert also improved. Insert is the largest win (1.49x); find hit is the closest to a tie at 1.06x (synthetic 64-byte).

The earlier page was made with 0.70 load; the `map_mac.md` numbers above are from the current 0.80 build.
