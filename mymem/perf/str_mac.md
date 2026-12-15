# mystr::Str vs std::string - Mac clang, C++23

Date 2026-12-15 01:12. Apple M1, Apple clang 21, on mains power, Low Power Mode off. Build tree build/bench-clang-release-23: Release, -O3 -DNDEBUG, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 01:12:22 to 2026-12-15 01:12:40. Library and harness commit 8eb47ad + uncommitted edits. Median of 5 whole runs.
A row labelled [Str], shakespeare calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

None.

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.6 | 0.6 | 1.00x | 1.00-1.17x |
| trim vs string_view trim [Str] | 3.7 | 5.1 | 1.38x | 1.38-1.51x |
| trim_right vs string_view trim [Str] | 2.3 | 3.8 | 1.65x | 1.48-1.65x |
| trim_left vs string_view trim [Str] | 2.1 | 3.5 | 1.67x | 1.55-1.76x |
| hash vs std::hash [Str] | 28.7 | 49.4 | 1.72x | 1.61-2.36x |
| sub vs string_view::substr [Str] | 0.8 | 1.4 | 1.75x | 1.67-1.88x |
| new vs std::string [Str] | 20.6 | 43.0 | 2.09x | 1.96-2.55x |
| to_u64 vs from_chars [Str] | 4.7 | 11.1 | 2.36x | 2.34-2.38x |
| to_i64 vs from_chars [Str] | 5.3 | 13.9 | 2.62x | 2.57-2.64x |
| ends_with (hit) vs ends_with [Str] | 1.0 | 4.3 | 4.30x | 3.91-4.70x |
| cmp vs compare [Str] | 2.0 | 9.0 | 4.50x | 4.20-5.45x |
| cmp (operator<) vs compare [Str] | 2.0 | 9.2 | 4.60x | 4.37-5.20x |
| ends_with (miss) vs ends_with [Str] | 1.0 | 4.6 | 4.60x | 4.10-4.60x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 4.85-4.87x |
| to_u64 vs stoull [Str] | 4.7 | 25.5 | 5.43x | 5.37-5.47x |
| eq vs == [Str] | 1.6 | 8.9 | 5.56x | 5.25-5.56x |
| find (hit) vs find [Str] | 1.5 | 9.6 | 6.40x | 5.87-8.56x |
| rfind_any (hit) vs find_last_of [Str] | 7.2 | 58.6 | 8.14x | 6.36-8.74x |
| rfind_any (miss) vs find_last_of [Str] | 6.8 | 70.3 | 10.34x | 8.38-11.07x |
| find (miss) vs find [Str] | 18.5 | 468.0 | 25.30x | 25.01-25.77x |

## 8-byte pieces (SSO)

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| new vs std::string [Str] | 2.7 | 1.9 | **0.70x** | 0.70-0.74x |
| hash vs std::hash [Str] | 3.3 | 2.8 | **0.85x** | 0.82-0.86x |

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| new vs std::string [Str] | 2.7 | 1.9 | **0.70x** | 0.70-0.74x |
| hash vs std::hash [Str] | 3.3 | 2.8 | **0.85x** | 0.82-0.86x |
| len vs size() (in cache) [Str] | 0.6 | 0.6 | 1.00x | 1.00-1.00x |
| shakespeare split only (space) vs find loop | 21,577,917.0 | 27,978,041.0 | 1.30x | 1.29-1.30x |
| shakespeare load+split (space) vs std::string [Str] | 21,848,209.0 | 29,029,167.0 | 1.33x | 1.33-1.36x |
| shakespeare load+split (space) vs std::string | 21,713,583.0 | 29,094,542.0 | 1.34x | 1.32-1.37x |
| trim vs string_view trim [Str] | 3.5 | 4.8 | 1.37x | 1.36-1.39x |
| ends_with (hit) vs ends_with [Str] | 0.5 | 0.7 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with [Str] | 0.5 | 0.7 | 1.40x | 1.40-1.40x |
| trim_right vs string_view trim [Str] | 2.2 | 3.1 | 1.41x | 1.41-1.48x |
| shakespeare split to views (space) vs string_view find loop | 11,090,875.0 | 16,782,625.0 | 1.51x | 1.51-1.55x |
| trim_left vs string_view trim [Str] | 1.9 | 2.9 | 1.53x | 1.53-1.53x |
| rfind_any (hit) vs find_last_of [Str] | 1.5 | 2.6 | 1.73x | 1.69-1.73x |
| find (hit) vs find [Str] | 1.6 | 2.9 | 1.81x | 1.76-1.88x |
| cmp vs compare [Str] | 1.3 | 2.4 | 1.85x | 1.85-1.92x |
| cmp (operator<) vs compare [Str] | 1.3 | 2.5 | 1.92x | 1.85-2.00x |
| eq vs == [Str] | 1.2 | 2.5 | 2.08x | 2.00-2.08x |
| find (miss) vs find [Str] | 1.4 | 3.0 | 2.14x | 2.07-2.21x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.33-2.34x |
| to_i64 vs from_chars [Str] | 5.3 | 13.8 | 2.60x | 2.57-2.66x |
| shakespeare load+split interned vs unordered_set | 29,470,166.0 | 77,928,125.0 | 2.64x | 2.64-2.82x |
| shakespeare split only interned vs unordered_set | 29,549,333.0 | 77,940,709.0 | 2.64x | 2.60-2.85x |
| rfind_any (miss) vs find_last_of [Str] | 1.1 | 4.3 | 3.91x | 3.75-4.00x |
| sub vs string_view::substr [Str] | 0.3 | 1.3 | 4.33x | 4.33-4.33x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 4.85-4.87x |
| to_u64 vs stoull [Str] | 4.7 | 25.5 | 5.43x | 5.40-5.48x |
