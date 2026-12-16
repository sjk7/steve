# String map vs std::unordered_map - Mac clang, native Release

Date 2026-12-16 03:53. Apple Mac, CPU Apple M1; AC Power, Low Power Mode off. Native clang (`/usr/bin/c++`), C++23, Release with LTO. Runs made 2026-12-16 03:53:21 to 2026-12-16 03:53:24. Library and harness commit dd949e2. Median of 5 whole runs of `mystr_bench_test --only "map "`.

The rows compare `mystr_map` (the C API) against `std::unordered_map<std::string, uint64_t>` with the same keys. The synthetic rows use 50,000 distinct keys of 8 or 64 bytes; the Shakespeare rows use the 86,196 distinct words of `shakespeare.txt`. The maps and keys are built before the timed calls; each row times only the operation in its label. `--checks` runs every row pair and requires both sides to return the same checksum. A row under 1x whose range reaches 1x is within noise and carries a dagger (†). Losses in bold.

How the rows are kept fair:

- **insert**: both sides reserve for the keys first (`mystr_map_reserve`, `reserve`), then copy each key in and add it. The std side also frees its previous map's nodes inside the call, which an arena never has to do: part of std's time on this row is that teardown.
- **find (hit, stored key)**: mystr looks up the `MyStr*` it stored. Its hash is cached in the string, and the slot is matched by the key's offset with no byte compare. This is the map's intended use; std has no equivalent and hashes its `std::string` every call.
- **find (hit, bytes)**: the like-for-like row. mystr looks up std's own strings by view (`mystr_map_get_view`), hashing and comparing the bytes every call, as std does.
- **find (miss)**: the missing keys (each key with its last byte changed) are made once, outside the timing; both sides hash them every call, mystr by view.
- **remove**: takes every other entry by its stored key and puts it back, so the map is whole for the next call; std erases and re-adds the same keys.

## 64-byte pieces (non-SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit, bytes) vs unordered_map find | 21.5 | 27.4 | 1.27x | 1.27-1.43x |
| map find (miss) vs unordered_map find | 20.4 | 32.3 | 1.58x | 1.54-1.69x |
| map find (hit, stored key) vs unordered_map find | 11.3 | 27.4 | 2.42x | 1.97-2.66x |
| map insert vs unordered_map | 23.8 | 73.9 | 3.11x | 3.02-3.26x |
| map iterate vs unordered_map iterate | 4.8 | 16.1 | 3.35x | 3.27-3.41x |
| map remove vs unordered_map erase | 14.5 | 65.7 | 4.53x | 4.37-5.10x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| map find (hit, bytes) vs unordered_map find | 13.5 | 19.4 | 1.44x | 1.37-1.46x |
| map find (miss) vs unordered_map find | 16.1 | 25.4 | 1.58x | 1.56-1.63x |
| shakespeare map find (miss) vs unordered_map | 1,446,333.0 | 2,604,083.0 | 1.80x | 1.75-1.82x |
| map find (hit, stored key) vs unordered_map find | 10.6 | 19.5 | 1.84x | 1.81-1.90x |
| shakespeare map find (hit, bytes) vs unordered_map | 1,306,167.0 | 2,463,750.0 | 1.89x | 1.59-1.97x |
| shakespeare map insert vs unordered_map | 1,800,833.0 | 4,180,042.0 | 2.32x | 2.29-2.45x |
| shakespeare map find (hit, stored key) vs unordered_map | 953,041.0 | 2,449,167.0 | 2.57x | 2.51-3.06x |
| map insert vs unordered_map | 17.1 | 44.6 | 2.61x | 2.53-2.62x |
| map iterate vs unordered_map iterate | 4.7 | 13.9 | 2.96x | 2.89-2.96x |
| map remove vs unordered_map erase | 13.3 | 40.1 | 3.02x | 3.02-3.08x |
| shakespeare map iterate vs unordered_map | 312,750.0 | 1,048,833.0 | 3.35x | 3.34-3.69x |

## What the numbers say

The map is ahead on every row, at both sizes and on the Shakespeare words. The like-for-like lookup (hit by bytes) is 1.44x at 8 bytes and 1.27x at 64; a lookup by the stored key is 1.84x and 2.42x. Insert is 2.6-3.1x, remove 3.0-4.5x, iteration about 3x.

Against the previous page (commit 19d05d9, the same std times within 2%), the mystr side got faster: find hit 15.2 / 17.3 ns to 10.6 / 11.3 ns by stored key; insert 37.9 / 44.0 ns to 17.1 / 23.8 ns; remove 27.8 / 30.0 ns to 13.3 / 14.5 ns. That page's insert row had std reserve and mystr grow from 16 slots, and its miss rows built a `std::string` per lookup on both sides; those rows are not comparable.

## The design, and what was measured against it

One flat table in the arena: 16-byte slots (the key's 32-bit hash, the key's offset in the arena, the value), linear probing, at most 60% full, an occupancy bitmap for iteration, and removal by backward shift (no tombstones). A hit reads one slot, and its hash decides before any key byte is touched.

Measured on CI (Mac M1, Linux and Windows, Intel and AMD) and dropped:

- an 80% ceiling: half the table, iteration about 15% faster, but hits 30-55% slower;
- Robin Hood order: misses 2-8% faster, hits 5-12% slower;
- a control-byte (Swiss table) layout was not built: it puts the hash tags in a separate array, so a hit reads two cache lines where this layout reads one.

Changes since the previous page: `mystr_map_reserve`; put probes once (the search ends at the slot the key goes in); a lookup by the stored key matches its slot without reading the key's bytes; the arena's data pointer is read directly rather than through a call; the 60% ceiling.
