# mystr::Str vs std::string - Mac clang, C++23

Date 2026-12-15 01:34. Apple M1, Apple clang 21, on mains power, Low Power Mode off. Build tree build/bench-clang-release-23: Release, -O3 -DNDEBUG, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 01:34:40 to 2026-12-15 01:34:57. Library and harness commit c4b7e09 + uncommitted edits. Median of 5 whole runs.
A row labelled [Str], shakespeare calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).


Changes since the c4b7e09 pages, all uncommitted when these runs were made:

- Library, Apple only: `mystr_new`, `mystr_new_n` and `mystr_new_exact` inline again
  (the never-NULL test moved to the slow path; 8 B new 2.7 to 1.8 ns), and the sorts
  gather equal keys in one pass, as libc++ does (8 B sort_desc 0.94x to 1.06x).
- Harness, every toolchain: the pieces are made in a loop of their own, so they sit
  together on the heap, and the pair timer alternates which side runs first. Rows that
  build from the pieces at 64 B are 3-5x faster on both sides than on the earlier pages
  (mystr new 20.6 to 6.0 ns, hash 28.7 to 9.4, builder 15.9 to 3.2): the earlier pages
  timed cache misses on scattered pieces. Rows that read their own strings did not move.
- Ties at 8 B: `new [Str]` (1.00x, range 0.95-1.00x) and `hash [Str]` (1.00x): the
  class adds a little to the C call, which wins 1.06x and 1.08x on the C API page.

## 64-byte pieces

### Losses

None.

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.6 | 0.6 | 1.00x | 1.00-1.00x |
| ends_with (hit) vs ends_with [Str] | 0.9 | 1.0 | 1.11x | 1.00-1.11x |
| ends_with (miss) vs ends_with [Str] | 0.9 | 1.0 | 1.11x | 1.00-1.22x |
| cmp (operator<) vs compare [Str] | 1.9 | 2.3 | 1.21x | 1.15-1.21x |
| cmp vs compare [Str] | 1.9 | 2.3 | 1.21x | 1.15-1.21x |
| trim vs string_view trim [Str] | 3.5 | 4.9 | 1.40x | 1.36-3.69x |
| eq vs == [Str] | 1.6 | 2.3 | 1.44x | 1.35-1.50x |
| trim_right vs string_view trim [Str] | 2.2 | 3.3 | 1.50x | 1.43-3.50x |
| trim_left vs string_view trim [Str] | 1.9 | 3.1 | 1.63x | 1.58-4.21x |
| sub vs string_view::substr [Str] | 0.8 | 1.4 | 1.75x | 1.75-1.75x |
| find (hit) vs find [Str] | 1.4 | 2.9 | 2.07x | 1.93-2.07x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.34-2.34x |
| to_i64 vs from_chars [Str] | 5.3 | 14.0 | 2.64x | 2.59-2.64x |
| hash vs std::hash [Str] | 9.4 | 31.0 | 3.30x | 3.29-3.34x |
| new vs std::string [Str] | 6.0 | 24.9 | 4.15x | 4.13-4.17x |
| rfind_any (hit) vs find_last_of [Str] | 7.2 | 31.3 | 4.35x | 3.32-4.41x |
| rfind_any (miss) vs find_last_of [Str] | 6.8 | 31.1 | 4.57x | 4.52-4.59x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 1.84-4.87x |
| to_u64 vs stoull [Str] | 4.7 | 25.5 | 5.43x | 5.40-5.49x |
| find (miss) vs find [Str] | 18.8 | 459.6 | 24.45x | 24.41-24.45x |

## 8-byte pieces (SSO)

### Losses

None.

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| hash vs std::hash [Str] | 2.8 | 2.8 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.6 | 0.6 | 1.00x | 1.00-1.00x |
| new vs std::string [Str] | 1.9 | 1.9 | 1.00x | 0.95-1.00x |
| shakespeare split only (space) vs find loop | 21,635,417.0 | 28,019,750.0 | 1.30x | 1.29-1.30x |
| shakespeare load+split (space) vs std::string | 21,598,083.0 | 28,948,250.0 | 1.34x | 1.34-1.34x |
| shakespeare load+split (space) vs std::string [Str] | 21,530,416.0 | 28,891,542.0 | 1.34x | 1.33-1.35x |
| trim vs string_view trim [Str] | 3.5 | 4.7 | 1.34x | 1.34-1.34x |
| ends_with (hit) vs ends_with [Str] | 0.5 | 0.7 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with [Str] | 0.5 | 0.7 | 1.40x | 1.40-1.40x |
| trim_right vs string_view trim [Str] | 2.2 | 3.1 | 1.41x | 1.35-1.41x |
| shakespeare split to views (space) vs string_view find loop | 11,059,791.0 | 16,493,541.0 | 1.49x | 1.49-1.50x |
| trim_left vs string_view trim [Str] | 1.9 | 2.9 | 1.53x | 1.53-1.53x |
| rfind_any (hit) vs find_last_of [Str] | 1.5 | 2.6 | 1.73x | 1.73-1.73x |
| find (hit) vs find [Str] | 1.6 | 2.9 | 1.81x | 1.81-1.81x |
| cmp (operator<) vs compare [Str] | 1.3 | 2.4 | 1.85x | 1.85-1.85x |
| cmp vs compare [Str] | 1.3 | 2.4 | 1.85x | 1.85-1.85x |
| eq vs == [Str] | 1.2 | 2.5 | 2.08x | 2.00-2.08x |
| find (miss) vs find [Str] | 1.3 | 2.9 | 2.23x | 2.07-2.23x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.34-2.34x |
| shakespeare split only interned vs unordered_set | 29,538,500.0 | 76,795,250.0 | 2.60x | 2.60-2.61x |
| shakespeare load+split interned vs unordered_set | 29,509,042.0 | 77,678,250.0 | 2.63x | 2.63-2.63x |
| to_i64 vs from_chars [Str] | 5.3 | 14.0 | 2.64x | 2.62-2.64x |
| rfind_any (miss) vs find_last_of [Str] | 1.1 | 4.3 | 3.91x | 3.91-3.91x |
| sub vs string_view::substr [Str] | 0.3 | 1.3 | 4.33x | 4.33-4.33x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 1.84-4.87x |
| to_u64 vs stoull [Str] | 4.7 | 25.4 | 5.40x | 5.29-5.40x |
