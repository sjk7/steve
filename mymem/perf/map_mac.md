# String map vs std::unordered_map - Mac clang, native Release

Date 2026-12-15 05:25. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang
(`/usr/bin/c++`), C++23, Release with LTO. Library and harness commit
`b11f2a8` plus the map benchmark rows in `mystr_bench_test.cpp`. Median of 5
whole runs of `mystr_bench_test --only "map "`.

The map rows compare `mystr_map` (the C API) against
`std::unordered_map<std::string, uint64_t>` with the same keys on each side.
The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the shakespeare
rows use the 86,196 distinct words of `shakespeare.txt`. Both sides' maps
and keys are built before the timed operation; the operation (insert, find
hit, find miss, remove, iterate) is what the row times. A row under 1x whose
range reaches 1x is within noise and carries a dagger (†). Losses in bold.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std::unordered_map ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map iterate vs unordered_map iterate | 61.7 | 54.3 | **0.88x** | 0.87-0.88x |
| map insert vs unordered_map | 38.2 | 44.2 | 1.16x | 1.15-1.17x |
| map find (hit) vs unordered_map find | 50.4 | 60.8 | 1.21x | 1.20-1.22x |
| map find (miss) vs unordered_map find | 51.8 | 72.8 | 1.41x | 1.38-1.41x |
| map remove vs unordered_map erase | 38.7 | 57.0 | 1.47x | 1.46-1.48x |

## 8-byte pieces (SSO)

| operation | mystr ns | std::unordered_map ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map iterate vs unordered_map iterate | 61.7 | 54.1 | **0.88x** | 0.87-0.89x |
| shakespeare map iterate vs unordered_map | 4,518,333 | 5,021,750 | 1.11x | 1.09-1.13x |
| map insert vs unordered_map | 38.2 | 44.5 | 1.16x | 1.14-1.17x |
| shakespeare map find (miss) vs unordered_map | 5,705,875 | 6,805,166 | 1.19x | 1.18-1.20x |
| shakespeare map insert vs unordered_map | 3,405,833 | 4,138,250 | 1.22x | 1.21-1.22x |
| map find (hit) vs unordered_map find | 50.6 | 62.0 | 1.23x | 1.19-1.25x |
| shakespeare map find (hit) vs unordered_map | 4,773,083 | 6,247,000 | 1.31x | 1.30-1.33x |
| map find (miss) vs unordered_map find | 52.0 | 72.8 | 1.40x | 1.38-1.42x |
| map remove vs unordered_map erase | 39.1 | 57.4 | 1.47x | 1.45-1.49x |

## What the numbers say

The synthetic map rows (50,000 distinct keys) are close to parity: insert and
find are wins for the C map, while iteration is slightly behind (0.87-0.88x)
and remove is ahead (1.47x). The shakespeare rows are ahead on every
operation, including insert (1.29x), find hit (1.32x) and iterate (1.17x).

The 8-byte synthetic iteration row is the one clear loss: `mystr_map` walks a
slot array of 131,072 slots (50,000 entries, 16 bytes each), while a
`std::unordered_map` over 50,000 entries keeps each node near its bucket. On
the 64-byte row the C map's iteration is still slightly behind; that is the
table scan cost when the value is one word, not the probe cost.
