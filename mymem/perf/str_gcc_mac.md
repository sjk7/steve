# mystr::Str vs std::string - Mac GCC 16, C++23

Date 2026-12-15 02:28. Apple M1, Homebrew GCC 16.2 (libstdc++), on mains power, Low Power Mode off. Build tree build/gcc16-Release-bench: Release, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 02:28:21 to 2026-12-15 02:28:36. Library and harness commit bb830ff. Median of 5 whole runs.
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
| cmp vs compare [Str] | 1.6 | 1.9 | 1.19x | 1.18-1.19x |
| ends_with (hit) vs ends_with [Str] | 0.9 | 1.1 | 1.22x | 1.20-1.22x |
| ends_with (miss) vs ends_with [Str] | 0.9 | 1.1 | 1.22x | 1.20-1.33x |
| eq vs == [Str] | 1.3 | 1.8 | 1.38x | 1.38-1.54x |
| to_i64 vs from_chars [Str] | 4.0 | 6.3 | 1.57x | 1.56-1.57x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.57-1.61x |
| find (hit) vs find [Str] | 1.5 | 2.6 | 1.73x | 1.62-1.73x |
| sub vs string_view::substr [Str] | 0.9 | 2.2 | 2.44x | 2.44-2.44x |
| rfind_any (hit) vs find_last_of [Str] | 8.1 | 24.4 | 3.01x | 3.00-3.05x |
| trim_right vs string_view trim [Str] | 3.8 | 12.5 | 3.29x | 3.18-4.23x |
| trim vs string_view trim [Str] | 5.1 | 19.9 | 3.90x | 3.47-4.44x |
| hash vs std::hash [Str] | 8.6 | 35.6 | 4.14x | 4.12-4.16x |
| new vs std::string [Str] | 5.8 | 24.7 | 4.26x | 4.11-4.26x |
| trim_left vs string_view trim [Str] | 3.1 | 13.6 | 4.39x | 4.16-8.68x |
| rfind_any (miss) vs find_last_of [Str] | 7.8 | 35.8 | 4.59x | 4.51-4.65x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.75-4.85x |
| to_u64 vs stoull [Str] | 3.6 | 18.4 | 5.11x | 5.08-5.11x |
| find (miss) vs find [Str] | 10.4 | 458.9 | 44.12x | 44.11-44.50x |

## 8-byte pieces (SSO)

### Losses

None.

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 0.7 | 0.6 | 0.86x † | 0.86-1.00x |
| ends_with (miss) vs ends_with [Str] | 0.7 | 0.6 | 0.86x † | 0.86-1.00x |
| cmp (operator<) vs compare [Str] | 1.9 | 1.9 | 1.00x | 0.95-1.00x |
| cmp vs compare [Str] | 1.9 | 1.9 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.4 | 0.4 | 1.00x | 1.00-1.00x |
| hash vs std::hash [Str] | 4.3 | 4.5 | 1.05x | 1.02-1.05x |
| find (hit) vs find [Str] | 2.0 | 2.5 | 1.25x | 1.25-1.30x |
| shakespeare split only (space) vs find loop | 18,549,000.0 | 23,895,000.0 | 1.29x | 1.28-1.29x |
| shakespeare load+split (space) vs std::string | 18,552,000.0 | 24,850,000.0 | 1.34x | 1.33-1.35x |
| shakespeare load+split (space) vs std::string [Str] | 18,554,000.0 | 24,802,000.0 | 1.34x | 1.33-1.35x |
| new vs std::string [Str] | 2.0 | 2.9 | 1.45x | 1.38-1.45x |
| rfind_any (hit) vs find_last_of [Str] | 1.5 | 2.3 | 1.53x | 1.53-1.60x |
| to_i64 vs from_chars [Str] | 4.0 | 6.3 | 1.57x | 1.57-1.59x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| eq vs == [Str] | 1.1 | 1.9 | 1.73x | 1.58-1.73x |
| find (miss) vs find [Str] | 1.6 | 2.9 | 1.81x | 1.76-1.81x |
| shakespeare split to views (space) vs string_view find loop | 7,637,000.0 | 16,665,000.0 | 2.18x | 2.17-2.19x |
| trim_left vs string_view trim [Str] | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| trim_right vs string_view trim [Str] | 3.8 | 9.2 | 2.42x | 2.42-2.47x |
| shakespeare split only interned vs unordered_set | 26,761,000.0 | 65,365,000.0 | 2.44x | 2.44-2.46x |
| shakespeare load+split interned vs unordered_set | 26,762,000.0 | 66,489,000.0 | 2.48x | 2.47-2.49x |
| trim vs string_view trim [Str] | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
| rfind_any (miss) vs find_last_of [Str] | 1.3 | 4.4 | 3.38x | 3.38-3.54x |
| sub vs string_view::substr [Str] | 0.6 | 2.2 | 3.67x | 3.67-3.83x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.79-4.83x |
| to_u64 vs stoull [Str] | 3.6 | 18.4 | 5.11x | 5.11-5.14x |

**†**: under 1x but some run reached it (noise).

## Notes

- **ends_with at 8 bytes (0.7 against 0.6 ns)**: GCC's loop is already three
  instructions of work. A MyStr keeps its length beside its bytes, so the
  test is three loads one after another (the string, its length, its last
  bytes); a string_view holds its pointer and size side by side, so std's
  two loads run at once. The gap is the layout, not GCC: on clang the row
  wins, because libc++'s ends_with is slower (perf/c_mac.md).
- Before the GCC work (40f7eb5) this page had 72 losses on the C API and 13
  on the class. Most were GCC on macOS ignoring static-archive members at the
  LTO link (fixed in 6649fcd by linking the objects); the rest are fixed by
  GCC-only forced inlining and three small GCC-only rewrites (86a7de9,
  f2c8143, bb830ff). clang, MSVC and clang-cl build what they did before.
