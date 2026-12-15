# mystr vs std::string - Mac GCC 16, C++23

Date 2026-12-15 01:44. Apple M1, Homebrew GCC 16.2 (libstdc++), on mains power, Low Power Mode off. Build tree build/gcc16-Release-bench: Release, LTO on, C++23.
Runs made 2026-12-15 01:43:35 to 2026-12-15 01:44:11. Library and harness commit aa9e507. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| starts_with (miss) vs starts_with | 5.1 | 1.100 | **0.22x** | 0.20-0.22x |
| starts_with (hit) vs starts_with | 4.8 | 1.100 | **0.23x** | 0.21-0.23x |
| ends_with (hit) vs ends_with [Str] | 4.6 | 1.100 | **0.24x** | 0.23-0.24x |
| ends_with (miss) vs ends_with [Str] | 4.6 | 1.100 | **0.24x** | 0.23-0.26x |
| find_from (hit) vs find(pos) | 6.0 | 2.6 | **0.43x** | 0.42-0.44x |
| find (hit) vs find | 5.3 | 2.5 | **0.47x** | 0.46-0.49x |
| find (hit) vs find [Str] | 5.3 | 2.5 | **0.47x** | 0.47-0.48x |
| find_not_any (hit) vs find_first_not_of | 2.3 | 1.200 | **0.52x** | 0.48-0.52x |
| ends_with (hit) vs ends_with | 1.600 | 1.100 | **0.69x** | 0.69-0.69x |
| ends_with (miss) vs ends_with | 1.600 | 1.100 | **0.69x** | 0.69-0.73x |
| contains (hit) vs contains | 3.7 | 2.6 | **0.70x** | 0.68-0.70x |
| slice_to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.71-0.71x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.71-0.71x |
| slice_to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.77-0.77x |
| to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.77-0.77x |
| to_u64 vs from_chars [Str] | 7.5 | 5.8 | **0.77x** | 0.77-0.77x |
| slice_to_double vs from_chars | 14.6 | 11.5 | **0.79x** | 0.77-0.79x |
| to_double vs from_chars | 14.6 | 11.5 | **0.79x** | 0.78-0.79x |
| find_any (hit) vs find_first_of | 3.2 | 2.6 | **0.81x** | 0.78-0.81x |
| find_nocase (hit) vs std::search | 8.3 | 6.7 | **0.81x** | 0.79-0.82x |
| starts_with_nocase (hit) vs std::equal | 3.9 | 3.5 | **0.90x** | 0.90-0.92x |
| eq vs == | 1.900 | 1.800 | **0.95x** | 0.95-0.95x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| starts_with (hit) vs starts_with | 4.8 | 0.500 | **0.10x** | 0.10-0.10x |
| starts_with (miss) vs starts_with | 5.1 | 0.500 | **0.10x** | 0.09-0.10x |
| ends_with (hit) vs ends_with [Str] | 4.5 | 0.600 | **0.13x** | 0.13-0.15x |
| ends_with (miss) vs ends_with [Str] | 4.4 | 0.600 | **0.14x** | 0.13-0.14x |
| ends_with (hit) vs ends_with | 1.600 | 0.600 | **0.37x** | 0.37-0.40x |
| ends_with (miss) vs ends_with | 1.600 | 0.600 | **0.37x** | 0.37-0.41x |
| find_from (hit) vs find(pos) | 6.2 | 2.5 | **0.40x** | 0.40-0.41x |
| find (hit) vs find | 5.6 | 2.5 | **0.45x** | 0.45-0.45x |
| find (hit) vs find [Str] | 5.7 | 2.6 | **0.46x** | 0.45-0.46x |
| find_not_any (hit) vs find_first_not_of | 1.900 | 1.000 | **0.53x** | 0.47-0.53x |
| push_str vs string() | 8.8 | 5.1 | **0.58x** | 0.57-0.58x |
| rfind (hit) vs rfind | 5.7 | 3.5 | **0.61x** | 0.61-0.61x |
| contains (hit) vs contains | 3.9 | 2.5 | **0.64x** | 0.64-0.67x |
| slice_to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.68-0.71x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.71-0.71x |
| rfind_any (hit) vs find_last_of | 3.2 | 2.3 | **0.72x** | 0.71-0.75x |
| rfind_any (hit) vs find_last_of [Str] | 3.2 | 2.3 | **0.72x** | 0.71-0.72x |
| find_from (miss) vs find(pos) | 4.2 | 3.1 | **0.74x** | 0.71-0.74x |
| contains (miss) vs contains | 3.8 | 2.9 | **0.76x** | 0.75-0.77x |
| find (miss) vs find | 3.8 | 2.9 | **0.76x** | 0.76-0.79x |
| find (miss) vs find [Str] | 3.8 | 2.9 | **0.76x** | 0.76-0.77x |
| slice_to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.77-0.78x |
| to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.76-0.77x |
| to_u64 vs from_chars [Str] | 7.5 | 5.8 | **0.77x** | 0.77-0.78x |
| to_double vs from_chars | 14.7 | 11.5 | **0.78x** | 0.78-0.79x |
| slice_to_double vs from_chars | 14.6 | 11.5 | **0.79x** | 0.79-0.79x |
| new vs std::string | 3.4 | 2.9 | **0.85x** | 0.83-0.85x |
| new vs std::string [Str] | 3.3 | 2.9 | **0.88x** | 0.85-0.88x |
| starts_with_nocase (hit) vs std::equal | 3.8 | 3.5 | **0.92x** | 0.92-0.92x |
| find_any (hit) vs find_first_of | 2.7 | 2.5 | **0.93x** | 0.93-0.96x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| starts_with (hit) vs starts_with | 4.8 | 1.100 | **0.23x** | 0.21-0.23x |
| starts_with (miss) vs starts_with | 5.1 | 1.100 | **0.22x** | 0.20-0.22x |
| ends_with (hit) vs ends_with [Str] | 4.6 | 1.100 | **0.24x** | 0.23-0.24x |
| ends_with (miss) vs ends_with [Str] | 4.6 | 1.100 | **0.24x** | 0.23-0.26x |
| find_from (hit) vs find(pos) | 6.0 | 2.6 | **0.43x** | 0.42-0.44x |
| find_from (miss) vs find(pos) | 17.4 | 458.7 | 26.36x | 25.88-26.36x |
| find (hit) vs find | 5.3 | 2.5 | **0.47x** | 0.46-0.49x |
| find (miss) vs find | 15.8 | 459.4 | 29.08x | 28.60-29.08x |
| find (hit) vs find [Str] | 5.3 | 2.5 | **0.47x** | 0.47-0.48x |
| find (miss) vs find [Str] | 16.0 | 459.0 | 28.69x | 28.69-29.08x |
| find_not_any (hit) vs find_first_not_of | 2.3 | 1.200 | **0.52x** | 0.48-0.52x |
| find_not_any (miss) vs find_first_not_of | 58.7 | 128.8 | 2.19x | 2.19-2.21x |
| ends_with (hit) vs ends_with | 1.600 | 1.100 | **0.69x** | 0.69-0.69x |
| ends_with (miss) vs ends_with | 1.600 | 1.100 | **0.69x** | 0.69-0.73x |
| contains (hit) vs contains | 3.7 | 2.6 | **0.70x** | 0.68-0.70x |
| contains (miss) vs contains | 15.9 | 459.0 | 28.87x | 28.67-29.01x |
| slice_to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.71-0.71x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.71-0.71x |
| slice_to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.77-0.77x |
| to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.77-0.77x |
| to_u64 vs from_chars [Str] | 7.5 | 5.8 | **0.77x** | 0.77-0.77x |
| slice_to_double vs from_chars | 14.6 | 11.5 | **0.79x** | 0.77-0.79x |
| to_double vs from_chars | 14.6 | 11.5 | **0.79x** | 0.78-0.79x |
| find_any (hit) vs find_first_of | 3.2 | 2.6 | **0.81x** | 0.78-0.81x |
| find_any (miss) vs find_first_of | 10.8 | 34.5 | 3.19x | 3.19-3.22x |
| find_nocase (hit) vs std::search | 8.3 | 6.7 | **0.81x** | 0.79-0.82x |
| find_nocase (miss) vs std::search | 32.1 | 166.7 | 5.19x | 5.13-5.22x |
| starts_with_nocase (hit) vs std::equal | 3.9 | 3.5 | **0.90x** | 0.90-0.92x |
| starts_with_nocase (miss) vs std::equal | 3.2 | 3.5 | 1.09x | 1.09-1.12x |
| eq vs == | 1.900 | 1.800 | **0.95x** | 0.95-0.95x |
| eq vs == [Str] | 1.900 | 1.800 | 0.95x † | 0.95-1.05x |
| cmp (operator<) vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| cmp vs compare | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| cmp vs compare [Str] | 1.900 | 1.900 | 1.00x | 0.95-1.00x |
| ends_with_nocase (hit) vs std::equal | 5.1 | 5.1 | 1.00x | 1.00-1.00x |
| ends_with_nocase (miss) vs std::equal | 3.9 | 4.1 | 1.05x | 1.05-1.05x |
| len vs size() (in cache) | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| read file vs std::string | 42,800.0 | 42,800.0 | 1.00x | 0.99-1.01x |
| eq_nocase vs std::equal | 4.1 | 4.2 | 1.02x | 1.02-1.07x |
| cmp_nocase vs lexicographical_compare | 4.7 | 5.0 | 1.06x | 1.04-1.09x |
| builder vs += | 3.0 | 3.3 | 1.10x | 0.97-1.13x |
| write file vs std::string | 526,100.0 | 592,800.0 | 1.13x | 0.99-1.14x |
| cmp_natural vs digit-run compare | 10.6 | 12.1 | 1.14x | 1.14-1.16x |
| builder (reserved) vs += (reserved) | 2.7 | 3.3 | 1.22x | 1.09-1.22x |
| find_char (hit) vs find(char) | 1.600 | 2.1 | 1.31x | 1.31-1.38x |
| find_char (miss) vs find(char) | 2.6 | 4.5 | 1.73x | 1.73-1.73x |
| from_slice vs string(string_view) | 4.1 | 5.9 | 1.44x | 1.41-1.44x |
| sort (std::sort+cmp) vs std::sort | 71.9 | 104.2 | 1.45x | 1.44-1.45x |
| sort_by (custom cmp) vs std::sort(cmp) | 243.9 | 360.7 | 1.48x | 1.47-1.49x |
| from_u32 vs to_string | 7.5 | 12.7 | 1.69x | 1.69-1.72x |
| to_double vs stod | 14.7 | 25.2 | 1.71x | 1.70-1.73x |
| sort_desc vs std::sort greater | 58.5 | 104.6 | 1.79x | 1.77-1.79x |
| sort (mystr_sort) vs std::sort | 56.2 | 103.8 | 1.85x | 1.83-1.86x |
| from_i32 vs to_string | 7.4 | 13.8 | 1.86x | 1.85-1.88x |
| from_i64 vs to_string | 8.1 | 15.3 | 1.89x | 1.86-1.89x |
| rfind_any (hit) vs find_last_of | 11.6 | 24.4 | 2.10x | 2.08-2.12x |
| rfind_any (miss) vs find_last_of | 11.5 | 35.7 | 3.10x | 3.03-3.15x |
| rfind_any (hit) vs find_last_of [Str] | 11.6 | 24.4 | 2.10x | 2.10-2.12x |
| rfind_any (miss) vs find_last_of [Str] | 11.5 | 35.2 | 3.06x | 3.03-3.14x |
| to_i64 vs stoll | 8.9 | 18.7 | 2.10x | 2.10-2.11x |
| to_i64 vs stoll [Str] | 8.9 | 18.7 | 2.10x | 2.10-2.11x |
| sort (qsort) vs std::sort | 48.9 | 103.8 | 2.12x | 2.12-2.14x |
| fmt vs std::format | 23.0 | 49.7 | 2.16x | 2.15-2.16x |
| sub vs string_view::substr | 1.000 | 2.2 | 2.20x | 2.09-2.20x |
| sub vs string_view::substr [Str] | 1.000 | 2.2 | 2.20x | 2.20-2.30x |
| rfind_not_any (hit) vs find_last_not_of | 6.4 | 20.3 | 3.17x | 3.15-3.17x |
| rfind_not_any (miss) vs find_last_not_of | 57.9 | 129.5 | 2.24x | 2.23-2.25x |
| eq_cstr vs == const char* | 2.3 | 5.4 | 2.35x | 2.33-2.39x |
| rfind (hit) vs rfind | 9.0 | 21.4 | 2.38x | 2.35-2.39x |
| rfind (miss) vs rfind | 8.6 | 27.1 | 3.15x | 3.15-3.21x |
| to_u64 vs stoull | 7.5 | 18.4 | 2.45x | 2.45-2.47x |
| to_u64 vs stoull [Str] | 7.5 | 18.4 | 2.45x | 2.40-2.48x |
| fmt vs snprintf | 23.0 | 66.0 | 2.87x | 2.86-2.89x |
| push_str vs string() | 9.8 | 28.1 | 2.87x | 2.85-2.90x |
| rfind_char (hit) vs rfind(char) | 6.4 | 20.3 | 3.17x | 3.12-3.22x |
| rfind_char (miss) vs rfind(char) | 6.1 | 27.2 | 4.46x | 4.38-4.62x |
| hash vs std::hash [Str] | 9.4 | 35.6 | 3.79x | 3.78-3.84x |
| hash vs std::hash | 9.2 | 35.6 | 3.87x | 3.87-3.93x |
| substr vs substr | 6.7 | 26.3 | 3.93x | 3.91-4.03x |
| to_upper vs std::transform | 7.4 | 29.7 | 4.01x | 4.01-4.16x |
| to_lower vs std::transform | 7.4 | 30.1 | 4.07x | 4.03-4.08x |
| new vs std::string | 5.9 | 24.9 | 4.22x | 4.16-4.28x |
| new vs std::string [Str] | 5.8 | 24.8 | 4.28x | 4.18-4.28x |
| reverse vs string(rbegin, rend) | 7.0 | 48.0 | 6.86x | 6.76-6.99x |
| replace_char vs std::replace | 6.2 | 54.5 | 8.79x | 8.73-9.16x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| starts_with (hit) vs starts_with | 4.8 | 0.500 | **0.10x** | 0.10-0.10x |
| starts_with (miss) vs starts_with | 5.1 | 0.500 | **0.10x** | 0.09-0.10x |
| ends_with (hit) vs ends_with [Str] | 4.5 | 0.600 | **0.13x** | 0.13-0.15x |
| ends_with (miss) vs ends_with [Str] | 4.4 | 0.600 | **0.14x** | 0.13-0.14x |
| ends_with (hit) vs ends_with | 1.600 | 0.600 | **0.37x** | 0.37-0.40x |
| ends_with (miss) vs ends_with | 1.600 | 0.600 | **0.37x** | 0.37-0.41x |
| find_from (hit) vs find(pos) | 6.2 | 2.5 | **0.40x** | 0.40-0.41x |
| find_from (miss) vs find(pos) | 4.2 | 3.1 | **0.74x** | 0.71-0.74x |
| find (hit) vs find | 5.6 | 2.5 | **0.45x** | 0.45-0.45x |
| find (miss) vs find | 3.8 | 2.9 | **0.76x** | 0.76-0.79x |
| find (hit) vs find [Str] | 5.7 | 2.6 | **0.46x** | 0.45-0.46x |
| find (miss) vs find [Str] | 3.8 | 2.9 | **0.76x** | 0.76-0.77x |
| find_not_any (hit) vs find_first_not_of | 1.900 | 1.000 | **0.53x** | 0.47-0.53x |
| find_not_any (miss) vs find_first_not_of | 16.9 | 16.9 | 1.00x | 1.00-1.01x |
| push_str vs string() | 8.8 | 5.1 | **0.58x** | 0.57-0.58x |
| rfind (hit) vs rfind | 5.7 | 3.5 | **0.61x** | 0.61-0.61x |
| rfind (miss) vs rfind | 3.8 | 4.5 | 1.18x | 1.15-1.18x |
| contains (hit) vs contains | 3.9 | 2.5 | **0.64x** | 0.64-0.67x |
| contains (miss) vs contains | 3.8 | 2.9 | **0.76x** | 0.75-0.77x |
| slice_to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.70-0.71x |
| to_i64 vs from_chars | 8.9 | 6.3 | **0.71x** | 0.68-0.71x |
| to_i64 vs from_chars [Str] | 8.9 | 6.3 | **0.71x** | 0.71-0.71x |
| rfind_any (hit) vs find_last_of | 3.2 | 2.3 | **0.72x** | 0.71-0.75x |
| rfind_any (miss) vs find_last_of | 3.2 | 4.5 | 1.41x | 1.38-1.41x |
| rfind_any (hit) vs find_last_of [Str] | 3.2 | 2.3 | **0.72x** | 0.71-0.72x |
| rfind_any (miss) vs find_last_of [Str] | 3.2 | 4.5 | 1.41x | 1.38-1.41x |
| slice_to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.77-0.78x |
| to_u64 vs from_chars | 7.5 | 5.8 | **0.77x** | 0.76-0.77x |
| to_u64 vs from_chars [Str] | 7.5 | 5.8 | **0.77x** | 0.77-0.78x |
| to_double vs from_chars | 14.7 | 11.5 | **0.78x** | 0.78-0.79x |
| slice_to_double vs from_chars | 14.6 | 11.5 | **0.79x** | 0.79-0.79x |
| new vs std::string | 3.4 | 2.9 | **0.85x** | 0.83-0.85x |
| new vs std::string [Str] | 3.3 | 2.9 | **0.88x** | 0.85-0.88x |
| starts_with_nocase (hit) vs std::equal | 3.8 | 3.5 | **0.92x** | 0.92-0.92x |
| starts_with_nocase (miss) vs std::equal | 3.2 | 3.5 | 1.09x | 1.09-1.12x |
| find_any (hit) vs find_first_of | 2.7 | 2.5 | **0.93x** | 0.93-0.96x |
| find_any (miss) vs find_first_of | 2.5 | 4.4 | 1.76x | 1.73-1.77x |
| cmp (operator<) vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.00x |
| cmp vs compare | 1.900 | 1.900 | 1.00x | 0.95-1.00x |
| cmp vs compare [Str] | 1.900 | 1.900 | 1.00x | 1.00-1.05x |
| ends_with_nocase (hit) vs std::equal | 5.1 | 5.1 | 1.00x | 1.00-1.00x |
| ends_with_nocase (miss) vs std::equal | 3.9 | 4.1 | 1.05x | 1.02-1.08x |
| len vs size() (in cache) | 0.400 | 0.400 | 1.00x | 1.00-1.25x |
| len vs size() (in cache) [Str] | 0.400 | 0.400 | 1.00x | 1.00-1.00x |
| read file vs std::string | 42,750.0 | 42,750.0 | 1.00x | 1.00-1.01x |
| rfind_not_any (hit) vs find_last_not_of | 1.900 | 2.3 | 1.21x | 1.15-1.21x |
| rfind_not_any (miss) vs find_last_not_of | 17.0 | 17.2 | 1.01x | 1.01-1.01x |
| eq_nocase vs std::equal | 4.1 | 4.2 | 1.02x | 1.00-1.05x |
| find_nocase (hit) vs std::search | 6.6 | 6.7 | 1.02x | 1.02-1.02x |
| find_nocase (miss) vs std::search | 9.4 | 10.5 | 1.12x | 1.10-1.12x |
| hash vs std::hash [Str] | 4.4 | 4.5 | 1.02x | 1.00-1.02x |
| write file vs std::string | 444,350.0 | 451,600.0 | 1.02x | 0.95-1.05x |
| hash vs std::hash | 4.3 | 4.5 | 1.05x | 1.04-1.05x |
| cmp_nocase vs lexicographical_compare | 4.7 | 5.0 | 1.06x | 1.06-1.08x |
| builder (reserved) vs += (reserved) | 2.3 | 2.5 | 1.09x | 1.09-1.14x |
| builder vs += | 2.3 | 2.5 | 1.09x | 1.09-1.09x |
| cmp_natural vs digit-run compare | 10.2 | 12.1 | 1.19x | 1.18-1.19x |
| eq vs == | 1.600 | 1.900 | 1.19x | 1.18-1.19x |
| eq vs == [Str] | 1.600 | 1.900 | 1.19x | 1.18-1.19x |
| rfind_char (hit) vs rfind(char) | 1.800 | 2.3 | 1.28x | 1.26-1.28x |
| rfind_char (miss) vs rfind(char) | 2.5 | 3.2 | 1.28x | 1.23-1.28x |
| find_char (hit) vs find(char) | 1.600 | 2.1 | 1.31x | 1.31-1.31x |
| find_char (miss) vs find(char) | 1.600 | 2.2 | 1.38x | 1.38-1.44x |
| sort_by (custom cmp) vs std::sort(cmp) | 104.9 | 143.0 | 1.36x | 1.35-1.36x |
| from_slice vs string(string_view) | 4.1 | 5.9 | 1.44x | 1.43-1.44x |
| shakespeare split only (space) vs find loop | 15,907,000.0 | 24,018,000.0 | 1.51x | 1.50-1.52x |
| shakespeare load+split (space) vs std::string | 15,807,000.0 | 24,738,000.0 | 1.57x | 1.56-1.57x |
| shakespeare load+split (space) vs std::string [Str] | 15,827,000.0 | 24,886,000.0 | 1.57x | 1.57-1.60x |
| sort (std::sort+cmp) vs std::sort | 61.5 | 97.9 | 1.59x | 1.59-1.60x |
| eq_cstr vs == const char* | 1.900 | 3.2 | 1.68x | 1.68-1.68x |
| from_u32 vs to_string | 7.5 | 12.7 | 1.69x | 1.69-1.72x |
| to_double vs stod | 14.6 | 25.3 | 1.73x | 1.72-1.73x |
| reverse vs string(rbegin, rend) | 4.9 | 8.6 | 1.76x | 1.73-1.88x |
| from_i32 vs to_string | 7.4 | 13.8 | 1.86x | 1.85-1.86x |
| from_i64 vs to_string | 8.1 | 15.3 | 1.89x | 1.87-1.89x |
| to_i64 vs stoll | 8.9 | 18.7 | 2.10x | 2.08-2.10x |
| to_i64 vs stoll [Str] | 8.9 | 18.7 | 2.10x | 2.09-2.10x |
| fmt vs std::format | 23.0 | 49.7 | 2.16x | 2.15-2.17x |
| shakespeare split to views (space) vs string_view find loop | 7,599,000.0 | 16,634,000.0 | 2.19x | 2.16-2.22x |
| sub vs string_view::substr | 1.000 | 2.2 | 2.20x | 2.20-2.50x |
| sub vs string_view::substr [Str] | 1.000 | 2.2 | 2.20x | 2.20-2.50x |
| sort_desc vs std::sort greater | 43.5 | 98.2 | 2.26x | 2.26-2.26x |
| sort (mystr_sort) vs std::sort | 42.3 | 97.7 | 2.31x | 2.30-2.32x |
| sort (qsort) vs std::sort | 40.6 | 97.8 | 2.41x | 2.40-2.42x |
| to_u64 vs stoull | 7.5 | 18.4 | 2.45x | 2.45-2.49x |
| to_u64 vs stoull [Str] | 7.5 | 18.4 | 2.45x | 2.45-2.46x |
| to_lower vs std::transform | 3.9 | 9.9 | 2.54x | 2.54-2.56x |
| to_upper vs std::transform | 3.9 | 9.9 | 2.54x | 2.54-2.59x |
| replace_char vs std::replace | 4.8 | 12.4 | 2.58x | 2.51-2.62x |
| substr vs substr | 4.1 | 10.8 | 2.63x | 2.63-2.68x |
| shakespeare split only interned vs unordered_set | 23,886,000.0 | 66,526,000.0 | 2.79x | 2.74-3.12x |
| shakespeare load+split interned vs unordered_set | 23,859,000.0 | 67,142,000.0 | 2.81x | 2.79-2.82x |
| fmt vs snprintf | 23.0 | 66.1 | 2.87x | 2.83-2.96x |

## Operations std::string has no single call for


### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | split_next vs find loop | 21.0 | 6.4 | **0.30x** | 0.30-0.31x |
| 64 B | cut (hit) vs find + views | 6.9 | 2.7 | **0.39x** | 0.39-0.42x |
| 8 B | rcut (hit) vs rfind + views | 6.0 | 2.6 | **0.43x** | 0.43-0.43x |
| 8 B | cut (hit) vs find + views | 5.9 | 2.6 | **0.44x** | 0.43-0.44x |
| 8 B | cut (miss) vs find + views | 3.8 | 1.900 | **0.50x** | 0.50-0.50x |
| 8 B | trim_chars vs find_first/last_not_of | 7.3 | 4.4 | **0.60x** | 0.60-0.62x |
| 8 B | count (same find loop on mystr) vs find loop | 23.1 | 18.6 | **0.81x** | 0.80-0.81x |
| 64 B | cut (miss) vs find + views | 5.1 | 4.2 | **0.82x** | 0.80-0.83x |
| 8 B | trim_prefix (hit) vs compare | 4.8 | 4.1 | **0.85x** | 0.85-0.85x |
| 64 B | trim_prefix (hit) vs compare | 4.8 | 4.1 | **0.85x** | 0.85-0.88x |
| 8 B | trim_suffix (hit) vs compare | 4.8 | 4.1 | **0.85x** | 0.85-0.86x |
| 64 B | trim_suffix (hit) vs compare | 4.9 | 4.2 | **0.86x** | 0.85-0.88x |
| 64 B | trim_suffix (miss) vs compare | 5.2 | 4.5 | **0.87x** | 0.85-0.89x |
| 8 B | trim_prefix (miss) vs compare | 5.1 | 4.5 | **0.88x** | 0.85-0.88x |
| 64 B | trim_prefix (miss) vs compare | 5.1 | 4.5 | **0.88x** | 0.86-0.90x |
| 8 B | lines vs string_view loop | 8.0 | 7.3 | **0.91x** | 0.91-0.94x |
| 8 B | trim_suffix (miss) vs compare | 5.1 | 4.7 | **0.92x** | 0.90-0.94x |
| 8 B | split vs string_view split | 8.3 | 8.0 | **0.96x** | 0.93-0.98x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cut (hit) vs find + views | 6.9 | 2.7 | **0.39x** | 0.39-0.42x |
| cut (miss) vs find + views | 5.1 | 4.2 | **0.82x** | 0.80-0.83x |
| trim_prefix (hit) vs compare | 4.8 | 4.1 | **0.85x** | 0.85-0.88x |
| trim_prefix (miss) vs compare | 5.1 | 4.5 | **0.88x** | 0.86-0.90x |
| trim_suffix (hit) vs compare | 4.9 | 4.2 | **0.86x** | 0.85-0.88x |
| trim_suffix (miss) vs compare | 5.2 | 4.5 | **0.87x** | 0.85-0.89x |
| count (same find loop on mystr) vs find loop | 473.0 | 531.8 | 1.12x | 1.12-1.16x |
| split_next vs find loop | 154.3 | 181.9 | 1.18x | 1.08-1.22x |
| intern vs std::unordered_set | 27.9 | 45.7 | 1.64x | 1.58-1.65x |
| fields vs string_view loop | 33.1 | 58.5 | 1.77x | 1.74-1.82x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 14.0 | 26.0 | 1.86x | 1.34-2.20x |
| join vs reserve+append | 4.5 | 9.0 | 2.00x | 1.98-2.05x |
| trim_chars vs find_first/last_not_of | 7.4 | 14.9 | 2.01x | 1.23-2.55x |
| replace_all (shrink) vs find/append | 138.5 | 299.4 | 2.16x | 2.15-2.20x |
| rcut (hit) vs rfind + views | 8.1 | 20.7 | 2.56x | 2.56-2.62x |
| rcut (miss) vs rfind + views | 8.0 | 22.3 | 2.79x | 2.79-2.82x |
| split_strs vs vector<string> | 60.6 | 179.2 | 2.96x | 2.84-2.96x |
| split_strs intern vs unordered_set | 200.7 | 654.6 | 3.26x | 3.23-3.29x |
| replace_first vs find/replace | 9.1 | 34.4 | 3.78x | 3.75-3.88x |
| replace_all (grow) vs find/append | 19.3 | 78.1 | 4.05x | 4.03-4.05x |
| intern_slice vs unordered_set | 10.8 | 45.3 | 4.19x | 4.08-4.22x |
| trim vs string_view trim | 5.0 | 22.1 | 4.42x | 3.54-5.08x |
| trim vs string_view trim [Str] | 5.0 | 22.4 | 4.48x | 3.78-5.31x |
| slice_trim vs string_view trim | 5.1 | 23.3 | 4.57x | 3.69-4.96x |
| trim_right vs string_view trim [Str] | 3.2 | 14.7 | 4.59x | 4.00-5.28x |
| trim_right vs string_view trim | 3.2 | 15.5 | 4.84x | 4.00-5.94x |
| lines vs string_view loop | 30.7 | 156.9 | 5.11x | 5.01-5.18x |
| trim_left vs string_view trim [Str] | 3.1 | 17.0 | 5.48x | 4.48-6.41x |
| trim_left vs string_view trim | 3.1 | 17.3 | 5.58x | 4.97-6.61x |
| split vs string_view split | 25.9 | 157.7 | 6.09x | 6.03-6.16x |
| count vs find loop | 8.7 | 530.7 | 61.00x | 61.00-61.52x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| split_next vs find loop | 21.0 | 6.4 | **0.30x** | 0.30-0.31x |
| rcut (hit) vs rfind + views | 6.0 | 2.6 | **0.43x** | 0.43-0.43x |
| rcut (miss) vs rfind + views | 4.4 | 4.4 | 1.00x | 0.98-1.02x |
| cut (hit) vs find + views | 5.9 | 2.6 | **0.44x** | 0.43-0.44x |
| cut (miss) vs find + views | 3.8 | 1.900 | **0.50x** | 0.50-0.50x |
| trim_chars vs find_first/last_not_of | 7.3 | 4.4 | **0.60x** | 0.60-0.62x |
| count (same find loop on mystr) vs find loop | 23.1 | 18.6 | **0.81x** | 0.80-0.81x |
| trim_prefix (hit) vs compare | 4.8 | 4.1 | **0.85x** | 0.85-0.85x |
| trim_prefix (miss) vs compare | 5.1 | 4.5 | **0.88x** | 0.85-0.88x |
| trim_suffix (hit) vs compare | 4.8 | 4.1 | **0.85x** | 0.85-0.86x |
| trim_suffix (miss) vs compare | 5.1 | 4.7 | **0.92x** | 0.90-0.94x |
| lines vs string_view loop | 8.0 | 7.3 | **0.91x** | 0.91-0.94x |
| split vs string_view split | 8.3 | 8.0 | **0.96x** | 0.93-0.98x |
| split_strs vs vector<string> | 16.9 | 17.2 | 1.02x | 1.02-1.03x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 14.0 | 16.2 | 1.16x | 1.15-1.17x |
| fields vs string_view loop | 6.3 | 8.0 | 1.27x | 1.25-1.29x |
| replace_all (shrink) vs find/append | 18.9 | 25.4 | 1.34x | 1.34-1.35x |
| intern vs std::unordered_set | 17.1 | 23.3 | 1.36x | 1.31-1.37x |
| replace_all (grow) vs find/append | 16.2 | 28.0 | 1.73x | 1.73-1.74x |
| trim_left vs string_view trim | 3.8 | 8.9 | 2.34x | 2.33-2.34x |
| trim_left vs string_view trim [Str] | 3.8 | 8.9 | 2.34x | 2.33-2.34x |
| replace_first vs find/replace | 6.4 | 15.1 | 2.36x | 2.28-2.42x |
| split_strs intern vs unordered_set | 43.2 | 105.9 | 2.45x | 2.45-2.47x |
| join vs reserve+append | 2.4 | 6.4 | 2.67x | 2.60-2.67x |
| trim_right vs string_view trim | 3.2 | 9.2 | 2.87x | 2.87-2.94x |
| trim_right vs string_view trim [Str] | 3.2 | 9.2 | 2.87x | 2.87-2.94x |
| count vs find loop | 6.4 | 18.6 | 2.91x | 2.89-2.97x |
| slice_trim vs string_view trim | 5.4 | 16.2 | 3.00x | 3.00-3.02x |
| trim vs string_view trim | 5.4 | 16.2 | 3.00x | 2.98-3.02x |
| trim vs string_view trim [Str] | 5.4 | 16.2 | 3.00x | 3.00-3.00x |
| intern_slice vs unordered_set | 10.8 | 35.9 | 3.32x | 3.23-3.39x |
