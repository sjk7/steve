# mystr::Str vs std::string - clang-cl, native Windows, C++23

Date 2026-12-14 03:34. clang-cl Release, C++23, native Windows, x64. 50,000 calls per row. Desktop on mains power, High performance plan. Runs made one at a time, nothing else timing.
Runs made 2026-12-14 03:31:16 to 2026-12-14 03:34:09. Library and harness commit 5671aee (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all 5 runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_nocase (hit) vs std::search | 7.3 | 6.6 | **0.90x** | 0.88-0.93x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| read file vs std::string | 114,455.0 | 114,785.0 | 1.00x | 1.00-1.00x |
| to_u64 vs from_chars | 9.2 | 9.2 | 1.00x | 0.98-1.02x |
| to_u64 vs from_chars [Str] | 9.0 | 9.0 | 1.00x | 1.00-1.01x |
| write file vs std::string | 5,759,430.0 | 5,769,360.0 | 1.00x | 1.00-1.02x |
| to_i64 vs from_chars | 9.6 | 9.9 | 1.03x | 1.03-1.04x |
| to_i64 vs from_chars [Str] | 9.4 | 9.9 | 1.05x | 1.03-1.05x |
| slice_to_u64 vs from_chars | 8.5 | 9.0 | 1.06x | 1.06-1.07x |
| slice_to_i64 vs from_chars | 9.2 | 9.9 | 1.08x | 1.02-1.08x |
| sort_by (custom cmp) vs std::sort(cmp) | 491.5 | 610.9 | 1.24x | 1.19-1.31x |
| builder vs += | 24.7 | 30.8 | 1.25x | 1.24-1.49x |
| builder (reserved) vs += (reserved) | 24.0 | 31.3 | 1.30x | 1.22-1.36x |
| from_u32 vs to_string | 12.4 | 17.3 | 1.40x | 1.35-1.47x |
| sub vs string_view::substr | 2.4 | 3.4 | 1.42x | 0.93-1.50x |
| sub vs string_view::substr [Str] | 2.3 | 3.4 | 1.48x | 1.25-1.50x |
| from_i32 vs to_string | 11.4 | 18.0 | 1.58x | 1.53-1.61x |
| from_i64 vs to_string | 13.2 | 21.8 | 1.65x | 1.49-1.69x |
| sort (qsort) vs std::sort | 194.3 | 336.0 | 1.73x | 1.69-1.79x |
| find_from (hit) vs find(pos) | 5.2 | 38.4 | 7.38x | 5.63-7.44x |
| find_from (miss) vs find(pos) | 41.1 | 74.3 | 1.81x | 1.78-1.83x |
| find (hit) vs find | 5.2 | 30.5 | 5.87x | 5.45-6.27x |
| find (miss) vs find | 38.1 | 74.1 | 1.94x | 1.89-1.95x |
| find (hit) vs find [Str] | 4.9 | 34.4 | 7.02x | 6.59-8.12x |
| find (miss) vs find [Str] | 38.1 | 73.9 | 1.94x | 1.91-1.98x |
| contains (hit) vs contains | 5.4 | 35.3 | 6.54x | 6.33-6.66x |
| contains (miss) vs contains | 38.4 | 76.0 | 1.98x | 1.93-2.06x |
| sort_desc vs std::sort greater | 168.9 | 346.9 | 2.05x | 1.91-2.15x |
| find_not_any (hit) vs find_first_not_of | 4.3 | 39.0 | 9.07x | 7.07-9.07x |
| find_not_any (miss) vs find_first_not_of | 26.8 | 55.3 | 2.06x | 2.03-2.27x |
| sort (mystr_sort) vs std::sort | 162.1 | 337.3 | 2.08x | 2.03-2.15x |
| rfind_char (hit) vs rfind(char) | 11.6 | 25.4 | 2.19x | 2.14-2.28x |
| rfind_char (miss) vs rfind(char) | 11.3 | 25.1 | 2.22x | 2.17-2.42x |
| rfind_not_any (hit) vs find_last_not_of | 10.0 | 52.7 | 5.27x | 5.15-5.48x |
| rfind_not_any (miss) vs find_last_not_of | 24.5 | 55.6 | 2.27x | 2.21-2.30x |
| sort (std::sort+cmp) vs std::sort | 144.0 | 338.3 | 2.35x | 2.15-2.41x |
| ends_with (hit) vs ends_with [Str] | 3.2 | 7.7 | 2.41x | 2.33-2.50x |
| ends_with (miss) vs ends_with [Str] | 3.1 | 7.6 | 2.45x | 2.19-2.58x |
| starts_with (hit) vs starts_with | 2.8 | 7.5 | 2.68x | 2.05-2.77x |
| starts_with (miss) vs starts_with | 2.9 | 7.1 | 2.45x | 2.37-2.76x |
| eq_cstr vs == const char* | 13.7 | 34.2 | 2.50x | 2.23-2.51x |
| rfind (hit) vs rfind | 13.2 | 34.4 | 2.61x | 2.56-2.95x |
| rfind (miss) vs rfind | 13.4 | 34.0 | 2.54x | 2.51-2.70x |
| ends_with (hit) vs ends_with | 3.0 | 8.4 | 2.80x | 2.67-2.88x |
| ends_with (miss) vs ends_with | 3.0 | 7.8 | 2.60x | 2.53-2.68x |
| cmp_natural vs digit-run compare | 18.7 | 50.9 | 2.72x | 2.68-2.96x |
| find_any (hit) vs find_first_of | 5.8 | 36.4 | 6.28x | 6.14-6.38x |
| find_any (miss) vs find_first_of | 18.6 | 52.5 | 2.82x | 2.77-3.19x |
| push_str vs string() | 57.6 | 176.6 | 3.07x | 2.96-3.21x |
| cmp (operator<) vs compare [Str] | 5.3 | 16.4 | 3.09x | 3.06-3.15x |
| cmp vs compare [Str] | 5.3 | 16.4 | 3.09x | 3.05-3.11x |
| starts_with_nocase (hit) vs std::equal | 3.3 | 10.6 | 3.21x | 3.21-3.36x |
| starts_with_nocase (miss) vs std::equal | 3.1 | 9.6 | 3.10x | 3.10-3.33x |
| cmp vs compare | 5.3 | 16.5 | 3.11x | 3.06-3.19x |
| from_slice vs string(string_view) | 4.1 | 13.4 | 3.27x | 3.16-3.35x |
| find_char (hit) vs find(char) | 5.0 | 17.5 | 3.50x | 2.93-3.50x |
| find_char (miss) vs find(char) | 6.3 | 23.5 | 3.73x | 3.71-3.83x |
| cmp_nocase vs lexicographical_compare | 8.2 | 29.1 | 3.55x | 3.50-4.08x |
| fmt vs snprintf | 35.3 | 125.8 | 3.56x | 3.52-3.57x |
| fmt vs std::format | 35.3 | 126.0 | 3.57x | 3.43-3.72x |
| hash vs std::hash [Str] | 65.7 | 239.3 | 3.64x | 3.34-3.73x |
| rfind_any (hit) vs find_last_of | 14.4 | 54.2 | 3.75x | 3.68-3.88x |
| rfind_any (miss) vs find_last_of | 14.4 | 54.9 | 3.82x | 3.67-3.95x |
| rfind_any (hit) vs find_last_of [Str] | 14.8 | 55.7 | 3.76x | 3.75-3.87x |
| rfind_any (miss) vs find_last_of [Str] | 14.5 | 55.8 | 3.85x | 3.79-3.86x |
| hash vs std::hash | 63.7 | 244.3 | 3.84x | 3.56-3.98x |
| ends_with_nocase (hit) vs std::equal | 3.5 | 16.1 | 4.60x | 4.26-4.69x |
| ends_with_nocase (miss) vs std::equal | 3.6 | 14.2 | 3.94x | 3.91-4.31x |
| to_double vs from_chars | 21.6 | 91.0 | 4.21x | 4.19-4.26x |
| slice_to_double vs from_chars | 21.4 | 90.8 | 4.24x | 4.23-4.27x |
| eq vs == | 4.1 | 18.1 | 4.41x | 4.34-4.70x |
| eq_nocase vs std::equal | 6.3 | 27.9 | 4.43x | 4.43-4.87x |
| new vs std::string | 41.6 | 186.5 | 4.48x | 4.29-4.56x |
| new vs std::string [Str] | 41.0 | 186.2 | 4.54x | 4.43-4.73x |
| to_u64 vs stoull | 9.5 | 45.2 | 4.76x | 4.76-6.47x |
| to_u64 vs stoull [Str] | 9.4 | 45.1 | 4.80x | 4.77-5.52x |
| find_nocase (hit) vs std::search | 6.2 | 29.9 | 4.82x | 4.53-5.00x |
| find_nocase (miss) vs std::search | 30.1 | 181.4 | 6.03x | 5.90-6.12x |
| to_i64 vs stoll [Str] | 9.9 | 48.1 | 4.86x | 4.76-5.46x |
| eq vs == [Str] | 3.8 | 18.6 | 4.89x | 4.64-4.95x |
| to_i64 vs stoll | 9.9 | 51.6 | 5.21x | 4.60-5.39x |
| to_double vs stod | 22.4 | 149.5 | 6.67x | 6.37-6.89x |
| to_upper vs std::transform | 17.5 | 162.5 | 9.29x | 7.98-10.85x |
| reverse vs string(rbegin, rend) | 15.9 | 180.7 | 11.36x | 10.62-11.55x |
| substr vs substr | 11.9 | 139.4 | 11.71x | 10.94-11.93x |
| to_lower vs std::transform | 17.7 | 207.6 | 11.73x | 8.18-12.74x |
| replace_char vs std::replace | 13.2 | 200.4 | 15.18x | 12.75-15.88x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_nocase (hit) vs std::search | 7.3 | 6.6 | **0.90x** | 0.88-0.93x |
| find_nocase (miss) vs std::search | 9.0 | 9.1 | 1.01x | 1.00-1.01x |
| write file vs std::string | 5,802,850.0 | 5,760,605.0 | 0.99x † | 0.99-1.01x |
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| read file vs std::string | 114,735.0 | 114,750.0 | 1.00x | 1.00-1.00x |
| to_u64 vs from_chars [Str] | 9.0 | 9.0 | 1.00x | 1.00-1.01x |
| to_u64 vs from_chars | 8.9 | 9.0 | 1.01x | 1.01-1.01x |
| sort_by (custom cmp) vs std::sort(cmp) | 147.8 | 151.3 | 1.02x | 0.98-1.03x |
| to_i64 vs from_chars | 9.3 | 9.7 | 1.04x | 1.03-1.08x |
| to_i64 vs from_chars [Str] | 9.3 | 9.7 | 1.04x | 1.03-1.08x |
| slice_to_i64 vs from_chars | 9.2 | 9.7 | 1.05x | 1.05-1.10x |
| slice_to_u64 vs from_chars | 8.5 | 9.3 | 1.09x | 1.06-1.09x |
| sort (qsort) vs std::sort | 106.0 | 124.5 | 1.17x | 1.15-1.20x |
| ends_with (hit) vs ends_with | 1.100 | 1.300 | 1.18x | 1.18-1.18x |
| ends_with (miss) vs ends_with | 1.100 | 1.300 | 1.18x | 1.06-1.18x |
| ends_with (hit) vs ends_with [Str] | 1.100 | 1.300 | 1.18x | 1.08-1.18x |
| ends_with (miss) vs ends_with [Str] | 1.100 | 1.300 | 1.18x | 1.08-1.18x |
| cmp_nocase vs lexicographical_compare | 7.0 | 8.4 | 1.20x | 1.20-1.22x |
| cmp_natural vs digit-run compare | 16.5 | 20.0 | 1.21x | 1.20-1.24x |
| reverse vs string(rbegin, rend) | 8.2 | 10.3 | 1.26x | 1.01-1.30x |
| starts_with (hit) vs starts_with | 1.000 | 1.300 | 1.30x | 1.18-1.30x |
| starts_with (miss) vs starts_with | 1.000 | 1.300 | 1.30x | 1.30-1.30x |
| starts_with_nocase (hit) vs std::equal | 1.200 | 1.600 | 1.33x | 1.33-1.42x |
| starts_with_nocase (miss) vs std::equal | 1.200 | 1.600 | 1.33x | 1.31-1.62x |
| eq_nocase vs std::equal | 4.8 | 6.7 | 1.40x | 1.38-1.40x |
| to_lower vs std::transform | 6.3 | 9.0 | 1.43x | 1.37-1.54x |
| replace_char vs std::replace | 7.6 | 11.1 | 1.46x | 1.44-1.48x |
| from_u32 vs to_string | 11.9 | 17.7 | 1.49x | 1.35-1.49x |
| to_upper vs std::transform | 6.1 | 9.1 | 1.49x | 1.43-1.49x |
| from_i32 vs to_string | 11.0 | 17.7 | 1.61x | 1.52-1.61x |
| push_str vs string() | 6.7 | 10.8 | 1.61x | 1.61-1.63x |
| sort (mystr_sort) vs std::sort | 76.6 | 123.4 | 1.61x | 1.60-1.64x |
| sort_desc vs std::sort greater | 79.3 | 128.5 | 1.62x | 1.59-1.64x |
| from_i64 vs to_string | 13.2 | 21.8 | 1.65x | 1.61-1.69x |
| substr vs substr | 5.9 | 9.8 | 1.66x | 1.66-1.74x |
| find_char (hit) vs find(char) | 4.2 | 7.1 | 1.69x | 1.69-1.74x |
| find_char (miss) vs find(char) | 4.1 | 8.2 | 2.00x | 2.00-2.00x |
| ends_with_nocase (hit) vs std::equal | 1.400 | 2.4 | 1.71x | 1.60-1.71x |
| ends_with_nocase (miss) vs std::equal | 1.400 | 2.4 | 1.71x | 1.56-1.71x |
| new vs std::string [Str] | 3.8 | 6.5 | 1.71x | 1.70-1.80x |
| new vs std::string | 3.7 | 6.4 | 1.73x | 1.70-1.81x |
| hash vs std::hash [Str] | 6.1 | 10.7 | 1.75x | 1.72-1.80x |
| find_any (hit) vs find_first_of | 3.0 | 5.4 | 1.80x | 1.73-1.81x |
| find_any (miss) vs find_first_of | 2.1 | 6.7 | 3.19x | 3.19-3.23x |
| sort (std::sort+cmp) vs std::sort | 67.9 | 124.5 | 1.83x | 1.80-1.87x |
| hash vs std::hash | 5.7 | 10.9 | 1.91x | 1.87-1.96x |
| rfind_any (hit) vs find_last_of [Str] | 2.9 | 5.8 | 2.00x | 2.00-2.07x |
| rfind_any (miss) vs find_last_of [Str] | 2.0 | 7.0 | 3.50x | 3.33-3.52x |
| rfind_char (hit) vs rfind(char) | 3.4 | 6.8 | 2.00x | 1.91-2.00x |
| rfind_char (miss) vs rfind(char) | 3.1 | 8.2 | 2.65x | 2.62-2.65x |
| rfind_any (hit) vs find_last_of | 2.8 | 5.7 | 2.04x | 1.97-2.07x |
| rfind_any (miss) vs find_last_of | 2.1 | 7.0 | 3.33x | 3.33-3.62x |
| builder (reserved) vs += (reserved) | 2.3 | 5.0 | 2.17x | 2.17-2.23x |
| builder vs += | 2.3 | 5.1 | 2.22x | 2.17-2.23x |
| find_not_any (hit) vs find_first_not_of | 2.2 | 4.9 | 2.23x | 2.17-2.23x |
| find_not_any (miss) vs find_first_not_of | 6.5 | 23.0 | 3.54x | 3.46-3.55x |
| cmp vs compare | 2.9 | 6.6 | 2.28x | 1.85-2.29x |
| cmp (operator<) vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.20-2.29x |
| cmp vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.21-2.94x |
| find_from (hit) vs find(pos) | 4.6 | 10.6 | 2.30x | 2.22-2.33x |
| find_from (miss) vs find(pos) | 4.0 | 11.8 | 2.95x | 2.95-3.03x |
| sub vs string_view::substr | 1.500 | 3.5 | 2.33x | 2.33-2.83x |
| rfind_not_any (hit) vs find_last_not_of | 2.0 | 5.2 | 2.60x | 2.48-2.62x |
| rfind_not_any (miss) vs find_last_not_of | 6.0 | 22.8 | 3.80x | 3.77-3.80x |
| sub vs string_view::substr [Str] | 1.200 | 3.5 | 2.92x | 2.40-2.92x |
| eq vs == | 2.1 | 6.4 | 3.05x | 3.00-3.05x |
| eq vs == [Str] | 2.0 | 6.7 | 3.35x | 3.19-4.11x |
| from_slice vs string(string_view) | 3.7 | 12.7 | 3.43x | 3.29-3.43x |
| contains (hit) vs contains | 3.7 | 12.9 | 3.49x | 3.49-3.49x |
| contains (miss) vs contains | 3.0 | 14.3 | 4.77x | 4.59-4.77x |
| fmt vs snprintf | 35.2 | 127.0 | 3.61x | 3.55-3.65x |
| find (hit) vs find | 3.5 | 13.2 | 3.77x | 3.75-3.77x |
| find (miss) vs find | 3.1 | 14.6 | 4.71x | 4.62-4.71x |
| find (hit) vs find [Str] | 3.5 | 13.2 | 3.77x | 3.77-3.81x |
| find (miss) vs find [Str] | 3.1 | 14.6 | 4.71x | 4.56-4.71x |
| fmt vs std::format | 35.3 | 146.6 | 4.15x | 4.12-4.34x |
| to_double vs from_chars | 22.1 | 93.7 | 4.24x | 4.21-4.39x |
| slice_to_double vs from_chars | 21.7 | 93.1 | 4.29x | 4.23-4.38x |
| eq_cstr vs == const char* | 2.2 | 9.7 | 4.41x | 3.78-4.55x |
| to_i64 vs stoll | 9.3 | 44.4 | 4.77x | 4.77-4.78x |
| to_i64 vs stoll [Str] | 9.3 | 44.6 | 4.80x | 4.77-4.86x |
| to_u64 vs stoull | 8.9 | 42.7 | 4.80x | 4.80-4.86x |
| to_u64 vs stoull [Str] | 8.9 | 42.7 | 4.80x | 4.80-4.84x |
| rfind (hit) vs rfind | 2.1 | 12.9 | 6.14x | 5.95-6.14x |
| rfind (miss) vs rfind | 1.500 | 12.5 | 8.33x | 7.81-8.53x |
| to_double vs stod | 21.6 | 139.5 | 6.46x | 6.35-6.50x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 131.0 | 231.2 | 1.76x | 1.66-1.82x |
| split_next vs find loop | 90.8 | 177.4 | 1.95x | 1.88-2.04x |
| fields vs string_view loop | 61.1 | 141.6 | 2.32x | 2.28-2.33x |
| split_strs vs vector<string> | 114.1 | 271.4 | 2.38x | 2.30-2.42x |
| replace_all (shrink) vs find/append | 276.9 | 725.8 | 2.62x | 2.57-2.71x |
| rcut (hit) vs rfind + views | 11.9 | 33.8 | 2.84x | 2.79-2.88x |
| rcut (miss) vs rfind + views | 10.8 | 33.1 | 3.06x | 3.03-3.14x |
| lines vs string_view loop | 52.9 | 151.2 | 2.86x | 2.84-3.19x |
| split_strs intern vs unordered_set | 349.0 | 1,306.4 | 3.74x | 3.74-3.93x |
| trim_prefix (hit) vs compare | 3.3 | 13.2 | 4.00x | 3.00-4.22x |
| trim_prefix (miss) vs compare | 2.9 | 12.0 | 4.14x | 2.82-4.17x |
| trim_suffix (hit) vs compare | 3.2 | 13.3 | 4.16x | 3.20-4.33x |
| trim_suffix (miss) vs compare | 3.3 | 13.8 | 4.18x | 3.02-4.31x |
| cut (hit) vs find + views | 6.2 | 26.3 | 4.24x | 3.31-4.55x |
| cut (miss) vs find + views | 6.8 | 30.9 | 4.54x | 4.27-4.61x |
| join vs reserve+append | 12.1 | 53.6 | 4.43x | 4.33-4.79x |
| split vs string_view split | 39.7 | 192.4 | 4.85x | 4.82-4.94x |
| intern_slice vs unordered_set | 16.4 | 88.9 | 5.42x | 5.14-5.55x |
| replace_all (grow) vs find/append | 39.5 | 215.7 | 5.46x | 4.53-5.60x |
| replace_first vs find/replace | 23.9 | 179.5 | 7.51x | 6.02-7.75x |
| count vs find loop | 67.9 | 558.0 | 8.22x | 8.01-8.30x |
| trim_chars vs find_first/last_not_of | 7.4 | 75.5 | 10.20x | 9.93-10.31x |
| trim_left vs string_view trim | 4.5 | 54.6 | 12.13x | 11.29-12.88x |
| trim_right vs string_view trim [Str] | 5.4 | 65.6 | 12.15x | 11.44-12.65x |
| trim_left vs string_view trim [Str] | 4.7 | 58.4 | 12.43x | 11.58-12.44x |
| trim_right vs string_view trim | 5.3 | 65.9 | 12.43x | 11.84-12.75x |
| trim vs string_view trim | 6.6 | 88.1 | 13.35x | 12.52-14.06x |
| trim vs string_view trim [Str] | 6.4 | 87.9 | 13.73x | 13.42-13.73x |
| slice_trim vs string_view trim | 6.4 | 90.7 | 14.17x | 13.81-14.17x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 14.2 | 15.4 | 1.08x | 1.03-1.08x |
| intern vs std::unordered_set | 27.6 | 33.5 | 1.21x | 1.18-1.22x |
| replace_first vs find/replace | 12.3 | 15.6 | 1.27x | 1.27-1.30x |
| split_strs vs vector<string> | 27.4 | 39.7 | 1.45x | 1.42-1.45x |
| lines vs string_view loop | 11.2 | 17.5 | 1.56x | 1.54-1.57x |
| split_next vs find loop | 13.1 | 20.7 | 1.58x | 1.53-1.58x |
| replace_all (grow) vs find/append | 22.3 | 39.3 | 1.76x | 1.76-1.79x |
| replace_all (shrink) vs find/append | 19.3 | 37.1 | 1.92x | 1.92-1.95x |
| trim_chars vs find_first/last_not_of | 6.1 | 12.1 | 1.98x | 1.98-2.00x |
| split vs string_view split | 11.0 | 24.2 | 2.20x | 2.17-2.20x |
| cut (hit) vs find + views | 4.7 | 11.1 | 2.36x | 2.33-2.36x |
| cut (miss) vs find + views | 4.9 | 11.8 | 2.41x | 2.41-2.41x |
| trim_prefix (hit) vs compare | 1.100 | 3.0 | 2.73x | 2.31-2.73x |
| trim_prefix (miss) vs compare | 1.100 | 2.6 | 2.36x | 2.33-2.45x |
| trim_suffix (hit) vs compare | 1.100 | 2.9 | 2.64x | 2.50-2.64x |
| trim_suffix (miss) vs compare | 1.100 | 2.9 | 2.64x | 2.42-2.64x |
| rcut (hit) vs rfind + views | 3.8 | 11.3 | 2.97x | 2.97-3.09x |
| rcut (miss) vs rfind + views | 2.0 | 12.3 | 6.15x | 5.77-6.15x |
| split_strs intern vs unordered_set | 72.6 | 223.1 | 3.07x | 2.94-3.13x |
| count vs find loop | 9.3 | 30.7 | 3.30x | 3.20-3.30x |
| join vs reserve+append | 2.9 | 14.8 | 5.10x | 5.10-5.28x |
| intern_slice vs unordered_set | 16.2 | 89.0 | 5.49x | 5.40-5.49x |
| trim_left vs string_view trim [Str] | 3.2 | 26.1 | 8.16x | 8.16-8.45x |
| trim_left vs string_view trim | 3.1 | 26.1 | 8.42x | 8.42-8.45x |
| trim_right vs string_view trim | 2.7 | 25.2 | 9.33x | 9.00-9.69x |
| slice_trim vs string_view trim | 5.7 | 53.5 | 9.39x | 9.37-9.67x |
| trim vs string_view trim | 5.9 | 55.6 | 9.42x | 6.86-9.59x |
| trim vs string_view trim [Str] | 5.6 | 53.7 | 9.59x | 9.37-9.84x |
| trim_right vs string_view trim [Str] | 2.6 | 25.2 | 9.69x | 9.25-9.69x |
