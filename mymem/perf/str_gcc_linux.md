# mystr::Str vs std::string - Linux GCC, CI, C++23

Date 2026-12-15 02:37. GitHub Actions ubuntu-latest runner (X64), GNU 15.2.0 (a shared VM: noisier than a local machine). Release, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 02:37:20 to 2026-12-15 02:37:34. Library and harness commit 522dc98. Median of 5 whole runs.
A row labelled [Str], shakespeare calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| sub vs string_view::substr [Str] | 2.6 | 1.8 | **0.69x** | 0.62-0.73x |

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| sub vs string_view::substr [Str] | 2.6 | 1.8 | **0.69x** | 0.62-0.73x |
| len vs size() (in cache) [Str] | 0.3 | 0.3 | 1.00x | 1.00-1.00x |
| to_u64 vs from_chars [Str] | 4.0 | 4.8 | 1.20x | 1.15-1.22x |
| ends_with (hit) vs ends_with [Str] | 2.9 | 3.5 | 1.21x | 1.17-1.21x |
| ends_with (miss) vs ends_with [Str] | 2.9 | 3.5 | 1.21x | 1.17-1.25x |
| cmp (operator<) vs compare [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.28x |
| cmp vs compare [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.28x |
| eq vs == [Str] | 2.9 | 3.7 | 1.28x | 1.20-1.32x |
| find (hit) vs find [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.32x |
| to_i64 vs from_chars [Str] | 3.5 | 5.5 | 1.57x | 1.53-1.62x |
| hash vs std::hash [Str] | 14.3 | 34.1 | 2.38x | 2.34-2.49x |
| trim_left vs string_view trim [Str] | 3.1 | 7.7 | 2.48x | 2.48-2.60x |
| trim vs string_view trim [Str] | 5.4 | 15.4 | 2.85x | 2.66-3.06x |
| new vs std::string [Str] | 6.5 | 18.8 | 2.89x | 2.89-2.94x |
| to_u64 vs stoull [Str] | 4.2 | 13.9 | 3.31x | 2.98-4.40x |
| rfind_any (hit) vs find_last_of [Str] | 8.8 | 36.1 | 4.10x | 4.08-4.27x |
| trim_right vs string_view trim [Str] | 3.0 | 13.2 | 4.40x | 4.03-4.43x |
| to_i64 vs stoll [Str] | 3.6 | 16.5 | 4.58x | 4.03-4.71x |
| rfind_any (miss) vs find_last_of [Str] | 8.3 | 47.3 | 5.70x | 5.48-5.71x |
| find (miss) vs find [Str] | 10.9 | 310.8 | 28.51x | 27.26-29.16x |

## 8-byte pieces (SSO)

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 0.8 | 0.7 | **0.87x** | 0.87-0.87x |

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 0.8 | 0.7 | **0.87x** | 0.87-0.87x |
| ends_with (miss) vs ends_with [Str] | 0.8 | 0.7 | 0.87x † | 0.87-1.00x |
| rfind_any (hit) vs find_last_of [Str] | 1.4 | 1.3 | 0.93x † | 0.93-1.00x |
| find (hit) vs find [Str] | 1.8 | 1.7 | 0.94x † | 0.94-1.00x |
| len vs size() (in cache) [Str] | 0.3 | 0.3 | 1.00x | 1.00-1.00x |
| cmp (operator<) vs compare [Str] | 1.6 | 1.7 | 1.06x | 1.00-1.06x |
| cmp vs compare [Str] | 1.6 | 1.7 | 1.06x | 1.00-1.12x |
| to_u64 vs from_chars [Str] | 4.0 | 4.8 | 1.20x | 1.17-1.23x |
| shakespeare split only (space) vs find loop | 15,764,754.0 | 20,351,796.0 | 1.29x | 1.29-1.31x |
| new vs std::string [Str] | 2.2 | 2.9 | 1.32x | 1.27-1.38x |
| find (miss) vs find [Str] | 1.5 | 2.0 | 1.33x | 1.25-1.40x |
| shakespeare load+split (space) vs std::string | 15,766,775.0 | 21,109,946.0 | 1.34x | 1.33-1.35x |
| shakespeare load+split (space) vs std::string [Str] | 15,772,231.0 | 21,096,488.0 | 1.34x | 1.33-1.35x |
| eq vs == [Str] | 1.1 | 1.6 | 1.45x | 1.45-1.45x |
| to_i64 vs from_chars [Str] | 3.5 | 5.5 | 1.57x | 1.49-1.62x |
| shakespeare split to views (space) vs string_view find loop | 10,325,501.0 | 19,382,281.0 | 1.88x | 1.86-1.94x |
| shakespeare split only interned vs unordered_set | 27,303,447.0 | 57,320,743.0 | 2.10x | 2.06-2.15x |
| shakespeare load+split interned vs unordered_set | 27,257,757.0 | 58,109,543.0 | 2.13x | 2.10-2.18x |
| sub vs string_view::substr [Str] | 0.6 | 1.4 | 2.33x | 2.00-2.33x |
| trim_left vs string_view trim [Str] | 2.4 | 5.9 | 2.46x | 2.21-2.58x |
| trim_right vs string_view trim [Str] | 2.1 | 6.2 | 2.95x | 2.86-3.05x |
| hash vs std::hash [Str] | 3.3 | 10.8 | 3.27x | 3.27-3.36x |
| trim vs string_view trim [Str] | 3.7 | 12.1 | 3.27x | 3.05-3.44x |
| to_u64 vs stoull [Str] | 4.2 | 16.1 | 3.83x | 3.43-4.36x |
| to_i64 vs stoll [Str] | 3.7 | 15.3 | 4.14x | 4.03-4.60x |
| rfind_any (miss) vs find_last_of [Str] | 1.1 | 5.0 | 4.55x | 4.45-4.55x |

**†**: under 1x but some run reached it (noise).
