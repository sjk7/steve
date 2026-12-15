# mystr vs std::string - Mac GCC 16, C++23

Date 2026-12-15 02:28. Apple M1, Homebrew GCC 16.2 (libstdc++), on mains power, Low Power Mode off. Build tree build/gcc16-Release-bench: Release, LTO on, C++23.
Runs made 2026-12-15 02:27:36 to 2026-12-15 02:28:12. Library and harness commit bb830ff. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with | 0.700 | 0.600 | **0.86x** | 0.86-0.86x |
| ends_with (miss) vs ends_with | 0.700 | 0.600 | **0.86x** | 0.86-0.86x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 497,200.0 | 493,950.0 | 0.99x † | 0.89-1.08x |
| find_not_any (hit) vs find_first_not_of | 1.100 | 1.100 | 1.00x | 1.00-1.09x |
| find_not_any (miss) vs find_first_not_of | 57.3 | 137.4 | 2.40x | 2.38-2.41x |
| len vs size() (in cache) | 0.400 | 0.400 | 1.00x | 1.00-1.25x |
| len vs size() (in cache) [Str] | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| read file vs std::string | 42,950.0 | 43,050.0 | 1.00x | 0.97-1.03x |
| eq_nocase vs std::equal | 4.1 | 4.3 | 1.05x | 1.02-1.05x |
| cmp_nocase vs lexicographical_compare | 4.7 | 5.1 | 1.09x | 1.04-1.09x |
| builder vs += | 3.0 | 3.3 | 1.10x | 1.10-1.18x |
| ends_with (hit) vs ends_with [Str] | 1.000 | 1.200 | 1.20x | 0.92-1.30x |
| ends_with (miss) vs ends_with [Str] | 1.000 | 1.100 | 1.10x | 1.10-1.30x |
| slice_to_double vs from_chars | 10.4 | 11.5 | 1.11x | 1.11-1.13x |
| to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.13-1.14x |
| builder (reserved) vs += (reserved) | 2.8 | 3.3 | 1.18x | 1.13-1.18x |
| cmp (operator<) vs compare [Str] | 1.600 | 1.900 | 1.19x | 1.18-1.39x |
| cmp vs compare | 1.600 | 1.900 | 1.19x | 1.11-1.19x |
| cmp vs compare [Str] | 1.600 | 1.900 | 1.19x | 1.12-1.19x |
| ends_with (hit) vs ends_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| ends_with (miss) vs ends_with | 0.900 | 1.100 | 1.22x | 1.22-1.33x |
| starts_with (hit) vs starts_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| starts_with (miss) vs starts_with | 0.900 | 1.100 | 1.22x | 1.10-1.22x |
| cmp_natural vs digit-run compare | 9.5 | 12.1 | 1.27x | 1.27-1.29x |
| find_char (hit) vs find(char) | 1.600 | 2.1 | 1.31x | 1.31-1.38x |
| find_char (miss) vs find(char) | 2.9 | 4.5 | 1.55x | 1.52-1.72x |
| find_any (hit) vs find_first_of | 1.800 | 2.6 | 1.44x | 1.37-1.44x |
| find_any (miss) vs find_first_of | 7.3 | 28.5 | 3.90x | 3.85-3.93x |
| eq vs == | 1.300 | 1.900 | 1.46x | 1.18-1.46x |
| eq vs == [Str] | 1.300 | 1.900 | 1.46x | 1.38-1.46x |
| sort_by (custom cmp) vs std::sort(cmp) | 243.2 | 360.7 | 1.48x | 1.45-1.50x |
| find_from (hit) vs find(pos) | 1.700 | 2.6 | 1.53x | 1.53-1.59x |
| find_from (miss) vs find(pos) | 11.5 | 464.8 | 40.42x | 39.58-40.56x |
| slice_to_i64 vs from_chars | 4.1 | 6.3 | 1.54x | 1.52-1.56x |
| slice_to_u64 vs from_chars | 3.8 | 5.9 | 1.55x | 1.55-1.57x |
| to_i64 vs from_chars [Str] | 4.0 | 6.3 | 1.57x | 1.54-1.62x |
| sort (std::sort+cmp) vs std::sort | 67.1 | 106.5 | 1.59x | 1.56-1.60x |
| to_u64 vs from_chars | 3.6 | 5.8 | 1.61x | 1.57-1.61x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.59-1.61x |
| to_i64 vs from_chars | 3.9 | 6.3 | 1.62x | 1.60-1.62x |
| find (hit) vs find | 1.600 | 2.7 | 1.69x | 1.47-1.75x |
| find (miss) vs find | 10.4 | 468.2 | 45.02x | 44.40-46.12x |
| find (hit) vs find [Str] | 1.600 | 2.7 | 1.69x | 1.62-1.81x |
| find (miss) vs find [Str] | 10.4 | 465.7 | 44.78x | 44.20-45.40x |
| sort_desc vs std::sort greater | 59.2 | 109.1 | 1.84x | 1.77-1.89x |
| sort (mystr_sort) vs std::sort | 56.8 | 105.6 | 1.86x | 1.83-2.08x |
| from_u32 vs to_string | 6.5 | 12.6 | 1.94x | 1.94-1.97x |
| sort (qsort) vs std::sort | 53.0 | 105.0 | 1.98x | 1.95-2.02x |
| contains (hit) vs contains | 1.300 | 2.6 | 2.00x | 1.86-2.08x |
| contains (miss) vs contains | 10.8 | 466.5 | 43.19x | 42.54-43.27x |
| from_i64 vs to_string | 7.5 | 15.4 | 2.05x | 1.97-2.05x |
| fmt vs std::format | 22.8 | 49.6 | 2.18x | 2.13-2.37x |
| from_slice vs string(string_view) | 2.6 | 5.9 | 2.27x | 2.19-2.27x |
| from_i32 vs to_string | 5.9 | 13.7 | 2.32x | 2.32-2.46x |
| eq_cstr vs == const char* | 2.3 | 5.4 | 2.35x | 2.25-2.55x |
| ends_with_nocase (hit) vs std::equal | 1.600 | 4.8 | 3.00x | 3.00-3.06x |
| ends_with_nocase (miss) vs std::equal | 1.600 | 3.8 | 2.37x | 2.37-2.44x |
| rfind_not_any (hit) vs find_last_not_of | 4.9 | 20.3 | 4.14x | 4.12-4.18x |
| rfind_not_any (miss) vs find_last_not_of | 57.8 | 141.2 | 2.44x | 2.41-2.47x |
| sub vs string_view::substr | 0.900 | 2.2 | 2.44x | 2.44-2.56x |
| sub vs string_view::substr [Str] | 0.900 | 2.2 | 2.44x | 2.44-2.56x |
| find_nocase (hit) vs std::search | 2.7 | 6.7 | 2.48x | 2.39-2.48x |
| find_nocase (miss) vs std::search | 19.2 | 166.4 | 8.67x | 8.58-8.79x |
| to_double vs stod | 10.2 | 25.3 | 2.48x | 2.46-2.54x |
| fmt vs snprintf | 22.7 | 66.2 | 2.92x | 2.91-3.05x |
| rfind_any (hit) vs find_last_of | 8.1 | 24.4 | 3.02x | 2.96-3.06x |
| rfind_any (miss) vs find_last_of | 7.8 | 36.2 | 4.63x | 4.58-4.78x |
| rfind_any (hit) vs find_last_of [Str] | 8.1 | 24.6 | 3.04x | 2.99-3.06x |
| rfind_any (miss) vs find_last_of [Str] | 7.7 | 36.0 | 4.68x | 4.61-4.68x |
| rfind (hit) vs rfind | 6.9 | 21.5 | 3.12x | 3.08-3.13x |
| rfind (miss) vs rfind | 6.8 | 22.4 | 3.29x | 3.28-3.30x |
| rfind_char (hit) vs rfind(char) | 6.3 | 20.4 | 3.24x | 3.22-3.29x |
| rfind_char (miss) vs rfind(char) | 6.2 | 27.8 | 4.48x | 4.39-4.53x |
| push_str vs string() | 8.2 | 28.2 | 3.44x | 3.35-3.48x |
| starts_with_nocase (hit) vs std::equal | 1.000 | 3.8 | 3.80x | 3.80-3.90x |
| starts_with_nocase (miss) vs std::equal | 1.000 | 3.5 | 3.50x | 3.45-3.60x |
| substr vs substr | 6.7 | 26.0 | 3.88x | 3.82-3.97x |
| hash vs std::hash | 8.6 | 35.4 | 4.12x | 4.10-4.20x |
| hash vs std::hash [Str] | 8.6 | 35.4 | 4.12x | 4.12-4.30x |
| new vs std::string | 6.0 | 24.8 | 4.13x | 4.00-4.20x |
| new vs std::string [Str] | 5.9 | 24.7 | 4.19x | 4.17-4.30x |
| to_lower vs std::transform | 6.9 | 29.9 | 4.33x | 4.33-4.76x |
| to_upper vs std::transform | 6.8 | 29.9 | 4.40x | 4.37-4.42x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.79-5.12x |
| to_i64 vs stoll | 3.9 | 18.8 | 4.82x | 4.72-4.83x |
| to_u64 vs stoull | 3.7 | 18.7 | 5.05x | 5.05-5.19x |
| to_u64 vs stoull [Str] | 3.6 | 18.7 | 5.19x | 5.05-5.22x |
| reverse vs string(rbegin, rend) | 6.8 | 48.8 | 7.18x | 7.03-7.28x |
| replace_char vs std::replace | 5.9 | 54.6 | 9.25x | 8.95-9.25x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with | 0.700 | 0.600 | **0.86x** | 0.86-0.86x |
| ends_with (miss) vs ends_with | 0.700 | 0.600 | **0.86x** | 0.86-0.86x |
| ends_with (hit) vs ends_with [Str] | 0.700 | 0.600 | 0.86x † | 0.86-1.00x |
| ends_with (miss) vs ends_with [Str] | 0.700 | 0.600 | 0.86x † | 0.86-1.00x |
| write file vs std::string | 460,950.0 | 440,200.0 | 0.95x † | 0.92-1.20x |
| cmp (operator<) vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.15x |
| cmp vs compare | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| cmp vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| find_from (hit) vs find(pos) | 2.5 | 2.5 | 1.00x | 1.00-1.00x |
| find_from (miss) vs find(pos) | 2.1 | 3.0 | 1.43x | 1.43-1.50x |
| find_not_any (hit) vs find_first_not_of | 1.000 | 1.000 | 1.00x | 0.90-1.00x |
| find_not_any (miss) vs find_first_not_of | 15.6 | 20.4 | 1.31x | 1.30-1.31x |
| len vs size() (in cache) | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| read file vs std::string | 43,250.0 | 43,300.0 | 1.00x | 0.99-1.01x |
| starts_with (hit) vs starts_with | 0.500 | 0.500 | 1.00x | 1.00-1.20x |
| starts_with (miss) vs starts_with | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| eq_nocase vs std::equal | 4.1 | 4.2 | 1.02x | 1.00-1.05x |
| hash vs std::hash [Str] | 4.3 | 4.5 | 1.05x | 1.02-1.24x |
| cmp_nocase vs lexicographical_compare | 4.7 | 5.0 | 1.06x | 1.06-1.09x |
| hash vs std::hash | 4.0 | 4.5 | 1.12x | 1.12-1.45x |
| slice_to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.13-1.14x |
| to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.12-1.13x |
| find (hit) vs find | 2.0 | 2.5 | 1.25x | 1.25-1.30x |
| find (miss) vs find | 1.600 | 2.9 | 1.81x | 1.72-1.88x |
| find (hit) vs find [Str] | 2.0 | 2.5 | 1.25x | 1.25-1.30x |
| find (miss) vs find [Str] | 1.600 | 2.9 | 1.81x | 1.72-1.81x |
| rfind_char (hit) vs rfind(char) | 1.800 | 2.3 | 1.28x | 1.28-1.28x |
| rfind_char (miss) vs rfind(char) | 2.5 | 3.2 | 1.28x | 1.23-1.28x |
| shakespeare split only (space) vs find loop | 18,686,000.0 | 23,985,000.0 | 1.28x | 1.28-1.30x |
| cmp_natural vs digit-run compare | 9.3 | 12.1 | 1.30x | 1.24-1.30x |
| shakespeare load+split (space) vs std::string | 18,964,000.0 | 25,494,000.0 | 1.34x | 1.33-1.45x |
| shakespeare load+split (space) vs std::string [Str] | 18,813,000.0 | 25,310,000.0 | 1.35x | 1.33-1.36x |
| contains (hit) vs contains | 1.800 | 2.5 | 1.39x | 1.32-1.47x |
| contains (miss) vs contains | 1.700 | 2.9 | 1.71x | 1.71-1.72x |
| find_any (hit) vs find_first_of | 1.800 | 2.5 | 1.39x | 1.37-1.39x |
| find_any (miss) vs find_first_of | 1.300 | 4.4 | 3.38x | 3.38-3.62x |
| sort_by (custom cmp) vs std::sort(cmp) | 101.6 | 144.1 | 1.42x | 1.41-1.43x |
| new vs std::string | 2.0 | 2.9 | 1.45x | 1.45-1.80x |
| new vs std::string [Str] | 2.0 | 2.9 | 1.45x | 1.45-1.70x |
| rfind_any (hit) vs find_last_of | 1.500 | 2.3 | 1.53x | 1.53-1.64x |
| rfind_any (miss) vs find_last_of | 1.300 | 4.5 | 3.42x | 3.36-3.46x |
| rfind_any (hit) vs find_last_of [Str] | 1.500 | 2.3 | 1.53x | 1.53-1.60x |
| rfind_any (miss) vs find_last_of [Str] | 1.300 | 4.5 | 3.46x | 3.38-3.69x |
| slice_to_i64 vs from_chars | 4.1 | 6.3 | 1.54x | 1.52-1.54x |
| slice_to_u64 vs from_chars | 3.7 | 5.8 | 1.57x | 1.57-1.57x |
| to_i64 vs from_chars | 4.0 | 6.3 | 1.57x | 1.57-1.62x |
| push_str vs string() | 3.2 | 5.1 | 1.59x | 1.58-1.59x |
| rfind_not_any (hit) vs find_last_not_of | 1.100 | 2.3 | 2.09x | 2.09-2.09x |
| rfind_not_any (miss) vs find_last_not_of | 13.1 | 21.0 | 1.60x | 1.58-1.61x |
| to_u64 vs from_chars | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_i64 vs from_chars [Str] | 3.9 | 6.3 | 1.62x | 1.54-1.62x |
| eq vs == | 1.100 | 1.900 | 1.73x | 1.67-1.73x |
| eq vs == [Str] | 1.100 | 1.900 | 1.73x | 1.58-1.73x |
| sort (std::sort+cmp) vs std::sort | 53.6 | 98.1 | 1.83x | 1.83-1.90x |
| find_char (hit) vs find(char) | 1.100 | 2.1 | 1.91x | 1.75-1.91x |
| find_char (miss) vs find(char) | 0.900 | 2.2 | 2.44x | 2.44-2.56x |
| find_nocase (hit) vs std::search | 3.5 | 6.7 | 1.91x | 1.91-1.91x |
| find_nocase (miss) vs std::search | 5.3 | 10.6 | 2.00x | 1.98-2.00x |
| from_u32 vs to_string | 6.5 | 12.5 | 1.92x | 1.92-1.94x |
| reverse vs string(rbegin, rend) | 4.7 | 9.1 | 1.94x | 1.92-1.96x |
| eq_cstr vs == const char* | 1.600 | 3.2 | 2.00x | 2.00-2.06x |
| from_i64 vs to_string | 7.5 | 15.3 | 2.04x | 2.03-2.05x |
| builder (reserved) vs += (reserved) | 1.200 | 2.5 | 2.08x | 2.08-2.17x |
| builder vs += | 1.200 | 2.5 | 2.08x | 2.00-2.08x |
| fmt vs std::format | 22.8 | 49.6 | 2.18x | 2.16-2.29x |
| shakespeare split to views (space) vs string_view find loop | 7,631,000.0 | 16,717,000.0 | 2.19x | 2.16-2.26x |
| sort (qsort) vs std::sort | 44.9 | 99.1 | 2.21x | 2.18-2.22x |
| from_slice vs string(string_view) | 2.6 | 5.9 | 2.27x | 2.21-2.27x |
| sort_desc vs std::sort greater | 43.7 | 99.2 | 2.27x | 2.24-2.30x |
| sort (mystr_sort) vs std::sort | 42.5 | 98.1 | 2.31x | 2.28-2.33x |
| from_i32 vs to_string | 5.8 | 13.8 | 2.38x | 2.30-2.41x |
| to_double vs stod | 10.2 | 25.3 | 2.48x | 2.46-2.49x |
| shakespeare split only interned vs unordered_set | 27,664,000.0 | 69,227,000.0 | 2.50x | 2.44-2.75x |
| ends_with_nocase (hit) vs std::equal | 1.500 | 4.8 | 3.20x | 3.20-3.27x |
| ends_with_nocase (miss) vs std::equal | 1.500 | 3.8 | 2.53x | 2.44-2.60x |
| replace_char vs std::replace | 4.7 | 12.0 | 2.55x | 2.55-2.66x |
| shakespeare load+split interned vs unordered_set | 27,804,000.0 | 76,258,000.0 | 2.74x | 2.55-2.83x |
| fmt vs snprintf | 22.7 | 66.6 | 2.93x | 2.87-2.93x |
| to_lower vs std::transform | 3.2 | 9.6 | 3.00x | 3.00-3.19x |
| to_upper vs std::transform | 3.2 | 9.7 | 3.03x | 2.94-3.09x |
| rfind (hit) vs rfind | 1.000 | 3.5 | 3.50x | 3.50-3.60x |
| rfind (miss) vs rfind | 1.300 | 4.5 | 3.46x | 3.38-3.46x |
| sub vs string_view::substr | 0.600 | 2.2 | 3.67x | 3.67-3.67x |
| sub vs string_view::substr [Str] | 0.600 | 2.2 | 3.67x | 3.67-3.67x |
| starts_with_nocase (hit) vs std::equal | 0.900 | 3.8 | 4.22x | 4.22-4.22x |
| starts_with_nocase (miss) vs std::equal | 0.900 | 3.5 | 3.89x | 3.89-4.00x |
| substr vs substr | 2.7 | 10.5 | 3.89x | 3.66-3.89x |
| to_i64 vs stoll | 3.9 | 18.7 | 4.79x | 4.79-4.88x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.78-4.79x |
| to_u64 vs stoull | 3.7 | 18.7 | 5.05x | 5.05-5.05x |
| to_u64 vs stoull [Str] | 3.6 | 18.7 | 5.19x | 5.19-5.22x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for


### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.59-1.72x |
| cut (miss) vs find + views | 2.9 | 4.2 | 1.45x | 1.41-1.45x |
| count (same find loop on mystr) vs find loop | 365.8 | 536.0 | 1.47x | 1.46-1.47x |
| intern vs std::unordered_set | 26.7 | 45.9 | 1.72x | 1.66-1.73x |
| fields vs string_view loop | 33.4 | 60.6 | 1.81x | 1.79-2.23x |
| replace_all (shrink) vs find/append | 167.8 | 307.0 | 1.83x | 1.78-1.85x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.5 | 22.5 | 2.14x | 2.02-2.50x |
| join vs reserve+append | 3.7 | 8.7 | 2.35x | 2.26-2.43x |
| split_next vs find loop | 69.4 | 170.0 | 2.45x | 2.31-2.72x |
| trim_chars vs find_first/last_not_of | 4.5 | 11.5 | 2.56x | 2.00-3.85x |
| rcut (hit) vs rfind + views | 7.3 | 20.8 | 2.85x | 2.81-2.88x |
| rcut (miss) vs rfind + views | 6.7 | 22.4 | 3.34x | 3.26-3.39x |
| split_strs vs vector<string> | 60.6 | 176.7 | 2.92x | 2.84-2.97x |
| replace_all (grow) vs find/append | 22.4 | 78.3 | 3.50x | 3.44-3.56x |
| split_strs intern vs unordered_set | 181.7 | 668.0 | 3.68x | 3.61-3.71x |
| replace_first vs find/replace | 8.9 | 33.7 | 3.79x | 3.79-3.91x |
| trim vs string_view trim | 5.2 | 22.0 | 4.23x | 4.13-5.50x |
| trim_right vs string_view trim [Str] | 3.8 | 16.2 | 4.26x | 4.08-4.68x |
| trim_suffix (hit) vs compare | 1.000 | 4.3 | 4.30x | 4.30-4.67x |
| trim_suffix (miss) vs compare | 0.900 | 4.7 | 5.22x | 3.92-5.22x |
| intern_slice vs unordered_set | 10.4 | 45.6 | 4.38x | 4.32-4.49x |
| slice_trim vs string_view trim | 5.2 | 23.5 | 4.52x | 4.10-5.19x |
| trim_right vs string_view trim | 3.8 | 17.2 | 4.53x | 3.76-5.39x |
| trim_prefix (hit) vs compare | 0.900 | 4.1 | 4.56x | 4.50-4.67x |
| trim_prefix (miss) vs compare | 0.900 | 4.5 | 5.00x | 4.60-5.00x |
| trim vs string_view trim [Str] | 5.1 | 24.9 | 4.88x | 4.17-5.11x |
| lines vs string_view loop | 30.4 | 155.9 | 5.13x | 5.13-5.20x |
| trim_left vs string_view trim [Str] | 3.2 | 18.5 | 5.78x | 5.16-7.38x |
| trim_left vs string_view trim | 3.1 | 18.3 | 5.90x | 5.61-6.75x |
| split vs string_view split | 23.4 | 159.1 | 6.80x | 6.69-7.01x |
| count vs find loop | 7.2 | 536.1 | 74.46x | 73.64-74.97x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| trim_chars vs find_first/last_not_of | 4.5 | 4.8 | 1.07x | 1.07-1.09x |
| rcut (hit) vs rfind + views | 2.4 | 2.6 | 1.08x | 1.08-1.08x |
| rcut (miss) vs rfind + views | 2.5 | 4.5 | 1.80x | 1.76-1.81x |
| split_strs vs vector<string> | 15.7 | 17.3 | 1.10x | 1.10-1.13x |
| cut (hit) vs find + views | 1.700 | 2.6 | 1.53x | 1.53-1.59x |
| cut (miss) vs find + views | 1.600 | 1.900 | 1.19x | 1.19-1.19x |
| split_next vs find loop | 5.1 | 6.4 | 1.25x | 1.25-1.25x |
| lines vs string_view loop | 5.8 | 7.3 | 1.26x | 1.24-1.30x |
| fields vs string_view loop | 6.3 | 8.6 | 1.37x | 1.37-1.39x |
| replace_all (shrink) vs find/append | 19.4 | 27.8 | 1.43x | 1.39-1.46x |
| intern vs std::unordered_set | 16.3 | 23.5 | 1.44x | 1.41-1.45x |
| split vs string_view split | 5.1 | 7.7 | 1.51x | 1.48-1.59x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.5 | 16.3 | 1.55x | 1.54-1.55x |
| replace_all (grow) vs find/append | 17.0 | 28.0 | 1.65x | 1.63-1.66x |
| count (same find loop on mystr) vs find loop | 10.2 | 18.6 | 1.82x | 1.81-1.89x |
| trim_left vs string_view trim | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| trim_left vs string_view trim [Str] | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| replace_first vs find/replace | 5.8 | 13.7 | 2.36x | 2.36-2.38x |
| trim_right vs string_view trim | 3.8 | 9.2 | 2.42x | 2.42-2.47x |
| trim_right vs string_view trim [Str] | 3.8 | 9.2 | 2.42x | 2.42-2.42x |
| slice_trim vs string_view trim | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
| trim vs string_view trim | 5.4 | 16.2 | 3.00x | 2.95-3.02x |
| trim vs string_view trim [Str] | 5.4 | 16.2 | 3.00x | 3.00-3.04x |
| split_strs intern vs unordered_set | 32.3 | 107.2 | 3.32x | 3.30-3.37x |
| intern_slice vs unordered_set | 10.3 | 36.2 | 3.51x | 3.39-3.58x |
| count vs find loop | 4.5 | 18.6 | 4.13x | 4.13-4.23x |
| join vs reserve+append | 1.500 | 6.4 | 4.27x | 4.20-4.27x |
| trim_suffix (hit) vs compare | 0.700 | 4.1 | 5.86x | 5.25-5.86x |
| trim_suffix (miss) vs compare | 0.700 | 4.7 | 6.71x | 6.57-6.86x |
| trim_prefix (hit) vs compare | 0.600 | 4.1 | 6.83x | 6.29-6.83x |
| trim_prefix (miss) vs compare | 0.600 | 4.4 | 7.33x | 6.43-7.50x |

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
