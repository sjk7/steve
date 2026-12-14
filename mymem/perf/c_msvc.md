# mystr C API vs std::string - MSVC, native Windows, C++23

Date 2026-12-14 04:19. MSVC (cl.exe) Release, C++23, native Windows, x64. 50,000 calls per row. Pinned to core 4, the other benches running at the same time on their own cores. Desktop on mains power, High performance plan.
Runs made 2026-12-14 04:17:47 to 2026-12-14 04:19:10. Library and harness commit a048ee0 (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| sub vs string_view::substr | 4.4 | 3.5 | 0.80x † | 0.71-1.10x |
| sub vs string_view::substr [Str] | 3.8 | 3.5 | 0.92x † | 0.81-1.14x |
| read file vs std::string | 142,510.0 | 139,100.0 | 0.98x † | 0.88-1.00x |
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| write file vs std::string | 2,379,415.0 | 2,386,635.0 | 1.00x | 0.92-1.08x |
| to_i64 vs from_chars [Str] | 10.1 | 13.3 | 1.32x | 1.29-1.32x |
| to_i64 vs from_chars | 9.9 | 13.7 | 1.38x | 1.17-1.38x |
| to_u64 vs from_chars [Str] | 9.2 | 12.9 | 1.40x | 1.39-1.68x |
| slice_to_i64 vs from_chars | 9.2 | 13.3 | 1.45x | 1.43-1.47x |
| sort_by (custom cmp) vs std::sort(cmp) | 537.3 | 791.9 | 1.47x | 1.41-1.50x |
| to_u64 vs from_chars | 8.7 | 12.9 | 1.48x | 1.47-1.60x |
| from_i64 vs to_string | 19.3 | 28.9 | 1.50x | 1.42-1.52x |
| find_not_any (hit) vs find_first_not_of | 6.2 | 42.7 | 6.89x | 6.17-7.57x |
| find_not_any (miss) vs find_first_not_of | 38.1 | 58.6 | 1.54x | 1.19-1.66x |
| from_u32 vs to_string | 15.5 | 24.8 | 1.60x | 1.59-1.60x |
| builder (reserved) vs += (reserved) | 23.1 | 38.0 | 1.65x | 1.54-1.73x |
| slice_to_u64 vs from_chars | 8.0 | 13.3 | 1.66x | 1.27-1.93x |
| builder vs += | 22.3 | 39.0 | 1.75x | 1.62-1.77x |
| rfind_not_any (hit) vs find_last_not_of | 12.5 | 58.9 | 4.71x | 4.54-5.02x |
| rfind_not_any (miss) vs find_last_not_of | 34.9 | 62.6 | 1.79x | 1.72-2.29x |
| from_i32 vs to_string | 12.3 | 23.4 | 1.90x | 1.89-1.91x |
| sort_desc vs std::sort greater | 231.3 | 447.0 | 1.93x | 1.81-2.02x |
| sort (qsort) vs std::sort | 204.8 | 410.5 | 2.00x | 1.87-2.19x |
| eq_cstr vs == const char* | 23.6 | 49.0 | 2.08x | 1.66-2.48x |
| from_slice vs string(string_view) | 10.2 | 22.4 | 2.20x | 2.12-2.91x |
| ends_with (hit) vs ends_with [Str] | 4.3 | 10.6 | 2.47x | 1.84-2.76x |
| ends_with (miss) vs ends_with [Str] | 3.5 | 9.2 | 2.63x | 2.55-2.67x |
| sort (mystr_sort) vs std::sort | 172.2 | 437.6 | 2.54x | 2.22-2.57x |
| rfind (hit) vs rfind | 16.0 | 41.1 | 2.57x | 2.29-2.80x |
| rfind (miss) vs rfind | 15.6 | 41.1 | 2.63x | 2.41-2.76x |
| starts_with_nocase (hit) vs std::equal | 4.2 | 15.6 | 3.71x | 2.42-3.71x |
| starts_with_nocase (miss) vs std::equal | 3.7 | 9.8 | 2.65x | 2.25-3.64x |
| starts_with (hit) vs starts_with | 3.5 | 9.5 | 2.71x | 1.90-2.85x |
| starts_with (miss) vs starts_with | 4.3 | 11.5 | 2.67x | 1.70-4.00x |
| rfind_char (hit) vs rfind(char) | 12.9 | 34.8 | 2.70x | 2.34-2.87x |
| rfind_char (miss) vs rfind(char) | 13.0 | 36.0 | 2.77x | 2.40-2.99x |
| ends_with (hit) vs ends_with | 4.1 | 11.1 | 2.71x | 2.38-2.94x |
| ends_with (miss) vs ends_with | 4.0 | 10.9 | 2.73x | 2.46-3.08x |
| sort (std::sort+cmp) vs std::sort | 162.7 | 454.1 | 2.79x | 2.57-3.05x |
| cmp (operator<) vs compare [Str] | 6.8 | 21.2 | 3.12x | 2.41-3.12x |
| ends_with_nocase (hit) vs std::equal | 3.6 | 11.9 | 3.31x | 2.78-3.67x |
| ends_with_nocase (miss) vs std::equal | 3.6 | 11.6 | 3.22x | 3.00-3.58x |
| push_str vs string() | 62.5 | 201.4 | 3.22x | 2.84-3.39x |
| find_from (hit) vs find(pos) | 7.4 | 49.2 | 6.65x | 6.13-9.32x |
| find_from (miss) vs find(pos) | 26.1 | 84.8 | 3.25x | 3.04-3.62x |
| cmp vs compare [Str] | 6.3 | 20.9 | 3.32x | 3.27-4.86x |
| fmt vs snprintf | 40.9 | 136.5 | 3.34x | 3.26-3.40x |
| cmp_natural vs digit-run compare | 19.1 | 64.0 | 3.35x | 3.10-3.44x |
| cmp vs compare | 6.4 | 21.6 | 3.38x | 3.30-4.47x |
| find (hit) vs find [Str] | 7.5 | 43.1 | 5.75x | 5.26-9.40x |
| find (miss) vs find [Str] | 23.6 | 80.6 | 3.42x | 3.20-3.61x |
| rfind_any (hit) vs find_last_of | 17.8 | 61.5 | 3.46x | 3.30-3.94x |
| rfind_any (miss) vs find_last_of | 18.1 | 62.6 | 3.45x | 3.24-4.20x |
| contains (hit) vs contains | 7.9 | 41.9 | 5.30x | 4.55-6.33x |
| contains (miss) vs contains | 23.4 | 81.0 | 3.46x | 3.23-3.93x |
| find (hit) vs find | 7.1 | 40.4 | 5.69x | 5.38-6.07x |
| find (miss) vs find | 23.6 | 81.9 | 3.47x | 3.20-4.06x |
| find_any (hit) vs find_first_of | 6.6 | 42.5 | 6.44x | 5.96-6.74x |
| find_any (miss) vs find_first_of | 16.7 | 59.1 | 3.54x | 3.32-3.92x |
| rfind_any (hit) vs find_last_of [Str] | 17.8 | 63.7 | 3.58x | 3.40-4.11x |
| rfind_any (miss) vs find_last_of [Str] | 18.2 | 71.8 | 3.95x | 3.27-4.31x |
| hash vs std::hash [Str] | 71.0 | 257.7 | 3.63x | 2.97-4.02x |
| hash vs std::hash | 69.2 | 255.8 | 3.70x | 3.40-3.98x |
| find_char (hit) vs find(char) | 7.8 | 34.9 | 4.47x | 3.27-4.59x |
| find_char (miss) vs find(char) | 7.9 | 30.2 | 3.82x | 3.59-3.87x |
| eq_nocase vs std::equal | 7.7 | 30.0 | 3.90x | 3.52-4.45x |
| new vs std::string [Str] | 48.1 | 204.6 | 4.25x | 4.18-4.48x |
| cmp_nocase vs lexicographical_compare | 9.7 | 42.2 | 4.35x | 3.81-4.92x |
| fmt vs std::format | 40.9 | 178.1 | 4.35x | 4.15-4.46x |
| new vs std::string | 44.2 | 197.3 | 4.46x | 3.89-4.81x |
| find_nocase (hit) vs std::search | 8.8 | 39.6 | 4.50x | 4.29-5.55x |
| find_nocase (miss) vs std::search | 36.5 | 297.2 | 8.14x | 7.51-8.25x |
| to_i64 vs stoll [Str] | 10.5 | 47.3 | 4.50x | 4.38-4.50x |
| to_i64 vs stoll | 9.8 | 46.3 | 4.72x | 4.72-4.94x |
| to_u64 vs stoull [Str] | 9.2 | 45.0 | 4.89x | 4.79-4.92x |
| eq vs == | 4.7 | 23.9 | 5.09x | 4.76-6.02x |
| eq vs == [Str] | 4.5 | 23.1 | 5.13x | 3.97-5.97x |
| to_u64 vs stoull | 8.7 | 45.1 | 5.18x | 5.10-5.40x |
| to_double vs from_chars | 18.1 | 121.4 | 6.71x | 6.48-6.84x |
| slice_to_double vs from_chars | 17.8 | 123.3 | 6.93x | 6.88-6.98x |
| to_double vs stod | 17.8 | 144.8 | 8.13x | 8.00-8.13x |
| reverse vs string(rbegin, rend) | 17.9 | 181.2 | 10.12x | 8.07-13.99x |
| to_upper vs std::transform | 22.1 | 236.2 | 10.69x | 9.11-12.34x |
| to_lower vs std::transform | 22.2 | 252.6 | 11.38x | 8.92-11.38x |
| substr vs substr | 13.3 | 159.8 | 12.02x | 10.58-13.32x |
| replace_char vs std::replace | 15.6 | 235.0 | 15.06x | 13.04-15.88x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 2,397,145.0 | 2,346,670.0 | 0.98x † | 0.97-1.02x |
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| read file vs std::string | 135,760.0 | 135,830.0 | 1.00x | 0.89-1.01x |
| shakespeare split only (space) vs find loop | 27,814,500.0 | 29,474,300.0 | 1.06x | 1.05-1.08x |
| ends_with (hit) vs ends_with [Str] | 1.500 | 1.600 | 1.07x | 1.00-1.15x |
| ends_with (miss) vs ends_with [Str] | 1.400 | 1.500 | 1.07x | 1.07-1.15x |
| ends_with (hit) vs ends_with | 1.400 | 1.600 | 1.14x | 1.09-1.23x |
| ends_with (miss) vs ends_with | 1.300 | 1.500 | 1.15x | 1.05-1.25x |
| shakespeare load+split (space) vs std::string [Str] | 27,890,400.0 | 31,714,200.0 | 1.14x | 0.99-1.28x |
| starts_with_nocase (hit) vs std::equal | 1.400 | 1.600 | 1.14x | 1.07-1.21x |
| starts_with_nocase (miss) vs std::equal | 1.300 | 1.500 | 1.15x | 1.14-1.17x |
| shakespeare load+split (space) vs std::string | 28,547,800.0 | 32,941,200.0 | 1.15x | 1.02-1.17x |
| find_not_any (hit) vs find_first_not_of | 3.3 | 6.8 | 2.06x | 1.97-2.21x |
| find_not_any (miss) vs find_first_not_of | 19.7 | 24.1 | 1.22x | 1.21-1.24x |
| starts_with (hit) vs starts_with | 1.700 | 2.3 | 1.35x | 1.21-1.35x |
| starts_with (miss) vs starts_with | 1.300 | 1.700 | 1.31x | 1.04-1.32x |
| to_i64 vs from_chars [Str] | 10.4 | 13.8 | 1.33x | 1.06-1.33x |
| sort_by (custom cmp) vs std::sort(cmp) | 168.0 | 225.8 | 1.34x | 1.31-1.39x |
| sort_desc vs std::sort greater | 129.8 | 173.3 | 1.34x | 1.20-1.41x |
| ends_with_nocase (hit) vs std::equal | 1.400 | 1.900 | 1.36x | 1.18-1.36x |
| ends_with_nocase (miss) vs std::equal | 1.400 | 1.900 | 1.36x | 1.33-1.36x |
| replace_char vs std::replace | 14.3 | 19.6 | 1.37x | 1.03-1.37x |
| to_i64 vs from_chars | 9.9 | 13.6 | 1.37x | 1.08-1.64x |
| sort (qsort) vs std::sort | 120.4 | 166.7 | 1.38x | 1.20-1.49x |
| new vs std::string [Str] | 6.1 | 8.6 | 1.41x | 1.13-1.41x |
| rfind_not_any (hit) vs find_last_not_of | 2.6 | 6.6 | 2.54x | 2.34-2.56x |
| rfind_not_any (miss) vs find_last_not_of | 17.3 | 25.2 | 1.46x | 1.27-1.49x |
| slice_to_i64 vs from_chars | 9.4 | 13.7 | 1.46x | 1.10-1.48x |
| eq_nocase vs std::equal | 6.8 | 10.0 | 1.47x | 1.45-1.48x |
| from_i64 vs to_string | 19.1 | 28.3 | 1.48x | 1.44-1.49x |
| to_u64 vs from_chars [Str] | 9.2 | 14.0 | 1.52x | 0.98-1.52x |
| hash vs std::hash [Str] | 9.2 | 14.1 | 1.53x | 1.53-1.57x |
| to_u64 vs from_chars | 8.6 | 13.8 | 1.60x | 1.19-1.63x |
| cmp (operator<) vs compare [Str] | 4.4 | 7.1 | 1.61x | 0.99-1.61x |
| from_u32 vs to_string | 15.8 | 25.4 | 1.61x | 1.60-1.62x |
| slice_to_u64 vs from_chars | 8.2 | 13.4 | 1.63x | 1.23-1.73x |
| find_char (hit) vs find(char) | 4.6 | 7.7 | 1.67x | 1.58-1.70x |
| find_char (miss) vs find(char) | 4.4 | 9.7 | 2.20x | 1.92-2.26x |
| sub vs string_view::substr | 1.600 | 2.8 | 1.75x | 1.67-1.92x |
| to_upper vs std::transform | 8.8 | 15.7 | 1.78x | 1.49-2.08x |
| find_nocase (hit) vs std::search | 7.3 | 18.2 | 2.49x | 2.28-2.49x |
| find_nocase (miss) vs std::search | 10.4 | 18.6 | 1.79x | 1.77-1.79x |
| substr vs substr | 7.7 | 13.9 | 1.81x | 1.69-1.92x |
| shakespeare split to views (space) vs string_view find loop | 17,131,500.0 | 31,203,000.0 | 1.82x | 1.74-1.90x |
| cmp_natural vs digit-run compare | 14.9 | 27.5 | 1.85x | 1.82-2.05x |
| sort (std::sort+cmp) vs std::sort | 91.2 | 168.7 | 1.85x | 1.79-1.91x |
| from_i32 vs to_string | 12.9 | 24.3 | 1.88x | 1.64-1.91x |
| sort (mystr_sort) vs std::sort | 84.9 | 163.3 | 1.92x | 1.84-2.09x |
| cmp_nocase vs lexicographical_compare | 7.4 | 14.3 | 1.93x | 1.73-1.95x |
| find_from (hit) vs find(pos) | 5.9 | 11.4 | 1.93x | 1.43-2.27x |
| find_from (miss) vs find(pos) | 5.1 | 13.2 | 2.59x | 1.83-2.59x |
| sub vs string_view::substr [Str] | 1.500 | 2.9 | 1.93x | 1.81-1.93x |
| new vs std::string | 4.3 | 8.4 | 1.95x | 1.80-2.05x |
| push_str vs string() | 7.2 | 14.1 | 1.96x | 1.94-1.99x |
| hash vs std::hash | 6.8 | 14.0 | 2.06x | 1.83-2.09x |
| reverse vs string(rbegin, rend) | 6.8 | 15.0 | 2.21x | 2.06-2.22x |
| to_lower vs std::transform | 8.0 | 17.7 | 2.21x | 2.13-2.26x |
| rfind_char (hit) vs rfind(char) | 3.2 | 7.9 | 2.47x | 2.19-2.47x |
| rfind_char (miss) vs rfind(char) | 2.6 | 9.5 | 3.65x | 2.86-4.00x |
| cmp vs compare [Str] | 2.8 | 7.1 | 2.54x | 1.59-2.54x |
| cmp vs compare | 2.8 | 7.3 | 2.61x | 2.30-2.61x |
| from_slice vs string(string_view) | 6.5 | 17.7 | 2.72x | 2.39-3.38x |
| builder (reserved) vs += (reserved) | 2.4 | 7.0 | 2.92x | 2.80-3.98x |
| builder vs += | 2.5 | 7.3 | 2.92x | 2.23-2.96x |
| shakespeare split only interned vs unordered_set | 57,285,700.0 | 169,059,700.0 | 2.95x | 2.67-3.07x |
| shakespeare load+split interned vs unordered_set | 53,527,700.0 | 158,992,700.0 | 2.97x | 2.65-3.22x |
| find (hit) vs find | 4.3 | 13.6 | 3.16x | 3.14-3.26x |
| find (miss) vs find | 3.6 | 15.2 | 4.22x | 3.47-4.29x |
| rfind_any (hit) vs find_last_of [Str] | 4.6 | 14.9 | 3.24x | 3.24-3.34x |
| rfind_any (miss) vs find_last_of [Str] | 2.7 | 13.5 | 5.00x | 4.52-5.50x |
| find (hit) vs find [Str] | 4.1 | 13.5 | 3.29x | 3.21-3.31x |
| find (miss) vs find [Str] | 3.6 | 15.2 | 4.22x | 3.98-4.28x |
| find_any (hit) vs find_first_of | 4.2 | 13.8 | 3.29x | 2.72-3.48x |
| find_any (miss) vs find_first_of | 4.5 | 17.6 | 3.91x | 3.73-4.94x |
| rfind_any (hit) vs find_last_of | 3.3 | 11.2 | 3.34x | 3.02-3.44x |
| rfind_any (miss) vs find_last_of | 2.8 | 13.9 | 5.04x | 4.18-5.15x |
| rfind (hit) vs rfind | 4.1 | 13.9 | 3.39x | 2.84-3.49x |
| rfind (miss) vs rfind | 3.5 | 13.2 | 3.77x | 3.67-3.97x |
| fmt vs snprintf | 40.0 | 135.8 | 3.40x | 3.28-3.41x |
| contains (hit) vs contains | 4.0 | 14.5 | 3.62x | 3.52-3.72x |
| contains (miss) vs contains | 3.6 | 15.9 | 4.42x | 2.88-4.56x |
| eq vs == | 2.1 | 8.0 | 3.81x | 3.48-6.30x |
| eq vs == [Str] | 1.900 | 7.9 | 4.16x | 2.89-4.26x |
| eq_cstr vs == const char* | 2.6 | 11.1 | 4.27x | 3.77-4.58x |
| to_i64 vs stoll [Str] | 10.6 | 48.0 | 4.53x | 4.42-4.53x |
| to_i64 vs stoll | 10.0 | 48.2 | 4.82x | 4.74-5.84x |
| fmt vs std::format | 40.2 | 195.9 | 4.87x | 4.68-5.01x |
| to_u64 vs stoull [Str] | 9.0 | 45.6 | 5.07x | 4.84-5.21x |
| to_u64 vs stoull | 8.9 | 45.5 | 5.11x | 5.02-5.92x |
| to_double vs from_chars | 17.9 | 121.7 | 6.80x | 6.74-6.91x |
| slice_to_double vs from_chars | 18.1 | 124.0 | 6.85x | 6.84-10.84x |
| to_double vs stod | 17.9 | 146.0 | 8.16x | 7.98-8.25x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for


### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | fields vs string_view loop | 16.7 | 15.6 | **0.93x** | 0.60-0.94x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| count (same find loop on mystr) vs find loop | 394.1 | 547.1 | 1.39x | 1.28-1.84x |
| intern vs std::unordered_set | 151.8 | 266.5 | 1.76x | 1.71-1.76x |
| fields vs string_view loop | 75.5 | 150.0 | 1.99x | 1.95-2.04x |
| split_next vs find loop | 78.5 | 193.8 | 2.47x | 2.21-2.88x |
| trim_prefix (hit) vs compare | 5.5 | 13.7 | 2.49x | 2.47-4.52x |
| trim_prefix (miss) vs compare | 3.7 | 13.1 | 3.54x | 3.33-4.69x |
| split_strs vs vector<string> | 128.3 | 347.0 | 2.70x | 2.61-3.22x |
| rcut (hit) vs rfind + views | 13.1 | 42.1 | 3.21x | 2.87-3.29x |
| rcut (miss) vs rfind + views | 13.8 | 41.0 | 2.97x | 2.59-3.39x |
| split_strs intern vs unordered_set | 462.1 | 1,474.2 | 3.19x | 3.13-3.72x |
| replace_all (shrink) vs find/append | 305.9 | 997.4 | 3.26x | 3.23-3.75x |
| trim_suffix (hit) vs compare | 4.3 | 17.1 | 3.98x | 3.98-5.13x |
| trim_suffix (miss) vs compare | 5.0 | 18.0 | 3.60x | 2.41-4.47x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 26.6 | 100.7 | 3.79x | 3.68-4.15x |
| lines vs string_view loop | 47.8 | 184.5 | 3.86x | 3.75-4.11x |
| split vs string_view split | 54.3 | 211.8 | 3.90x | 3.64-3.98x |
| cut (hit) vs find + views | 6.8 | 34.8 | 5.12x | 4.77-5.12x |
| cut (miss) vs find + views | 7.8 | 35.3 | 4.53x | 4.31-4.75x |
| join vs reserve+append | 15.0 | 74.0 | 4.93x | 4.68-7.22x |
| intern_slice vs unordered_set | 17.8 | 98.2 | 5.52x | 5.42-5.62x |
| replace_all (grow) vs find/append | 41.1 | 231.5 | 5.63x | 4.84-6.09x |
| trim_chars vs find_first/last_not_of | 11.8 | 82.0 | 6.95x | 6.60-7.05x |
| replace_first vs find/replace | 22.5 | 205.8 | 9.15x | 7.27-9.71x |
| trim_left vs string_view trim | 7.3 | 72.1 | 9.88x | 9.49-14.55x |
| trim_left vs string_view trim [Str] | 6.2 | 69.6 | 11.23x | 8.38-14.47x |
| trim_right vs string_view trim [Str] | 7.3 | 86.0 | 11.78x | 9.86-13.86x |
| trim_right vs string_view trim | 7.0 | 82.7 | 11.81x | 8.38-14.61x |
| trim vs string_view trim [Str] | 8.2 | 100.0 | 12.20x | 11.06-15.34x |
| count vs find loop | 45.2 | 559.2 | 12.37x | 11.78-14.27x |
| trim vs string_view trim | 6.7 | 103.0 | 15.37x | 14.75-17.45x |
| slice_trim vs string_view trim | 6.3 | 102.6 | 16.29x | 11.83-16.62x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 16.7 | 15.6 | **0.93x** | 0.60-0.94x |
| split vs string_view split | 24.1 | 25.7 | 1.07x | 1.03-1.09x |
| count (same find loop on mystr) vs find loop | 25.5 | 31.1 | 1.22x | 1.18-1.41x |
| replace_all (shrink) vs find/append | 43.5 | 54.3 | 1.25x | 0.89-1.31x |
| intern vs std::unordered_set | 32.2 | 46.1 | 1.43x | 1.41-1.50x |
| replace_all (grow) vs find/append | 37.1 | 54.9 | 1.48x | 1.26-1.48x |
| split_strs vs vector<string> | 34.5 | 53.3 | 1.54x | 1.48-1.67x |
| split_next vs find loop | 13.8 | 22.0 | 1.59x | 1.53-1.61x |
| lines vs string_view loop | 12.6 | 20.6 | 1.63x | 1.63-1.70x |
| replace_first vs find/replace | 12.1 | 21.8 | 1.80x | 1.67-1.86x |
| trim_chars vs find_first/last_not_of | 11.7 | 21.2 | 1.81x | 1.51-2.09x |
| trim_prefix (hit) vs compare | 1.600 | 2.9 | 1.81x | 1.76-1.93x |
| trim_prefix (miss) vs compare | 1.400 | 2.7 | 1.93x | 1.93-2.27x |
| trim_suffix (hit) vs compare | 1.400 | 3.0 | 2.14x | 2.07-2.31x |
| trim_suffix (miss) vs compare | 1.400 | 3.0 | 2.14x | 2.14-2.32x |
| cut (hit) vs find + views | 5.2 | 12.0 | 2.31x | 1.91-2.40x |
| cut (miss) vs find + views | 5.0 | 12.5 | 2.50x | 2.16-2.52x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 26.2 | 60.4 | 2.31x | 1.60-2.89x |
| split_strs intern vs unordered_set | 100.0 | 256.5 | 2.56x | 2.45-2.72x |
| count vs find loop | 9.2 | 30.0 | 3.26x | 3.22-3.31x |
| rcut (hit) vs rfind + views | 4.8 | 18.0 | 3.75x | 3.49-4.17x |
| rcut (miss) vs rfind + views | 4.1 | 15.2 | 3.71x | 3.71-5.19x |
| join vs reserve+append | 4.7 | 25.4 | 5.40x | 5.26-5.71x |
| intern_slice vs unordered_set | 18.0 | 98.6 | 5.48x | 5.39-5.88x |
| trim_right vs string_view trim | 3.0 | 27.2 | 9.07x | 6.57-10.38x |
| trim_left vs string_view trim | 3.5 | 31.9 | 9.11x | 8.18-10.91x |
| trim_left vs string_view trim [Str] | 2.8 | 26.2 | 9.36x | 8.80-10.71x |
| trim_right vs string_view trim [Str] | 2.9 | 27.4 | 9.45x | 7.10-10.38x |
| trim vs string_view trim | 7.7 | 77.8 | 10.10x | 9.37-13.86x |
| trim vs string_view trim [Str] | 4.4 | 59.8 | 13.59x | 8.94-13.93x |
| slice_trim vs string_view trim | 4.3 | 59.3 | 13.79x | 13.18-14.18x |
