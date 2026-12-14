# mystr C API vs std::string - clang-cl, native Windows, C++23

Date 2026-12-14 04:11. clang-cl Release, C++23, native Windows, x64. 50,000 calls per row. Pinned to core 3, the other bench running at the same time on its own core. Desktop on mains power, High performance plan.
Runs made 2026-12-14 04:10:35 to 2026-12-14 04:11:42. Library and harness commit cba562c (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 136,955.0 | 135,840.0 | 0.99x † | 0.97-1.00x |
| write file vs std::string | 2,241,225.0 | 2,221,710.0 | 0.99x † | 0.92-1.03x |
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| to_u64 vs from_chars | 8.5 | 9.2 | 1.08x | 1.06-1.14x |
| to_u64 vs from_chars [Str] | 8.6 | 9.3 | 1.08x | 1.07-1.09x |
| to_i64 vs from_chars [Str] | 9.0 | 10.0 | 1.11x | 1.10-1.18x |
| sub vs string_view::substr | 3.4 | 3.8 | 1.12x | 0.83-1.16x |
| sub vs string_view::substr [Str] | 3.2 | 3.6 | 1.12x | 1.09-1.20x |
| slice_to_u64 vs from_chars | 8.0 | 9.2 | 1.15x | 1.13-1.18x |
| to_i64 vs from_chars | 8.6 | 9.9 | 1.15x | 1.12-1.16x |
| slice_to_i64 vs from_chars | 8.5 | 9.9 | 1.16x | 1.16-1.17x |
| sort_by (custom cmp) vs std::sort(cmp) | 517.7 | 634.9 | 1.23x | 1.20-1.25x |
| builder vs += | 21.9 | 28.2 | 1.29x | 1.28-1.33x |
| builder (reserved) vs += (reserved) | 21.4 | 28.2 | 1.32x | 1.29-1.38x |
| from_u32 vs to_string | 11.8 | 17.6 | 1.49x | 1.45-1.54x |
| from_i32 vs to_string | 11.3 | 18.2 | 1.61x | 1.60-1.69x |
| from_i64 vs to_string | 13.4 | 22.5 | 1.68x | 1.67-1.69x |
| sort (qsort) vs std::sort | 190.8 | 379.4 | 1.99x | 1.66-2.14x |
| find_from (hit) vs find(pos) | 5.9 | 44.2 | 7.49x | 6.75-7.69x |
| find_from (miss) vs find(pos) | 39.4 | 79.6 | 2.02x | 1.98-2.04x |
| find (hit) vs find | 5.9 | 36.3 | 6.15x | 6.05-6.37x |
| find (miss) vs find | 35.5 | 77.4 | 2.18x | 2.14-2.25x |
| sort (mystr_sort) vs std::sort | 172.8 | 376.1 | 2.18x | 1.90-2.20x |
| find_not_any (hit) vs find_first_not_of | 4.4 | 39.4 | 8.95x | 7.75-9.09x |
| find_not_any (miss) vs find_first_not_of | 27.7 | 60.6 | 2.19x | 2.08-2.42x |
| find (hit) vs find [Str] | 5.5 | 36.9 | 6.71x | 6.47-6.90x |
| find (miss) vs find [Str] | 35.7 | 78.7 | 2.20x | 2.12-2.28x |
| sort_desc vs std::sort greater | 176.9 | 394.4 | 2.23x | 2.07-2.25x |
| contains (hit) vs contains | 5.6 | 38.1 | 6.80x | 5.97-9.49x |
| contains (miss) vs contains | 35.1 | 78.9 | 2.25x | 2.14-2.32x |
| rfind_char (hit) vs rfind(char) | 12.1 | 27.6 | 2.28x | 2.20-2.34x |
| rfind_char (miss) vs rfind(char) | 12.0 | 27.5 | 2.29x | 2.26-2.50x |
| eq_cstr vs == const char* | 17.4 | 40.3 | 2.32x | 2.22-2.42x |
| sort (std::sort+cmp) vs std::sort | 153.3 | 369.1 | 2.41x | 2.26-2.43x |
| rfind_not_any (hit) vs find_last_not_of | 10.1 | 63.1 | 6.25x | 4.27-6.25x |
| rfind_not_any (miss) vs find_last_not_of | 25.3 | 61.1 | 2.42x | 1.77-2.47x |
| starts_with (hit) vs starts_with | 3.1 | 7.9 | 2.55x | 1.91-2.55x |
| starts_with (miss) vs starts_with | 2.8 | 7.4 | 2.64x | 2.43-2.86x |
| find_any (hit) vs find_first_of | 7.2 | 42.9 | 5.96x | 5.96-9.53x |
| find_any (miss) vs find_first_of | 28.0 | 71.6 | 2.56x | 2.38-3.01x |
| ends_with (hit) vs ends_with [Str] | 3.6 | 9.4 | 2.61x | 2.61-2.69x |
| ends_with (miss) vs ends_with [Str] | 3.4 | 8.9 | 2.62x | 2.62-2.65x |
| ends_with (hit) vs ends_with | 3.2 | 8.8 | 2.75x | 2.67-3.00x |
| ends_with (miss) vs ends_with | 3.2 | 8.7 | 2.72x | 2.60-2.81x |
| rfind (hit) vs rfind | 13.6 | 37.3 | 2.74x | 2.68-2.87x |
| rfind (miss) vs rfind | 13.1 | 37.0 | 2.82x | 2.69-3.67x |
| cmp vs compare | 6.2 | 18.5 | 2.98x | 2.98-3.18x |
| push_str vs string() | 61.2 | 184.8 | 3.02x | 2.79-3.16x |
| cmp vs compare [Str] | 5.7 | 17.4 | 3.05x | 2.97-3.13x |
| cmp (operator<) vs compare [Str] | 5.8 | 18.1 | 3.12x | 3.04-3.15x |
| from_slice vs string(string_view) | 4.4 | 13.9 | 3.16x | 2.75-3.34x |
| cmp_natural vs digit-run compare | 19.4 | 62.1 | 3.20x | 2.91-3.35x |
| find_char (hit) vs find(char) | 5.8 | 18.6 | 3.21x | 3.12-3.84x |
| find_char (miss) vs find(char) | 6.9 | 26.1 | 3.78x | 3.78-4.09x |
| starts_with_nocase (hit) vs std::equal | 3.5 | 12.0 | 3.43x | 2.54-3.50x |
| starts_with_nocase (miss) vs std::equal | 3.4 | 11.5 | 3.38x | 3.18-3.41x |
| cmp_nocase vs lexicographical_compare | 10.5 | 36.4 | 3.47x | 3.37-5.23x |
| fmt vs std::format | 36.6 | 129.8 | 3.55x | 3.53-3.85x |
| fmt vs snprintf | 36.7 | 130.6 | 3.56x | 3.40-3.67x |
| hash vs std::hash [Str] | 66.7 | 248.1 | 3.72x | 3.60-3.79x |
| hash vs std::hash | 67.0 | 255.6 | 3.81x | 3.62-4.01x |
| ends_with_nocase (hit) vs std::equal | 4.0 | 18.1 | 4.53x | 4.23-4.72x |
| ends_with_nocase (miss) vs std::equal | 4.3 | 17.0 | 3.95x | 3.84-4.06x |
| rfind_any (hit) vs find_last_of [Str] | 14.8 | 59.5 | 4.02x | 3.50-4.03x |
| rfind_any (miss) vs find_last_of [Str] | 14.8 | 58.6 | 3.96x | 3.56-4.22x |
| rfind_any (hit) vs find_last_of | 14.8 | 61.0 | 4.12x | 3.62-4.24x |
| rfind_any (miss) vs find_last_of | 14.5 | 60.0 | 4.14x | 3.56-5.08x |
| new vs std::string [Str] | 42.4 | 190.3 | 4.49x | 4.21-4.66x |
| new vs std::string | 41.7 | 192.0 | 4.60x | 4.37-4.79x |
| eq vs == | 4.2 | 19.9 | 4.74x | 4.32-4.85x |
| slice_to_double vs from_chars | 20.4 | 96.9 | 4.75x | 4.63-4.75x |
| to_double vs from_chars | 20.4 | 97.8 | 4.79x | 4.67-4.89x |
| find_nocase (hit) vs std::search | 6.7 | 32.2 | 4.81x | 4.63-5.00x |
| find_nocase (miss) vs std::search | 31.0 | 183.7 | 5.93x | 5.87-6.09x |
| eq_nocase vs std::equal | 6.6 | 31.9 | 4.83x | 4.66-6.65x |
| eq vs == [Str] | 4.2 | 21.1 | 5.02x | 4.57-5.17x |
| to_u64 vs stoull | 8.6 | 44.8 | 5.21x | 5.18-5.76x |
| to_u64 vs stoull [Str] | 8.5 | 45.1 | 5.31x | 5.12-6.19x |
| to_i64 vs stoll [Str] | 8.7 | 46.5 | 5.34x | 5.34-6.29x |
| to_i64 vs stoll | 8.9 | 48.6 | 5.46x | 5.34-5.67x |
| to_double vs stod | 20.3 | 144.5 | 7.12x | 6.99-7.81x |
| reverse vs string(rbegin, rend) | 16.9 | 158.0 | 9.35x | 8.83-11.17x |
| to_upper vs std::transform | 17.7 | 170.8 | 9.65x | 9.05-11.44x |
| to_lower vs std::transform | 17.9 | 175.7 | 9.82x | 8.85-11.27x |
| substr vs substr | 12.8 | 153.1 | 11.96x | 11.39-12.65x |
| replace_char vs std::replace | 15.1 | 185.7 | 12.30x | 11.58-13.44x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| sort_by (custom cmp) vs std::sort(cmp) | 158.0 | 151.3 | 0.96x † | 0.93-1.00x |
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| read file vs std::string | 138,235.0 | 138,175.0 | 1.00x | 0.98-1.02x |
| write file vs std::string | 2,237,115.0 | 2,259,180.0 | 1.01x | 0.98-1.03x |
| shakespeare split only (space) vs find loop | 25,917,400.0 | 27,196,000.0 | 1.05x | 1.04-1.09x |
| ends_with (hit) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 1.00-1.08x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 1.00-1.17x |
| to_u64 vs from_chars [Str] | 8.5 | 9.3 | 1.09x | 1.08-1.13x |
| to_i64 vs from_chars [Str] | 8.8 | 9.9 | 1.12x | 1.09-1.16x |
| to_u64 vs from_chars | 8.3 | 9.3 | 1.12x | 1.08-1.13x |
| shakespeare load+split (space) vs std::string | 25,688,500.0 | 29,134,000.0 | 1.13x | 1.09-1.17x |
| to_i64 vs from_chars | 8.6 | 9.7 | 1.13x | 1.10-1.16x |
| shakespeare load+split (space) vs std::string [Str] | 25,496,100.0 | 29,147,600.0 | 1.14x | 1.09-1.17x |
| sort (qsort) vs std::sort | 110.0 | 125.7 | 1.14x | 1.13-1.18x |
| slice_to_u64 vs from_chars | 7.8 | 9.0 | 1.15x | 1.12-1.17x |
| slice_to_i64 vs from_chars | 8.5 | 9.9 | 1.16x | 1.11-1.22x |
| ends_with (hit) vs ends_with | 1.100 | 1.300 | 1.18x | 1.17-1.18x |
| ends_with (miss) vs ends_with | 1.100 | 1.300 | 1.18x | 1.17-1.27x |
| starts_with (hit) vs starts_with | 1.100 | 1.300 | 1.18x | 1.18-1.30x |
| starts_with (miss) vs starts_with | 1.100 | 1.300 | 1.18x | 1.18-1.30x |
| cmp_nocase vs lexicographical_compare | 7.2 | 8.8 | 1.22x | 1.19-1.28x |
| cmp_natural vs digit-run compare | 17.0 | 20.9 | 1.23x | 1.21-1.24x |
| starts_with_nocase (hit) vs std::equal | 1.300 | 1.600 | 1.23x | 1.23-1.33x |
| starts_with_nocase (miss) vs std::equal | 1.300 | 1.600 | 1.23x | 1.23-1.33x |
| reverse vs string(rbegin, rend) | 8.5 | 10.8 | 1.27x | 1.24-1.30x |
| eq_nocase vs std::equal | 5.0 | 6.8 | 1.36x | 1.23-1.39x |
| find_nocase (hit) vs std::search | 4.9 | 6.8 | 1.39x | 1.39-1.40x |
| find_nocase (miss) vs std::search | 6.5 | 9.1 | 1.40x | 1.37-1.43x |
| to_lower vs std::transform | 6.7 | 9.4 | 1.40x | 1.39-1.46x |
| from_u32 vs to_string | 11.9 | 17.5 | 1.47x | 1.40-1.47x |
| to_upper vs std::transform | 6.6 | 9.7 | 1.47x | 1.35-1.52x |
| find_char (hit) vs find(char) | 4.7 | 7.3 | 1.55x | 1.49-1.55x |
| find_char (miss) vs find(char) | 4.6 | 8.2 | 1.78x | 1.74-1.89x |
| replace_char vs std::replace | 8.0 | 12.4 | 1.55x | 1.50-1.59x |
| ends_with_nocase (hit) vs std::equal | 1.500 | 2.4 | 1.60x | 1.60-1.67x |
| ends_with_nocase (miss) vs std::equal | 1.500 | 2.5 | 1.67x | 1.56-1.71x |
| shakespeare split to views (space) vs string_view find loop | 16,721,400.0 | 26,824,100.0 | 1.60x | 1.56-1.62x |
| sort (mystr_sort) vs std::sort | 78.9 | 126.9 | 1.61x | 1.59-1.65x |
| sort_desc vs std::sort greater | 82.4 | 132.4 | 1.61x | 1.59-1.65x |
| from_i32 vs to_string | 11.0 | 18.0 | 1.64x | 1.60-1.64x |
| from_i64 vs to_string | 13.4 | 22.0 | 1.64x | 1.63-1.71x |
| push_str vs string() | 6.7 | 11.0 | 1.64x | 1.60-1.78x |
| new vs std::string | 3.7 | 6.3 | 1.70x | 1.67-1.72x |
| new vs std::string [Str] | 3.8 | 6.5 | 1.71x | 1.68-1.74x |
| sort (std::sort+cmp) vs std::sort | 72.8 | 125.2 | 1.72x | 1.67-1.74x |
| find_any (hit) vs find_first_of | 3.0 | 5.2 | 1.73x | 1.68-1.73x |
| find_any (miss) vs find_first_of | 2.2 | 6.7 | 3.05x | 3.05-3.23x |
| hash vs std::hash [Str] | 6.1 | 10.6 | 1.74x | 1.70-1.74x |
| substr vs substr | 5.7 | 10.1 | 1.77x | 1.74-1.81x |
| hash vs std::hash | 5.7 | 10.9 | 1.91x | 1.81-1.98x |
| rfind_char (hit) vs rfind(char) | 3.6 | 7.0 | 1.94x | 1.89-2.00x |
| rfind_char (miss) vs rfind(char) | 3.4 | 8.4 | 2.47x | 2.29-2.48x |
| rfind_any (hit) vs find_last_of | 2.8 | 5.8 | 2.05x | 2.00-2.07x |
| rfind_any (miss) vs find_last_of | 2.1 | 7.2 | 3.43x | 3.33-3.43x |
| rfind_any (hit) vs find_last_of [Str] | 2.8 | 5.8 | 2.07x | 2.00-2.11x |
| rfind_any (miss) vs find_last_of [Str] | 2.2 | 7.3 | 3.32x | 3.32-3.33x |
| builder (reserved) vs += (reserved) | 2.2 | 4.9 | 2.23x | 2.17-2.23x |
| builder vs += | 2.2 | 4.9 | 2.23x | 2.17-2.23x |
| find_not_any (hit) vs find_first_not_of | 2.2 | 4.9 | 2.23x | 2.17-2.23x |
| find_not_any (miss) vs find_first_not_of | 6.5 | 22.9 | 3.52x | 3.39-3.52x |
| cmp vs compare | 2.9 | 6.6 | 2.28x | 2.23-2.29x |
| find_from (hit) vs find(pos) | 4.7 | 10.7 | 2.28x | 2.24-2.33x |
| find_from (miss) vs find(pos) | 4.0 | 11.8 | 2.95x | 2.95-3.08x |
| cmp (operator<) vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.28-2.29x |
| cmp vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.23-2.29x |
| rfind_not_any (hit) vs find_last_not_of | 2.1 | 5.4 | 2.57x | 2.57-2.71x |
| rfind_not_any (miss) vs find_last_not_of | 6.2 | 23.4 | 3.77x | 3.62-3.87x |
| sub vs string_view::substr | 1.300 | 3.4 | 2.62x | 2.57-3.00x |
| shakespeare split only interned vs unordered_set | 45,909,000.0 | 133,927,300.0 | 2.92x | 2.69-3.03x |
| shakespeare load+split interned vs unordered_set | 46,350,100.0 | 136,577,100.0 | 2.95x | 2.83-3.07x |
| eq vs == | 2.1 | 6.4 | 3.05x | 2.83-3.05x |
| sub vs string_view::substr [Str] | 1.100 | 3.4 | 3.09x | 2.62-3.09x |
| from_slice vs string(string_view) | 4.4 | 14.0 | 3.18x | 3.06-4.23x |
| eq vs == [Str] | 1.900 | 6.4 | 3.37x | 3.25-3.47x |
| contains (hit) vs contains | 3.9 | 13.3 | 3.41x | 3.41-3.57x |
| contains (miss) vs contains | 3.0 | 14.5 | 4.83x | 4.58-4.83x |
| fmt vs snprintf | 35.8 | 128.2 | 3.58x | 3.54-3.66x |
| find (hit) vs find | 3.7 | 13.5 | 3.65x | 3.65-3.75x |
| find (miss) vs find | 3.4 | 15.2 | 4.47x | 4.34-4.71x |
| find (hit) vs find [Str] | 3.6 | 13.5 | 3.75x | 3.72-3.86x |
| find (miss) vs find [Str] | 3.2 | 15.1 | 4.72x | 4.53-4.94x |
| fmt vs std::format | 36.0 | 149.0 | 4.14x | 3.97-4.59x |
| eq_cstr vs == const char* | 2.3 | 10.2 | 4.43x | 3.96-4.55x |
| slice_to_double vs from_chars | 20.2 | 93.8 | 4.64x | 4.56-4.77x |
| to_double vs from_chars | 20.2 | 94.7 | 4.69x | 4.66-4.73x |
| to_u64 vs stoull [Str] | 8.3 | 43.7 | 5.27x | 5.23-5.32x |
| to_u64 vs stoull | 8.3 | 43.9 | 5.29x | 5.12-5.32x |
| to_i64 vs stoll | 8.7 | 47.1 | 5.41x | 5.34-5.48x |
| to_i64 vs stoll [Str] | 8.6 | 47.4 | 5.51x | 5.28-5.51x |
| rfind (hit) vs rfind | 2.1 | 12.9 | 6.14x | 5.61-6.19x |
| rfind (miss) vs rfind | 1.500 | 12.5 | 8.33x | 7.29-8.53x |
| to_double vs stod | 20.2 | 141.6 | 7.01x | 6.97-7.17x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 146.1 | 249.7 | 1.71x | 1.69-1.75x |
| split_next vs find loop | 92.9 | 183.3 | 1.97x | 1.92-2.04x |
| fields vs string_view loop | 62.1 | 149.4 | 2.41x | 1.90-2.46x |
| split_strs vs vector<string> | 117.6 | 283.4 | 2.41x | 2.37-2.43x |
| rcut (hit) vs rfind + views | 13.3 | 38.9 | 2.92x | 2.92-3.19x |
| rcut (miss) vs rfind + views | 13.5 | 41.4 | 3.07x | 3.07-3.50x |
| replace_all (shrink) vs find/append | 272.1 | 809.2 | 2.97x | 2.83-3.02x |
| lines vs string_view loop | 48.6 | 152.3 | 3.13x | 2.11-3.16x |
| split_strs intern vs unordered_set | 387.7 | 1,339.6 | 3.46x | 3.41-3.46x |
| trim_prefix (hit) vs compare | 3.5 | 12.9 | 3.69x | 3.08-4.39x |
| trim_prefix (miss) vs compare | 3.0 | 12.2 | 4.07x | 3.87-4.31x |
| trim_suffix (hit) vs compare | 3.6 | 14.4 | 4.00x | 4.00-4.25x |
| trim_suffix (miss) vs compare | 3.5 | 14.7 | 4.20x | 4.08-4.26x |
| cut (hit) vs find + views | 6.6 | 35.9 | 5.44x | 4.83-7.25x |
| cut (miss) vs find + views | 7.9 | 34.9 | 4.42x | 4.42-5.39x |
| join vs reserve+append | 13.7 | 61.1 | 4.46x | 4.46-6.20x |
| split vs string_view split | 45.7 | 206.2 | 4.51x | 4.48-4.58x |
| intern_slice vs unordered_set | 17.6 | 89.9 | 5.11x | 5.03-5.19x |
| replace_all (grow) vs find/append | 41.5 | 229.3 | 5.53x | 4.63-6.06x |
| replace_first vs find/replace | 24.3 | 164.7 | 6.78x | 6.52-8.10x |
| count vs find loop | 72.5 | 565.6 | 7.80x | 7.65-8.01x |
| trim_chars vs find_first/last_not_of | 8.0 | 77.0 | 9.62x | 8.92-10.27x |
| trim_left vs string_view trim | 5.9 | 67.9 | 11.51x | 10.70-12.35x |
| trim_left vs string_view trim [Str] | 5.7 | 67.9 | 11.91x | 10.66-12.35x |
| trim_right vs string_view trim | 6.3 | 78.2 | 12.41x | 11.33-13.80x |
| trim_right vs string_view trim [Str] | 6.3 | 79.4 | 12.60x | 11.60-12.76x |
| trim vs string_view trim [Str] | 7.2 | 97.1 | 13.49x | 13.14-14.28x |
| slice_trim vs string_view trim | 7.2 | 97.5 | 13.54x | 12.87-14.26x |
| trim vs string_view trim | 7.0 | 95.9 | 13.70x | 12.79-14.54x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 14.7 | 16.3 | 1.11x | 0.94-1.13x |
| intern vs std::unordered_set | 29.3 | 34.3 | 1.17x | 1.17-1.19x |
| replace_first vs find/replace | 13.2 | 17.0 | 1.29x | 1.23-1.34x |
| split_strs vs vector<string> | 32.3 | 41.9 | 1.30x | 1.25-1.30x |
| split_next vs find loop | 15.7 | 21.1 | 1.34x | 1.18-1.37x |
| split vs string_view split | 19.5 | 27.5 | 1.41x | 0.89-1.42x |
| lines vs string_view loop | 11.2 | 16.0 | 1.43x | 1.37-1.46x |
| replace_all (grow) vs find/append | 23.7 | 42.4 | 1.79x | 1.74-1.83x |
| replace_all (shrink) vs find/append | 20.5 | 41.0 | 2.00x | 1.93-2.04x |
| trim_chars vs find_first/last_not_of | 6.0 | 12.2 | 2.03x | 1.49-2.07x |
| trim_prefix (hit) vs compare | 1.300 | 3.1 | 2.38x | 1.69-2.64x |
| trim_prefix (miss) vs compare | 1.300 | 2.8 | 2.15x | 1.83-2.55x |
| cut (hit) vs find + views | 5.2 | 11.3 | 2.17x | 2.15-2.23x |
| cut (miss) vs find + views | 5.1 | 11.9 | 2.33x | 2.07-2.38x |
| trim_suffix (hit) vs compare | 1.300 | 3.0 | 2.31x | 2.31-2.64x |
| trim_suffix (miss) vs compare | 1.200 | 2.9 | 2.42x | 2.31-2.64x |
| split_strs intern vs unordered_set | 79.0 | 226.1 | 2.86x | 2.81-2.97x |
| rcut (hit) vs rfind + views | 3.8 | 11.4 | 3.00x | 2.97-3.59x |
| rcut (miss) vs rfind + views | 2.1 | 12.1 | 5.76x | 5.27-5.90x |
| count vs find loop | 10.6 | 32.4 | 3.06x | 2.51-3.08x |
| join vs reserve+append | 3.1 | 15.3 | 4.94x | 4.76-5.17x |
| intern_slice vs unordered_set | 17.4 | 88.5 | 5.09x | 4.98-6.79x |
| trim_left vs string_view trim | 3.4 | 26.9 | 7.91x | 7.66-8.58x |
| trim_left vs string_view trim [Str] | 3.3 | 27.6 | 8.36x | 7.72-8.38x |
| trim_right vs string_view trim [Str] | 2.9 | 25.9 | 8.93x | 5.65-9.48x |
| trim_right vs string_view trim | 2.9 | 26.2 | 9.03x | 8.00-9.52x |
| slice_trim vs string_view trim | 6.0 | 56.0 | 9.33x | 9.18-9.54x |
| trim vs string_view trim | 5.9 | 56.2 | 9.53x | 9.37-12.65x |
| trim vs string_view trim [Str] | 5.8 | 55.7 | 9.60x | 9.28-9.69x |
