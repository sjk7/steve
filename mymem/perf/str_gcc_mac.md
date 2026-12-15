# mystr::Str vs std::string - Mac GCC 16, C++23

Date 2026-12-15 02:33. Apple M1, Homebrew GCC 16.2 (libstdc++), on mains power, Low Power Mode off. Build tree build/gcc16-Release-bench: Release, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 02:33:02 to 2026-12-15 02:33:17. Library and harness commit 1c0f8c1. Median of 5 whole runs.
A row labelled [Str], shakespeare calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

None.

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.4 | 0.4 | 1.00x | 1.00-1.00x |
| cmp (operator<) vs compare [Str] | 1.6 | 1.9 | 1.19x | 1.12-1.19x |
| cmp vs compare [Str] | 1.6 | 1.9 | 1.19x | 1.19-1.19x |
| ends_with (hit) vs ends_with [Str] | 0.9 | 1.1 | 1.22x | 1.20-1.22x |
| ends_with (miss) vs ends_with [Str] | 0.9 | 1.1 | 1.22x | 1.22-1.22x |
| eq vs == [Str] | 1.3 | 1.8 | 1.38x | 1.38-1.38x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_i64 vs from_chars [Str] | 3.9 | 6.3 | 1.62x | 1.62-1.62x |
| find (hit) vs find [Str] | 1.5 | 2.5 | 1.67x | 1.67-1.73x |
| sub vs string_view::substr [Str] | 0.9 | 2.2 | 2.44x | 2.44-2.44x |
| rfind_any (hit) vs find_last_of [Str] | 8.1 | 24.4 | 3.01x | 2.96-3.12x |
| trim_right vs string_view trim [Str] | 3.8 | 12.7 | 3.34x | 3.24-3.95x |
| rfind_any (miss) vs find_last_of [Str] | 7.7 | 28.7 | 3.73x | 3.70-3.73x |
| trim vs string_view trim [Str] | 5.1 | 19.9 | 3.90x | 3.57-4.10x |
| hash vs std::hash [Str] | 8.6 | 35.4 | 4.12x | 4.12-4.19x |
| trim_left vs string_view trim [Str] | 3.1 | 12.8 | 4.13x | 4.13-5.44x |
| new vs std::string [Str] | 5.8 | 24.8 | 4.28x | 4.24-4.35x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.79-4.79x |
| to_u64 vs stoull [Str] | 3.6 | 18.4 | 5.11x | 5.11-5.11x |
| find (miss) vs find [Str] | 10.3 | 459.2 | 44.58x | 44.15-44.60x |

## 8-byte pieces (SSO)

### Losses

None.

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cmp (operator<) vs compare [Str] | 1.9 | 1.9 | 1.00x | 1.00-1.00x |
| cmp vs compare [Str] | 1.9 | 1.9 | 1.00x | 1.00-1.00x |
| ends_with (hit) vs ends_with [Str] | 0.6 | 0.6 | 1.00x | 1.00-1.00x |
| ends_with (miss) vs ends_with [Str] | 0.6 | 0.6 | 1.00x | 1.00-1.17x |
| len vs size() (in cache) [Str] | 0.4 | 0.4 | 1.00x | 1.00-1.00x |
| hash vs std::hash [Str] | 4.3 | 4.5 | 1.05x | 1.02-1.05x |
| find (hit) vs find [Str] | 2.0 | 2.5 | 1.25x | 1.25-1.32x |
| shakespeare split only (space) vs find loop | 18,591,000.0 | 23,879,000.0 | 1.28x | 1.28-1.29x |
| shakespeare load+split (space) vs std::string | 18,570,000.0 | 24,808,000.0 | 1.34x | 1.33-1.35x |
| shakespeare load+split (space) vs std::string [Str] | 18,522,000.0 | 24,759,000.0 | 1.34x | 1.33-1.34x |
| new vs std::string [Str] | 2.0 | 2.9 | 1.45x | 1.38-1.45x |
| rfind_any (hit) vs find_last_of [Str] | 1.5 | 2.3 | 1.53x | 1.53-1.64x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_i64 vs from_chars [Str] | 3.9 | 6.3 | 1.62x | 1.62-1.62x |
| eq vs == [Str] | 1.1 | 1.9 | 1.73x | 1.73-1.73x |
| find (miss) vs find [Str] | 1.6 | 2.9 | 1.81x | 1.81-1.81x |
| shakespeare split to views (space) vs string_view find loop | 7,568,000.0 | 16,616,000.0 | 2.20x | 2.18-2.20x |
| trim_left vs string_view trim [Str] | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| trim_right vs string_view trim [Str] | 3.8 | 9.2 | 2.42x | 2.42-2.42x |
| shakespeare split only interned vs unordered_set | 26,830,000.0 | 65,589,000.0 | 2.44x | 2.44-2.46x |
| shakespeare load+split interned vs unordered_set | 26,861,000.0 | 66,680,000.0 | 2.48x | 2.44-2.50x |
| trim vs string_view trim [Str] | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
| rfind_any (miss) vs find_last_of [Str] | 1.3 | 4.4 | 3.38x | 3.38-3.46x |
| sub vs string_view::substr [Str] | 0.6 | 2.2 | 3.67x | 3.67-3.67x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.79-4.82x |
| to_u64 vs stoull [Str] | 3.6 | 18.4 | 5.11x | 5.11-5.11x |

## Notes

- No losses. Before the GCC work (40f7eb5) this page had 72 losses on the C
  API and 13 on the class. Most were GCC on macOS ignoring static-archive
  members at the LTO link (fixed in 6649fcd by linking the objects); the rest
  are fixed by GCC-only forced inlining and small GCC-only rewrites (86a7de9,
  f2c8143, bb830ff, 1c0f8c1). clang, MSVC and clang-cl build what they did
  before.
