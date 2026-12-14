# mystr::Str vs std::string - MSVC, native Windows, C++23

Date 2026-12-14 03:30. MSVC (cl.exe) Release, C++23, native Windows, x64. 50,000 calls per row. Desktop on mains power, High performance plan. Runs made one at a time, nothing else timing.
Runs made 2026-12-14 03:27:38 to 2026-12-14 03:30:30. Library and harness commit 7a41b92 (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all 5 runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| read file vs std::string | 114,830.0 | 115,025.0 | 1.00x | 0.99-1.00x |
| write file vs std::string | 5,748,195.0 | 5,747,975.0 | 1.00x | 0.99-1.01x |
| sub vs string_view::substr | 2.8 | 3.2 | 1.14x | 0.93-1.23x |
| to_i64 vs from_chars [Str] | 10.9 | 13.2 | 1.21x | 1.21-1.25x |
| sub vs string_view::substr [Str] | 2.6 | 3.2 | 1.23x | 0.97-1.28x |
| to_u64 vs from_chars [Str] | 9.8 | 12.5 | 1.28x | 1.27-1.30x |
| to_i64 vs from_chars | 9.9 | 13.3 | 1.34x | 1.08-1.34x |
| sort_by (custom cmp) vs std::sort(cmp) | 497.6 | 692.0 | 1.39x | 1.34-1.44x |
| slice_to_i64 vs from_chars | 9.2 | 13.0 | 1.41x | 1.13-1.45x |
| slice_to_u64 vs from_chars | 8.7 | 12.5 | 1.44x | 1.42-1.47x |
| to_u64 vs from_chars | 8.5 | 12.5 | 1.47x | 1.44-1.51x |
| find_not_any (hit) vs find_first_not_of | 5.0 | 37.9 | 7.58x | 6.83-8.06x |
| find_not_any (miss) vs find_first_not_of | 37.0 | 55.5 | 1.50x | 1.47-1.54x |
| from_i64 vs to_string | 18.5 | 28.8 | 1.56x | 1.52-1.57x |
| from_u32 vs to_string | 15.0 | 23.9 | 1.59x | 1.55-1.63x |
| builder vs += | 18.8 | 31.6 | 1.68x | 1.68-1.71x |
| rfind_not_any (hit) vs find_last_not_of | 12.3 | 57.7 | 4.69x | 4.57-5.05x |
| rfind_not_any (miss) vs find_last_not_of | 35.2 | 59.1 | 1.68x | 1.64-1.76x |
| builder (reserved) vs += (reserved) | 18.8 | 32.8 | 1.74x | 1.72-1.79x |
| sort_desc vs std::sort greater | 195.9 | 368.3 | 1.88x | 1.81-1.92x |
| from_i32 vs to_string | 11.9 | 22.6 | 1.90x | 1.88-1.93x |
| sort (qsort) vs std::sort | 180.7 | 364.7 | 2.02x | 2.00-2.07x |
| rfind (hit) vs rfind | 15.5 | 36.0 | 2.32x | 2.25-2.40x |
| rfind (miss) vs rfind | 15.2 | 34.6 | 2.28x | 2.26-2.39x |
| sort (mystr_sort) vs std::sort | 159.8 | 365.3 | 2.29x | 2.25-2.29x |
| rfind_char (hit) vs rfind(char) | 12.4 | 28.7 | 2.31x | 2.31-2.37x |
| rfind_char (miss) vs rfind(char) | 12.4 | 28.9 | 2.33x | 2.31-2.35x |
| sort (std::sort+cmp) vs std::sort | 144.1 | 365.9 | 2.54x | 2.49-2.62x |
| eq_cstr vs == const char* | 14.0 | 36.6 | 2.61x | 2.56-2.66x |
| ends_with (hit) vs ends_with | 3.4 | 9.2 | 2.71x | 2.62-2.87x |
| ends_with (miss) vs ends_with | 3.3 | 8.7 | 2.64x | 2.61-2.82x |
| from_slice vs string(string_view) | 6.2 | 16.6 | 2.68x | 2.68-2.84x |
| ends_with (hit) vs ends_with [Str] | 3.2 | 8.9 | 2.78x | 2.31-2.80x |
| ends_with (miss) vs ends_with [Str] | 3.3 | 9.0 | 2.73x | 2.62-2.85x |
| starts_with (hit) vs starts_with | 3.0 | 8.3 | 2.77x | 2.68-2.81x |
| starts_with (miss) vs starts_with | 2.9 | 8.0 | 2.76x | 2.72-2.84x |
| cmp (operator<) vs compare [Str] | 5.8 | 16.5 | 2.84x | 2.83-2.93x |
| starts_with_nocase (hit) vs std::equal | 3.0 | 8.6 | 2.87x | 2.36-3.09x |
| starts_with_nocase (miss) vs std::equal | 3.0 | 8.8 | 2.93x | 2.77-3.10x |
| push_str vs string() | 61.1 | 183.0 | 3.00x | 2.90-3.11x |
| find_from (hit) vs find(pos) | 5.8 | 39.8 | 6.86x | 6.31-7.00x |
| find_from (miss) vs find(pos) | 25.5 | 79.3 | 3.11x | 3.03-3.21x |
| cmp_natural vs digit-run compare | 17.0 | 53.8 | 3.16x | 3.01-3.22x |
| ends_with_nocase (hit) vs std::equal | 3.4 | 10.9 | 3.21x | 3.21-3.30x |
| ends_with_nocase (miss) vs std::equal | 3.4 | 11.1 | 3.26x | 3.09-3.28x |
| find (hit) vs find [Str] | 5.3 | 34.5 | 6.51x | 6.47-6.80x |
| find (miss) vs find [Str] | 22.7 | 73.9 | 3.26x | 3.21-3.31x |
| rfind_any (hit) vs find_last_of | 16.9 | 56.8 | 3.35x | 3.22-3.42x |
| rfind_any (miss) vs find_last_of | 17.5 | 57.3 | 3.27x | 3.19-3.58x |
| rfind_any (hit) vs find_last_of [Str] | 17.1 | 57.0 | 3.33x | 3.17-3.47x |
| rfind_any (miss) vs find_last_of [Str] | 17.9 | 58.9 | 3.29x | 3.23-3.35x |
| find (hit) vs find | 5.8 | 31.1 | 5.36x | 4.93-6.13x |
| find (miss) vs find | 22.8 | 75.3 | 3.30x | 3.22-3.34x |
| find_any (hit) vs find_first_of | 5.4 | 36.5 | 6.76x | 6.55-6.76x |
| find_any (miss) vs find_first_of | 16.1 | 53.2 | 3.30x | 3.24-3.43x |
| eq_nocase vs std::equal | 7.2 | 23.8 | 3.31x | 3.27-3.42x |
| fmt vs snprintf | 39.1 | 129.7 | 3.32x | 3.27-3.32x |
| contains (hit) vs contains | 5.5 | 35.8 | 6.51x | 6.34-6.70x |
| contains (miss) vs contains | 23.0 | 76.8 | 3.34x | 3.25-3.39x |
| cmp vs compare [Str] | 4.9 | 16.6 | 3.39x | 3.39-3.79x |
| find_char (hit) vs find(char) | 5.1 | 17.4 | 3.41x | 3.40-3.53x |
| find_char (miss) vs find(char) | 6.6 | 23.3 | 3.53x | 3.48-3.73x |
| cmp vs compare | 4.8 | 16.7 | 3.48x | 3.44-3.55x |
| cmp_nocase vs lexicographical_compare | 8.3 | 29.5 | 3.55x | 3.55-3.73x |
| hash vs std::hash [Str] | 66.7 | 246.0 | 3.69x | 3.66-3.77x |
| hash vs std::hash | 64.3 | 246.0 | 3.83x | 3.79-3.94x |
| fmt vs std::format | 39.2 | 152.5 | 3.89x | 3.86-4.02x |
| find_nocase (hit) vs std::search | 7.2 | 30.2 | 4.19x | 4.14-4.37x |
| find_nocase (miss) vs std::search | 40.5 | 285.4 | 7.05x | 6.43-7.09x |
| to_i64 vs stoll [Str] | 11.4 | 48.2 | 4.23x | 3.93-5.67x |
| new vs std::string [Str] | 42.9 | 184.6 | 4.30x | 4.13-4.53x |
| new vs std::string | 39.8 | 185.2 | 4.65x | 4.50-4.87x |
| to_i64 vs stoll | 10.4 | 49.3 | 4.74x | 3.80-5.94x |
| to_u64 vs stoull [Str] | 10.5 | 50.4 | 4.80x | 4.44-5.43x |
| eq vs == [Str] | 3.6 | 18.7 | 5.19x | 5.00-5.62x |
| eq vs == | 3.6 | 19.0 | 5.28x | 5.08-5.36x |
| to_double vs from_chars | 17.6 | 123.2 | 7.00x | 6.89-7.09x |
| slice_to_double vs from_chars | 17.1 | 122.4 | 7.16x | 6.96-7.57x |
| to_u64 vs stoull | 8.9 | 64.9 | 7.29x | 5.43-7.74x |
| to_double vs stod | 18.2 | 146.1 | 8.03x | 7.50-8.10x |
| to_upper vs std::transform | 20.9 | 203.1 | 9.72x | 8.64-10.69x |
| to_lower vs std::transform | 20.9 | 207.2 | 9.91x | 9.00-10.80x |
| reverse vs string(rbegin, rend) | 14.6 | 173.6 | 11.89x | 10.22-14.43x |
| substr vs substr | 11.3 | 136.7 | 12.10x | 11.89-12.40x |
| replace_char vs std::replace | 13.8 | 224.6 | 16.28x | 13.14-16.99x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| read file vs std::string | 114,515.0 | 114,850.0 | 1.00x | 1.00-1.01x |
| write file vs std::string | 5,777,620.0 | 5,761,485.0 | 1.00x | 0.99-1.02x |
| ends_with (hit) vs ends_with | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| ends_with (miss) vs ends_with | 1.200 | 1.400 | 1.17x | 1.17-1.33x |
| ends_with (hit) vs ends_with [Str] | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.400 | 1.17x | 1.15-1.17x |
| starts_with_nocase (hit) vs std::equal | 1.100 | 1.400 | 1.27x | 1.25-2.36x |
| starts_with_nocase (miss) vs std::equal | 1.200 | 1.400 | 1.17x | 1.17-1.17x |
| find_not_any (hit) vs find_first_not_of | 3.0 | 6.2 | 2.07x | 1.90-2.17x |
| find_not_any (miss) vs find_first_not_of | 18.9 | 22.9 | 1.21x | 1.18-1.24x |
| to_i64 vs from_chars [Str] | 10.4 | 12.9 | 1.24x | 1.24-1.27x |
| starts_with (hit) vs starts_with | 1.100 | 1.400 | 1.27x | 1.27-1.36x |
| starts_with (miss) vs starts_with | 1.100 | 1.500 | 1.36x | 1.27-1.36x |
| replace_char vs std::replace | 12.7 | 16.3 | 1.28x | 1.23-1.30x |
| to_u64 vs from_chars [Str] | 9.8 | 12.5 | 1.28x | 1.27-1.29x |
| sort_by (custom cmp) vs std::sort(cmp) | 164.2 | 220.7 | 1.34x | 1.32-1.36x |
| new vs std::string [Str] | 5.9 | 8.1 | 1.37x | 1.34-1.42x |
| ends_with_nocase (hit) vs std::equal | 1.300 | 1.800 | 1.38x | 1.38-1.38x |
| ends_with_nocase (miss) vs std::equal | 1.300 | 1.800 | 1.38x | 1.38-1.77x |
| sort_desc vs std::sort greater | 116.9 | 162.6 | 1.39x | 1.37-1.44x |
| to_i64 vs from_chars | 9.6 | 13.3 | 1.39x | 1.34-1.42x |
| slice_to_u64 vs from_chars | 8.7 | 12.2 | 1.40x | 1.37-1.45x |
| sort (qsort) vs std::sort | 112.4 | 160.9 | 1.43x | 1.35-1.53x |
| rfind_not_any (hit) vs find_last_not_of | 2.3 | 6.2 | 2.70x | 2.39-2.70x |
| rfind_not_any (miss) vs find_last_not_of | 16.4 | 23.8 | 1.45x | 1.44-1.46x |
| slice_to_i64 vs from_chars | 9.0 | 13.1 | 1.46x | 1.40-1.49x |
| find_nocase (hit) vs std::search | 6.8 | 14.4 | 2.12x | 2.06-2.12x |
| find_nocase (miss) vs std::search | 12.2 | 17.9 | 1.47x | 1.43-1.48x |
| eq_nocase vs std::equal | 6.4 | 9.5 | 1.48x | 1.48-1.52x |
| to_u64 vs from_chars | 8.1 | 12.2 | 1.51x | 1.49-1.54x |
| from_i64 vs to_string | 18.5 | 28.9 | 1.56x | 1.52-1.57x |
| hash vs std::hash [Str] | 8.5 | 13.3 | 1.56x | 1.24-1.56x |
| cmp (operator<) vs compare [Str] | 4.4 | 7.0 | 1.59x | 1.59-1.62x |
| from_u32 vs to_string | 15.0 | 24.6 | 1.64x | 1.60-2.17x |
| to_upper vs std::transform | 8.0 | 14.4 | 1.80x | 1.77-1.81x |
| cmp_natural vs digit-run compare | 14.7 | 26.7 | 1.82x | 1.82-1.83x |
| find_char (hit) vs find(char) | 4.0 | 7.4 | 1.85x | 1.85-1.90x |
| find_char (miss) vs find(char) | 3.9 | 8.9 | 2.28x | 2.28-2.30x |
| sort (std::sort+cmp) vs std::sort | 87.6 | 161.7 | 1.85x | 1.77-1.88x |
| sort (mystr_sort) vs std::sort | 85.2 | 158.6 | 1.86x | 1.85-1.89x |
| sub vs string_view::substr | 1.500 | 2.8 | 1.87x | 1.67-1.93x |
| from_i32 vs to_string | 12.0 | 22.7 | 1.89x | 1.89-2.05x |
| cmp_nocase vs lexicographical_compare | 7.2 | 13.9 | 1.93x | 1.88-1.99x |
| sub vs string_view::substr [Str] | 1.400 | 2.7 | 1.93x | 1.93-2.08x |
| substr vs substr | 6.2 | 12.1 | 1.95x | 1.92-1.95x |
| find_from (hit) vs find(pos) | 5.4 | 10.6 | 1.96x | 1.95-1.98x |
| find_from (miss) vs find(pos) | 4.8 | 12.3 | 2.56x | 2.43-2.56x |
| push_str vs string() | 6.9 | 13.6 | 1.97x | 1.92-1.97x |
| new vs std::string | 4.1 | 8.1 | 1.98x | 1.98-2.02x |
| hash vs std::hash | 6.3 | 13.1 | 2.08x | 2.06-2.12x |
| to_lower vs std::transform | 7.5 | 16.4 | 2.19x | 2.17-2.22x |
| reverse vs string(rbegin, rend) | 7.0 | 15.4 | 2.20x | 1.85-2.21x |
| cmp vs compare [Str] | 2.7 | 6.9 | 2.56x | 2.43-2.56x |
| cmp vs compare | 2.7 | 7.0 | 2.59x | 2.52-3.77x |
| rfind_char (hit) vs rfind(char) | 3.0 | 7.8 | 2.60x | 2.58-2.60x |
| rfind_char (miss) vs rfind(char) | 2.4 | 10.7 | 4.46x | 4.46-4.65x |
| builder (reserved) vs += (reserved) | 2.4 | 6.7 | 2.79x | 2.72-2.91x |
| from_slice vs string(string_view) | 5.8 | 16.2 | 2.79x | 2.76-2.84x |
| builder vs += | 2.4 | 7.1 | 2.96x | 2.49-2.96x |
| find (hit) vs find [Str] | 4.0 | 12.4 | 3.10x | 3.10-3.10x |
| find (miss) vs find [Str] | 3.4 | 13.8 | 4.06x | 4.06-4.18x |
| find (hit) vs find | 4.1 | 12.8 | 3.12x | 2.95-3.17x |
| find (miss) vs find | 3.4 | 14.1 | 4.15x | 4.15-4.18x |
| fmt vs snprintf | 39.6 | 131.0 | 3.31x | 3.26-3.34x |
| rfind_any (hit) vs find_last_of [Str] | 3.2 | 10.6 | 3.31x | 3.31-3.66x |
| rfind_any (miss) vs find_last_of [Str] | 2.5 | 13.6 | 5.44x | 5.31-5.67x |
| find_any (hit) vs find_first_of | 3.8 | 13.0 | 3.42x | 3.29-3.76x |
| find_any (miss) vs find_first_of | 2.9 | 12.3 | 4.24x | 4.24-4.39x |
| contains (hit) vs contains | 3.7 | 12.9 | 3.49x | 3.42-3.51x |
| contains (miss) vs contains | 3.3 | 14.3 | 4.33x | 4.32-4.44x |
| rfind_any (hit) vs find_last_of | 2.9 | 10.6 | 3.66x | 3.31-3.66x |
| rfind_any (miss) vs find_last_of | 2.4 | 13.1 | 5.48x | 5.36-5.79x |
| rfind (hit) vs rfind | 3.9 | 15.2 | 3.90x | 3.79-4.00x |
| rfind (miss) vs rfind | 3.2 | 14.6 | 4.56x | 4.48-4.56x |
| eq vs == [Str] | 1.900 | 7.9 | 4.16x | 3.86-4.16x |
| to_i64 vs stoll [Str] | 10.5 | 44.7 | 4.26x | 4.26-4.36x |
| eq vs == | 1.800 | 7.7 | 4.28x | 4.26-4.32x |
| eq_cstr vs == const char* | 2.4 | 10.7 | 4.46x | 4.46-4.58x |
| to_u64 vs stoull [Str] | 9.6 | 43.3 | 4.51x | 4.45-4.58x |
| fmt vs std::format | 39.2 | 178.7 | 4.56x | 4.49-4.80x |
| to_i64 vs stoll | 9.6 | 44.7 | 4.66x | 4.66-4.71x |
| to_u64 vs stoull | 8.1 | 42.8 | 5.28x | 5.27-5.34x |
| to_double vs from_chars | 17.2 | 121.0 | 7.03x | 6.98-7.16x |
| slice_to_double vs from_chars | 17.2 | 121.6 | 7.07x | 6.64-7.17x |
| to_double vs stod | 17.2 | 139.3 | 8.10x | 8.06-8.12x |

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | fields vs string_view loop | 15.7 | 14.6 | **0.93x** | 0.93-0.94x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 133.1 | 239.1 | 1.80x | 1.75-1.85x |
| fields vs string_view loop | 71.9 | 143.5 | 2.00x | 1.96-2.02x |
| split_strs vs vector<string> | 129.4 | 314.0 | 2.43x | 2.37-2.44x |
| split_next vs find loop | 74.3 | 190.3 | 2.56x | 2.53-2.58x |
| rcut (hit) vs rfind + views | 12.5 | 36.5 | 2.92x | 2.86-3.08x |
| rcut (miss) vs rfind + views | 13.0 | 35.1 | 2.70x | 2.58-2.70x |
| split_strs intern vs unordered_set | 449.6 | 1,365.9 | 3.04x | 3.01-3.07x |
| replace_all (shrink) vs find/append | 313.9 | 967.8 | 3.08x | 2.99-3.14x |
| trim_prefix (hit) vs compare | 3.0 | 10.4 | 3.47x | 3.23-3.71x |
| trim_prefix (miss) vs compare | 2.9 | 10.8 | 3.72x | 3.66-3.86x |
| lines vs string_view loop | 46.4 | 171.9 | 3.70x | 3.64-3.75x |
| split vs string_view split | 51.3 | 201.5 | 3.93x | 3.89-3.99x |
| trim_suffix (hit) vs compare | 3.2 | 13.7 | 4.28x | 4.15-4.69x |
| trim_suffix (miss) vs compare | 3.1 | 13.7 | 4.42x | 2.96-4.68x |
| cut (hit) vs find + views | 5.8 | 30.0 | 5.17x | 4.16-5.30x |
| cut (miss) vs find + views | 7.1 | 31.0 | 4.37x | 4.30-4.54x |
| join vs reserve+append | 12.8 | 59.6 | 4.66x | 4.59-4.74x |
| replace_all (grow) vs find/append | 40.2 | 218.4 | 5.43x | 4.68-5.54x |
| intern_slice vs unordered_set | 17.2 | 96.4 | 5.60x | 5.56-5.70x |
| trim_chars vs find_first/last_not_of | 11.8 | 76.5 | 6.48x | 6.42-6.55x |
| replace_first vs find/replace | 22.0 | 194.4 | 8.84x | 7.27-9.05x |
| count vs find loop | 44.8 | 533.7 | 11.91x | 11.80-12.06x |
| trim vs string_view trim [Str] | 6.6 | 91.4 | 13.85x | 13.56-13.85x |
| trim vs string_view trim | 6.6 | 91.7 | 13.89x | 13.03-15.39x |
| trim_left vs string_view trim [Str] | 4.1 | 57.0 | 13.90x | 11.98-13.90x |
| trim_right vs string_view trim [Str] | 5.2 | 76.2 | 14.65x | 12.84-14.65x |
| trim_right vs string_view trim | 4.8 | 70.5 | 14.69x | 13.37-14.69x |
| trim_left vs string_view trim | 4.3 | 63.8 | 14.84x | 12.40-14.84x |
| slice_trim vs string_view trim | 5.8 | 97.7 | 16.84x | 16.02-17.81x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 15.7 | 14.6 | **0.93x** | 0.93-0.94x |
| split vs string_view split | 22.7 | 25.4 | 1.12x | 1.10-1.12x |
| replace_all (shrink) vs find/append | 43.8 | 49.5 | 1.13x | 1.11-1.15x |
| intern vs std::unordered_set | 31.7 | 45.0 | 1.42x | 1.40-1.44x |
| split_strs vs vector<string> | 33.6 | 48.4 | 1.44x | 1.44-1.45x |
| replace_all (grow) vs find/append | 35.7 | 52.6 | 1.47x | 1.45-1.48x |
| lines vs string_view loop | 11.6 | 19.8 | 1.71x | 1.69-1.75x |
| replace_first vs find/replace | 11.5 | 20.5 | 1.78x | 1.77-1.80x |
| split_next vs find loop | 12.8 | 22.8 | 1.78x | 1.78-1.81x |
| trim_chars vs find_first/last_not_of | 10.9 | 20.0 | 1.83x | 1.82-1.87x |
| trim_prefix (hit) vs compare | 1.200 | 2.5 | 2.08x | 2.08-2.08x |
| trim_prefix (miss) vs compare | 1.100 | 2.3 | 2.09x | 2.09-2.18x |
| trim_suffix (hit) vs compare | 1.200 | 2.8 | 2.33x | 2.33-2.42x |
| trim_suffix (miss) vs compare | 1.100 | 2.8 | 2.55x | 2.42-2.55x |
| split_strs intern vs unordered_set | 95.8 | 238.2 | 2.49x | 2.35-2.61x |
| cut (hit) vs find + views | 4.5 | 12.0 | 2.67x | 2.67-2.67x |
| cut (miss) vs find + views | 4.6 | 12.5 | 2.72x | 2.68-2.84x |
| count vs find loop | 9.2 | 31.4 | 3.41x | 3.38-3.49x |
| rcut (hit) vs rfind + views | 3.3 | 12.6 | 3.82x | 3.82-4.06x |
| rcut (miss) vs rfind + views | 2.2 | 14.9 | 6.77x | 6.28-6.77x |
| join vs reserve+append | 4.1 | 19.2 | 4.68x | 4.63-4.86x |
| intern_slice vs unordered_set | 17.0 | 97.0 | 5.71x | 5.49-5.77x |
| trim vs string_view trim | 6.2 | 56.0 | 9.03x | 8.85-9.21x |
| trim vs string_view trim [Str] | 6.1 | 56.0 | 9.18x | 9.18-9.29x |
| trim_right vs string_view trim | 2.4 | 26.5 | 11.04x | 10.68-11.52x |
| trim_right vs string_view trim [Str] | 2.3 | 26.0 | 11.30x | 10.83-11.43x |
| trim_left vs string_view trim | 2.1 | 24.4 | 11.62x | 11.57-12.29x |
| trim_left vs string_view trim [Str] | 2.1 | 24.4 | 11.62x | 11.57-12.20x |
| slice_trim vs string_view trim | 3.9 | 55.9 | 14.33x | 13.97-14.71x |
