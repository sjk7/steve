# mystr::Str vs std::string - Mac GCC 16, C++23

Date 2026-12-15 01:44. Apple M1, Homebrew GCC 16.2 (libstdc++), on mains power, Low Power Mode off. Build tree build/gcc16-Release-bench: Release, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 01:44:16 to 2026-12-15 01:44:31. Library and harness commit aa9e507. Median of 5 whole runs.
A row labelled [Str], shakespeare calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 4.6 | 1.1 | **0.24x** | 0.23-0.24x |
| ends_with (miss) vs ends_with [Str] | 4.6 | 1.1 | **0.24x** | 0.23-0.24x |
| find (hit) vs find [Str] | 5.2 | 2.6 | **0.50x** | 0.48-0.50x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| to_u64 vs from_chars [Str] | 7.8 | 5.8 | **0.74x** | 0.74-0.76x |

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 4.6 | 1.1 | **0.24x** | 0.23-0.24x |
| ends_with (miss) vs ends_with [Str] | 4.6 | 1.1 | **0.24x** | 0.23-0.24x |
| find (hit) vs find [Str] | 5.2 | 2.6 | **0.50x** | 0.48-0.50x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| to_u64 vs from_chars [Str] | 7.8 | 5.8 | **0.74x** | 0.74-0.76x |
| eq vs == [Str] | 1.9 | 1.8 | 0.95x † | 0.95-1.00x |
| cmp (operator<) vs compare [Str] | 1.9 | 1.9 | 1.00x | 1.00-1.00x |
| cmp vs compare [Str] | 1.9 | 1.9 | 1.00x | 0.95-1.00x |
| len vs size() (in cache) [Str] | 0.4 | 0.4 | 1.00x | 0.80-1.00x |
| rfind_any (hit) vs find_last_of [Str] | 11.6 | 24.4 | 2.10x | 2.09-2.13x |
| to_i64 vs stoll [Str] | 8.9 | 18.7 | 2.10x | 2.10-2.13x |
| sub vs string_view::substr [Str] | 1.0 | 2.2 | 2.20x | 2.20-2.30x |
| to_u64 vs stoull [Str] | 7.8 | 18.4 | 2.36x | 2.35-2.36x |
| rfind_any (miss) vs find_last_of [Str] | 11.5 | 28.6 | 2.49x | 2.49-2.51x |
| hash vs std::hash [Str] | 9.3 | 35.6 | 3.83x | 3.79-3.84x |
| new vs std::string [Str] | 5.9 | 24.8 | 4.20x | 4.13-4.29x |
| trim vs string_view trim [Str] | 5.0 | 22.8 | 4.56x | 4.24-5.08x |
| trim_right vs string_view trim [Str] | 3.2 | 15.9 | 4.97x | 4.78-8.83x |
| trim_left vs string_view trim [Str] | 3.1 | 20.1 | 6.48x | 5.71-13.26x |
| find (miss) vs find [Str] | 16.0 | 458.5 | 28.66x | 28.47-29.06x |

**†**: under 1x but some run reached it (noise).

## 8-byte pieces (SSO)

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 4.4 | 0.6 | **0.14x** | 0.14-0.14x |
| ends_with (miss) vs ends_with [Str] | 4.4 | 0.6 | **0.14x** | 0.14-0.14x |
| find (hit) vs find [Str] | 5.6 | 2.5 | **0.45x** | 0.45-0.45x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| rfind_any (hit) vs find_last_of [Str] | 3.2 | 2.3 | **0.72x** | 0.72-0.72x |
| find (miss) vs find [Str] | 3.9 | 2.9 | **0.74x** | 0.74-0.74x |
| to_u64 vs from_chars [Str] | 7.8 | 5.8 | **0.74x** | 0.74-0.74x |
| new vs std::string [Str] | 3.4 | 2.9 | **0.85x** | 0.85-0.88x |

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 4.4 | 0.6 | **0.14x** | 0.14-0.14x |
| ends_with (miss) vs ends_with [Str] | 4.4 | 0.6 | **0.14x** | 0.14-0.14x |
| find (hit) vs find [Str] | 5.6 | 2.5 | **0.45x** | 0.45-0.45x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| rfind_any (hit) vs find_last_of [Str] | 3.2 | 2.3 | **0.72x** | 0.72-0.72x |
| find (miss) vs find [Str] | 3.9 | 2.9 | **0.74x** | 0.74-0.74x |
| to_u64 vs from_chars [Str] | 7.8 | 5.8 | **0.74x** | 0.74-0.74x |
| new vs std::string [Str] | 3.4 | 2.9 | **0.85x** | 0.85-0.88x |
| cmp (operator<) vs compare [Str] | 1.9 | 1.9 | 1.00x | 1.00-1.05x |
| cmp vs compare [Str] | 1.9 | 1.9 | 1.00x | 1.00-1.00x |
| hash vs std::hash [Str] | 4.5 | 4.5 | 1.00x | 1.00-1.02x |
| len vs size() (in cache) [Str] | 0.4 | 0.4 | 1.00x | 1.00-1.00x |
| eq vs == [Str] | 1.6 | 1.9 | 1.19x | 1.18-1.19x |
| rfind_any (miss) vs find_last_of [Str] | 3.2 | 4.4 | 1.38x | 1.38-1.41x |
| shakespeare split only (space) vs find loop | 16,030,000.0 | 23,894,000.0 | 1.49x | 1.48-1.50x |
| shakespeare load+split (space) vs std::string | 16,002,000.0 | 24,827,000.0 | 1.55x | 1.52-1.57x |
| shakespeare load+split (space) vs std::string [Str] | 16,017,000.0 | 24,948,000.0 | 1.56x | 1.53-1.56x |
| to_i64 vs stoll [Str] | 8.9 | 18.7 | 2.10x | 2.10-2.10x |
| shakespeare split to views (space) vs string_view find loop | 7,592,000.0 | 16,623,000.0 | 2.19x | 2.17-2.24x |
| sub vs string_view::substr [Str] | 1.0 | 2.2 | 2.20x | 2.20-2.20x |
| trim_left vs string_view trim [Str] | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| to_u64 vs stoull [Str] | 7.8 | 18.4 | 2.36x | 2.36-2.36x |
| shakespeare split only interned vs unordered_set | 23,791,000.0 | 65,902,000.0 | 2.77x | 2.74-2.82x |
| shakespeare load+split interned vs unordered_set | 24,028,000.0 | 67,052,000.0 | 2.79x | 2.77-2.82x |
| trim_right vs string_view trim [Str] | 3.2 | 9.2 | 2.87x | 2.87-2.87x |
| trim vs string_view trim [Str] | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
