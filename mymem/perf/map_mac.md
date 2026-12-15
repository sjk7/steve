# String map vs std::unordered_map - Mac clang, native Release

> **Out of date (2026-12-15):** the map and the harness changed after this page was made (commits ffaa702, 05fabb7). The map gained `mystr_map_reserve`, a one-probe put and a stored-key match. The harness now reserves on both insert sides, splits find (hit) into "stored key" and "bytes" rows, and makes the miss keys outside the timing. The page is remade on mains power; until then, the CI A/B results in the commit messages are the current figures.

Date 2026-12-15 06:22. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang (`/usr/bin/c++`), C++23, Release with LTO. Median of 5 whole runs of `mystr_bench_test --only "map "`.

The map rows compare `mystr_map` (the C API) against `std::unordered_map<std::string, uint64_t>` with the same keys. The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the shakespeare rows use the 86,196 distinct words of `shakespeare.txt`. The maps and their keys are built once before the timed calls (the `insert` rows build them inside the timed call, on both sides); each timed row then runs only the operation in its label. The remove rows take every other entry and re-add those same entries on both sides, so the map is whole for the next call. The key copies live in the map's own arena, as `mystr_map` requires (a slot names its key by an offset into that arena). Iteration follows the table's occupancy bitmap (one bit per slot, one word per 64 slots): the inline `mystr_map_walk_next` drains a word with a bit scan, so it costs the entries rather than the table's size. A row under 1x whose range reaches 1x is within noise and carries a dagger (†). Losses in bold.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 17.3 | 27.6 | 1.60x | 1.51-1.73x |
| map find (miss) vs unordered_map find | 69.0 | 71.2 | 1.03x | 0.98-1.06x |
| map insert vs unordered_map | 44.0 | 73.5 | 1.67x | 1.64-1.70x |
| map remove vs unordered_map erase | 30.0 | 63.2 | 2.11x | 2.09-2.20x |
| map iterate vs unordered_map iterate | 4.5 | 16.1 | 3.58x | 3.53-3.62x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit) vs unordered_map find | 15.2 | 19.8 | 1.30x | 1.28-1.38x |
| map find (miss) vs unordered_map find | 31.3 | 32.1 | 1.03x | 0.99-1.06x |
| shakespeare map find (hit) vs unordered_map | 1,787,625.0 | 2,410,917.0 | 1.35x | 1.23-1.41x |
| shakespeare map find (miss) vs unordered_map | 2,673,041.0 | 3,021,208.0 | 1.13x | 1.09-1.18x |
| map insert vs unordered_map | 37.9 | 44.1 | 1.16x | 1.13-1.19x |
| shakespeare map insert vs unordered_map | 3,609,750.0 | 4,200,625.0 | 1.16x | 1.14-1.26x |
| map remove vs unordered_map erase | 27.8 | 40.6 | 1.46x | 1.40-1.47x |
| map iterate vs unordered_map iterate | 4.5 | 14.1 | 3.13x | 3.00-3.20x |
| shakespeare map iterate vs unordered_map | 266,458.0 | 1,080,625.0 | 4.06x | 3.97-4.25x |

## What the numbers say

The map is ahead on every row. Iteration is now the biggest win: 3.13x on the 8-byte synthetic rows, 3.58x on the 64-byte rows, and 4.06x on the Shakespeare words — the occupancy bitmap lets the walk skip empty slots a word at a time instead of testing each slot's hash, so a 131,072-slot table still iterates at the cost of its 86,196 entries. Remove is 1.46x / 2.11x, insert 1.16x / 1.67x, find hit 1.30x / 1.60x, find miss 1.03x at both sizes (range touches 1x).

The fix that made iteration fast: the map's table now carries one occupancy bit per slot, maintained by put, remove, backshift and grow, and `mystr_map_walk_next` is an inline header loop over those bits (a bit scan per entry). The earlier page had Shakespeare iteration at 0.65x, a real loss — the walk then tested every slot of the sparse table.
