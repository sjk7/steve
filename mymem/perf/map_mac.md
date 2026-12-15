# String map vs std::unordered_map - Mac clang, native Release

Date 2026-12-15 06:03. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang (`/usr/bin/c++`), C++23, Release with LTO. Library and harness commit `f173d1c` plus the key-arena fix for the map rows. Median of 5 whole runs of `mystr_bench_test --only "map "`.

The map rows compare `mystr_map` (the C API) against `std::unordered_map<std::string, uint64_t>` with the same keys. The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the shakespeare rows use the 86,196 distinct words of `shakespeare.txt`. Both maps and all keys are built before the timed operation; the key copies live in the map's own arena, as `mystr_map` requires (a slot names its key by an offset into that arena). Iteration in the C map uses the `mystr_map_walk_begin` / `mystr_map_walk_next` cursor (one call per entry, no handle lookup per step). A row under 1x whose range reaches 1x is within noise and carries a dagger (†). Losses in bold.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 56.2 | 95.0 | 1.69x | 1.68-1.74x |
| map find (miss) vs unordered_map find | 109.0 | 138.7 | 1.27x | 1.27-1.42x |
| map iterate vs unordered_map iterate | 52.5 | 86.3 | 1.64x | 1.59-1.76x |
| map remove vs unordered_map erase | 57.2 | 94.1 | 1.65x | 1.59-2.33x |
| map insert vs unordered_map | 42.4 | 73.7 | 1.74x | 1.70-1.79x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| shakespeare map iterate vs unordered_map | 4,728,708.0 | 4,962,334.0 | 1.05x | 1.04-1.06x |
| map find (hit) vs unordered_map find | 48.4 | 64.1 | 1.32x | 1.29-1.35x |
| map find (miss) vs unordered_map find | 66.0 | 73.2 | 1.11x | 1.11-1.18x |
| map remove vs unordered_map erase | 49.5 | 57.3 | 1.16x | 1.15-1.17x |
| shakespeare map find (hit) vs unordered_map | 4,993,917.0 | 6,382,459.0 | 1.28x | 1.25-1.40x |
| shakespeare map find (miss) vs unordered_map | 5,883,583.0 | 6,845,042.0 | 1.16x | 1.16-1.19x |
| shakespeare map insert vs unordered_map | 3,570,541.0 | 4,227,958.0 | 1.18x | 1.16-1.20x |
| map iterate vs unordered_map iterate | 46.6 | 55.6 | 1.19x | 1.16-1.25x |
| map insert vs unordered_map | 36.0 | 44.6 | 1.24x | 1.23-1.30x |

## What the numbers say

The map is ahead on every operation, at every size. The 64-byte rows lead most strongly: insert 1.74x, find hit 1.69x, remove 1.65x, iterate 1.64x, find miss 1.27x. On the 8-byte rows insert is 1.24x, find hit 1.32x, iterate 1.19x, remove 1.16x and find miss 1.11x; the Shakespeare rows are 1.05-1.28x. No losses.

These replace the earlier page: those runs were made with the synthetic map keys in a different arena from the map, so the offsets stored in the slots did not point at the keys (the lookup happened to still find the bytes on macOS; on Windows it crashed). The library is unchanged; the harness now copies the keys into the map's arena before timing the operation.
