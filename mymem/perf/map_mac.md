# String map vs std::unordered_map - Mac clang, native Release

Date 2026-12-15 06:14. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang (`/usr/bin/c++`), C++23, Release with LTO. Median of 5 whole runs of `mystr_bench_test --only "map "`.

The map rows compare `mystr_map` (the C API) against `std::unordered_map<std::string, uint64_t>` with the same keys. The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the shakespeare rows use the 86,196 distinct words of `shakespeare.txt`. The maps and their keys are built once before the timed calls (the `insert` rows build them inside the timed call, on both sides); each timed row then runs only the operation in its label. The remove rows take every other entry and re-add those same entries on both sides, so the map is whole for the next call. The key copies live in the map's own arena, as `mystr_map` requires (a slot names its key by an offset into that arena). Iteration in the C map uses the `mystr_map_walk_begin` / `mystr_map_walk_next` cursor (one call per entry, no handle lookup per step). A row under 1x whose range reaches 1x is within noise and carries a dagger (†). Losses in bold.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 17.5 | 26.8 | 1.53x | 1.51-1.73x |
| map find (miss) vs unordered_map find | 69.0 | 68.1 | 0.99x † | 0.97-1.06x |
| map iterate vs unordered_map iterate | 13.1 | 16.3 | 1.24x | 1.20-1.28x |
| map insert vs unordered_map | 42.6 | 73.5 | 1.73x | 1.69-1.75x |
| map remove vs unordered_map erase | 29.7 | 63.1 | 2.12x | 2.08-2.17x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| shakespeare map iterate vs unordered_map | 1,619,750.0 | 1,060,291.0 | **0.65x** | 0.64-0.66x |
| map find (hit) vs unordered_map find | 15.1 | 19.7 | 1.30x | 1.28-1.38x |
| map find (miss) vs unordered_map find | 31.5 | 32.4 | 1.03x | 0.98-1.05x |
| map iterate vs unordered_map iterate | 13.1 | 13.9 | 1.06x | 1.04-1.08x |
| shakespeare map find (hit) vs unordered_map | 1,729,292.0 | 2,372,042.0 | 1.37x | 1.21-1.38x |
| shakespeare map find (miss) vs unordered_map | 2,646,375.0 | 2,918,791.0 | 1.10x | 1.10-1.12x |
| shakespeare map insert vs unordered_map | 3,595,042.0 | 4,194,000.0 | 1.17x | 1.15-1.20x |
| map insert vs unordered_map | 35.9 | 44.2 | 1.23x | 1.23-1.24x |
| map remove vs unordered_map erase | 27.0 | 40.5 | 1.50x | 1.47-1.51x |

## What the numbers say

Every synthetic operation is ahead or level: insert 1.23x / 1.73x, find hit 1.30x / 1.53x, remove 1.50x / 2.12x, iterate 1.06x / 1.24x, find miss 1.03x / 0.99x (the 64-byte miss is within noise, hence the dagger).

The one real loss is Shakespeare iteration at 0.65x. The C map walks its 131,072-slot table (65.8% load) and skips empty slots one by one, while `std::unordered_map` walks a linked list of just the 86,196 entries; the sparser the table, the more empty slots to skip. This shows up only when setup is excluded — earlier pages timed the whole map build inside each row, which hid iteration behind inserts and made every row look ahead.

These replace the earlier page: those runs timed map construction inside every row (so the labels overstated the per-operation cost), and before that the synthetic keys lived in a different arena from the map, which did not crash on macOS by accident but did on Windows.
