# mystr C API vs std::string - MSVC, native Windows, C++23

Date 2026-12-14 04:11. MSVC (cl.exe) Release, C++23, native Windows, x64. 50,000 calls per row. Pinned to core 4, the other bench running at the same time on its own core. Desktop on mains power, High performance plan.
Runs made 2026-12-14 04:10:36 to 2026-12-14 04:11:48. Library and harness commit cba562c (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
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
| read file vs std::string | 134,410.0 | 135,240.0 | 1.01x | 1.00-1.08x |
| write file vs std::string | 2,230,140.0 | 2,265,445.0 | 1.02x | 0.98-1.06x |
| sub vs string_view::substr | 3.1 | 3.3 | 1.06x | 0.71-1.10x |
| sub vs string_view::substr [Str] | 3.1 | 3.3 | 1.06x | 0.77-1.19x |
| from_i64 vs to_string | 19.3 | 27.4 | 1.42x | 1.39-1.46x |
| to_i64 vs from_chars | 9.6 | 14.0 | 1.46x | 1.42-1.48x |
| to_i64 vs from_chars [Str] | 9.7 | 14.3 | 1.47x | 1.42-1.47x |
| slice_to_i64 vs from_chars | 9.3 | 13.9 | 1.49x | 1.49-1.53x |
| sort_by (custom cmp) vs std::sort(cmp) | 521.3 | 774.6 | 1.49x | 1.24-1.49x |
| to_u64 vs from_chars [Str] | 9.2 | 14.0 | 1.52x | 1.40-1.57x |
| rfind_not_any (hit) vs find_last_not_of | 12.4 | 59.6 | 4.81x | 4.55-5.13x |
| rfind_not_any (miss) vs find_last_not_of | 38.6 | 62.0 | 1.61x | 1.55-1.70x |
| from_u32 vs to_string | 15.4 | 24.9 | 1.62x | 1.58-1.63x |
| find_not_any (hit) vs find_first_not_of | 5.6 | 39.2 | 7.00x | 6.75-7.54x |
| find_not_any (miss) vs find_first_not_of | 34.8 | 57.2 | 1.64x | 1.60-1.75x |
| to_u64 vs from_chars | 8.5 | 14.3 | 1.68x | 1.66-1.72x |
| builder vs += | 27.1 | 45.8 | 1.69x | 1.57-2.09x |
| builder (reserved) vs += (reserved) | 27.5 | 48.1 | 1.75x | 1.75-2.06x |
| slice_to_u64 vs from_chars | 7.9 | 14.3 | 1.81x | 1.74-1.88x |
| from_i32 vs to_string | 12.4 | 24.6 | 1.98x | 1.78-2.06x |
| sort_desc vs std::sort greater | 209.8 | 424.2 | 2.02x | 1.86-2.16x |
| sort (qsort) vs std::sort | 186.5 | 380.7 | 2.04x | 1.94-2.11x |
| sort (mystr_sort) vs std::sort | 169.4 | 392.9 | 2.32x | 2.07-2.38x |
| rfind (hit) vs rfind | 16.1 | 38.3 | 2.38x | 2.32-2.45x |
| rfind (miss) vs rfind | 15.5 | 37.9 | 2.45x | 2.32-2.63x |
| sort (std::sort+cmp) vs std::sort | 158.6 | 383.0 | 2.41x | 2.36-2.57x |
| eq_cstr vs == const char* | 16.5 | 41.7 | 2.53x | 2.34-2.61x |
| rfind_char (hit) vs rfind(char) | 12.3 | 33.6 | 2.73x | 2.51-2.77x |
| rfind_char (miss) vs rfind(char) | 12.7 | 33.0 | 2.60x | 2.39-2.77x |
| starts_with (hit) vs starts_with | 3.0 | 8.3 | 2.77x | 2.12-3.94x |
| starts_with (miss) vs starts_with | 3.1 | 8.2 | 2.65x | 2.52-3.84x |
| from_slice vs string(string_view) | 6.5 | 17.5 | 2.69x | 2.10-2.75x |
| starts_with_nocase (hit) vs std::equal | 3.2 | 8.6 | 2.69x | 2.26-3.00x |
| starts_with_nocase (miss) vs std::equal | 3.2 | 9.4 | 2.94x | 2.69-3.06x |
| ends_with (hit) vs ends_with | 3.4 | 9.7 | 2.85x | 2.75-3.72x |
| ends_with (miss) vs ends_with | 3.3 | 9.0 | 2.73x | 2.65-3.62x |
| ends_with (hit) vs ends_with [Str] | 3.5 | 9.7 | 2.77x | 2.75-3.88x |
| ends_with (miss) vs ends_with [Str] | 3.6 | 9.9 | 2.75x | 2.62-3.75x |
| push_str vs string() | 63.0 | 191.5 | 3.04x | 2.99-3.22x |
| ends_with_nocase (hit) vs std::equal | 3.4 | 11.3 | 3.32x | 3.21-3.32x |
| ends_with_nocase (miss) vs std::equal | 3.9 | 11.9 | 3.05x | 3.05-3.31x |
| cmp (operator<) vs compare [Str] | 6.4 | 19.9 | 3.11x | 2.83-3.61x |
| find_from (hit) vs find(pos) | 6.5 | 46.4 | 7.14x | 6.46-7.48x |
| find_from (miss) vs find(pos) | 26.3 | 82.2 | 3.13x | 3.06-3.31x |
| fmt vs snprintf | 42.5 | 132.9 | 3.13x | 2.53-3.13x |
| contains (hit) vs contains | 6.0 | 37.7 | 6.28x | 5.85-9.07x |
| contains (miss) vs contains | 23.5 | 76.1 | 3.24x | 2.77-3.40x |
| eq_nocase vs std::equal | 7.5 | 24.3 | 3.24x | 3.07-3.45x |
| find (hit) vs find | 5.7 | 36.0 | 6.32x | 6.26-6.49x |
| find (miss) vs find | 23.2 | 75.4 | 3.25x | 3.23-3.37x |
| find (hit) vs find [Str] | 5.9 | 37.8 | 6.41x | 5.82-9.00x |
| find (miss) vs find [Str] | 23.2 | 76.8 | 3.31x | 3.21-3.50x |
| cmp_natural vs digit-run compare | 17.8 | 59.2 | 3.33x | 3.11-3.43x |
| rfind_any (hit) vs find_last_of | 17.5 | 60.0 | 3.43x | 3.22-3.73x |
| rfind_any (miss) vs find_last_of | 18.0 | 60.3 | 3.35x | 3.17-3.76x |
| find_char (hit) vs find(char) | 5.9 | 20.5 | 3.47x | 3.40-3.49x |
| find_char (miss) vs find(char) | 7.1 | 27.1 | 3.82x | 3.71-3.94x |
| rfind_any (hit) vs find_last_of [Str] | 17.2 | 60.8 | 3.53x | 3.35-3.84x |
| rfind_any (miss) vs find_last_of [Str] | 17.9 | 63.6 | 3.55x | 3.21-3.78x |
| hash vs std::hash | 69.9 | 249.7 | 3.57x | 3.25-3.78x |
| cmp vs compare | 5.4 | 19.4 | 3.59x | 3.19-4.74x |
| cmp vs compare [Str] | 5.5 | 19.8 | 3.60x | 3.41-4.58x |
| hash vs std::hash [Str] | 71.2 | 256.4 | 3.60x | 3.13-3.68x |
| find_any (hit) vs find_first_of | 6.7 | 42.6 | 6.36x | 6.16-6.87x |
| find_any (miss) vs find_first_of | 16.4 | 59.7 | 3.64x | 3.45-3.85x |
| cmp_nocase vs lexicographical_compare | 8.4 | 32.8 | 3.90x | 3.48-4.18x |
| fmt vs std::format | 43.1 | 171.8 | 3.99x | 3.78-3.99x |
| new vs std::string [Str] | 45.5 | 198.8 | 4.37x | 2.60-4.39x |
| find_nocase (hit) vs std::search | 7.2 | 31.6 | 4.39x | 4.22-4.56x |
| find_nocase (miss) vs std::search | 34.0 | 285.5 | 8.40x | 8.28-8.64x |
| new vs std::string | 42.7 | 195.5 | 4.58x | 3.60-4.88x |
| to_i64 vs stoll | 10.0 | 46.6 | 4.66x | 4.66-7.48x |
| to_u64 vs stoull [Str] | 9.0 | 43.9 | 4.88x | 4.75-4.99x |
| to_i64 vs stoll [Str] | 9.6 | 47.0 | 4.90x | 4.22-4.90x |
| eq vs == | 4.5 | 22.7 | 5.04x | 4.45-6.48x |
| to_u64 vs stoull | 8.8 | 45.3 | 5.15x | 5.15-6.47x |
| eq vs == [Str] | 4.0 | 21.8 | 5.45x | 4.58-6.04x |
| slice_to_double vs from_chars | 18.9 | 121.0 | 6.40x | 6.36-7.07x |
| to_double vs from_chars | 19.0 | 121.8 | 6.41x | 6.18-6.71x |
| to_double vs stod | 18.9 | 144.2 | 7.63x | 7.45-7.81x |
| to_lower vs std::transform | 21.1 | 206.5 | 9.79x | 9.34-11.65x |
| reverse vs string(rbegin, rend) | 16.0 | 172.5 | 10.78x | 9.53-13.51x |
| to_upper vs std::transform | 21.4 | 234.0 | 10.93x | 9.73-11.25x |
| substr vs substr | 12.5 | 153.4 | 12.27x | 11.40-12.46x |
| replace_char vs std::replace | 14.6 | 237.1 | 16.24x | 12.57-17.27x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 2,301,530.0 | 2,252,795.0 | 0.98x † | 0.94-1.04x |
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| read file vs std::string | 134,835.0 | 134,935.0 | 1.00x | 1.00-1.01x |
| ends_with (hit) vs ends_with [Str] | 1.400 | 1.500 | 1.07x | 1.07-1.15x |
| ends_with (miss) vs ends_with [Str] | 1.300 | 1.500 | 1.15x | 1.15-1.15x |
| shakespeare split only (space) vs find loop | 26,262,300.0 | 28,226,800.0 | 1.07x | 1.05-1.09x |
| shakespeare load+split (space) vs std::string | 26,161,600.0 | 29,660,100.0 | 1.13x | 1.07-1.21x |
| shakespeare load+split (space) vs std::string [Str] | 26,147,600.0 | 30,170,300.0 | 1.15x | 1.12-1.17x |
| replace_char vs std::replace | 12.9 | 15.7 | 1.22x | 1.16-1.22x |
| starts_with_nocase (hit) vs std::equal | 1.300 | 1.600 | 1.23x | 1.14-1.25x |
| starts_with_nocase (miss) vs std::equal | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| ends_with (hit) vs ends_with | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| ends_with (miss) vs ends_with | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| starts_with (hit) vs starts_with | 1.100 | 1.400 | 1.27x | 1.23-1.37x |
| starts_with (miss) vs starts_with | 1.100 | 1.500 | 1.36x | 1.25-1.36x |
| ends_with_nocase (hit) vs std::equal | 1.400 | 1.900 | 1.36x | 1.36-1.38x |
| ends_with_nocase (miss) vs std::equal | 1.400 | 1.800 | 1.29x | 1.29-1.43x |
| rfind_not_any (hit) vs find_last_not_of | 2.5 | 6.6 | 2.64x | 2.56-2.85x |
| rfind_not_any (miss) vs find_last_not_of | 19.2 | 25.1 | 1.31x | 1.07-1.31x |
| sort_by (custom cmp) vs std::sort(cmp) | 170.2 | 225.6 | 1.33x | 1.31-1.36x |
| sort_desc vs std::sort greater | 122.4 | 167.2 | 1.37x | 1.36-1.38x |
| new vs std::string [Str] | 6.0 | 8.3 | 1.38x | 1.12-1.50x |
| sort (qsort) vs std::sort | 112.7 | 161.1 | 1.43x | 1.22-1.47x |
| to_i64 vs from_chars | 9.7 | 13.9 | 1.43x | 1.06-1.45x |
| to_i64 vs from_chars [Str] | 9.7 | 13.9 | 1.43x | 1.04-1.45x |
| from_i64 vs to_string | 18.9 | 27.3 | 1.44x | 1.42-1.44x |
| find_not_any (hit) vs find_first_not_of | 3.2 | 6.1 | 1.91x | 1.87-2.06x |
| find_not_any (miss) vs find_first_not_of | 16.4 | 24.0 | 1.46x | 1.02-1.46x |
| eq_nocase vs std::equal | 6.6 | 9.7 | 1.47x | 1.44-1.48x |
| slice_to_i64 vs from_chars | 9.2 | 13.9 | 1.51x | 1.36-1.55x |
| to_u64 vs from_chars [Str] | 9.2 | 14.5 | 1.58x | 1.21-1.60x |
| cmp (operator<) vs compare [Str] | 4.4 | 7.1 | 1.61x | 1.58-1.61x |
| from_u32 vs to_string | 15.1 | 24.8 | 1.64x | 1.58-1.66x |
| hash vs std::hash [Str] | 8.2 | 13.6 | 1.66x | 1.61-1.66x |
| to_u64 vs from_chars | 8.7 | 14.7 | 1.69x | 1.23-1.71x |
| find_nocase (hit) vs std::search | 7.6 | 14.8 | 1.95x | 1.92-2.01x |
| find_nocase (miss) vs std::search | 8.9 | 15.2 | 1.71x | 1.70-1.71x |
| sort (std::sort+cmp) vs std::sort | 91.3 | 161.7 | 1.77x | 1.74-1.80x |
| shakespeare split to views (space) vs string_view find loop | 16,349,600.0 | 29,114,400.0 | 1.78x | 1.74-1.82x |
| to_upper vs std::transform | 8.4 | 15.1 | 1.80x | 1.72-1.82x |
| sort (mystr_sort) vs std::sort | 86.9 | 160.7 | 1.85x | 1.79-1.89x |
| sub vs string_view::substr | 1.500 | 2.8 | 1.87x | 1.60-1.87x |
| find_char (hit) vs find(char) | 4.0 | 7.5 | 1.88x | 1.83-1.90x |
| find_char (miss) vs find(char) | 4.0 | 9.2 | 2.30x | 2.24-2.36x |
| find_from (hit) vs find(pos) | 5.7 | 10.8 | 1.89x | 1.89-1.95x |
| find_from (miss) vs find(pos) | 4.8 | 12.6 | 2.62x | 2.43-2.71x |
| slice_to_u64 vs from_chars | 7.8 | 14.8 | 1.90x | 1.30-1.90x |
| cmp_natural vs digit-run compare | 14.8 | 28.2 | 1.91x | 1.50-1.91x |
| push_str vs string() | 7.4 | 14.3 | 1.93x | 1.86-1.97x |
| sub vs string_view::substr [Str] | 1.400 | 2.7 | 1.93x | 1.72-2.00x |
| from_i32 vs to_string | 12.0 | 23.8 | 1.98x | 1.90-2.13x |
| new vs std::string | 4.0 | 7.9 | 1.98x | 1.79-1.98x |
| substr vs substr | 6.3 | 12.6 | 2.00x | 1.91-2.03x |
| reverse vs string(rbegin, rend) | 6.9 | 13.9 | 2.01x | 1.68-2.04x |
| cmp_nocase vs lexicographical_compare | 7.3 | 15.0 | 2.05x | 1.56-2.34x |
| hash vs std::hash | 6.5 | 13.5 | 2.08x | 1.96-2.14x |
| to_lower vs std::transform | 7.8 | 16.7 | 2.14x | 2.09-2.33x |
| cmp vs compare | 2.8 | 7.1 | 2.54x | 2.54-2.54x |
| cmp vs compare [Str] | 2.8 | 7.1 | 2.54x | 2.37-2.56x |
| rfind_char (hit) vs rfind(char) | 3.1 | 8.0 | 2.58x | 2.28-2.58x |
| rfind_char (miss) vs rfind(char) | 2.4 | 11.0 | 4.58x | 3.31-4.62x |
| from_slice vs string(string_view) | 6.0 | 16.6 | 2.77x | 2.28-2.80x |
| builder (reserved) vs += (reserved) | 2.4 | 6.8 | 2.83x | 2.80-4.03x |
| shakespeare split only interned vs unordered_set | 48,208,900.0 | 138,619,000.0 | 2.88x | 2.71-3.06x |
| builder vs += | 2.4 | 7.1 | 2.96x | 2.96-4.28x |
| shakespeare load+split interned vs unordered_set | 47,475,700.0 | 141,521,000.0 | 2.98x | 2.86-3.20x |
| find (hit) vs find | 4.2 | 12.8 | 3.05x | 2.91-3.12x |
| find (miss) vs find | 3.5 | 14.2 | 4.06x | 3.94-4.18x |
| fmt vs snprintf | 42.6 | 131.5 | 3.09x | 3.07-3.21x |
| find (hit) vs find [Str] | 4.0 | 12.5 | 3.12x | 3.05-3.12x |
| find (miss) vs find [Str] | 3.6 | 14.2 | 3.94x | 3.94-4.09x |
| find_any (hit) vs find_first_of | 4.0 | 13.1 | 3.27x | 2.83-3.38x |
| find_any (miss) vs find_first_of | 2.9 | 12.7 | 4.38x | 3.81-4.48x |
| contains (hit) vs contains | 3.9 | 13.4 | 3.44x | 2.68-3.53x |
| contains (miss) vs contains | 3.4 | 14.5 | 4.26x | 3.45-4.36x |
| rfind_any (hit) vs find_last_of [Str] | 3.3 | 11.4 | 3.45x | 3.00-3.68x |
| rfind_any (miss) vs find_last_of [Str] | 2.7 | 15.4 | 5.70x | 4.51-6.08x |
| rfind_any (hit) vs find_last_of | 3.2 | 11.4 | 3.58x | 2.98-3.88x |
| rfind_any (miss) vs find_last_of | 2.5 | 15.2 | 6.08x | 4.75-8.10x |
| rfind (hit) vs rfind | 3.8 | 15.3 | 4.03x | 3.92-4.13x |
| rfind (miss) vs rfind | 3.3 | 15.0 | 4.55x | 4.29-4.56x |
| eq vs == [Str] | 1.900 | 7.7 | 4.05x | 3.85-4.28x |
| eq vs == | 1.900 | 7.9 | 4.16x | 3.85-4.28x |
| fmt vs std::format | 42.6 | 187.0 | 4.39x | 4.33-4.65x |
| eq_cstr vs == const char* | 2.5 | 11.0 | 4.40x | 3.39-4.58x |
| to_i64 vs stoll [Str] | 9.9 | 46.0 | 4.65x | 4.62-4.86x |
| to_i64 vs stoll | 9.7 | 46.7 | 4.81x | 4.70-5.23x |
| to_u64 vs stoull [Str] | 8.9 | 43.6 | 4.90x | 4.89-6.15x |
| to_u64 vs stoull | 8.3 | 43.9 | 5.29x | 5.18-6.27x |
| slice_to_double vs from_chars | 18.9 | 120.6 | 6.38x | 6.37-6.45x |
| to_double vs from_chars | 19.0 | 122.9 | 6.47x | 5.58-6.61x |
| to_double vs stod | 19.7 | 146.2 | 7.42x | 7.33-8.57x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | fields vs string_view loop | 15.9 | 14.8 | **0.93x** | 0.91-0.94x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 153.4 | 258.2 | 1.68x | 1.65-1.76x |
| fields vs string_view loop | 72.2 | 150.3 | 2.08x | 2.05-2.09x |
| split_strs vs vector<string> | 129.9 | 340.2 | 2.62x | 2.49-2.71x |
| split_next vs find loop | 72.6 | 195.8 | 2.70x | 2.61-3.00x |
| rcut (hit) vs rfind + views | 12.8 | 40.7 | 3.18x | 2.98-3.25x |
| rcut (miss) vs rfind + views | 12.9 | 36.3 | 2.81x | 2.65-3.08x |
| replace_all (shrink) vs find/append | 320.5 | 1,015.1 | 3.17x | 3.03-3.19x |
| split_strs intern vs unordered_set | 427.4 | 1,394.8 | 3.26x | 3.24-3.32x |
| trim_prefix (hit) vs compare | 3.6 | 12.0 | 3.33x | 2.57-3.64x |
| trim_prefix (miss) vs compare | 3.2 | 11.4 | 3.56x | 3.45-3.80x |
| lines vs string_view loop | 48.3 | 174.1 | 3.60x | 3.49-3.67x |
| split vs string_view split | 53.8 | 215.4 | 4.00x | 3.54-4.10x |
| trim_suffix (hit) vs compare | 3.3 | 14.6 | 4.42x | 3.03-4.44x |
| trim_suffix (miss) vs compare | 3.3 | 14.6 | 4.42x | 3.60-4.61x |
| cut (hit) vs find + views | 6.6 | 34.2 | 5.18x | 4.39-5.49x |
| cut (miss) vs find + views | 7.6 | 35.5 | 4.67x | 4.40-4.88x |
| join vs reserve+append | 14.0 | 71.4 | 5.10x | 4.46-5.47x |
| intern_slice vs unordered_set | 17.5 | 97.9 | 5.59x | 5.27-6.28x |
| replace_all (grow) vs find/append | 40.9 | 232.6 | 5.69x | 4.71-5.78x |
| trim_chars vs find_first/last_not_of | 11.8 | 83.1 | 7.04x | 6.72-7.16x |
| replace_first vs find/replace | 21.9 | 203.3 | 9.28x | 7.17-9.46x |
| count vs find loop | 46.2 | 543.1 | 11.76x | 11.59-12.01x |
| trim_left vs string_view trim | 5.0 | 63.8 | 12.76x | 12.48-13.83x |
| trim_left vs string_view trim [Str] | 4.7 | 64.7 | 13.77x | 12.62-14.75x |
| trim_right vs string_view trim | 5.7 | 80.1 | 14.05x | 13.44-16.38x |
| slice_trim vs string_view trim | 6.9 | 97.3 | 14.10x | 13.72-17.25x |
| trim_right vs string_view trim [Str] | 5.3 | 77.1 | 14.55x | 13.83-14.90x |
| trim vs string_view trim | 6.2 | 97.3 | 15.69x | 15.51-19.64x |
| trim vs string_view trim [Str] | 6.1 | 96.7 | 15.85x | 15.38-20.08x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 15.9 | 14.8 | **0.93x** | 0.91-0.94x |
| split vs string_view split | 24.7 | 26.9 | 1.09x | 1.09-1.11x |
| replace_all (shrink) vs find/append | 43.8 | 51.3 | 1.17x | 0.95-1.18x |
| intern vs std::unordered_set | 32.1 | 45.0 | 1.40x | 1.38-1.45x |
| split_strs vs vector<string> | 35.2 | 50.0 | 1.42x | 1.40-1.52x |
| replace_all (grow) vs find/append | 36.8 | 55.6 | 1.51x | 1.48-1.54x |
| lines vs string_view loop | 12.2 | 19.1 | 1.57x | 1.19-1.67x |
| replace_first vs find/replace | 12.0 | 21.0 | 1.75x | 1.57-1.81x |
| trim_chars vs find_first/last_not_of | 11.7 | 20.9 | 1.79x | 1.49-1.90x |
| split_next vs find loop | 12.7 | 23.0 | 1.81x | 1.76-1.86x |
| trim_prefix (hit) vs compare | 1.500 | 2.9 | 1.93x | 1.87-2.58x |
| trim_prefix (miss) vs compare | 1.300 | 2.6 | 2.00x | 1.92-2.69x |
| trim_suffix (hit) vs compare | 1.400 | 3.0 | 2.14x | 2.07-2.33x |
| trim_suffix (miss) vs compare | 1.400 | 2.9 | 2.07x | 2.07-2.55x |
| cut (hit) vs find + views | 4.8 | 12.4 | 2.58x | 2.48-2.58x |
| cut (miss) vs find + views | 4.8 | 13.0 | 2.71x | 2.17-2.71x |
| split_strs intern vs unordered_set | 93.7 | 241.4 | 2.58x | 2.47-2.64x |
| count vs find loop | 10.1 | 33.1 | 3.28x | 2.95-3.44x |
| rcut (hit) vs rfind + views | 3.3 | 12.2 | 3.70x | 3.46-3.81x |
| rcut (miss) vs rfind + views | 2.4 | 14.7 | 6.12x | 5.72-6.12x |
| intern_slice vs unordered_set | 17.3 | 90.9 | 5.25x | 5.14-5.32x |
| join vs reserve+append | 4.1 | 22.6 | 5.51x | 5.46-5.76x |
| slice_trim vs string_view trim | 6.3 | 57.2 | 9.08x | 8.97-9.76x |
| trim_right vs string_view trim | 2.7 | 26.7 | 9.89x | 9.50-11.30x |
| trim_left vs string_view trim | 2.5 | 25.0 | 10.00x | 9.88-10.87x |
| trim_left vs string_view trim [Str] | 2.5 | 25.3 | 10.12x | 9.83-11.62x |
| trim_right vs string_view trim [Str] | 2.6 | 26.6 | 10.23x | 9.50-10.83x |
| trim vs string_view trim | 4.1 | 57.5 | 14.02x | 13.85-14.38x |
| trim vs string_view trim [Str] | 4.0 | 57.3 | 14.32x | 14.00-14.49x |
