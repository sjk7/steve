# mystr vs std::string - Linux GCC, CI, C++23

Date 2026-12-15 03:27. GitHub Actions ubuntu-latest runner (X64, AMD EPYC 9V74 80-Core Processor), GNU 15.2.0 (a shared VM: noisier than a local machine, and the CPU differs from run to run). Release, LTO on, C++23.
Runs made 2026-12-15 03:26:44 to 2026-12-15 03:27:32. Library and harness commit c8efd5e. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cmp_natural vs digit-run compare | 10.7 | 8.4 | **0.79x** | 0.79-0.83x |
| to_double vs from_chars | 12.4 | 10.9 | **0.88x** | 0.87-0.89x |
| cmp_nocase vs lexicographical_compare | 4.1 | 3.9 | **0.95x** | 0.93-0.97x |
| read file vs std::string | 42,093.1 | 41,362.9 | **0.98x** | 0.98-0.98x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| ends_with (hit) vs ends_with [Str] | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| ends_with (miss) vs ends_with | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| ends_with (miss) vs ends_with [Str] | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| cmp_natural vs digit-run compare | 10.6 | 8.4 | **0.79x** | 0.79-0.79x |
| rfind_char (hit) vs rfind(char) | 2.1 | 1.700 | **0.81x** | 0.81-0.81x |
| to_double vs from_chars | 12.5 | 10.9 | **0.87x** | 0.86-0.88x |
| cmp_nocase vs lexicographical_compare | 4.0 | 3.8 | **0.95x** | 0.95-0.95x |
| read file vs std::string | 42,272.3 | 41,033.8 | **0.97x** | 0.97-0.98x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cmp_natural vs digit-run compare | 10.7 | 8.4 | **0.79x** | 0.79-0.83x |
| to_double vs from_chars | 12.4 | 10.9 | **0.88x** | 0.87-0.89x |
| find_not_any (hit) vs find_first_not_of | 1.200 | 1.100 | 0.92x † | 0.92-1.00x |
| find_not_any (miss) vs find_first_not_of | 25.8 | 159.2 | 6.17x | 6.05-6.84x |
| cmp_nocase vs lexicographical_compare | 4.1 | 3.9 | **0.95x** | 0.93-0.97x |
| read file vs std::string | 42,093.1 | 41,362.9 | **0.98x** | 0.98-0.98x |
| write file vs std::string | 3,983,332.1 | 3,940,482.5 | 0.99x † | 0.70-1.03x |
| ends_with (hit) vs ends_with | 1.100 | 1.100 | 1.00x | 1.00-1.00x |
| ends_with (miss) vs ends_with | 1.100 | 1.100 | 1.00x | 1.00-1.00x |
| ends_with (hit) vs ends_with [Str] | 1.100 | 1.100 | 1.00x | 1.00-1.00x |
| ends_with (miss) vs ends_with [Str] | 1.100 | 1.100 | 1.00x | 1.00-1.00x |
| find_any (hit) vs find_first_of | 1.900 | 1.900 | 1.00x | 0.95-1.00x |
| find_any (miss) vs find_first_of | 8.8 | 52.4 | 5.95x | 5.94-5.97x |
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| slice_to_double vs from_chars | 10.6 | 11.0 | 1.04x | 1.02-1.05x |
| fmt vs snprintf | 29.4 | 31.1 | 1.06x | 1.05-1.06x |
| cmp vs compare [Str] | 2.5 | 2.7 | 1.08x | 1.08-1.13x |
| builder vs += | 2.7 | 3.1 | 1.15x | 1.15-1.19x |
| builder (reserved) vs += (reserved) | 2.6 | 3.1 | 1.19x | 1.11-1.19x |
| sort_by (custom cmp) vs std::sort(cmp) | 279.7 | 339.6 | 1.21x | 1.20-1.25x |
| eq_nocase vs std::equal | 3.2 | 3.9 | 1.22x | 1.19-1.22x |
| starts_with (hit) vs starts_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| starts_with (miss) vs starts_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| cmp (operator<) vs compare [Str] | 2.2 | 2.7 | 1.23x | 1.23-1.23x |
| cmp vs compare | 2.2 | 2.7 | 1.23x | 1.23-1.23x |
| slice_to_u64 vs from_chars | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| to_u64 vs from_chars | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| to_u64 vs from_chars [Str] | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| find_char (hit) vs find(char) | 1.400 | 2.7 | 1.93x | 1.93-1.93x |
| find_char (miss) vs find(char) | 2.7 | 3.6 | 1.33x | 1.22-1.33x |
| sub vs string_view::substr | 0.900 | 1.200 | 1.33x | 1.33-1.33x |
| sub vs string_view::substr [Str] | 0.900 | 1.200 | 1.33x | 1.33-1.33x |
| from_i32 vs to_string | 9.6 | 13.4 | 1.40x | 1.40-2.30x |
| from_u32 vs to_string | 10.4 | 14.6 | 1.40x | 1.39-1.81x |
| from_i64 vs to_string | 10.0 | 14.1 | 1.41x | 1.41-2.32x |
| to_i64 vs from_chars [Str] | 4.4 | 6.4 | 1.45x | 1.45-1.49x |
| find_from (hit) vs find(pos) | 1.900 | 2.8 | 1.47x | 1.47-1.56x |
| find_from (miss) vs find(pos) | 13.4 | 250.2 | 18.67x | 18.53-18.67x |
| slice_to_i64 vs from_chars | 4.3 | 6.4 | 1.49x | 1.43-1.49x |
| to_i64 vs from_chars | 4.3 | 6.4 | 1.49x | 1.49-1.49x |
| find (hit) vs find | 1.700 | 2.8 | 1.65x | 1.59-1.65x |
| find (miss) vs find | 13.2 | 247.6 | 18.76x | 18.76-18.79x |
| find (hit) vs find [Str] | 1.700 | 2.8 | 1.65x | 1.59-1.65x |
| find (miss) vs find [Str] | 13.2 | 247.7 | 18.77x | 18.74-18.77x |
| sort (mystr_sort) vs std::sort | 73.6 | 122.0 | 1.66x | 1.64-1.68x |
| sort_desc vs std::sort greater | 76.0 | 126.7 | 1.67x | 1.66-1.68x |
| from_slice vs string(string_view) | 2.6 | 4.4 | 1.69x | 1.69-1.81x |
| sort (std::sort+cmp) vs std::sort | 72.5 | 122.2 | 1.69x | 1.68-1.70x |
| contains (hit) vs contains | 1.600 | 2.8 | 1.75x | 1.69-1.75x |
| contains (miss) vs contains | 13.2 | 247.7 | 18.77x | 18.75-18.78x |
| sort (qsort) vs std::sort | 66.5 | 122.0 | 1.83x | 1.77-1.87x |
| eq vs == | 1.400 | 2.7 | 1.93x | 1.32-2.14x |
| eq vs == [Str] | 1.400 | 2.7 | 1.93x | 1.93-2.14x |
| rfind_any (hit) vs find_last_of | 9.7 | 18.8 | 1.94x | 1.88-1.95x |
| rfind_any (miss) vs find_last_of | 9.5 | 50.8 | 5.35x | 5.29-5.43x |
| rfind_any (hit) vs find_last_of [Str] | 9.7 | 18.9 | 1.95x | 1.85-1.96x |
| rfind_any (miss) vs find_last_of [Str] | 9.5 | 50.8 | 5.35x | 5.35-5.35x |
| fmt vs std::format | 29.4 | 57.5 | 1.96x | 1.93-2.29x |
| find_nocase (hit) vs std::search | 3.1 | 7.5 | 2.42x | 2.42-2.42x |
| find_nocase (miss) vs std::search | 21.1 | 147.4 | 6.99x | 6.98-7.01x |
| ends_with_nocase (hit) vs std::equal | 1.700 | 4.9 | 2.88x | 2.71-2.88x |
| ends_with_nocase (miss) vs std::equal | 1.700 | 4.4 | 2.59x | 2.59-2.59x |
| rfind_not_any (hit) vs find_last_not_of | 6.3 | 17.7 | 2.81x | 2.76-2.84x |
| rfind_not_any (miss) vs find_last_not_of | 23.8 | 176.1 | 7.40x | 7.39-8.13x |
| push_str vs string() | 9.4 | 27.9 | 2.97x | 2.82-3.13x |
| starts_with_nocase (hit) vs std::equal | 1.200 | 4.4 | 3.67x | 3.67-3.67x |
| starts_with_nocase (miss) vs std::equal | 1.200 | 3.8 | 3.17x | 3.17-3.17x |
| eq_cstr vs == const char* | 1.700 | 5.5 | 3.24x | 3.24-3.35x |
| to_upper vs std::transform | 9.4 | 31.0 | 3.30x | 3.27-3.35x |
| to_lower vs std::transform | 9.4 | 31.1 | 3.31x | 3.30-3.38x |
| to_u64 vs stoull | 4.6 | 16.4 | 3.57x | 3.57-3.61x |
| to_u64 vs stoull [Str] | 4.6 | 16.4 | 3.57x | 3.57-3.61x |
| to_i64 vs stoll | 4.3 | 15.7 | 3.65x | 3.57-3.70x |
| to_i64 vs stoll [Str] | 4.3 | 15.9 | 3.70x | 3.57-3.70x |
| hash vs std::hash [Str] | 10.1 | 40.3 | 3.99x | 3.87-4.01x |
| hash vs std::hash | 9.9 | 40.3 | 4.07x | 4.06-4.09x |
| new vs std::string [Str] | 6.0 | 24.8 | 4.13x | 3.86-4.20x |
| new vs std::string | 6.0 | 24.9 | 4.15x | 3.95-4.22x |
| substr vs substr | 6.0 | 27.0 | 4.50x | 4.27-4.77x |
| to_double vs stod | 12.4 | 56.2 | 4.53x | 4.48-4.60x |
| rfind (hit) vs rfind | 3.3 | 19.4 | 5.88x | 5.05-5.88x |
| rfind (miss) vs rfind | 3.5 | 19.2 | 5.49x | 5.33-5.49x |
| rfind_char (hit) vs rfind(char) | 3.3 | 19.1 | 5.79x | 5.61-6.15x |
| rfind_char (miss) vs rfind(char) | 3.1 | 19.1 | 6.16x | 6.13-6.16x |
| reverse vs string(rbegin, rend) | 5.4 | 44.3 | 8.20x | 7.96-8.44x |
| replace_char vs std::replace | 4.7 | 47.9 | 10.19x | 10.06-10.40x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| ends_with (miss) vs ends_with | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| ends_with (hit) vs ends_with [Str] | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| ends_with (miss) vs ends_with [Str] | 0.900 | 0.700 | **0.78x** | 0.78-0.78x |
| cmp_natural vs digit-run compare | 10.6 | 8.4 | **0.79x** | 0.79-0.79x |
| rfind_char (hit) vs rfind(char) | 2.1 | 1.700 | **0.81x** | 0.81-0.81x |
| rfind_char (miss) vs rfind(char) | 1.900 | 3.5 | 1.84x | 1.84-1.84x |
| to_double vs from_chars | 12.5 | 10.9 | **0.87x** | 0.86-0.88x |
| cmp_nocase vs lexicographical_compare | 4.0 | 3.8 | **0.95x** | 0.95-0.95x |
| read file vs std::string | 42,272.3 | 41,033.8 | **0.97x** | 0.97-0.98x |
| cmp vs compare [Str] | 2.4 | 2.4 | 1.00x | 1.00-1.00x |
| find_not_any (hit) vs find_first_not_of | 1.100 | 1.100 | 1.00x | 1.00-1.10x |
| find_not_any (miss) vs find_first_not_of | 12.6 | 20.7 | 1.64x | 1.63-1.80x |
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| rfind_any (hit) vs find_last_of | 1.700 | 1.700 | 1.00x | 0.94-1.00x |
| rfind_any (miss) vs find_last_of | 1.400 | 5.6 | 4.00x | 4.00-4.19x |
| rfind_any (hit) vs find_last_of [Str] | 1.700 | 1.700 | 1.00x | 1.00-1.00x |
| rfind_any (miss) vs find_last_of [Str] | 1.400 | 5.6 | 4.00x | 4.00-4.00x |
| starts_with (hit) vs starts_with | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| starts_with (miss) vs starts_with | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| write file vs std::string | 3,980,776.2 | 3,962,753.4 | 1.00x | 0.60-1.11x |
| slice_to_double vs from_chars | 10.6 | 10.9 | 1.03x | 1.02-1.04x |
| find_from (hit) vs find(pos) | 2.6 | 2.7 | 1.04x | 1.00-1.04x |
| find_from (miss) vs find(pos) | 2.5 | 3.6 | 1.44x | 1.44-1.44x |
| fmt vs snprintf | 29.4 | 31.2 | 1.06x | 1.06-1.07x |
| find_any (hit) vs find_first_of | 1.700 | 1.900 | 1.12x | 1.06-1.12x |
| find_any (miss) vs find_first_of | 1.400 | 6.5 | 4.64x | 4.64-5.00x |
| push_str vs string() | 5.6 | 6.3 | 1.12x | 1.05-1.21x |
| eq_nocase vs std::equal | 3.2 | 3.8 | 1.19x | 1.19-1.19x |
| shakespeare split only (space) vs find loop | 12,936,037.0 | 15,477,262.0 | 1.20x | 1.19-1.22x |
| sort_by (custom cmp) vs std::sort(cmp) | 106.3 | 129.1 | 1.21x | 1.21-1.22x |
| contains (hit) vs contains | 2.2 | 2.7 | 1.23x | 1.23-1.50x |
| contains (miss) vs contains | 2.1 | 3.3 | 1.57x | 1.57-1.71x |
| find (hit) vs find | 2.2 | 2.7 | 1.23x | 1.23-1.23x |
| find (miss) vs find | 2.0 | 3.3 | 1.65x | 1.65-1.65x |
| find (hit) vs find [Str] | 2.2 | 2.7 | 1.23x | 1.23-1.23x |
| find (miss) vs find [Str] | 2.0 | 3.3 | 1.65x | 1.65-1.65x |
| slice_to_u64 vs from_chars | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| to_u64 vs from_chars | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| to_u64 vs from_chars [Str] | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| shakespeare load+split (space) vs std::string [Str] | 12,983,098.0 | 16,235,977.0 | 1.25x | 1.24-1.28x |
| cmp (operator<) vs compare [Str] | 1.900 | 2.4 | 1.26x | 1.26-1.26x |
| cmp vs compare | 1.900 | 2.4 | 1.26x | 1.26-1.26x |
| shakespeare load+split (space) vs std::string | 12,803,077.0 | 16,297,503.0 | 1.27x | 1.25-1.29x |
| from_i32 vs to_string | 9.6 | 13.4 | 1.40x | 1.40-2.22x |
| from_u32 vs to_string | 10.4 | 14.6 | 1.40x | 1.39-2.06x |
| from_i64 vs to_string | 10.0 | 14.1 | 1.41x | 1.40-2.41x |
| new vs std::string | 2.6 | 3.8 | 1.46x | 1.46-1.46x |
| slice_to_i64 vs from_chars | 4.3 | 6.4 | 1.49x | 1.45-1.49x |
| to_i64 vs from_chars | 4.3 | 6.4 | 1.49x | 1.45-1.49x |
| to_i64 vs from_chars [Str] | 4.3 | 6.4 | 1.49x | 1.45-1.49x |
| new vs std::string [Str] | 2.5 | 3.8 | 1.52x | 1.52-1.52x |
| rfind_not_any (hit) vs find_last_not_of | 1.100 | 1.700 | 1.55x | 1.42-1.55x |
| rfind_not_any (miss) vs find_last_not_of | 12.6 | 22.4 | 1.78x | 1.64-1.96x |
| from_slice vs string(string_view) | 2.6 | 4.4 | 1.69x | 1.69-1.69x |
| fmt vs std::format | 29.4 | 57.6 | 1.96x | 1.96-2.28x |
| eq vs == | 1.200 | 2.4 | 2.00x | 2.00-2.00x |
| eq vs == [Str] | 1.200 | 2.4 | 2.00x | 2.00-2.00x |
| sub vs string_view::substr | 0.600 | 1.200 | 2.00x | 2.00-2.00x |
| sub vs string_view::substr [Str] | 0.600 | 1.200 | 2.00x | 2.00-2.00x |
| rfind (hit) vs rfind | 1.300 | 2.7 | 2.08x | 2.08-2.08x |
| rfind (miss) vs rfind | 0.800 | 3.3 | 4.12x | 4.12-4.12x |
| sort (qsort) vs std::sort | 58.7 | 125.3 | 2.13x | 2.13-2.14x |
| shakespeare split only interned vs unordered_set | 24,545,479.0 | 53,280,079.0 | 2.17x | 2.12-2.22x |
| shakespeare load+split interned vs unordered_set | 24,507,342.0 | 54,530,332.0 | 2.23x | 2.14-2.25x |
| sort (std::sort+cmp) vs std::sort | 55.8 | 125.3 | 2.25x | 2.24-2.26x |
| sort_desc vs std::sort greater | 55.5 | 125.7 | 2.26x | 2.26-2.30x |
| sort (mystr_sort) vs std::sort | 55.1 | 125.4 | 2.28x | 2.27-2.29x |
| shakespeare split to views (space) vs string_view find loop | 7,841,499.0 | 17,957,604.0 | 2.29x | 2.27-2.29x |
| reverse vs string(rbegin, rend) | 4.0 | 9.5 | 2.38x | 2.38-2.45x |
| find_char (hit) vs find(char) | 1.100 | 2.7 | 2.45x | 2.18-2.45x |
| find_char (miss) vs find(char) | 1.000 | 3.3 | 3.30x | 2.70-3.30x |
| substr vs substr | 3.1 | 7.7 | 2.48x | 2.48-2.48x |
| replace_char vs std::replace | 4.1 | 10.7 | 2.61x | 2.08-2.63x |
| find_nocase (hit) vs std::search | 2.7 | 7.4 | 2.74x | 2.74-2.74x |
| find_nocase (miss) vs std::search | 3.9 | 10.3 | 2.64x | 2.58-2.64x |
| builder (reserved) vs += (reserved) | 1.300 | 3.5 | 2.69x | 2.54-2.92x |
| ends_with_nocase (hit) vs std::equal | 1.600 | 4.9 | 3.06x | 2.88-3.06x |
| ends_with_nocase (miss) vs std::equal | 1.600 | 4.3 | 2.69x | 2.53-2.81x |
| eq_cstr vs == const char* | 1.700 | 4.9 | 2.88x | 2.88-2.88x |
| builder vs += | 1.300 | 3.8 | 2.92x | 2.69-2.92x |
| hash vs std::hash [Str] | 3.7 | 12.3 | 3.32x | 3.32-3.38x |
| hash vs std::hash | 3.5 | 12.3 | 3.51x | 3.51-3.54x |
| to_u64 vs stoull | 4.6 | 16.5 | 3.59x | 3.57-3.61x |
| to_u64 vs stoull [Str] | 4.6 | 16.6 | 3.61x | 3.57-3.65x |
| to_i64 vs stoll | 4.3 | 15.9 | 3.70x | 3.57-3.70x |
| to_i64 vs stoll [Str] | 4.3 | 15.9 | 3.70x | 3.57-3.70x |
| to_lower vs std::transform | 3.7 | 13.8 | 3.73x | 3.73-3.78x |
| to_upper vs std::transform | 3.7 | 14.0 | 3.78x | 3.73-3.78x |
| starts_with_nocase (hit) vs std::equal | 1.000 | 4.3 | 4.30x | 3.91-4.30x |
| starts_with_nocase (miss) vs std::equal | 1.000 | 3.8 | 3.80x | 3.80-3.80x |
| to_double vs stod | 12.5 | 55.8 | 4.46x | 4.43-4.53x |

## Operations std::string has no single call for


### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | rcut (hit) vs rfind + views | 2.6 | 1.800 | **0.69x** | 0.65-0.73x |
| 8 B | replace_all (shrink) vs find/append | 25.5 | 18.1 | **0.71x** | 0.70-0.72x |
| 8 B | fields vs string_view loop | 8.4 | 6.7 | **0.80x** | 0.77-0.83x |
| 8 B | split_strs vs vector<string> | 18.5 | 15.8 | **0.85x** | 0.84-0.86x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cut (hit) vs find + views | 1.900 | 3.3 | 1.74x | 1.74-1.89x |
| cut (miss) vs find + views | 2.8 | 3.0 | 1.07x | 1.07-1.07x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 17.5 | 19.7 | 1.13x | 1.05-1.14x |
| count (same find loop on mystr) vs find loop | 218.6 | 298.0 | 1.36x | 1.36-1.37x |
| intern vs std::unordered_set | 25.0 | 35.0 | 1.40x | 1.35-1.41x |
| replace_all (shrink) vs find/append | 144.6 | 232.2 | 1.61x | 1.59-1.62x |
| join vs reserve+append | 4.2 | 8.0 | 1.90x | 1.88-1.98x |
| trim_chars vs find_first/last_not_of | 3.0 | 5.8 | 1.93x | 1.90-2.07x |
| replace_all (grow) vs find/append | 24.3 | 57.1 | 2.35x | 2.32-2.38x |
| split_strs intern vs unordered_set | 191.6 | 526.1 | 2.75x | 2.42-2.77x |
| split_strs vs vector<string> | 89.1 | 254.8 | 2.86x | 2.68-2.98x |
| split_next vs find loop | 52.5 | 157.1 | 2.99x | 2.81-3.30x |
| trim_left vs string_view trim | 3.0 | 10.4 | 3.47x | 3.27-3.53x |
| trim_left vs string_view trim [Str] | 3.0 | 10.4 | 3.47x | 3.33-3.63x |
| trim_right vs string_view trim [Str] | 3.0 | 10.9 | 3.63x | 3.43-3.90x |
| trim_right vs string_view trim | 2.9 | 10.9 | 3.76x | 3.60-3.83x |
| intern_slice vs unordered_set | 7.8 | 29.6 | 3.79x | 3.52-3.86x |
| replace_first vs find/replace | 9.5 | 37.1 | 3.91x | 3.70-3.94x |
| trim vs string_view trim | 4.5 | 19.3 | 4.29x | 4.04-4.29x |
| slice_trim vs string_view trim | 4.5 | 19.5 | 4.33x | 4.04-4.43x |
| fields vs string_view loop | 38.5 | 168.7 | 4.38x | 3.94-4.76x |
| trim vs string_view trim [Str] | 4.5 | 19.7 | 4.38x | 4.02-4.40x |
| trim_prefix (hit) vs compare | 0.900 | 4.4 | 4.89x | 4.89-4.89x |
| trim_prefix (miss) vs compare | 0.900 | 4.1 | 4.56x | 4.56-4.56x |
| trim_suffix (hit) vs compare | 0.900 | 4.1 | 4.56x | 4.56-4.56x |
| trim_suffix (miss) vs compare | 0.900 | 4.1 | 4.56x | 4.40-4.56x |
| rcut (hit) vs rfind + views | 3.5 | 18.9 | 5.40x | 5.14-5.43x |
| rcut (miss) vs rfind + views | 3.3 | 19.2 | 5.82x | 5.76-5.85x |
| lines vs string_view loop | 34.0 | 202.4 | 5.95x | 5.75-6.30x |
| split vs string_view split | 28.2 | 209.4 | 7.43x | 6.72-7.91x |
| count vs find loop | 10.8 | 298.0 | 27.59x | 27.59-27.85x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| rcut (hit) vs rfind + views | 2.6 | 1.800 | **0.69x** | 0.65-0.73x |
| rcut (miss) vs rfind + views | 2.2 | 3.3 | 1.50x | 1.38-1.50x |
| replace_all (shrink) vs find/append | 25.5 | 18.1 | **0.71x** | 0.70-0.72x |
| fields vs string_view loop | 8.4 | 6.7 | **0.80x** | 0.77-0.83x |
| split_strs vs vector<string> | 18.5 | 15.8 | **0.85x** | 0.84-0.86x |
| replace_all (grow) vs find/append | 23.1 | 22.5 | 0.97x † | 0.96-1.02x |
| split vs string_view split | 7.7 | 7.8 | 1.01x | 1.00-1.01x |
| lines vs string_view loop | 6.8 | 7.2 | 1.06x | 1.06-1.15x |
| split_next vs find loop | 5.1 | 6.3 | 1.24x | 1.24-1.33x |
| count (same find loop on mystr) vs find loop | 14.3 | 19.4 | 1.36x | 1.32-1.38x |
| intern vs std::unordered_set | 13.5 | 18.7 | 1.39x | 1.38-1.40x |
| cut (hit) vs find + views | 1.800 | 3.3 | 1.83x | 1.67-1.94x |
| cut (miss) vs find + views | 1.700 | 2.7 | 1.59x | 1.59-1.76x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.4 | 18.0 | 1.73x | 1.69-1.86x |
| trim_chars vs find_first/last_not_of | 3.0 | 5.2 | 1.73x | 1.73-1.73x |
| split_strs intern vs unordered_set | 37.7 | 66.3 | 1.76x | 1.34-1.77x |
| trim_left vs string_view trim | 3.0 | 9.5 | 3.17x | 3.07-3.37x |
| replace_first vs find/replace | 7.2 | 24.4 | 3.39x | 3.34-3.58x |
| trim_right vs string_view trim | 2.9 | 10.0 | 3.45x | 3.41-3.66x |
| count vs find loop | 5.6 | 19.7 | 3.52x | 3.46-3.61x |
| trim_left vs string_view trim [Str] | 2.7 | 9.6 | 3.56x | 3.44-3.64x |
| trim_right vs string_view trim [Str] | 2.8 | 10.0 | 3.57x | 3.30-3.86x |
| join vs reserve+append | 1.900 | 6.9 | 3.63x | 3.58-3.63x |
| intern_slice vs unordered_set | 7.8 | 29.5 | 3.78x | 3.28-3.93x |
| slice_trim vs string_view trim | 4.6 | 17.8 | 3.87x | 3.67-4.22x |
| trim vs string_view trim | 4.6 | 17.9 | 3.89x | 3.81-4.07x |
| trim vs string_view trim [Str] | 4.6 | 18.0 | 3.91x | 3.73-4.28x |
| trim_prefix (hit) vs compare | 0.600 | 4.3 | 7.17x | 7.17-7.33x |
| trim_prefix (miss) vs compare | 0.600 | 4.1 | 6.83x | 6.83-6.83x |
| trim_suffix (hit) vs compare | 0.600 | 4.1 | 6.83x | 5.86-6.83x |
| trim_suffix (miss) vs compare | 0.600 | 4.1 | 6.83x | 5.86-6.83x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Notes on the losses

- The runner's CPU changes from run to run (Intel Xeon 6973P/6975P/8370C/8573C, AMD EPYC 7763/9V74/9V45), and rows near 1x move with it. This page is one run, on an AMD EPYC 9V74.
- ends_with (8 B): inlined and branchless on GCC; mystr reads the length from the header and then the tail, two loads in a row, where std has the size and the bytes in its 32-byte handle. A layout cost, not code.
- cmp_natural, to_double, cmp_nocase: the same on every runner (0.8-0.95x); not yet improved on GCC.
- rfind_char (hit, 8 B): AMD only; 8 bytes is below the 16-byte step, so the 8-byte word path runs.
- read file: within 2-3%, the same read and the OS's time.
