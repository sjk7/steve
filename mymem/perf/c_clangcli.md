# mystr C API vs std::string - clang-cl, native Windows, C++23

Date 2026-12-14 04:07. clang-cl Release, C++23, native Windows, x64. 50,000 calls per row. Pinned to core 3, the other bench running at the same time on its own core. Desktop on mains power, High performance plan.
Runs made 2026-12-14 04:07:02 to 2026-12-14 04:07:38. Library and harness commit 1ef9895 (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.400 | 0.300 | 0.75x † | 0.75-1.00x |
| len vs size() (in cache) [Str] | 0.400 | 0.300 | 0.75x † | 0.75-1.00x |
| to_u64 vs from_chars [Str] | 9.3 | 9.2 | 0.99x † | 0.98-1.00x |
| read file vs std::string | 134,585.0 | 136,125.0 | 1.01x | 1.00-1.02x |
| write file vs std::string | 2,365,815.0 | 2,387,110.0 | 1.01x | 0.94-1.01x |
| to_u64 vs from_chars | 9.0 | 9.2 | 1.02x | 1.00-1.04x |
| sub vs string_view::substr | 3.6 | 3.7 | 1.03x | 0.79-1.09x |
| to_i64 vs from_chars [Str] | 9.6 | 9.9 | 1.03x | 1.03-1.05x |
| to_i64 vs from_chars | 9.6 | 10.0 | 1.04x | 1.04-1.05x |
| slice_to_u64 vs from_chars | 8.6 | 9.3 | 1.08x | 1.05-1.08x |
| slice_to_i64 vs from_chars | 9.3 | 10.1 | 1.09x | 1.04-1.09x |
| sub vs string_view::substr [Str] | 3.2 | 3.6 | 1.12x | 0.83-1.12x |
| sort_by (custom cmp) vs std::sort(cmp) | 529.6 | 656.4 | 1.24x | 1.16-1.26x |
| builder (reserved) vs += (reserved) | 22.7 | 29.6 | 1.30x | 1.27-1.33x |
| builder vs += | 24.7 | 32.4 | 1.31x | 1.25-1.34x |
| from_u32 vs to_string | 12.2 | 18.0 | 1.48x | 1.38-1.51x |
| from_i32 vs to_string | 11.8 | 19.1 | 1.62x | 1.59-1.62x |
| from_i64 vs to_string | 13.6 | 23.3 | 1.71x | 1.68-1.72x |
| sort (qsort) vs std::sort | 201.7 | 393.0 | 1.95x | 1.84-1.95x |
| find_from (hit) vs find(pos) | 6.2 | 45.7 | 7.37x | 6.07-7.37x |
| find_from (miss) vs find(pos) | 39.2 | 77.8 | 1.98x | 1.97-2.02x |
| sort_desc vs std::sort greater | 179.1 | 373.2 | 2.08x | 2.05-2.10x |
| sort (mystr_sort) vs std::sort | 174.4 | 376.7 | 2.16x | 2.07-2.19x |
| contains (hit) vs contains | 6.2 | 39.8 | 6.42x | 6.26-6.52x |
| contains (miss) vs contains | 36.2 | 78.6 | 2.17x | 2.17-2.37x |
| find (hit) vs find [Str] | 6.3 | 38.9 | 6.17x | 6.13-9.81x |
| find (miss) vs find [Str] | 35.8 | 77.7 | 2.17x | 2.13-2.18x |
| find (hit) vs find | 5.9 | 36.8 | 6.24x | 6.03-6.34x |
| find (miss) vs find | 36.6 | 79.9 | 2.18x | 1.96-2.25x |
| rfind_char (hit) vs rfind(char) | 12.3 | 28.3 | 2.30x | 2.22-2.45x |
| rfind_char (miss) vs rfind(char) | 11.6 | 27.8 | 2.40x | 2.30-2.40x |
| eq_cstr vs == const char* | 17.2 | 40.7 | 2.37x | 2.22-2.41x |
| sort (std::sort+cmp) vs std::sort | 148.3 | 353.8 | 2.39x | 2.23-2.39x |
| starts_with (hit) vs starts_with | 3.7 | 10.0 | 2.70x | 2.13-3.89x |
| starts_with (miss) vs starts_with | 3.3 | 8.1 | 2.45x | 2.45-3.35x |
| rfind_not_any (hit) vs find_last_not_of | 10.7 | 60.6 | 5.66x | 5.43-5.93x |
| rfind_not_any (miss) vs find_last_not_of | 24.9 | 61.3 | 2.46x | 2.00-2.48x |
| find_not_any (hit) vs find_first_not_of | 4.7 | 43.0 | 9.15x | 7.22-9.56x |
| find_not_any (miss) vs find_first_not_of | 28.6 | 71.5 | 2.50x | 2.09-2.50x |
| ends_with (hit) vs ends_with [Str] | 3.5 | 9.9 | 2.83x | 2.46-2.83x |
| ends_with (miss) vs ends_with [Str] | 3.4 | 8.6 | 2.53x | 2.53-2.82x |
| from_slice vs string(string_view) | 6.6 | 17.1 | 2.59x | 2.29-3.35x |
| ends_with (hit) vs ends_with | 3.3 | 9.1 | 2.76x | 2.76-3.20x |
| ends_with (miss) vs ends_with | 3.5 | 9.7 | 2.77x | 2.69-4.03x |
| rfind (hit) vs rfind | 13.5 | 38.0 | 2.81x | 2.58-3.28x |
| rfind (miss) vs rfind | 13.2 | 38.2 | 2.89x | 2.81-2.99x |
| cmp_natural vs digit-run compare | 20.1 | 60.7 | 3.02x | 2.92-3.23x |
| find_any (hit) vs find_first_of | 6.6 | 41.6 | 6.30x | 6.28-6.46x |
| find_any (miss) vs find_first_of | 19.3 | 58.3 | 3.02x | 2.85-3.07x |
| cmp vs compare | 6.6 | 20.1 | 3.05x | 3.05-4.40x |
| cmp vs compare [Str] | 6.2 | 19.5 | 3.15x | 2.98-3.47x |
| cmp (operator<) vs compare [Str] | 6.0 | 19.2 | 3.20x | 3.14-3.28x |
| starts_with_nocase (hit) vs std::equal | 3.6 | 12.1 | 3.36x | 3.18-3.41x |
| starts_with_nocase (miss) vs std::equal | 3.4 | 11.5 | 3.38x | 3.29-3.43x |
| push_str vs string() | 58.2 | 197.3 | 3.39x | 3.23-4.07x |
| find_char (hit) vs find(char) | 5.6 | 19.5 | 3.48x | 3.09-3.54x |
| find_char (miss) vs find(char) | 6.9 | 27.1 | 3.93x | 3.79-4.06x |
| fmt vs snprintf | 36.5 | 131.8 | 3.61x | 3.61-3.98x |
| hash vs std::hash | 68.3 | 253.6 | 3.71x | 3.43-3.83x |
| hash vs std::hash [Str] | 67.3 | 253.7 | 3.77x | 3.35-3.98x |
| fmt vs std::format | 37.0 | 139.7 | 3.78x | 3.73-3.78x |
| cmp_nocase vs lexicographical_compare | 8.7 | 33.3 | 3.83x | 3.79-4.39x |
| rfind_any (hit) vs find_last_of [Str] | 15.0 | 59.7 | 3.98x | 3.88-4.01x |
| rfind_any (miss) vs find_last_of [Str] | 14.7 | 60.9 | 4.14x | 3.90-4.38x |
| rfind_any (hit) vs find_last_of | 14.7 | 58.8 | 4.00x | 3.53-4.36x |
| rfind_any (miss) vs find_last_of | 14.6 | 60.2 | 4.13x | 3.85-4.14x |
| ends_with_nocase (hit) vs std::equal | 4.1 | 18.0 | 4.39x | 4.19-4.61x |
| ends_with_nocase (miss) vs std::equal | 3.8 | 15.7 | 4.13x | 4.08-4.23x |
| to_double vs from_chars | 22.4 | 94.7 | 4.23x | 4.23-4.29x |
| slice_to_double vs from_chars | 22.0 | 94.6 | 4.30x | 4.24-4.38x |
| new vs std::string [Str] | 39.9 | 185.2 | 4.64x | 4.60-4.73x |
| new vs std::string | 40.8 | 190.1 | 4.66x | 4.62-4.73x |
| eq_nocase vs std::equal | 6.6 | 31.5 | 4.77x | 4.64-4.94x |
| to_u64 vs stoull | 9.2 | 44.1 | 4.79x | 4.77-4.90x |
| to_u64 vs stoull [Str] | 9.3 | 45.2 | 4.86x | 4.81-4.90x |
| to_i64 vs stoll | 9.6 | 47.5 | 4.95x | 4.95-5.04x |
| to_i64 vs stoll [Str] | 9.6 | 47.5 | 4.95x | 4.95-5.02x |
| find_nocase (hit) vs std::search | 6.7 | 33.2 | 4.96x | 4.89-4.96x |
| find_nocase (miss) vs std::search | 30.6 | 180.6 | 5.90x | 5.81-5.91x |
| eq vs == | 4.4 | 22.4 | 5.09x | 4.42-5.09x |
| eq vs == [Str] | 5.1 | 27.6 | 5.41x | 4.60-5.73x |
| to_double vs stod | 22.4 | 145.7 | 6.50x | 6.47-6.53x |
| to_lower vs std::transform | 18.3 | 182.8 | 9.99x | 8.53-10.82x |
| reverse vs string(rbegin, rend) | 17.9 | 191.2 | 10.68x | 10.68-11.54x |
| to_upper vs std::transform | 17.7 | 190.2 | 10.75x | 9.38-11.12x |
| substr vs substr | 12.6 | 148.3 | 11.77x | 11.31-13.02x |
| replace_char vs std::replace | 13.6 | 202.6 | 14.90x | 12.26-16.57x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| slice_to_i64 vs from_chars | 11.5 | 11.0 | 0.96x † | 0.96-1.15x |
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| read file vs std::string | 135,565.0 | 136,060.0 | 1.00x | 1.00-1.10x |
| sort_by (custom cmp) vs std::sort(cmp) | 156.0 | 156.4 | 1.00x | 0.98-1.00x |
| to_u64 vs from_chars | 9.4 | 9.5 | 1.01x | 1.01-1.19x |
| to_i64 vs from_chars | 9.5 | 9.7 | 1.02x | 0.99-1.05x |
| write file vs std::string | 2,252,020.0 | 2,301,635.0 | 1.02x | 1.01-1.03x |
| to_i64 vs from_chars [Str] | 9.3 | 9.7 | 1.04x | 1.03-1.04x |
| ends_with (hit) vs ends_with [Str] | 1.300 | 1.400 | 1.08x | 1.08-1.08x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.400 | 1.17x | 1.17-1.17x |
| shakespeare split only (space) vs find loop | 25,611,300.0 | 27,820,100.0 | 1.09x | 1.06-1.12x |
| slice_to_u64 vs from_chars | 8.8 | 9.8 | 1.11x | 1.06-1.18x |
| shakespeare load+split (space) vs std::string | 25,765,100.0 | 29,229,700.0 | 1.13x | 1.13-1.27x |
| sort (qsort) vs std::sort | 114.3 | 129.4 | 1.13x | 1.08-1.15x |
| to_u64 vs from_chars [Str] | 14.4 | 16.5 | 1.15x | 0.98-1.17x |
| ends_with (hit) vs ends_with | 1.100 | 1.300 | 1.18x | 1.18-1.27x |
| ends_with (miss) vs ends_with | 1.100 | 1.300 | 1.18x | 1.18-1.18x |
| shakespeare load+split (space) vs std::string [Str] | 25,660,300.0 | 30,244,200.0 | 1.18x | 1.15-1.18x |
| cmp_natural vs digit-run compare | 17.0 | 20.5 | 1.21x | 1.20-1.21x |
| cmp_nocase vs lexicographical_compare | 7.0 | 8.7 | 1.24x | 1.20-1.26x |
| reverse vs string(rbegin, rend) | 8.4 | 10.5 | 1.25x | 1.24-1.26x |
| starts_with (hit) vs starts_with | 1.100 | 1.400 | 1.27x | 1.18-1.40x |
| starts_with (miss) vs starts_with | 1.100 | 1.400 | 1.27x | 1.18-1.28x |
| starts_with_nocase (hit) vs std::equal | 1.700 | 2.3 | 1.35x | 1.23-1.35x |
| starts_with_nocase (miss) vs std::equal | 1.300 | 1.700 | 1.31x | 1.23-1.42x |
| find_nocase (hit) vs std::search | 4.7 | 6.9 | 1.47x | 1.06-1.47x |
| find_nocase (miss) vs std::search | 6.9 | 9.1 | 1.32x | 1.32-1.60x |
| replace_char vs std::replace | 9.4 | 13.1 | 1.39x | 1.13-1.47x |
| from_u32 vs to_string | 12.1 | 17.2 | 1.42x | 1.36-1.46x |
| to_lower vs std::transform | 6.9 | 9.8 | 1.42x | 0.96-1.44x |
| eq_nocase vs std::equal | 4.8 | 6.9 | 1.44x | 1.34-1.44x |
| find_char (hit) vs find(char) | 4.9 | 7.2 | 1.47x | 1.47-1.51x |
| find_char (miss) vs find(char) | 4.6 | 8.4 | 1.83x | 1.71-1.83x |
| to_upper vs std::transform | 6.2 | 9.2 | 1.48x | 1.44-1.48x |
| from_i32 vs to_string | 11.2 | 17.8 | 1.59x | 1.52-1.64x |
| push_str vs string() | 6.7 | 10.7 | 1.60x | 1.41-1.60x |
| shakespeare split to views (space) vs string_view find loop | 16,638,600.0 | 26,680,800.0 | 1.60x | 1.59-1.62x |
| sort_desc vs std::sort greater | 84.4 | 135.0 | 1.60x | 1.59-1.77x |
| sort (mystr_sort) vs std::sort | 76.4 | 122.8 | 1.61x | 1.60-1.61x |
| ends_with_nocase (hit) vs std::equal | 1.500 | 2.5 | 1.67x | 1.67-1.72x |
| ends_with_nocase (miss) vs std::equal | 1.500 | 2.5 | 1.67x | 1.67-1.88x |
| from_i64 vs to_string | 13.4 | 22.6 | 1.69x | 1.65-1.71x |
| new vs std::string | 3.7 | 6.3 | 1.70x | 1.70-1.75x |
| sort (std::sort+cmp) vs std::sort | 72.6 | 123.6 | 1.70x | 1.69-1.71x |
| new vs std::string [Str] | 3.8 | 6.5 | 1.71x | 1.61-1.76x |
| find_any (hit) vs find_first_of | 3.2 | 5.6 | 1.75x | 1.73-1.81x |
| find_any (miss) vs find_first_of | 2.2 | 7.1 | 3.23x | 3.14-3.65x |
| hash vs std::hash [Str] | 6.1 | 10.8 | 1.77x | 1.72-1.77x |
| substr vs substr | 5.9 | 10.9 | 1.85x | 1.33-1.85x |
| hash vs std::hash | 5.7 | 11.0 | 1.93x | 1.89-1.93x |
| rfind_any (hit) vs find_last_of | 3.0 | 6.0 | 2.02x | 2.00-2.09x |
| rfind_any (miss) vs find_last_of | 2.2 | 7.3 | 3.42x | 3.32-3.88x |
| rfind_any (hit) vs find_last_of [Str] | 2.9 | 5.9 | 2.03x | 2.03-2.09x |
| rfind_any (miss) vs find_last_of [Str] | 2.1 | 7.3 | 3.48x | 3.32-3.62x |
| rfind_char (hit) vs rfind(char) | 3.5 | 7.5 | 2.14x | 2.03-2.15x |
| rfind_char (miss) vs rfind(char) | 3.4 | 10.3 | 3.03x | 2.92-3.03x |
| find_from (hit) vs find(pos) | 4.8 | 10.4 | 2.17x | 2.12-2.22x |
| find_from (miss) vs find(pos) | 4.1 | 11.4 | 2.78x | 2.75-2.78x |
| cmp vs compare | 2.9 | 6.4 | 2.21x | 2.21-2.29x |
| builder (reserved) vs += (reserved) | 2.2 | 4.9 | 2.23x | 1.67-2.23x |
| builder vs += | 2.2 | 4.9 | 2.23x | 1.67-2.23x |
| cmp (operator<) vs compare [Str] | 2.9 | 6.6 | 2.28x | 2.28-2.36x |
| cmp vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.29-2.36x |
| find_not_any (hit) vs find_first_not_of | 3.5 | 8.3 | 2.37x | 2.23-2.43x |
| find_not_any (miss) vs find_first_not_of | 6.9 | 23.8 | 3.45x | 1.95-3.45x |
| rfind_not_any (hit) vs find_last_not_of | 2.2 | 5.5 | 2.50x | 2.50-2.85x |
| rfind_not_any (miss) vs find_last_not_of | 6.2 | 23.4 | 3.77x | 3.71-3.81x |
| sub vs string_view::substr | 1.500 | 3.8 | 2.53x | 2.53-3.00x |
| sub vs string_view::substr [Str] | 1.200 | 3.5 | 2.92x | 2.57-2.92x |
| shakespeare load+split interned vs unordered_set | 46,598,100.0 | 138,076,800.0 | 2.96x | 2.87-3.03x |
| shakespeare split only interned vs unordered_set | 45,314,900.0 | 137,283,100.0 | 3.03x | 2.92-3.03x |
| eq vs == | 2.2 | 6.7 | 3.05x | 2.78-3.68x |
| contains (hit) vs contains | 3.8 | 12.0 | 3.16x | 3.15-3.31x |
| contains (miss) vs contains | 3.2 | 13.6 | 4.25x | 4.25-4.38x |
| from_slice vs string(string_view) | 4.4 | 14.1 | 3.20x | 2.88-3.36x |
| eq vs == [Str] | 2.0 | 6.6 | 3.30x | 3.20-3.47x |
| find (hit) vs find | 3.7 | 12.6 | 3.41x | 3.23-3.67x |
| find (miss) vs find | 3.3 | 14.1 | 4.27x | 3.94-4.27x |
| find (hit) vs find [Str] | 3.6 | 12.3 | 3.42x | 3.39-3.51x |
| find (miss) vs find [Str] | 3.3 | 14.0 | 4.24x | 3.26-4.24x |
| fmt vs snprintf | 35.2 | 128.2 | 3.64x | 3.56-3.65x |
| fmt vs std::format | 35.2 | 148.7 | 4.22x | 4.00-4.35x |
| to_double vs from_chars | 24.4 | 105.0 | 4.30x | 4.22-4.30x |
| slice_to_double vs from_chars | 21.8 | 94.7 | 4.34x | 4.31-4.38x |
| eq_cstr vs == const char* | 2.2 | 10.0 | 4.55x | 4.41-4.55x |
| to_u64 vs stoull [Str] | 9.0 | 43.7 | 4.86x | 4.81-4.88x |
| to_u64 vs stoull | 8.9 | 43.6 | 4.90x | 4.81-4.90x |
| to_i64 vs stoll [Str] | 9.7 | 48.3 | 4.98x | 4.84-5.03x |
| to_i64 vs stoll | 9.6 | 48.6 | 5.06x | 5.05-5.11x |
| to_double vs stod | 21.7 | 142.8 | 6.58x | 6.47-6.61x |
| rfind (hit) vs rfind | 2.1 | 14.2 | 6.76x | 6.35-6.76x |
| rfind (miss) vs rfind | 1.600 | 13.9 | 8.69x | 8.69-9.07x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 148.2 | 255.8 | 1.73x | 1.63-1.75x |
| split_next vs find loop | 93.1 | 186.1 | 2.00x | 2.00-2.81x |
| fields vs string_view loop | 61.4 | 148.3 | 2.42x | 2.40-2.48x |
| split_strs vs vector<string> | 113.2 | 283.2 | 2.50x | 2.45-2.79x |
| replace_all (shrink) vs find/append | 312.0 | 827.2 | 2.65x | 2.62-2.69x |
| lines vs string_view loop | 53.1 | 151.5 | 2.85x | 2.83-2.90x |
| rcut (hit) vs rfind + views | 14.8 | 55.1 | 3.72x | 3.04-3.72x |
| rcut (miss) vs rfind + views | 10.9 | 34.3 | 3.15x | 3.03-3.18x |
| split_strs intern vs unordered_set | 412.3 | 1,327.3 | 3.22x | 3.18-3.30x |
| trim_prefix (hit) vs compare | 3.2 | 12.5 | 3.91x | 2.60-4.25x |
| trim_prefix (miss) vs compare | 3.2 | 13.4 | 4.19x | 2.81-4.34x |
| trim_suffix (hit) vs compare | 3.3 | 14.7 | 4.45x | 4.29-4.90x |
| trim_suffix (miss) vs compare | 3.5 | 14.7 | 4.20x | 4.03-4.20x |
| cut (hit) vs find + views | 6.3 | 27.7 | 4.40x | 3.75-5.58x |
| cut (miss) vs find + views | 7.8 | 36.7 | 4.71x | 4.27-5.90x |
| split vs string_view split | 46.7 | 205.7 | 4.40x | 4.40-4.58x |
| join vs reserve+append | 13.5 | 63.3 | 4.69x | 4.69-4.88x |
| intern_slice vs unordered_set | 18.1 | 92.3 | 5.10x | 4.93-5.10x |
| replace_all (grow) vs find/append | 43.0 | 227.2 | 5.28x | 4.48-5.54x |
| replace_first vs find/replace | 24.8 | 188.9 | 7.62x | 6.71-8.31x |
| count vs find loop | 68.3 | 588.3 | 8.61x | 8.49-9.02x |
| trim_chars vs find_first/last_not_of | 8.7 | 82.0 | 9.43x | 9.00-10.09x |
| trim_left vs string_view trim | 6.3 | 70.3 | 11.16x | 10.45-11.16x |
| trim_left vs string_view trim [Str] | 6.1 | 68.6 | 11.25x | 10.89-11.83x |
| trim_right vs string_view trim | 6.9 | 77.8 | 11.28x | 11.11-12.60x |
| trim vs string_view trim | 7.7 | 96.4 | 12.52x | 11.57-13.58x |
| trim_right vs string_view trim [Str] | 5.9 | 75.7 | 12.83x | 11.95-12.83x |
| trim vs string_view trim [Str] | 7.6 | 98.5 | 12.96x | 12.93-13.87x |
| slice_trim vs string_view trim | 7.2 | 101.6 | 14.11x | 13.67-20.08x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 15.1 | 16.9 | 1.12x | 1.05-1.15x |
| intern vs std::unordered_set | 29.1 | 34.3 | 1.18x | 1.18-1.18x |
| replace_first vs find/replace | 14.5 | 17.5 | 1.21x | 1.21-1.26x |
| split_strs vs vector<string> | 33.4 | 43.3 | 1.30x | 0.92-1.30x |
| split_next vs find loop | 15.6 | 20.6 | 1.32x | 1.31-1.33x |
| lines vs string_view loop | 12.0 | 16.7 | 1.39x | 1.25-1.39x |
| split vs string_view split | 18.6 | 26.2 | 1.41x | 1.22-1.41x |
| trim_chars vs find_first/last_not_of | 8.3 | 12.4 | 1.49x | 1.49-2.00x |
| replace_all (grow) vs find/append | 24.3 | 43.4 | 1.79x | 1.79-2.11x |
| replace_all (shrink) vs find/append | 20.8 | 39.8 | 1.91x | 1.88-2.20x |
| trim_prefix (hit) vs compare | 1.200 | 3.0 | 2.50x | 2.50-2.64x |
| trim_prefix (miss) vs compare | 1.300 | 2.8 | 2.15x | 2.15-2.67x |
| cut (hit) vs find + views | 5.1 | 11.0 | 2.16x | 2.16-2.25x |
| cut (miss) vs find + views | 5.1 | 11.7 | 2.29x | 2.21-2.29x |
| trim_suffix (hit) vs compare | 1.200 | 3.0 | 2.50x | 2.42-2.76x |
| trim_suffix (miss) vs compare | 1.500 | 3.5 | 2.33x | 2.33-2.56x |
| split_strs intern vs unordered_set | 88.5 | 229.2 | 2.59x | 2.52-2.80x |
| count vs find loop | 10.4 | 30.3 | 2.91x | 2.85-3.05x |
| rcut (hit) vs rfind + views | 3.9 | 11.7 | 3.00x | 2.85-3.13x |
| rcut (miss) vs rfind + views | 2.3 | 14.3 | 6.22x | 5.28-6.52x |
| join vs reserve+append | 3.0 | 14.9 | 4.97x | 4.91-5.14x |
| intern_slice vs unordered_set | 17.8 | 90.5 | 5.08x | 5.02-5.55x |
| trim_left vs string_view trim [Str] | 3.4 | 27.5 | 8.09x | 7.94-8.58x |
| trim_left vs string_view trim | 3.3 | 27.4 | 8.30x | 8.15-8.41x |
| trim_right vs string_view trim | 3.4 | 30.1 | 8.85x | 6.96-8.85x |
| trim_right vs string_view trim [Str] | 2.9 | 26.4 | 9.10x | 9.10-9.79x |
| trim vs string_view trim | 6.0 | 54.8 | 9.13x | 9.03-9.45x |
| trim vs string_view trim [Str] | 6.0 | 55.4 | 9.23x | 9.23-9.37x |
| slice_trim vs string_view trim | 6.1 | 56.4 | 9.25x | 9.18-9.89x |
