# mystr vs std::string - Mac GCC 16, C++23

Date 2026-12-15 02:32. Apple M1, Homebrew GCC 16.2 (libstdc++), on mains power, Low Power Mode off. Build tree build/gcc16-Release-bench: Release, LTO on, C++23.
Runs made 2026-12-15 02:32:23 to 2026-12-15 02:32:57. Library and harness commit 1c0f8c1. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_not_any (hit) vs find_first_not_of | 1.100 | 1.100 | 1.00x | 1.00-1.09x |
| find_not_any (miss) vs find_first_not_of | 56.3 | 136.8 | 2.43x | 2.42-2.44x |
| len vs size() (in cache) | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| read file vs std::string | 43,250.0 | 43,200.0 | 1.00x | 0.99-1.00x |
| write file vs std::string | 642,300.0 | 651,350.0 | 1.01x | 0.86-1.13x |
| eq_nocase vs std::equal | 4.1 | 4.2 | 1.02x | 1.02-1.05x |
| cmp_nocase vs lexicographical_compare | 4.7 | 5.3 | 1.13x | 1.13-1.15x |
| slice_to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.13-1.14x |
| to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.12-1.13x |
| builder (reserved) vs += (reserved) | 2.9 | 3.3 | 1.14x | 1.14-1.18x |
| builder vs += | 2.8 | 3.3 | 1.18x | 1.14-1.21x |
| cmp (operator<) vs compare [Str] | 1.600 | 1.900 | 1.19x | 1.12-1.19x |
| cmp vs compare | 1.600 | 1.900 | 1.19x | 1.19-1.19x |
| cmp vs compare [Str] | 1.600 | 1.900 | 1.19x | 1.19-1.19x |
| ends_with (hit) vs ends_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| ends_with (miss) vs ends_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| ends_with (hit) vs ends_with [Str] | 0.900 | 1.100 | 1.22x | 1.22-1.30x |
| ends_with (miss) vs ends_with [Str] | 0.900 | 1.100 | 1.22x | 1.22-1.44x |
| starts_with (hit) vs starts_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| starts_with (miss) vs starts_with | 0.900 | 1.100 | 1.22x | 1.22-1.22x |
| cmp_natural vs digit-run compare | 9.5 | 12.1 | 1.27x | 1.27-1.30x |
| find_char (hit) vs find(char) | 1.600 | 2.1 | 1.31x | 1.31-1.31x |
| find_char (miss) vs find(char) | 2.9 | 4.5 | 1.55x | 1.52-1.55x |
| eq vs == | 1.300 | 1.800 | 1.38x | 1.38-1.46x |
| find_any (hit) vs find_first_of | 1.800 | 2.5 | 1.39x | 1.39-1.44x |
| find_any (miss) vs find_first_of | 7.3 | 28.4 | 3.89x | 3.84-3.90x |
| eq vs == [Str] | 1.300 | 1.900 | 1.46x | 1.38-1.46x |
| sort_by (custom cmp) vs std::sort(cmp) | 241.7 | 359.4 | 1.49x | 1.48-1.50x |
| find_from (hit) vs find(pos) | 1.700 | 2.6 | 1.53x | 1.47-1.53x |
| find_from (miss) vs find(pos) | 11.5 | 458.3 | 39.85x | 39.85-40.37x |
| slice_to_i64 vs from_chars | 4.1 | 6.3 | 1.54x | 1.54-1.54x |
| sort (std::sort+cmp) vs std::sort | 66.8 | 103.8 | 1.55x | 1.53-1.56x |
| slice_to_u64 vs from_chars | 3.7 | 5.8 | 1.57x | 1.57-1.59x |
| to_i64 vs from_chars [Str] | 4.0 | 6.3 | 1.57x | 1.57-1.57x |
| to_u64 vs from_chars | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_i64 vs from_chars | 3.9 | 6.3 | 1.62x | 1.62-1.62x |
| find (hit) vs find | 1.500 | 2.6 | 1.73x | 1.56-1.75x |
| find (miss) vs find | 10.4 | 459.2 | 44.15x | 44.05-44.58x |
| find (hit) vs find [Str] | 1.500 | 2.6 | 1.73x | 1.65-1.73x |
| find (miss) vs find [Str] | 10.3 | 459.2 | 44.58x | 44.15-44.64x |
| sort_desc vs std::sort greater | 59.4 | 104.9 | 1.77x | 1.72-1.77x |
| sort (mystr_sort) vs std::sort | 56.5 | 103.7 | 1.84x | 1.81-1.86x |
| from_u32 vs to_string | 6.5 | 12.5 | 1.92x | 1.92-1.95x |
| sort (qsort) vs std::sort | 52.8 | 104.0 | 1.97x | 1.95-1.98x |
| contains (hit) vs contains | 1.300 | 2.6 | 2.00x | 1.92-2.00x |
| contains (miss) vs contains | 10.8 | 459.0 | 42.50x | 42.45-42.69x |
| from_i64 vs to_string | 7.5 | 15.2 | 2.03x | 2.03-2.04x |
| fmt vs std::format | 22.7 | 50.3 | 2.22x | 2.21-2.22x |
| from_slice vs string(string_view) | 2.6 | 5.9 | 2.27x | 2.22-2.27x |
| from_i32 vs to_string | 5.8 | 13.7 | 2.36x | 2.34-2.36x |
| rfind_not_any (hit) vs find_last_not_of | 4.9 | 20.3 | 4.14x | 4.04-4.14x |
| rfind_not_any (miss) vs find_last_not_of | 57.8 | 140.4 | 2.43x | 2.42-2.44x |
| ends_with_nocase (hit) vs std::equal | 1.600 | 4.8 | 3.00x | 3.00-3.00x |
| ends_with_nocase (miss) vs std::equal | 1.600 | 3.9 | 2.44x | 2.37-2.44x |
| sub vs string_view::substr | 0.900 | 2.2 | 2.44x | 2.44-2.44x |
| sub vs string_view::substr [Str] | 0.900 | 2.2 | 2.44x | 2.44-2.44x |
| eq_cstr vs == const char* | 2.2 | 5.4 | 2.45x | 2.24-2.45x |
| to_double vs stod | 10.2 | 25.2 | 2.47x | 2.45-2.49x |
| find_nocase (hit) vs std::search | 2.7 | 6.7 | 2.48x | 2.43-2.52x |
| find_nocase (miss) vs std::search | 19.2 | 166.0 | 8.65x | 8.60-8.73x |
| fmt vs snprintf | 22.7 | 66.1 | 2.91x | 2.87-2.91x |
| rfind_any (hit) vs find_last_of | 8.1 | 24.4 | 3.01x | 3.01-3.06x |
| rfind_any (miss) vs find_last_of | 7.7 | 28.6 | 3.71x | 3.67-3.73x |
| rfind_any (hit) vs find_last_of [Str] | 8.0 | 24.3 | 3.04x | 3.00-3.05x |
| rfind_any (miss) vs find_last_of [Str] | 7.7 | 28.6 | 3.71x | 3.67-3.73x |
| rfind (hit) vs rfind | 6.9 | 21.3 | 3.09x | 3.06-3.10x |
| rfind (miss) vs rfind | 6.8 | 22.4 | 3.29x | 3.25-3.29x |
| rfind_char (hit) vs rfind(char) | 6.3 | 20.3 | 3.22x | 3.17-3.22x |
| rfind_char (miss) vs rfind(char) | 6.0 | 26.8 | 4.47x | 4.47-4.52x |
| push_str vs string() | 8.2 | 28.1 | 3.43x | 3.39-3.47x |
| starts_with_nocase (hit) vs std::equal | 1.000 | 3.8 | 3.80x | 3.80-3.90x |
| starts_with_nocase (miss) vs std::equal | 1.000 | 3.5 | 3.50x | 3.50-3.60x |
| substr vs substr | 6.7 | 25.8 | 3.85x | 3.82-3.90x |
| hash vs std::hash | 8.6 | 35.3 | 4.10x | 4.09-4.19x |
| hash vs std::hash [Str] | 8.6 | 35.4 | 4.12x | 4.05-4.12x |
| new vs std::string | 5.9 | 24.8 | 4.20x | 4.13-4.20x |
| new vs std::string [Str] | 5.8 | 24.7 | 4.26x | 4.19-4.28x |
| to_lower vs std::transform | 6.8 | 29.7 | 4.37x | 4.37-4.41x |
| to_upper vs std::transform | 6.8 | 30.0 | 4.41x | 4.37-4.47x |
| to_i64 vs stoll | 3.9 | 18.7 | 4.79x | 4.79-4.79x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.67-4.79x |
| to_u64 vs stoull | 3.7 | 18.4 | 4.97x | 4.97-4.97x |
| to_u64 vs stoull [Str] | 3.6 | 18.4 | 5.11x | 5.11-5.11x |
| reverse vs string(rbegin, rend) | 6.8 | 47.9 | 7.04x | 6.91-7.15x |
| replace_char vs std::replace | 6.0 | 54.3 | 9.05x | 8.95-9.10x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_not_any (hit) vs find_first_not_of | 1.000 | 0.900 | 0.90x † | 0.90-1.00x |
| find_not_any (miss) vs find_first_not_of | 15.6 | 20.3 | 1.30x | 1.30-1.30x |
| cmp (operator<) vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| cmp vs compare | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| cmp vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| ends_with (hit) vs ends_with | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| ends_with (miss) vs ends_with | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| ends_with (hit) vs ends_with [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.17x |
| ends_with (miss) vs ends_with [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.17x |
| find_from (hit) vs find(pos) | 2.5 | 2.5 | 1.00x | 1.00-1.04x |
| find_from (miss) vs find(pos) | 2.1 | 3.1 | 1.48x | 1.48-1.55x |
| len vs size() (in cache) | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| read file vs std::string | 42,900.0 | 42,800.0 | 1.00x | 0.99-1.00x |
| starts_with (hit) vs starts_with | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| starts_with (miss) vs starts_with | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| write file vs std::string | 442,250.0 | 441,200.0 | 1.00x | 0.92-1.05x |
| eq_nocase vs std::equal | 4.0 | 4.2 | 1.05x | 1.05-1.05x |
| hash vs std::hash [Str] | 4.3 | 4.5 | 1.05x | 1.05-1.05x |
| hash vs std::hash | 4.0 | 4.5 | 1.12x | 1.12-1.12x |
| cmp_nocase vs lexicographical_compare | 4.7 | 5.3 | 1.13x | 1.13-1.13x |
| slice_to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.13-1.13x |
| to_double vs from_chars | 10.2 | 11.5 | 1.13x | 1.12-1.13x |
| find (hit) vs find | 2.0 | 2.5 | 1.25x | 1.25-1.29x |
| find (miss) vs find | 1.600 | 2.9 | 1.81x | 1.81-1.82x |
| find (hit) vs find [Str] | 2.0 | 2.5 | 1.25x | 1.25-1.30x |
| find (miss) vs find [Str] | 1.600 | 2.9 | 1.81x | 1.81-1.82x |
| rfind_char (hit) vs rfind(char) | 1.800 | 2.3 | 1.28x | 1.28-1.28x |
| rfind_char (miss) vs rfind(char) | 2.5 | 3.2 | 1.28x | 1.23-1.28x |
| shakespeare split only (space) vs find loop | 18,594,000.0 | 23,903,000.0 | 1.29x | 1.28-1.30x |
| cmp_natural vs digit-run compare | 9.3 | 12.1 | 1.30x | 1.29-1.30x |
| shakespeare load+split (space) vs std::string | 18,538,000.0 | 24,835,000.0 | 1.34x | 1.33-1.35x |
| shakespeare load+split (space) vs std::string [Str] | 18,567,000.0 | 24,865,000.0 | 1.34x | 1.33-1.35x |
| contains (hit) vs contains | 1.800 | 2.5 | 1.39x | 1.39-1.39x |
| contains (miss) vs contains | 1.700 | 3.0 | 1.76x | 1.71-1.76x |
| find_any (hit) vs find_first_of | 1.800 | 2.5 | 1.39x | 1.39-1.39x |
| find_any (miss) vs find_first_of | 1.300 | 4.5 | 3.46x | 3.38-3.46x |
| sort_by (custom cmp) vs std::sort(cmp) | 100.8 | 142.5 | 1.41x | 1.41-1.42x |
| new vs std::string | 2.0 | 2.9 | 1.45x | 1.45-1.45x |
| new vs std::string [Str] | 2.0 | 2.9 | 1.45x | 1.45-1.45x |
| rfind_any (hit) vs find_last_of | 1.500 | 2.3 | 1.53x | 1.53-1.64x |
| rfind_any (miss) vs find_last_of | 1.300 | 4.4 | 3.38x | 3.38-3.46x |
| rfind_any (hit) vs find_last_of [Str] | 1.500 | 2.3 | 1.53x | 1.53-1.64x |
| rfind_any (miss) vs find_last_of [Str] | 1.300 | 4.5 | 3.46x | 3.38-3.46x |
| slice_to_i64 vs from_chars | 4.1 | 6.3 | 1.54x | 1.54-1.54x |
| slice_to_u64 vs from_chars | 3.7 | 5.8 | 1.57x | 1.57-1.57x |
| to_i64 vs from_chars [Str] | 4.0 | 6.3 | 1.57x | 1.57-1.57x |
| push_str vs string() | 3.2 | 5.1 | 1.59x | 1.59-1.59x |
| rfind_not_any (hit) vs find_last_not_of | 1.100 | 2.3 | 2.09x | 2.09-2.09x |
| rfind_not_any (miss) vs find_last_not_of | 13.1 | 21.0 | 1.60x | 1.60-1.61x |
| to_u64 vs from_chars | 3.6 | 5.8 | 1.61x | 1.61-1.61x |
| to_u64 vs from_chars [Str] | 3.6 | 5.8 | 1.61x | 1.57-1.61x |
| to_i64 vs from_chars | 3.9 | 6.3 | 1.62x | 1.62-1.62x |
| eq vs == | 1.100 | 1.900 | 1.73x | 1.73-1.73x |
| eq vs == [Str] | 1.100 | 1.900 | 1.73x | 1.73-1.73x |
| sort (std::sort+cmp) vs std::sort | 53.2 | 97.8 | 1.84x | 1.82-1.84x |
| find_char (hit) vs find(char) | 1.100 | 2.1 | 1.91x | 1.75-1.91x |
| find_char (miss) vs find(char) | 0.900 | 2.2 | 2.44x | 2.44-2.56x |
| find_nocase (hit) vs std::search | 3.5 | 6.7 | 1.91x | 1.91-1.91x |
| find_nocase (miss) vs std::search | 5.3 | 10.5 | 1.98x | 1.98-2.00x |
| from_u32 vs to_string | 6.5 | 12.5 | 1.92x | 1.92-1.95x |
| reverse vs string(rbegin, rend) | 4.7 | 9.1 | 1.94x | 1.90-1.96x |
| eq_cstr vs == const char* | 1.600 | 3.2 | 2.00x | 2.00-2.00x |
| from_i64 vs to_string | 7.5 | 15.2 | 2.03x | 2.03-2.04x |
| builder (reserved) vs += (reserved) | 1.200 | 2.5 | 2.08x | 2.08-2.08x |
| builder vs += | 1.200 | 2.5 | 2.08x | 2.08-2.08x |
| sort (qsort) vs std::sort | 44.7 | 97.7 | 2.19x | 2.18-2.20x |
| fmt vs std::format | 22.7 | 50.3 | 2.22x | 2.20-2.22x |
| shakespeare split to views (space) vs string_view find loop | 7,498,000.0 | 16,660,000.0 | 2.22x | 2.19-2.28x |
| sort_desc vs std::sort greater | 43.5 | 98.4 | 2.26x | 2.26-2.29x |
| from_slice vs string(string_view) | 2.6 | 5.9 | 2.27x | 2.19-2.27x |
| sort (mystr_sort) vs std::sort | 42.3 | 97.7 | 2.31x | 2.30-2.32x |
| from_i32 vs to_string | 5.8 | 13.7 | 2.36x | 2.36-2.36x |
| shakespeare split only interned vs unordered_set | 26,783,000.0 | 65,961,000.0 | 2.46x | 2.44-2.52x |
| shakespeare load+split interned vs unordered_set | 26,806,000.0 | 66,335,000.0 | 2.47x | 2.46-2.49x |
| to_double vs stod | 10.2 | 25.2 | 2.47x | 2.47-2.48x |
| ends_with_nocase (hit) vs std::equal | 1.500 | 4.8 | 3.20x | 3.20-3.20x |
| ends_with_nocase (miss) vs std::equal | 1.500 | 3.8 | 2.53x | 2.53-2.60x |
| replace_char vs std::replace | 4.7 | 12.0 | 2.55x | 2.55-2.63x |
| fmt vs snprintf | 22.7 | 66.0 | 2.91x | 2.89-2.93x |
| to_lower vs std::transform | 3.2 | 9.9 | 3.09x | 3.09-3.16x |
| to_upper vs std::transform | 3.2 | 9.9 | 3.09x | 3.00-3.09x |
| rfind (hit) vs rfind | 1.000 | 3.5 | 3.50x | 3.50-3.70x |
| rfind (miss) vs rfind | 1.300 | 4.4 | 3.38x | 3.38-3.54x |
| sub vs string_view::substr | 0.600 | 2.2 | 3.67x | 3.67-3.67x |
| sub vs string_view::substr [Str] | 0.600 | 2.2 | 3.67x | 3.67-3.67x |
| starts_with_nocase (hit) vs std::equal | 0.900 | 3.8 | 4.22x | 4.22-4.33x |
| starts_with_nocase (miss) vs std::equal | 0.900 | 3.5 | 3.89x | 3.89-3.89x |
| substr vs substr | 2.7 | 10.5 | 3.89x | 3.89-3.93x |
| to_i64 vs stoll | 3.9 | 18.7 | 4.79x | 4.75-4.82x |
| to_i64 vs stoll [Str] | 3.9 | 18.7 | 4.79x | 4.79-4.82x |
| to_u64 vs stoull | 3.7 | 18.4 | 4.97x | 4.97-4.97x |
| to_u64 vs stoull [Str] | 3.6 | 18.4 | 5.11x | 5.11-5.14x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for


### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.59-1.65x |
| cut (miss) vs find + views | 2.9 | 4.1 | 1.41x | 1.37-1.48x |
| count (same find loop on mystr) vs find loop | 363.3 | 531.2 | 1.46x | 1.45-1.47x |
| intern vs std::unordered_set | 26.8 | 45.6 | 1.70x | 1.68-1.71x |
| replace_all (shrink) vs find/append | 167.8 | 300.0 | 1.79x | 1.78-1.79x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.5 | 21.8 | 2.08x | 1.74-2.18x |
| trim_chars vs find_first/last_not_of | 4.5 | 9.4 | 2.09x | 2.02-2.18x |
| fields vs string_view loop | 33.2 | 71.9 | 2.17x | 2.15-2.19x |
| join vs reserve+append | 3.7 | 8.7 | 2.35x | 2.35-2.42x |
| split_next vs find loop | 69.0 | 171.1 | 2.48x | 2.25-2.74x |
| split_strs vs vector<string> | 60.6 | 172.7 | 2.85x | 2.84-2.88x |
| rcut (hit) vs rfind + views | 7.2 | 20.6 | 2.86x | 2.82-2.86x |
| rcut (miss) vs rfind + views | 6.8 | 22.3 | 3.28x | 3.28-3.33x |
| trim_right vs string_view trim | 3.8 | 12.2 | 3.21x | 3.13-4.47x |
| trim_right vs string_view trim [Str] | 3.8 | 12.2 | 3.21x | 3.18-4.59x |
| replace_all (grow) vs find/append | 21.9 | 77.0 | 3.52x | 3.49-3.53x |
| split_strs intern vs unordered_set | 181.3 | 650.4 | 3.59x | 3.58-3.60x |
| slice_trim vs string_view trim | 5.2 | 18.8 | 3.62x | 3.40-5.25x |
| replace_first vs find/replace | 8.8 | 33.6 | 3.82x | 3.81-3.88x |
| trim vs string_view trim | 5.1 | 20.1 | 3.94x | 3.69-5.53x |
| trim vs string_view trim [Str] | 5.1 | 20.6 | 4.04x | 3.44-4.45x |
| trim_left vs string_view trim [Str] | 3.1 | 13.1 | 4.23x | 4.06-6.81x |
| trim_left vs string_view trim | 3.1 | 13.3 | 4.29x | 4.13-5.65x |
| intern_slice vs unordered_set | 10.4 | 45.4 | 4.37x | 4.33-4.42x |
| trim_prefix (hit) vs compare | 0.900 | 4.1 | 4.56x | 4.56-4.67x |
| trim_prefix (miss) vs compare | 0.900 | 4.5 | 5.00x | 4.89-5.00x |
| trim_suffix (hit) vs compare | 0.900 | 4.1 | 4.56x | 4.56-4.67x |
| trim_suffix (miss) vs compare | 0.900 | 4.2 | 4.67x | 4.56-4.78x |
| lines vs string_view loop | 30.4 | 155.5 | 5.12x | 5.10-5.14x |
| split vs string_view split | 23.3 | 156.0 | 6.70x | 6.66-6.91x |
| count vs find loop | 7.2 | 531.5 | 73.82x | 73.69-73.99x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| trim_chars vs find_first/last_not_of | 4.5 | 4.8 | 1.07x | 1.07-1.09x |
| rcut (hit) vs rfind + views | 2.4 | 2.6 | 1.08x | 1.08-1.08x |
| rcut (miss) vs rfind + views | 2.5 | 4.4 | 1.76x | 1.76-1.76x |
| split_strs vs vector<string> | 15.6 | 17.2 | 1.10x | 1.10-1.11x |
| cut (hit) vs find + views | 1.700 | 2.6 | 1.53x | 1.53-1.53x |
| cut (miss) vs find + views | 1.600 | 1.900 | 1.19x | 1.19-1.19x |
| replace_all (shrink) vs find/append | 19.4 | 23.5 | 1.21x | 1.20-1.22x |
| split_next vs find loop | 5.1 | 6.4 | 1.25x | 1.25-1.25x |
| lines vs string_view loop | 5.8 | 7.3 | 1.26x | 1.24-1.29x |
| intern vs std::unordered_set | 16.4 | 23.1 | 1.41x | 1.40-1.43x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 10.5 | 16.2 | 1.54x | 1.54-1.55x |
| split vs string_view split | 5.1 | 7.9 | 1.55x | 1.51-1.57x |
| replace_all (grow) vs find/append | 16.9 | 27.8 | 1.64x | 1.64-1.64x |
| fields vs string_view loop | 6.3 | 10.5 | 1.67x | 1.67-1.69x |
| count (same find loop on mystr) vs find loop | 10.2 | 18.6 | 1.82x | 1.81-1.82x |
| trim_left vs string_view trim | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| trim_left vs string_view trim [Str] | 3.8 | 8.9 | 2.34x | 2.34-2.34x |
| replace_first vs find/replace | 5.8 | 13.7 | 2.36x | 2.36-2.36x |
| trim_right vs string_view trim | 3.8 | 9.2 | 2.42x | 2.42-2.42x |
| trim_right vs string_view trim [Str] | 3.8 | 9.2 | 2.42x | 2.42-2.42x |
| slice_trim vs string_view trim | 5.4 | 16.2 | 3.00x | 3.00-3.00x |
| trim vs string_view trim | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
| trim vs string_view trim [Str] | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
| split_strs intern vs unordered_set | 32.4 | 105.9 | 3.27x | 3.26-3.28x |
| intern_slice vs unordered_set | 10.4 | 36.0 | 3.46x | 3.38-3.49x |
| count vs find loop | 4.5 | 18.6 | 4.13x | 4.11-4.23x |
| join vs reserve+append | 1.500 | 6.4 | 4.27x | 4.20-4.27x |
| trim_suffix (hit) vs compare | 0.700 | 4.1 | 5.86x | 5.86-5.86x |
| trim_suffix (miss) vs compare | 0.700 | 4.1 | 5.86x | 5.86-5.86x |
| trim_prefix (hit) vs compare | 0.600 | 4.1 | 6.83x | 6.00-6.83x |
| trim_prefix (miss) vs compare | 0.600 | 4.4 | 7.33x | 6.29-7.50x |

## Notes

- No losses. Before the GCC work (40f7eb5) this page had 72 losses on the C
  API and 13 on the class. Most were GCC on macOS ignoring static-archive
  members at the LTO link (fixed in 6649fcd by linking the objects); the rest
  are fixed by GCC-only forced inlining and small GCC-only rewrites (86a7de9,
  f2c8143, bb830ff, 1c0f8c1). clang, MSVC and clang-cl build what they did
  before.
- find_not_any (hit), 8 bytes, 0.90x †: the answer is a byte or two in, so
  std's byte loop ends as soon as mystr's one word; some runs reach 1x.
