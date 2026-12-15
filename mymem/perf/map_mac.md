# String map vs std::unordered_map - Mac clang, native Release

Date 2026-12-15 05:42. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang (`/usr/bin/c++`), C++23, Release with LTO. Library and harness commit `d1daba9` plus the walk-cursor API and map rows. Median of 5 whole runs of `mystr_bench_test --only "map "`.

The map rows compare `mystr_map` (the C API) against `std::unordered_map<std::string, uint64_t>` with the same keys. The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the shakespeare rows use the 86,196 distinct words of `shakespeare.txt`. Both maps and all keys are built before the timed operation. Iteration in the C map uses the new `mystr_map_walk_begin` / `mystr_map_walk_next` cursor (one call per entry, no handle lookup per step). A row under 1x whose range reaches 1x is within noise and carries a dagger (†). Losses in bold.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std::unordered_map ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 57.6 | 60.6 | 1.05x | 1.05-1.18x |
| map find (miss) vs unordered_map find | 59.2 | 72.4 | 1.22x | 1.21-1.24x |
| map iterate vs unordered_map iterate | 39.7 | 54.4 | 1.37x | 1.37-1.39x |
| map remove vs unordered_map erase | 41.4 | 57.0 | 1.38x | 1.37-1.40x |
| map insert vs unordered_map | 29.7 | 44.7 | 1.51x | 1.48-1.53x |

## 8-byte pieces (SSO)

| operation | mystr ns | std::unordered_map ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 57.7 | 60.8 | 1.05x | 1.05-1.07x |
| shakespeare map iterate vs unordered_map | 4,755,875 | 5,042,084 | 1.06x | 1.05-1.18x |
| shakespeare map find (miss) vs unordered_map | 5,888,791 | 6,899,709 | 1.17x | 1.16-1.19x |
| shakespeare map insert vs unordered_map | 3,565,333 | 4,199,750 | 1.18x | 1.16-1.19x |
| map find (miss) vs unordered_map find | 59.0 | 72.2 | 1.22x | 1.21-1.26x |
| shakespeare map find (hit) vs unordered_map | 5,011,500 | 6,376,458 | 1.27x | 1.25-1.37x |
| map iterate vs unordered_map iterate | 39.5 | 54.0 | 1.37x | 1.37-1.45x |
| map remove vs unordered_map erase | 41.5 | 56.8 | 1.37x | 1.37-1.44x |
| map insert vs unordered_map | 29.5 | 44.2 | 1.50x | 1.49-1.51x |

## What the numbers say

The map is ahead on every operation. Insert is the largest win (1.50x); find hit is the closest to a tie at 1.05x. Iteration, which was the previous loss, is now 1.37x on the synthetic rows with the walk cursor (and was 1.38x with an 80% load factor even from the older first/next calls). Shakespeare rows are ahead on every operation too (1.06-1.27x).
