# mystr vs std::string - Linux GCC, CI, C++23

Date 2026-12-15 02:37. GitHub Actions ubuntu-latest runner (X64), GNU 15.2.0 (a shared VM: noisier than a local machine). Release, LTO on, C++23.
Runs made 2026-12-15 02:36:44 to 2026-12-15 02:37:15. Library and harness commit 522dc98. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| eq_cstr vs == const char* | 6.4 | 3.7 | **0.58x** | 0.58-0.59x |
| sub vs string_view::substr | 2.6 | 1.700 | **0.65x** | 0.62-0.72x |
| sub vs string_view::substr [Str] | 2.6 | 1.800 | **0.69x** | 0.62-0.73x |
| cmp_natural vs digit-run compare | 10.4 | 8.1 | **0.78x** | 0.77-0.80x |
| to_double vs from_chars | 11.4 | 10.5 | **0.92x** | 0.89-0.96x |
| builder (reserved) vs += (reserved) | 6.7 | 6.2 | **0.93x** | 0.93-0.94x |
| builder vs += | 6.6 | 6.2 | **0.94x** | 0.92-0.95x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_not_any (miss) vs find_first_not_of | 14.8 | 11.8 | **0.80x** | 0.77-0.81x |
| cmp_natural vs digit-run compare | 9.4 | 8.2 | **0.87x** | 0.86-0.91x |
| ends_with (hit) vs ends_with | 0.800 | 0.700 | **0.87x** | 0.87-0.87x |
| ends_with (miss) vs ends_with [Str] | 0.800 | 0.700 | **0.87x** | 0.87-0.87x |
| rfind_char (hit) vs rfind(char) | 1.900 | 1.700 | **0.89x** | 0.89-0.89x |
| to_double vs from_chars | 11.3 | 10.3 | **0.91x** | 0.91-0.93x |
| cmp_nocase vs lexicographical_compare | 4.2 | 4.0 | **0.95x** | 0.95-0.95x |
| find_from (hit) vs find(pos) | 2.1 | 2.0 | **0.95x** | 0.91-0.95x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| eq_cstr vs == const char* | 6.4 | 3.7 | **0.58x** | 0.58-0.59x |
| sub vs string_view::substr | 2.6 | 1.700 | **0.65x** | 0.62-0.72x |
| sub vs string_view::substr [Str] | 2.6 | 1.800 | **0.69x** | 0.62-0.73x |
| cmp_natural vs digit-run compare | 10.4 | 8.1 | **0.78x** | 0.77-0.80x |
| to_double vs from_chars | 11.4 | 10.5 | **0.92x** | 0.89-0.96x |
| builder (reserved) vs += (reserved) | 6.7 | 6.2 | **0.93x** | 0.93-0.94x |
| builder vs += | 6.6 | 6.2 | **0.94x** | 0.92-0.95x |
| cmp_nocase vs lexicographical_compare | 4.3 | 4.2 | 0.98x † | 0.95-1.02x |
| write file vs std::string | 529,664.0 | 526,860.6 | 0.99x † | 0.92-1.01x |
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| slice_to_u64 vs from_chars | 4.7 | 4.8 | 1.02x | 0.98-1.07x |
| to_u64 vs from_chars | 4.7 | 4.8 | 1.02x | 1.00-1.07x |
| read file vs std::string | 36,431.9 | 37,641.7 | 1.03x | 1.00-1.16x |
| slice_to_double vs from_chars | 9.9 | 10.4 | 1.05x | 1.00-1.08x |
| eq_nocase vs std::equal | 3.6 | 4.0 | 1.11x | 1.11-1.14x |
| to_u64 vs from_chars [Str] | 4.0 | 4.6 | 1.15x | 1.15-1.20x |
| ends_with (hit) vs ends_with | 2.9 | 3.5 | 1.21x | 1.21-1.21x |
| ends_with (miss) vs ends_with | 2.9 | 3.5 | 1.21x | 1.17-1.21x |
| ends_with (hit) vs ends_with [Str] | 2.9 | 3.5 | 1.21x | 1.21-1.25x |
| ends_with (miss) vs ends_with [Str] | 2.9 | 3.5 | 1.21x | 1.17-1.21x |
| find_not_any (hit) vs find_first_not_of | 2.9 | 3.5 | 1.21x | 1.17-1.32x |
| find_not_any (miss) vs find_first_not_of | 56.8 | 89.1 | 1.57x | 1.57-1.57x |
| sort_by (custom cmp) vs std::sort(cmp) | 245.9 | 301.2 | 1.22x | 1.22-1.23x |
| fmt vs snprintf | 24.5 | 30.2 | 1.23x | 1.23-1.24x |
| find_any (hit) vs find_first_of | 2.9 | 3.6 | 1.24x | 1.24-1.29x |
| find_any (miss) vs find_first_of | 6.6 | 50.2 | 7.61x | 7.44-7.62x |
| from_u32 vs to_string | 8.7 | 11.0 | 1.26x | 1.24-1.40x |
| cmp (operator<) vs compare [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.28x |
| cmp vs compare | 2.9 | 3.7 | 1.28x | 1.28-1.28x |
| cmp vs compare [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.32x |
| contains (hit) vs contains | 2.9 | 3.7 | 1.28x | 1.28-1.32x |
| contains (miss) vs contains | 10.8 | 309.3 | 28.64x | 27.62-29.36x |
| eq vs == | 2.9 | 3.7 | 1.28x | 1.28-1.28x |
| eq vs == [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.29x |
| find (hit) vs find | 2.9 | 3.7 | 1.28x | 1.28-1.31x |
| find (miss) vs find | 10.5 | 309.0 | 29.43x | 29.23-29.43x |
| find (hit) vs find [Str] | 2.9 | 3.7 | 1.28x | 1.28-1.31x |
| find (miss) vs find [Str] | 10.6 | 309.3 | 29.18x | 27.95-29.52x |
| find_char (hit) vs find(char) | 2.9 | 3.7 | 1.28x | 1.28-1.32x |
| find_char (miss) vs find(char) | 2.9 | 3.7 | 1.28x | 1.28-1.29x |
| to_i64 vs from_chars | 4.3 | 5.5 | 1.28x | 1.25-1.28x |
| find_from (hit) vs find(pos) | 2.9 | 3.8 | 1.31x | 1.28-1.31x |
| find_from (miss) vs find(pos) | 11.1 | 311.6 | 28.07x | 26.78-28.76x |
| slice_to_i64 vs from_chars | 4.2 | 5.5 | 1.31x | 1.28-1.34x |
| starts_with (hit) vs starts_with | 2.6 | 3.4 | 1.31x | 1.26-1.31x |
| starts_with (miss) vs starts_with | 2.6 | 3.4 | 1.31x | 1.26-1.31x |
| starts_with_nocase (hit) vs std::equal | 2.6 | 3.7 | 1.42x | 1.41-1.42x |
| starts_with_nocase (miss) vs std::equal | 2.7 | 3.7 | 1.37x | 1.37-1.42x |
| ends_with_nocase (hit) vs std::equal | 2.9 | 4.4 | 1.52x | 1.45-1.55x |
| ends_with_nocase (miss) vs std::equal | 2.9 | 4.1 | 1.41x | 1.34-1.45x |
| from_i64 vs to_string | 8.4 | 12.2 | 1.45x | 1.45-1.46x |
| sort (std::sort+cmp) vs std::sort | 79.3 | 114.6 | 1.45x | 1.42-1.45x |
| from_i32 vs to_string | 8.2 | 12.3 | 1.50x | 1.41-1.52x |
| sort (mystr_sort) vs std::sort | 76.2 | 115.0 | 1.51x | 1.49-1.51x |
| sort_desc vs std::sort greater | 80.9 | 121.8 | 1.51x | 1.47-1.51x |
| to_i64 vs from_chars [Str] | 3.5 | 5.5 | 1.57x | 1.53-1.62x |
| from_slice vs string(string_view) | 2.3 | 3.9 | 1.70x | 1.62-1.77x |
| rfind_not_any (hit) vs find_last_not_of | 4.8 | 37.0 | 7.71x | 7.48-7.73x |
| rfind_not_any (miss) vs find_last_not_of | 56.0 | 102.8 | 1.84x | 1.79-1.92x |
| sort (qsort) vs std::sort | 57.6 | 112.5 | 1.95x | 1.89-2.02x |
| fmt vs std::format | 24.7 | 50.3 | 2.04x | 1.98-2.11x |
| find_nocase (hit) vs std::search | 3.0 | 6.2 | 2.07x | 2.07-2.14x |
| find_nocase (miss) vs std::search | 17.1 | 141.2 | 8.26x | 8.17-8.34x |
| hash vs std::hash | 13.2 | 33.8 | 2.56x | 2.51-2.58x |
| hash vs std::hash [Str] | 13.2 | 34.0 | 2.58x | 2.54-2.59x |
| new vs std::string [Str] | 6.5 | 19.1 | 2.94x | 2.91-3.00x |
| new vs std::string | 6.4 | 19.1 | 2.98x | 2.87-2.98x |
| push_str vs string() | 6.9 | 22.1 | 3.20x | 3.11-3.23x |
| to_i64 vs stoll | 4.6 | 16.1 | 3.50x | 3.30-3.63x |
| to_upper vs std::transform | 7.8 | 27.7 | 3.55x | 3.54-3.77x |
| to_lower vs std::transform | 7.6 | 27.8 | 3.66x | 3.37-3.70x |
| to_u64 vs stoull | 4.7 | 17.7 | 3.77x | 3.11-4.06x |
| rfind_any (hit) vs find_last_of | 8.4 | 36.0 | 4.29x | 4.11-4.30x |
| rfind_any (miss) vs find_last_of | 8.0 | 47.0 | 5.88x | 5.56-5.99x |
| rfind_any (hit) vs find_last_of [Str] | 8.4 | 36.0 | 4.29x | 4.21-4.30x |
| rfind_any (miss) vs find_last_of [Str] | 8.0 | 47.0 | 5.88x | 5.67-6.08x |
| rfind_char (hit) vs rfind(char) | 6.3 | 27.3 | 4.33x | 4.23-4.35x |
| rfind_char (miss) vs rfind(char) | 6.1 | 27.6 | 4.52x | 4.47-4.52x |
| to_i64 vs stoll [Str] | 3.5 | 15.6 | 4.46x | 3.90-4.85x |
| substr vs substr | 4.8 | 22.5 | 4.69x | 4.27-4.91x |
| rfind (hit) vs rfind | 7.5 | 38.7 | 5.16x | 4.61-5.38x |
| rfind (miss) vs rfind | 7.6 | 37.1 | 4.88x | 4.53-5.08x |
| to_u64 vs stoull [Str] | 4.0 | 19.5 | 4.88x | 3.45-4.90x |
| to_double vs stod | 11.2 | 56.8 | 5.07x | 5.00-5.28x |
| reverse vs string(rbegin, rend) | 5.9 | 44.3 | 7.51x | 6.42-7.98x |
| replace_char vs std::replace | 5.7 | 51.5 | 9.04x | 7.80-9.18x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_not_any (hit) vs find_first_not_of | 0.900 | 0.900 | 1.00x | 1.00-1.12x |
| find_not_any (miss) vs find_first_not_of | 14.8 | 11.8 | **0.80x** | 0.77-0.81x |
| cmp_natural vs digit-run compare | 9.4 | 8.2 | **0.87x** | 0.86-0.91x |
| ends_with (hit) vs ends_with | 0.800 | 0.700 | **0.87x** | 0.87-0.87x |
| ends_with (miss) vs ends_with | 0.800 | 0.700 | 0.87x † | 0.87-1.00x |
| ends_with (hit) vs ends_with [Str] | 0.800 | 0.700 | 0.87x † | 0.87-1.00x |
| ends_with (miss) vs ends_with [Str] | 0.800 | 0.700 | **0.87x** | 0.87-0.87x |
| rfind_char (hit) vs rfind(char) | 1.900 | 1.700 | **0.89x** | 0.89-0.89x |
| rfind_char (miss) vs rfind(char) | 1.900 | 2.7 | 1.42x | 1.42-1.56x |
| to_double vs from_chars | 11.3 | 10.3 | **0.91x** | 0.91-0.93x |
| rfind_any (hit) vs find_last_of | 1.400 | 1.300 | 0.93x † | 0.93-1.00x |
| rfind_any (miss) vs find_last_of | 1.100 | 4.9 | 4.45x | 4.45-4.90x |
| rfind_any (hit) vs find_last_of [Str] | 1.400 | 1.300 | 0.93x † | 0.93-1.00x |
| rfind_any (miss) vs find_last_of [Str] | 1.100 | 4.9 | 4.45x | 4.36-4.55x |
| cmp_nocase vs lexicographical_compare | 4.2 | 4.0 | **0.95x** | 0.95-0.95x |
| find_from (hit) vs find(pos) | 2.1 | 2.0 | **0.95x** | 0.91-0.95x |
| find_from (miss) vs find(pos) | 1.900 | 2.3 | 1.21x | 1.21-1.21x |
| cmp vs compare | 1.600 | 1.600 | 1.00x | 1.00-1.06x |
| cmp vs compare [Str] | 1.600 | 1.600 | 1.00x | 1.00-1.06x |
| find (hit) vs find | 1.700 | 1.700 | 1.00x | 0.94-1.00x |
| find (miss) vs find | 1.500 | 2.0 | 1.33x | 1.33-1.40x |
| find (hit) vs find [Str] | 1.700 | 1.700 | 1.00x | 0.94-1.00x |
| find (miss) vs find [Str] | 1.500 | 2.1 | 1.40x | 1.33-1.40x |
| find_any (hit) vs find_first_of | 1.500 | 1.500 | 1.00x | 0.94-1.00x |
| find_any (miss) vs find_first_of | 1.200 | 6.2 | 5.17x | 5.17-5.17x |
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| starts_with (hit) vs starts_with | 0.600 | 0.600 | 1.00x | 1.00-1.17x |
| starts_with (miss) vs starts_with | 0.600 | 0.600 | 1.00x | 1.00-1.17x |
| slice_to_u64 vs from_chars | 4.7 | 4.8 | 1.02x | 0.98-1.02x |
| to_u64 vs from_chars | 4.7 | 4.8 | 1.02x | 1.00-1.04x |
| eq_nocase vs std::equal | 3.5 | 3.6 | 1.03x | 1.03-1.06x |
| write file vs std::string | 501,382.7 | 522,412.0 | 1.04x | 0.99-1.04x |
| slice_to_double vs from_chars | 9.8 | 10.3 | 1.05x | 1.03-1.07x |
| cmp (operator<) vs compare [Str] | 1.600 | 1.700 | 1.06x | 1.00-1.06x |
| contains (hit) vs contains | 1.600 | 1.700 | 1.06x | 1.06-1.06x |
| contains (miss) vs contains | 1.500 | 2.1 | 1.40x | 1.33-1.40x |
| read file vs std::string | 35,918.6 | 37,908.2 | 1.06x | 0.97-1.17x |
| rfind_not_any (hit) vs find_last_not_of | 1.000 | 1.500 | 1.50x | 1.50-1.60x |
| rfind_not_any (miss) vs find_last_not_of | 13.1 | 13.9 | 1.06x | 1.04-1.07x |
| sort_by (custom cmp) vs std::sort(cmp) | 102.9 | 116.3 | 1.13x | 1.12-1.13x |
| push_str vs string() | 3.3 | 3.8 | 1.15x | 1.15-1.21x |
| to_u64 vs from_chars [Str] | 4.1 | 4.8 | 1.17x | 1.12-1.20x |
| shakespeare load+split (space) vs std::string | 15,296,495.0 | 18,207,037.0 | 1.19x | 1.17-1.31x |
| fmt vs snprintf | 24.8 | 30.3 | 1.22x | 1.19-1.23x |
| shakespeare load+split (space) vs std::string [Str] | 15,373,034.0 | 19,037,524.0 | 1.24x | 1.18-1.33x |
| from_u32 vs to_string | 8.7 | 10.9 | 1.25x | 1.24-1.40x |
| shakespeare split only (space) vs find loop | 15,454,758.0 | 19,511,006.0 | 1.26x | 1.24-1.30x |
| new vs std::string | 2.2 | 2.8 | 1.27x | 1.27-1.33x |
| to_i64 vs from_chars | 4.3 | 5.5 | 1.28x | 1.25-1.28x |
| slice_to_i64 vs from_chars | 4.2 | 5.5 | 1.31x | 1.31-1.31x |
| new vs std::string [Str] | 2.2 | 2.9 | 1.32x | 1.27-1.38x |
| find_char (hit) vs find(char) | 1.000 | 1.600 | 1.60x | 1.60-1.60x |
| find_char (miss) vs find(char) | 0.900 | 1.300 | 1.44x | 1.44-1.44x |
| eq vs == | 1.100 | 1.600 | 1.45x | 1.45-1.45x |
| eq vs == [Str] | 1.100 | 1.600 | 1.45x | 1.45-1.45x |
| from_i32 vs to_string | 8.2 | 12.0 | 1.46x | 1.40-1.56x |
| from_i64 vs to_string | 8.3 | 12.1 | 1.46x | 1.45-1.48x |
| eq_cstr vs == const char* | 1.600 | 2.4 | 1.50x | 1.50-1.50x |
| to_i64 vs from_chars [Str] | 3.5 | 5.5 | 1.57x | 1.49-1.62x |
| builder (reserved) vs += (reserved) | 1.200 | 2.0 | 1.67x | 1.67-1.82x |
| from_slice vs string(string_view) | 2.3 | 3.9 | 1.70x | 1.70-1.83x |
| builder vs += | 1.200 | 2.1 | 1.75x | 1.62-1.75x |
| shakespeare split to views (space) vs string_view find loop | 10,020,339.0 | 17,605,809.0 | 1.76x | 1.72-1.93x |
| sort (std::sort+cmp) vs std::sort | 60.0 | 109.2 | 1.82x | 1.81-1.83x |
| sort_desc vs std::sort greater | 59.1 | 109.9 | 1.86x | 1.84-1.87x |
| sort (mystr_sort) vs std::sort | 57.4 | 109.3 | 1.90x | 1.90-1.92x |
| shakespeare split only interned vs unordered_set | 26,296,939.0 | 52,049,070.0 | 1.98x | 1.98-2.06x |
| sub vs string_view::substr | 0.700 | 1.400 | 2.00x | 2.00-2.33x |
| sub vs string_view::substr [Str] | 0.700 | 1.400 | 2.00x | 2.00-2.33x |
| shakespeare load+split interned vs unordered_set | 25,977,044.0 | 52,291,796.0 | 2.01x | 2.01-2.04x |
| fmt vs std::format | 24.6 | 50.5 | 2.05x | 1.91-2.09x |
| rfind (hit) vs rfind | 1.200 | 2.5 | 2.08x | 2.00-2.17x |
| rfind (miss) vs rfind | 1.000 | 2.7 | 2.70x | 2.70-2.80x |
| sort (qsort) vs std::sort | 49.4 | 109.0 | 2.21x | 2.19-2.22x |
| reverse vs string(rbegin, rend) | 3.7 | 8.2 | 2.22x | 2.15-2.41x |
| ends_with_nocase (hit) vs std::equal | 1.200 | 3.1 | 2.58x | 2.58-2.67x |
| ends_with_nocase (miss) vs std::equal | 1.200 | 3.0 | 2.50x | 2.50-2.50x |
| find_nocase (hit) vs std::search | 2.0 | 5.6 | 2.80x | 2.80-2.80x |
| find_nocase (miss) vs std::search | 3.0 | 8.4 | 2.80x | 2.77-2.83x |
| replace_char vs std::replace | 3.5 | 9.9 | 2.83x | 2.69-3.09x |
| starts_with_nocase (hit) vs std::equal | 0.800 | 2.6 | 3.25x | 3.12-3.38x |
| starts_with_nocase (miss) vs std::equal | 0.800 | 2.3 | 2.87x | 2.87-3.00x |
| to_u64 vs stoull | 4.6 | 14.5 | 3.15x | 2.83-4.19x |
| substr vs substr | 2.4 | 7.9 | 3.29x | 3.12-3.42x |
| hash vs std::hash [Str] | 3.3 | 11.0 | 3.33x | 3.24-3.36x |
| to_i64 vs stoll | 4.6 | 15.4 | 3.35x | 3.26-3.57x |
| to_lower vs std::transform | 2.7 | 9.6 | 3.56x | 3.52-3.67x |
| hash vs std::hash | 3.0 | 10.8 | 3.60x | 3.57-3.70x |
| to_upper vs std::transform | 2.7 | 9.9 | 3.67x | 3.44-3.67x |
| to_u64 vs stoull [Str] | 4.0 | 17.6 | 4.40x | 3.42-4.85x |
| to_i64 vs stoll [Str] | 3.6 | 16.2 | 4.50x | 4.33-4.69x |
| to_double vs stod | 11.1 | 56.7 | 5.11x | 5.04-5.25x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for


### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | replace_all (shrink) vs find/append | 21.0 | 15.5 | **0.74x** | 0.73-0.75x |
| 8 B | split_strs vs vector<string> | 16.3 | 14.5 | **0.89x** | 0.86-0.92x |
| 8 B | replace_all (grow) vs find/append | 18.9 | 17.1 | **0.90x** | 0.89-0.94x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cut (hit) vs find + views | 2.9 | 3.9 | 1.34x | 1.31-1.36x |
| cut (miss) vs find + views | 2.9 | 3.7 | 1.28x | 1.28-1.32x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.8 | 14.5 | 1.34x | 1.30-1.39x |
| count (same find loop on mystr) vs find loop | 267.7 | 369.5 | 1.38x | 1.38-1.38x |
| trim_suffix (hit) vs compare | 2.9 | 4.3 | 1.48x | 1.43-1.50x |
| trim_suffix (miss) vs compare | 2.9 | 4.3 | 1.48x | 1.45-1.48x |
| join vs reserve+append | 5.3 | 8.7 | 1.64x | 1.58-1.66x |
| trim_prefix (hit) vs compare | 2.6 | 4.3 | 1.65x | 1.54-1.68x |
| trim_prefix (miss) vs compare | 2.6 | 4.3 | 1.65x | 1.59-1.65x |
| fields vs string_view loop | 38.2 | 64.6 | 1.69x | 1.60-2.03x |
| split_next vs find loop | 66.3 | 112.9 | 1.70x | 1.63-2.11x |
| replace_all (shrink) vs find/append | 129.8 | 223.0 | 1.72x | 1.71-1.73x |
| intern vs std::unordered_set | 21.7 | 38.6 | 1.78x | 1.77-1.79x |
| split_strs intern vs unordered_set | 162.6 | 308.8 | 1.90x | 1.88-1.99x |
| split_strs vs vector<string> | 78.0 | 149.8 | 1.92x | 1.85-1.97x |
| replace_all (grow) vs find/append | 20.1 | 45.2 | 2.25x | 2.22-2.27x |
| trim_left vs string_view trim [Str] | 3.1 | 8.0 | 2.58x | 2.48-2.65x |
| trim_left vs string_view trim | 3.0 | 7.9 | 2.63x | 2.02-2.63x |
| trim vs string_view trim [Str] | 5.4 | 14.5 | 2.69x | 2.59-2.92x |
| trim vs string_view trim | 5.2 | 14.8 | 2.85x | 2.75-3.02x |
| slice_trim vs string_view trim | 5.2 | 15.6 | 3.00x | 2.71-3.20x |
| intern_slice vs unordered_set | 8.2 | 31.4 | 3.83x | 3.78-3.97x |
| trim_chars vs find_first/last_not_of | 3.1 | 12.6 | 4.06x | 3.71-4.28x |
| replace_first vs find/replace | 8.2 | 33.7 | 4.11x | 3.78-4.63x |
| lines vs string_view loop | 27.2 | 112.7 | 4.14x | 3.98-4.45x |
| trim_right vs string_view trim | 3.0 | 13.5 | 4.50x | 4.30-4.60x |
| trim_right vs string_view trim [Str] | 3.0 | 13.8 | 4.60x | 4.27-4.70x |
| split vs string_view split | 21.6 | 107.6 | 4.98x | 4.87-4.98x |
| rcut (hit) vs rfind + views | 6.2 | 36.9 | 5.95x | 5.87-6.02x |
| rcut (miss) vs rfind + views | 5.8 | 37.3 | 6.43x | 6.34-6.51x |
| count vs find loop | 8.9 | 369.6 | 41.53x | 40.96-42.44x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| replace_all (shrink) vs find/append | 21.0 | 15.5 | **0.74x** | 0.73-0.75x |
| split_strs vs vector<string> | 16.3 | 14.5 | **0.89x** | 0.86-0.92x |
| replace_all (grow) vs find/append | 18.9 | 17.1 | **0.90x** | 0.89-0.94x |
| fields vs string_view loop | 6.8 | 6.8 | 1.00x | 0.99-1.06x |
| lines vs string_view loop | 5.5 | 5.6 | 1.02x | 1.02-1.05x |
| count (same find loop on mystr) vs find loop | 11.3 | 11.7 | 1.04x | 1.03-1.07x |
| rcut (hit) vs rfind + views | 1.700 | 1.800 | 1.06x | 1.06-1.06x |
| rcut (miss) vs rfind + views | 1.300 | 2.7 | 2.08x | 1.86-2.23x |
| cut (hit) vs find + views | 1.400 | 2.1 | 1.50x | 1.43-1.50x |
| cut (miss) vs find + views | 1.300 | 1.400 | 1.08x | 1.00-1.08x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.9 | 12.1 | 1.11x | 1.02-1.12x |
| split vs string_view split | 5.2 | 6.3 | 1.21x | 1.17-1.21x |
| split_next vs find loop | 4.1 | 5.5 | 1.34x | 1.22-1.37x |
| intern vs std::unordered_set | 13.1 | 19.3 | 1.47x | 1.44-1.51x |
| trim_chars vs find_first/last_not_of | 3.0 | 4.7 | 1.57x | 1.57-1.63x |
| split_strs intern vs unordered_set | 32.1 | 52.6 | 1.64x | 1.64-1.70x |
| trim_left vs string_view trim | 2.4 | 5.4 | 2.25x | 2.25-2.33x |
| trim_left vs string_view trim [Str] | 2.4 | 5.5 | 2.29x | 2.17-2.62x |
| trim_right vs string_view trim | 2.1 | 5.9 | 2.81x | 2.81-2.95x |
| trim_right vs string_view trim [Str] | 2.1 | 6.1 | 2.90x | 2.71-3.19x |
| count vs find loop | 4.1 | 12.2 | 2.98x | 2.90-3.02x |
| trim vs string_view trim | 3.6 | 12.0 | 3.33x | 3.16-3.39x |
| trim vs string_view trim [Str] | 3.6 | 12.2 | 3.39x | 3.31-3.44x |
| intern_slice vs unordered_set | 7.9 | 27.4 | 3.47x | 3.39-3.49x |
| slice_trim vs string_view trim | 3.6 | 12.5 | 3.47x | 3.21-3.53x |
| trim_suffix (hit) vs compare | 0.700 | 2.9 | 4.14x | 3.86-4.43x |
| trim_suffix (miss) vs compare | 0.700 | 3.3 | 4.71x | 4.29-4.86x |
| join vs reserve+append | 1.500 | 6.4 | 4.27x | 4.13-4.53x |
| replace_first vs find/replace | 5.2 | 23.2 | 4.46x | 3.85-4.55x |
| trim_prefix (hit) vs compare | 0.600 | 2.9 | 4.83x | 4.14-4.83x |
| trim_prefix (miss) vs compare | 0.600 | 3.1 | 5.17x | 4.43-5.17x |
