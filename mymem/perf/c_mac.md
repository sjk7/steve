# mystr vs std::string - Mac clang, C++23

Date 2026-12-15 01:12. Apple M1, Apple clang 21, on mains power, Low Power Mode off. Build tree build/bench-clang-release-23: Release, -O3 -DNDEBUG, LTO on, C++23.
Runs made 2026-12-15 01:11:39 to 2026-12-15 01:12:16. Library and harness commit 8eb47ad + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).


Changes since the 2026-12-13 page (library 4e2407c, harness 0f244bb), median ns, mystr / std:

- `builder vs +=` and `builder (reserved)` at 64 B: 12.9 / 17.7 then, 14.0 / 7.8 now. The std side
  halved, mystr moved little. The `+=` loop itself (`appends_std`) is unchanged since 0f244bb;
  the cause is not yet found.
- `new vs std::string` at 8 B: 2.0 / 2.0 then, 2.7 / 1.9 now. Slower on the mystr side.
- `hash vs std::hash` at 8 B: 2.7 / 2.8 then, 3.2 / 2.8 now. Slower on the mystr side.
- `sort`, `sort_desc`, `sort_by` at 8 B: `sort (mystr_sort)` was 43.0 / 50.4, now 50.3 / 49.7.
  Slower on the mystr side; all three now sit just under 1x.
- `rcut (hit)` at 8 B, the one loss last time, is now 1.11x.
- The uncommitted edit is a formatter rewrap of one line in the harness's checks.

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| builder (reserved) vs += (reserved) | 13.9 | 7.7 | **0.55x** | 0.51-0.59x |
| builder vs += | 14.0 | 7.8 | **0.56x** | 0.53-0.60x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| new vs std::string | 2.7 | 1.900 | **0.70x** | 0.70-0.70x |
| new vs std::string [Str] | 2.7 | 1.900 | **0.70x** | 0.70-0.70x |
| hash vs std::hash [Str] | 3.3 | 2.8 | **0.85x** | 0.82-0.85x |
| hash vs std::hash | 3.2 | 2.8 | **0.87x** | 0.87-0.87x |
| sort_desc vs std::sort greater | 53.1 | 50.0 | **0.94x** | 0.94-0.95x |
| sort_by (custom cmp) vs std::sort(cmp) | 87.8 | 85.4 | **0.97x** | 0.97-0.97x |
| sort (mystr_sort) vs std::sort | 50.3 | 49.7 | **0.99x** | 0.98-0.99x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| builder (reserved) vs += (reserved) | 13.9 | 7.7 | **0.55x** | 0.51-0.59x |
| builder vs += | 14.0 | 7.8 | **0.56x** | 0.53-0.60x |
| write file vs std::string | 667,145.8 | 622,264.6 | 0.93x † | 0.88-1.15x |
| len vs size() (in cache) | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.600 | 0.600 | 1.00x | 0.86-1.00x |
| read file vs std::string | 42,731.2 | 42,720.8 | 1.00x | 0.99-1.02x |
| sort_by (custom cmp) vs std::sort(cmp) | 242.0 | 253.1 | 1.05x | 1.02-1.10x |
| sort_desc vs std::sort greater | 89.1 | 101.6 | 1.14x | 1.08-1.28x |
| sort (mystr_sort) vs std::sort | 86.1 | 102.0 | 1.18x | 1.11-1.36x |
| from_u32 vs to_string | 7.1 | 9.0 | 1.27x | 1.27-1.28x |
| sort (std::sort+cmp) vs std::sort | 70.0 | 101.8 | 1.45x | 1.37-1.64x |
| fmt vs std::format | 22.1 | 32.3 | 1.46x | 1.44-1.48x |
| sort (qsort) vs std::sort | 68.4 | 101.2 | 1.48x | 1.45-1.67x |
| from_i32 vs to_string | 6.1 | 10.1 | 1.66x | 1.63-1.66x |
| hash vs std::hash [Str] | 28.8 | 49.6 | 1.72x | 1.66-2.24x |
| hash vs std::hash | 28.5 | 49.5 | 1.74x | 1.72-2.26x |
| sub vs string_view::substr | 0.800 | 1.400 | 1.75x | 1.75-1.75x |
| sub vs string_view::substr [Str] | 0.800 | 1.400 | 1.75x | 1.75-1.75x |
| from_i64 vs to_string | 7.5 | 13.4 | 1.79x | 1.78-1.79x |
| push_str vs string() | 24.0 | 47.0 | 1.96x | 1.85-2.04x |
| slice_to_double vs from_chars | 11.2 | 22.0 | 1.96x | 1.96-1.97x |
| to_double vs from_chars | 11.2 | 21.9 | 1.96x | 1.96-1.96x |
| new vs std::string | 20.9 | 42.9 | 2.05x | 1.94-2.45x |
| from_slice vs string(string_view) | 2.7 | 5.6 | 2.07x | 2.07-2.07x |
| new vs std::string [Str] | 20.9 | 43.5 | 2.08x | 2.00-2.57x |
| cmp_natural vs digit-run compare | 9.5 | 20.1 | 2.12x | 1.95-2.53x |
| slice_to_u64 vs from_chars | 4.9 | 11.0 | 2.24x | 2.24-2.25x |
| to_u64 vs from_chars | 4.8 | 11.0 | 2.29x | 2.29-2.30x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.29-2.37x |
| eq_cstr vs == const char* | 5.9 | 14.7 | 2.49x | 2.26-2.49x |
| slice_to_i64 vs from_chars | 5.4 | 13.6 | 2.52x | 2.51-2.52x |
| to_i64 vs from_chars | 5.4 | 13.6 | 2.52x | 2.52-2.54x |
| to_i64 vs from_chars [Str] | 5.3 | 13.6 | 2.57x | 2.56-2.58x |
| fmt vs snprintf | 22.0 | 66.0 | 3.00x | 2.99-3.00x |
| to_double vs stod | 11.2 | 34.1 | 3.04x | 3.04-3.05x |
| find_not_any (hit) vs find_first_not_of | 1.400 | 6.9 | 4.93x | 4.79-5.15x |
| find_not_any (miss) vs find_first_not_of | 43.0 | 140.1 | 3.26x | 3.20-3.29x |
| cmp_nocase vs lexicographical_compare | 3.8 | 13.1 | 3.45x | 3.00-4.50x |
| rfind_not_any (hit) vs find_last_not_of | 4.3 | 48.8 | 11.35x | 8.86-12.44x |
| rfind_not_any (miss) vs find_last_not_of | 41.8 | 155.3 | 3.72x | 3.54-3.83x |
| ends_with (hit) vs ends_with | 1.000 | 3.8 | 3.80x | 3.80-4.40x |
| ends_with (miss) vs ends_with | 1.000 | 4.5 | 4.50x | 3.80-5.00x |
| ends_with (hit) vs ends_with [Str] | 1.000 | 3.9 | 3.90x | 3.80-4.70x |
| ends_with (miss) vs ends_with [Str] | 1.000 | 4.1 | 4.10x | 3.90-4.50x |
| starts_with (hit) vs starts_with | 1.000 | 4.1 | 4.10x | 3.50-4.40x |
| starts_with (miss) vs starts_with | 1.000 | 4.2 | 4.20x | 3.60-4.78x |
| eq_nocase vs std::equal | 2.6 | 11.4 | 4.38x | 3.88-5.12x |
| cmp vs compare [Str] | 2.0 | 8.8 | 4.40x | 4.20-5.70x |
| cmp vs compare | 2.0 | 8.9 | 4.45x | 4.20-5.75x |
| cmp (operator<) vs compare [Str] | 2.0 | 9.1 | 4.55x | 4.25-5.57x |
| to_i64 vs stoll | 5.4 | 25.8 | 4.78x | 4.76-4.78x |
| starts_with_nocase (hit) vs std::equal | 1.000 | 4.8 | 4.80x | 4.55-4.80x |
| starts_with_nocase (miss) vs std::equal | 1.000 | 4.8 | 4.80x | 4.70-5.00x |
| to_lower vs std::transform | 10.1 | 48.8 | 4.83x | 3.96-7.79x |
| to_i64 vs stoll [Str] | 5.3 | 25.7 | 4.85x | 4.79-4.85x |
| to_upper vs std::transform | 10.1 | 49.0 | 4.85x | 3.95-7.84x |
| find_nocase (hit) vs std::search | 2.6 | 13.0 | 5.00x | 4.54-6.31x |
| find_nocase (miss) vs std::search | 17.8 | 125.6 | 7.06x | 6.95-7.19x |
| find_char (hit) vs find(char) | 1.300 | 7.7 | 5.92x | 5.62-6.46x |
| find_char (miss) vs find(char) | 2.2 | 11.2 | 5.09x | 4.36-5.26x |
| find_any (hit) vs find_first_of | 1.600 | 8.4 | 5.25x | 4.88-6.00x |
| find_any (miss) vs find_first_of | 7.0 | 46.7 | 6.67x | 6.10-7.19x |
| to_u64 vs stoull | 4.8 | 25.4 | 5.29x | 5.29-5.31x |
| to_u64 vs stoull [Str] | 4.7 | 25.4 | 5.40x | 5.40-5.43x |
| ends_with_nocase (hit) vs std::equal | 1.100 | 6.3 | 5.73x | 5.50-5.73x |
| ends_with_nocase (miss) vs std::equal | 1.100 | 6.5 | 5.91x | 5.64-5.91x |
| eq vs == [Str] | 1.600 | 9.3 | 5.81x | 5.25-6.83x |
| find_from (hit) vs find(pos) | 1.600 | 9.3 | 5.81x | 5.31-6.00x |
| find_from (miss) vs find(pos) | 19.7 | 462.5 | 23.48x | 23.20-23.81x |
| contains (hit) vs contains | 1.500 | 8.8 | 5.87x | 5.73-6.87x |
| contains (miss) vs contains | 18.1 | 460.4 | 25.44x | 25.10-25.71x |
| substr vs substr | 7.3 | 43.8 | 6.00x | 5.89-7.58x |
| eq vs == | 1.700 | 10.4 | 6.12x | 5.31-6.47x |
| find (hit) vs find [Str] | 1.500 | 9.4 | 6.27x | 5.93-6.79x |
| find (miss) vs find [Str] | 18.1 | 465.2 | 25.70x | 25.15-25.86x |
| find (hit) vs find | 1.500 | 9.8 | 6.53x | 6.00-7.33x |
| find (miss) vs find | 18.1 | 458.2 | 25.31x | 25.02-25.73x |
| reverse vs string(rbegin, rend) | 6.8 | 44.4 | 6.53x | 6.45-6.78x |
| rfind_any (hit) vs find_last_of | 7.0 | 53.8 | 7.64x | 6.04-8.64x |
| rfind_any (miss) vs find_last_of | 6.8 | 66.3 | 9.68x | 8.03-10.45x |
| rfind_any (hit) vs find_last_of [Str] | 7.0 | 56.8 | 8.11x | 6.81-8.21x |
| rfind_any (miss) vs find_last_of [Str] | 6.7 | 65.0 | 9.70x | 8.55-10.90x |
| rfind (hit) vs rfind | 5.4 | 49.6 | 9.19x | 7.33-9.70x |
| rfind (miss) vs rfind | 5.1 | 50.7 | 9.94x | 7.96-10.52x |
| rfind_char (hit) vs rfind(char) | 5.1 | 47.9 | 9.39x | 7.59-9.88x |
| rfind_char (miss) vs rfind(char) | 4.8 | 50.1 | 10.44x | 8.35-10.98x |
| replace_char vs std::replace | 5.2 | 64.9 | 12.48x | 10.98-18.54x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| new vs std::string | 2.7 | 1.900 | **0.70x** | 0.70-0.70x |
| new vs std::string [Str] | 2.7 | 1.900 | **0.70x** | 0.70-0.70x |
| hash vs std::hash [Str] | 3.3 | 2.8 | **0.85x** | 0.82-0.85x |
| hash vs std::hash | 3.2 | 2.8 | **0.87x** | 0.87-0.87x |
| sort_desc vs std::sort greater | 53.1 | 50.0 | **0.94x** | 0.94-0.95x |
| sort_by (custom cmp) vs std::sort(cmp) | 87.8 | 85.4 | **0.97x** | 0.97-0.97x |
| sort (mystr_sort) vs std::sort | 50.3 | 49.7 | **0.99x** | 0.98-0.99x |
| len vs size() (in cache) | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| read file vs std::string | 42,852.1 | 42,708.3 | 1.00x | 0.99-1.01x |
| write file vs std::string | 444,950.0 | 467,456.2 | 1.05x | 0.94-1.13x |
| rfind_char (hit) vs rfind(char) | 1.600 | 1.700 | 1.06x | 1.06-1.06x |
| rfind_char (miss) vs rfind(char) | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| to_upper vs std::transform | 4.2 | 4.6 | 1.10x | 1.10-1.12x |
| to_lower vs std::transform | 4.2 | 4.7 | 1.12x | 1.10-1.12x |
| find_not_any (hit) vs find_first_not_of | 1.400 | 1.600 | 1.14x | 1.14-1.20x |
| find_not_any (miss) vs find_first_not_of | 5.7 | 20.2 | 3.54x | 3.54-3.90x |
| sort (qsort) vs std::sort | 42.8 | 50.1 | 1.17x | 1.17-1.18x |
| cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.18x | 1.16-1.18x |
| ends_with_nocase (hit) vs std::equal | 1.000 | 1.200 | 1.20x | 1.18-1.30x |
| ends_with_nocase (miss) vs std::equal | 1.000 | 1.200 | 1.20x | 1.20-1.30x |
| starts_with (hit) vs starts_with | 0.500 | 0.600 | 1.20x | 1.20-1.20x |
| starts_with (miss) vs starts_with | 0.500 | 0.600 | 1.20x | 1.20-1.20x |
| cmp_natural vs digit-run compare | 9.4 | 11.6 | 1.23x | 1.23-1.25x |
| reverse vs string(rbegin, rend) | 4.2 | 5.2 | 1.24x | 1.21-1.24x |
| from_u32 vs to_string | 7.1 | 9.0 | 1.27x | 1.27-1.27x |
| shakespeare split only (space) vs find loop | 21,634,667.0 | 28,064,458.0 | 1.30x | 1.28-1.30x |
| sort (std::sort+cmp) vs std::sort | 37.7 | 50.2 | 1.33x | 1.33-1.34x |
| starts_with_nocase (hit) vs std::equal | 0.600 | 0.800 | 1.33x | 1.33-1.33x |
| starts_with_nocase (miss) vs std::equal | 0.600 | 0.800 | 1.33x | 1.33-1.33x |
| shakespeare load+split (space) vs std::string | 21,535,042.0 | 28,905,917.0 | 1.34x | 1.34-1.38x |
| shakespeare load+split (space) vs std::string [Str] | 21,634,250.0 | 28,917,375.0 | 1.34x | 1.33-1.34x |
| eq_nocase vs std::equal | 2.6 | 3.6 | 1.38x | 1.38-1.44x |
| ends_with (hit) vs ends_with | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (hit) vs ends_with [Str] | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with [Str] | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| rfind_not_any (hit) vs find_last_not_of | 1.200 | 1.700 | 1.42x | 1.42-1.55x |
| rfind_not_any (miss) vs find_last_not_of | 5.6 | 20.5 | 3.66x | 3.66-3.73x |
| find_from (hit) vs find(pos) | 2.2 | 3.2 | 1.45x | 1.41-1.45x |
| find_from (miss) vs find(pos) | 2.0 | 3.2 | 1.60x | 1.55-1.60x |
| fmt vs std::format | 22.1 | 32.2 | 1.46x | 1.46-1.47x |
| replace_char vs std::replace | 4.2 | 6.3 | 1.50x | 1.48-1.50x |
| push_str vs string() | 3.7 | 5.6 | 1.51x | 1.50-1.51x |
| shakespeare split to views (space) vs string_view find loop | 10,843,625.0 | 16,321,250.0 | 1.51x | 1.50-1.52x |
| find_any (hit) vs find_first_of | 1.800 | 2.8 | 1.56x | 1.56-1.61x |
| find_any (miss) vs find_first_of | 1.400 | 4.3 | 3.07x | 3.07-3.23x |
| contains (hit) vs contains | 1.600 | 2.6 | 1.62x | 1.56-1.62x |
| contains (miss) vs contains | 1.400 | 2.9 | 2.07x | 2.07-2.07x |
| from_i32 vs to_string | 6.1 | 10.1 | 1.66x | 1.63-1.66x |
| find_char (hit) vs find(char) | 1.300 | 2.2 | 1.69x | 1.62-1.69x |
| find_char (miss) vs find(char) | 1.000 | 2.1 | 2.10x | 2.00-2.10x |
| rfind_any (hit) vs find_last_of | 1.500 | 2.6 | 1.73x | 1.67-1.75x |
| rfind_any (miss) vs find_last_of | 1.200 | 4.3 | 3.58x | 3.31-3.58x |
| rfind_any (hit) vs find_last_of [Str] | 1.500 | 2.6 | 1.73x | 1.67-1.73x |
| rfind_any (miss) vs find_last_of [Str] | 1.100 | 4.3 | 3.91x | 3.82-3.91x |
| find (hit) vs find | 1.600 | 2.8 | 1.75x | 1.75-1.81x |
| find (miss) vs find | 1.500 | 2.9 | 1.93x | 1.93-1.93x |
| find (hit) vs find [Str] | 1.600 | 2.8 | 1.75x | 1.75-1.87x |
| find (miss) vs find [Str] | 1.400 | 2.9 | 2.07x | 2.07-2.23x |
| from_i64 vs to_string | 7.5 | 13.4 | 1.79x | 1.77-1.80x |
| rfind (hit) vs rfind | 1.400 | 2.5 | 1.79x | 1.79-1.86x |
| rfind (miss) vs rfind | 1.200 | 2.7 | 2.25x | 2.25-2.25x |
| cmp (operator<) vs compare [Str] | 1.300 | 2.4 | 1.85x | 1.85-1.92x |
| cmp vs compare | 1.300 | 2.4 | 1.85x | 1.85-1.92x |
| cmp vs compare [Str] | 1.300 | 2.4 | 1.85x | 1.85-1.85x |
| eq vs == | 1.300 | 2.5 | 1.92x | 1.85-1.92x |
| slice_to_double vs from_chars | 11.2 | 22.0 | 1.96x | 1.96-2.00x |
| substr vs substr | 2.6 | 5.1 | 1.96x | 1.89-1.96x |
| to_double vs from_chars | 11.2 | 22.0 | 1.96x | 1.96-1.99x |
| from_slice vs string(string_view) | 2.7 | 5.6 | 2.07x | 2.04-2.07x |
| eq vs == [Str] | 1.200 | 2.5 | 2.08x | 2.08-2.08x |
| builder (reserved) vs += (reserved) | 1.300 | 2.9 | 2.23x | 2.23-2.23x |
| slice_to_u64 vs from_chars | 4.9 | 11.0 | 2.24x | 2.24-2.27x |
| to_u64 vs from_chars | 4.8 | 11.0 | 2.29x | 2.29-2.31x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.34-2.36x |
| find_nocase (hit) vs std::search | 2.5 | 6.3 | 2.52x | 2.46-2.52x |
| find_nocase (miss) vs std::search | 4.9 | 11.6 | 2.37x | 2.34-2.40x |
| builder vs += | 1.300 | 3.2 | 2.46x | 2.46-2.46x |
| slice_to_i64 vs from_chars | 5.4 | 13.6 | 2.52x | 2.47-2.53x |
| to_i64 vs from_chars | 5.4 | 13.6 | 2.52x | 2.46-2.56x |
| to_i64 vs from_chars [Str] | 5.3 | 13.6 | 2.57x | 2.57-2.60x |
| shakespeare split only interned vs unordered_set | 29,572,250.0 | 76,796,334.0 | 2.60x | 2.59-2.64x |
| shakespeare load+split interned vs unordered_set | 29,543,250.0 | 77,300,250.0 | 2.62x | 2.60-2.63x |
| fmt vs snprintf | 22.1 | 66.1 | 2.99x | 2.99-3.09x |
| to_double vs stod | 11.2 | 34.1 | 3.04x | 3.04-3.06x |
| eq_cstr vs == const char* | 1.300 | 4.6 | 3.54x | 3.46-3.62x |
| sub vs string_view::substr | 0.300 | 1.300 | 4.33x | 3.25-4.33x |
| sub vs string_view::substr [Str] | 0.300 | 1.300 | 4.33x | 3.25-4.33x |
| to_i64 vs stoll | 5.4 | 25.7 | 4.76x | 4.71-4.78x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 4.87-11.91x |
| to_u64 vs stoull | 4.8 | 25.4 | 5.29x | 5.25-5.40x |
| to_u64 vs stoull [Str] | 4.7 | 25.4 | 5.40x | 5.36-5.43x |

## Operations std::string has no single call for


### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | trim_right vs string_view trim | 4.5 | 3.1 | **0.69x** | 0.68-0.69x |
| 64 B | trim_right vs string_view trim | 4.5 | 3.6 | **0.80x** | 0.78-0.80x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| trim_right vs string_view trim | 4.5 | 3.6 | **0.80x** | 0.78-0.80x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 4.0 | 5.1 | 1.27x | 1.27-1.31x |
| trim_chars vs find_first/last_not_of | 3.7 | 4.7 | 1.27x | 1.27-1.31x |
| slice_trim vs string_view trim | 3.6 | 4.8 | 1.33x | 1.30-1.33x |
| intern vs std::unordered_set | 36.1 | 48.8 | 1.35x | 1.31-1.40x |
| trim vs string_view trim | 3.7 | 5.1 | 1.38x | 1.38-1.42x |
| trim vs string_view trim [Str] | 3.6 | 5.1 | 1.42x | 1.38-1.42x |
| trim_right vs string_view trim [Str] | 2.4 | 3.6 | 1.50x | 1.50-1.54x |
| trim_left vs string_view trim | 2.1 | 3.3 | 1.57x | 1.57-1.62x |
| trim_left vs string_view trim [Str] | 2.1 | 3.3 | 1.57x | 1.57-1.62x |
| count (same find loop on mystr) vs find loop | 326.0 | 533.5 | 1.64x | 1.63-1.64x |
| split_next vs find loop | 70.0 | 122.1 | 1.74x | 1.70-1.77x |
| fields vs string_view loop | 35.5 | 77.2 | 2.17x | 2.01-2.20x |
| split_strs vs vector<string> | 61.0 | 176.3 | 2.89x | 2.88-2.92x |
| replace_all (shrink) vs find/append | 131.9 | 385.8 | 2.92x | 2.88-3.05x |
| replace_all (grow) vs find/append | 19.0 | 65.1 | 3.43x | 3.33-4.19x |
| split_strs intern vs unordered_set | 191.2 | 771.5 | 4.04x | 4.01-4.06x |
| cut (hit) vs find + views | 1.800 | 8.8 | 4.89x | 4.88-5.56x |
| cut (miss) vs find + views | 2.5 | 11.8 | 4.72x | 4.04-4.84x |
| intern_slice vs unordered_set | 10.0 | 53.3 | 5.33x | 5.27-5.38x |
| split vs string_view split | 22.8 | 130.3 | 5.71x | 5.40-5.87x |
| replace_first vs find/replace | 8.9 | 51.3 | 5.76x | 4.87-8.84x |
| join vs reserve+append | 3.5 | 22.7 | 6.49x | 5.94-6.60x |
| trim_prefix (hit) vs compare | 1.000 | 7.2 | 7.20x | 7.10-7.82x |
| trim_prefix (miss) vs compare | 1.000 | 7.3 | 7.30x | 7.18-7.78x |
| lines vs string_view loop | 24.2 | 175.7 | 7.26x | 7.18-7.37x |
| trim_suffix (hit) vs compare | 1.000 | 7.3 | 7.30x | 7.30-8.00x |
| trim_suffix (miss) vs compare | 1.000 | 7.4 | 7.40x | 6.90-7.90x |
| rcut (hit) vs rfind + views | 5.7 | 48.4 | 8.49x | 7.39-10.12x |
| rcut (miss) vs rfind + views | 5.0 | 52.5 | 10.50x | 8.06-10.84x |
| count vs find loop | 31.3 | 537.3 | 17.17x | 16.95-17.56x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| trim_right vs string_view trim | 4.5 | 3.1 | **0.69x** | 0.68-0.69x |
| split vs string_view split | 7.2 | 7.2 | 1.00x | 1.00-1.01x |
| rcut (hit) vs rfind + views | 1.800 | 2.0 | 1.11x | 1.00-1.11x |
| rcut (miss) vs rfind + views | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| split_next vs find loop | 6.0 | 6.7 | 1.12x | 1.11-1.12x |
| lines vs string_view loop | 6.1 | 7.2 | 1.18x | 1.18-1.20x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 3.8 | 4.8 | 1.26x | 1.26-1.26x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.29x | 1.29-1.29x |
| trim_chars vs find_first/last_not_of | 3.5 | 4.5 | 1.29x | 1.27-1.29x |
| fields vs string_view loop | 6.7 | 8.9 | 1.33x | 1.32-1.35x |
| trim vs string_view trim | 3.5 | 4.8 | 1.37x | 1.35-1.37x |
| trim vs string_view trim [Str] | 3.5 | 4.8 | 1.37x | 1.36-1.37x |
| trim_right vs string_view trim [Str] | 2.2 | 3.1 | 1.41x | 1.41-1.41x |
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.59-1.59x |
| cut (miss) vs find + views | 1.600 | 2.4 | 1.50x | 1.50-1.50x |
| trim_left vs string_view trim | 1.900 | 2.9 | 1.53x | 1.47-1.53x |
| trim_left vs string_view trim [Str] | 1.900 | 2.9 | 1.53x | 1.47-1.53x |
| intern vs std::unordered_set | 15.7 | 24.9 | 1.59x | 1.58-1.61x |
| replace_all (shrink) vs find/append | 19.4 | 31.7 | 1.63x | 1.62-1.64x |
| count (same find loop on mystr) vs find loop | 11.2 | 18.9 | 1.69x | 1.68-1.69x |
| split_strs vs vector<string> | 15.0 | 25.9 | 1.73x | 1.69-1.74x |
| replace_all (grow) vs find/append | 15.7 | 31.8 | 2.03x | 2.01-2.03x |
| replace_first vs find/replace | 5.2 | 11.1 | 2.13x | 2.09-2.17x |
| trim_prefix (hit) vs compare | 0.500 | 1.300 | 2.60x | 2.60-2.80x |
| trim_prefix (miss) vs compare | 0.500 | 1.300 | 2.60x | 2.60-2.80x |
| trim_suffix (hit) vs compare | 0.500 | 1.400 | 2.80x | 2.80-3.00x |
| trim_suffix (miss) vs compare | 0.500 | 1.400 | 2.80x | 2.50-2.80x |
| split_strs intern vs unordered_set | 39.4 | 136.0 | 3.45x | 3.39-3.45x |
| count vs find loop | 5.2 | 18.9 | 3.63x | 3.63-3.65x |
| intern_slice vs unordered_set | 9.9 | 42.7 | 4.31x | 4.23-4.36x |
| join vs reserve+append | 1.600 | 7.6 | 4.75x | 4.56-4.81x |
