# mystr C API vs std::string - MSVC, native Windows, C++23

Date 2026-12-14 04:07. MSVC (cl.exe) Release, C++23, native Windows, x64. 50,000 calls per row. Pinned to core 4, the other bench running at the same time on its own core. Desktop on mains power, High performance plan.
Runs made 2026-12-14 04:07:03 to 2026-12-14 04:07:41. Library and harness commit 1ef9895 (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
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
| read file vs std::string | 134,930.0 | 134,925.0 | 1.00x | 1.00-1.00x |
| sub vs string_view::substr | 3.3 | 3.3 | 1.00x | 0.90-1.03x |
| write file vs std::string | 2,336,615.0 | 2,357,860.0 | 1.01x | 0.94-1.03x |
| sub vs string_view::substr [Str] | 3.0 | 3.2 | 1.07x | 0.97-1.19x |
| to_u64 vs from_chars [Str] | 9.9 | 12.5 | 1.26x | 1.22-1.27x |
| to_i64 vs from_chars [Str] | 10.5 | 13.3 | 1.27x | 1.24-1.29x |
| to_i64 vs from_chars | 9.9 | 13.5 | 1.36x | 1.36-1.39x |
| sort_by (custom cmp) vs std::sort(cmp) | 526.6 | 740.6 | 1.41x | 1.35-1.43x |
| from_i64 vs to_string | 19.1 | 28.1 | 1.47x | 1.41-1.53x |
| slice_to_u64 vs from_chars | 8.5 | 12.5 | 1.47x | 1.40-1.48x |
| slice_to_i64 vs from_chars | 9.0 | 13.5 | 1.50x | 1.48-1.50x |
| to_u64 vs from_chars | 8.2 | 12.4 | 1.51x | 1.44-1.52x |
| builder vs += | 23.0 | 35.6 | 1.55x | 1.53-2.03x |
| find_not_any (hit) vs find_first_not_of | 5.5 | 40.8 | 7.42x | 7.42-11.40x |
| find_not_any (miss) vs find_first_not_of | 37.6 | 58.6 | 1.56x | 1.49-1.59x |
| from_u32 vs to_string | 15.4 | 25.0 | 1.62x | 1.60-1.68x |
| builder (reserved) vs += (reserved) | 26.3 | 45.6 | 1.73x | 1.62-2.01x |
| sort_desc vs std::sort greater | 215.7 | 372.2 | 1.73x | 1.73-1.95x |
| rfind_not_any (hit) vs find_last_not_of | 12.7 | 62.9 | 4.95x | 4.67-4.95x |
| rfind_not_any (miss) vs find_last_not_of | 34.8 | 61.9 | 1.78x | 1.12-1.78x |
| from_i32 vs to_string | 12.5 | 23.3 | 1.86x | 1.86-1.99x |
| sort (qsort) vs std::sort | 204.8 | 395.6 | 1.93x | 1.90-2.04x |
| rfind (hit) vs rfind | 15.8 | 36.1 | 2.28x | 2.21-2.39x |
| rfind (miss) vs rfind | 15.4 | 35.3 | 2.29x | 2.25-2.42x |
| rfind_char (hit) vs rfind(char) | 12.6 | 30.5 | 2.42x | 2.25-2.53x |
| rfind_char (miss) vs rfind(char) | 12.7 | 31.0 | 2.44x | 2.27-2.60x |
| sort (mystr_sort) vs std::sort | 164.0 | 402.6 | 2.45x | 2.32-2.54x |
| starts_with_nocase (hit) vs std::equal | 3.0 | 8.4 | 2.80x | 2.46-2.80x |
| starts_with_nocase (miss) vs std::equal | 3.4 | 8.4 | 2.47x | 2.40-3.09x |
| sort (std::sort+cmp) vs std::sort | 153.9 | 387.2 | 2.52x | 2.52-2.63x |
| starts_with (hit) vs starts_with | 3.1 | 8.3 | 2.68x | 2.44-2.86x |
| starts_with (miss) vs starts_with | 3.0 | 8.2 | 2.73x | 2.56-2.73x |
| ends_with (hit) vs ends_with | 3.4 | 9.4 | 2.76x | 2.73-2.82x |
| ends_with (miss) vs ends_with | 3.5 | 9.7 | 2.77x | 2.72-2.77x |
| eq_cstr vs == const char* | 13.8 | 38.1 | 2.76x | 2.18-2.89x |
| from_slice vs string(string_view) | 6.0 | 16.8 | 2.80x | 2.23-2.93x |
| cmp (operator<) vs compare [Str] | 6.3 | 18.2 | 2.89x | 2.84-2.90x |
| find_from (hit) vs find(pos) | 6.3 | 43.4 | 6.89x | 6.42-7.00x |
| find_from (miss) vs find(pos) | 25.6 | 80.1 | 3.13x | 2.92-3.29x |
| ends_with_nocase (hit) vs std::equal | 4.1 | 13.2 | 3.22x | 3.09-3.67x |
| ends_with_nocase (miss) vs std::equal | 3.4 | 11.0 | 3.24x | 3.09-3.32x |
| push_str vs string() | 62.0 | 199.8 | 3.22x | 3.08-3.27x |
| fmt vs snprintf | 41.1 | 133.2 | 3.24x | 3.22-3.28x |
| cmp vs compare [Str] | 5.5 | 17.9 | 3.25x | 3.23-3.48x |
| eq_nocase vs std::equal | 7.2 | 23.4 | 3.25x | 3.21-3.52x |
| find (hit) vs find | 6.5 | 38.4 | 5.91x | 5.41-9.11x |
| find (miss) vs find | 23.2 | 76.0 | 3.28x | 3.20-3.33x |
| find (hit) vs find [Str] | 5.9 | 36.8 | 6.24x | 6.24-9.26x |
| find (miss) vs find [Str] | 23.4 | 79.1 | 3.38x | 3.20-3.41x |
| cmp_natural vs digit-run compare | 17.4 | 58.9 | 3.39x | 3.17-3.68x |
| cmp vs compare | 5.4 | 18.5 | 3.43x | 3.30-3.50x |
| contains (hit) vs contains | 7.0 | 40.9 | 5.84x | 5.84-6.03x |
| contains (miss) vs contains | 23.5 | 80.8 | 3.44x | 3.37-3.44x |
| find_char (hit) vs find(char) | 5.2 | 17.9 | 3.44x | 3.36-3.51x |
| find_char (miss) vs find(char) | 7.0 | 25.1 | 3.59x | 3.46-3.66x |
| hash vs std::hash | 71.4 | 245.9 | 3.44x | 2.93-3.80x |
| rfind_any (hit) vs find_last_of | 17.7 | 62.2 | 3.51x | 3.43-3.87x |
| rfind_any (miss) vs find_last_of | 17.9 | 65.5 | 3.67x | 3.07-3.80x |
| ends_with (hit) vs ends_with [Str] | 4.2 | 15.1 | 3.60x | 2.76-3.60x |
| ends_with (miss) vs ends_with [Str] | 4.7 | 17.4 | 3.70x | 2.72-3.70x |
| hash vs std::hash [Str] | 69.1 | 248.5 | 3.60x | 3.39-3.69x |
| rfind_any (hit) vs find_last_of [Str] | 17.5 | 64.6 | 3.69x | 3.45-3.75x |
| rfind_any (miss) vs find_last_of [Str] | 18.1 | 70.9 | 3.92x | 3.54-3.92x |
| find_any (hit) vs find_first_of | 7.0 | 44.0 | 6.29x | 6.29-6.66x |
| find_any (miss) vs find_first_of | 16.1 | 60.7 | 3.77x | 3.66-4.21x |
| cmp_nocase vs lexicographical_compare | 8.3 | 31.8 | 3.83x | 3.83-4.06x |
| fmt vs std::format | 41.0 | 169.2 | 4.13x | 4.07-4.50x |
| to_i64 vs stoll [Str] | 10.8 | 46.6 | 4.31x | 4.28-4.46x |
| find_nocase (hit) vs std::search | 7.7 | 33.6 | 4.36x | 4.21-6.61x |
| find_nocase (miss) vs std::search | 37.2 | 295.5 | 7.94x | 7.52-8.13x |
| new vs std::string [Str] | 44.7 | 197.0 | 4.41x | 4.33-4.41x |
| to_u64 vs stoull [Str] | 10.0 | 44.1 | 4.41x | 4.32-4.51x |
| to_i64 vs stoll | 10.0 | 46.2 | 4.62x | 4.62-4.65x |
| new vs std::string | 43.1 | 200.4 | 4.65x | 4.54-4.88x |
| eq vs == | 4.1 | 20.4 | 4.98x | 4.17-5.40x |
| eq vs == [Str] | 4.2 | 21.8 | 5.19x | 5.19-5.69x |
| to_u64 vs stoull | 8.3 | 44.1 | 5.31x | 5.24-6.27x |
| to_double vs from_chars | 17.6 | 119.7 | 6.80x | 6.58-6.95x |
| slice_to_double vs from_chars | 17.5 | 121.5 | 6.94x | 6.83-7.04x |
| to_double vs stod | 17.2 | 141.2 | 8.21x | 7.82-8.36x |
| to_lower vs std::transform | 23.5 | 195.8 | 8.33x | 8.28-9.69x |
| to_upper vs std::transform | 23.1 | 200.7 | 8.69x | 8.54-9.70x |
| reverse vs string(rbegin, rend) | 16.4 | 169.7 | 10.35x | 10.35-11.30x |
| substr vs substr | 12.7 | 149.1 | 11.74x | 9.73-11.76x |
| replace_char vs std::replace | 16.3 | 217.9 | 13.37x | 12.89-16.91x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| read file vs std::string | 138,370.0 | 138,705.0 | 1.00x | 0.99-1.01x |
| shakespeare split only (space) vs find loop | 26,359,500.0 | 27,909,100.0 | 1.06x | 1.06-1.07x |
| write file vs std::string | 2,239,675.0 | 2,368,445.0 | 1.06x | 1.02-1.13x |
| ends_with (hit) vs ends_with [Str] | 1.400 | 1.500 | 1.07x | 1.07-1.25x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| shakespeare load+split (space) vs std::string | 28,224,600.0 | 31,157,600.0 | 1.10x | 1.09-1.16x |
| shakespeare load+split (space) vs std::string [Str] | 26,346,500.0 | 29,631,200.0 | 1.12x | 1.11-1.21x |
| starts_with_nocase (hit) vs std::equal | 1.200 | 1.500 | 1.25x | 1.17-1.25x |
| starts_with_nocase (miss) vs std::equal | 1.200 | 1.400 | 1.17x | 1.17-1.25x |
| ends_with (hit) vs ends_with | 1.200 | 1.500 | 1.25x | 1.25-1.25x |
| ends_with (miss) vs ends_with | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| starts_with (hit) vs starts_with | 1.100 | 1.500 | 1.36x | 1.27-1.36x |
| starts_with (miss) vs starts_with | 1.200 | 1.500 | 1.25x | 1.25-1.27x |
| find_not_any (hit) vs find_first_not_of | 3.2 | 6.6 | 2.06x | 2.03-2.23x |
| find_not_any (miss) vs find_first_not_of | 19.5 | 24.6 | 1.26x | 1.12-1.29x |
| to_i64 vs from_chars [Str] | 11.1 | 14.0 | 1.26x | 1.23-1.32x |
| replace_char vs std::replace | 12.9 | 16.4 | 1.27x | 1.27-1.33x |
| to_u64 vs from_chars [Str] | 10.0 | 12.8 | 1.28x | 1.28-1.28x |
| sort_desc vs std::sort greater | 126.4 | 166.7 | 1.32x | 1.30-1.33x |
| sort_by (custom cmp) vs std::sort(cmp) | 167.9 | 227.0 | 1.35x | 1.33-1.40x |
| to_i64 vs from_chars | 10.9 | 14.7 | 1.35x | 1.34-1.39x |
| ends_with_nocase (hit) vs std::equal | 1.300 | 1.800 | 1.38x | 1.20-1.38x |
| ends_with_nocase (miss) vs std::equal | 1.400 | 1.900 | 1.36x | 1.19-1.38x |
| sort (qsort) vs std::sort | 116.8 | 161.6 | 1.38x | 1.37-1.40x |
| new vs std::string [Str] | 5.7 | 8.0 | 1.40x | 1.40-1.42x |
| slice_to_u64 vs from_chars | 9.1 | 12.9 | 1.42x | 1.42-1.57x |
| from_i64 vs to_string | 19.0 | 27.4 | 1.44x | 1.43-1.47x |
| rfind_not_any (hit) vs find_last_not_of | 2.4 | 6.6 | 2.75x | 2.58-3.06x |
| rfind_not_any (miss) vs find_last_not_of | 17.3 | 25.3 | 1.46x | 1.23-1.46x |
| slice_to_i64 vs from_chars | 9.4 | 13.8 | 1.47x | 1.44-1.51x |
| eq_nocase vs std::equal | 6.6 | 9.8 | 1.48x | 1.46-1.48x |
| to_u64 vs from_chars | 8.4 | 12.5 | 1.49x | 1.46-1.50x |
| hash vs std::hash [Str] | 8.7 | 13.7 | 1.57x | 1.57-1.59x |
| cmp (operator<) vs compare [Str] | 4.3 | 6.9 | 1.60x | 1.60-1.62x |
| from_u32 vs to_string | 15.0 | 24.5 | 1.63x | 1.59-1.65x |
| find_nocase (hit) vs std::search | 7.3 | 17.9 | 2.45x | 2.20-2.51x |
| find_nocase (miss) vs std::search | 10.2 | 18.0 | 1.76x | 1.56-1.78x |
| shakespeare split to views (space) vs string_view find loop | 16,082,600.0 | 28,366,100.0 | 1.76x | 1.71-1.76x |
| find_char (hit) vs find(char) | 4.4 | 7.8 | 1.77x | 1.67-1.81x |
| find_char (miss) vs find(char) | 4.1 | 9.5 | 2.32x | 2.04-2.32x |
| sort (std::sort+cmp) vs std::sort | 88.1 | 160.4 | 1.82x | 1.79-1.82x |
| to_upper vs std::transform | 8.3 | 15.5 | 1.87x | 1.55-1.87x |
| sort (mystr_sort) vs std::sort | 84.1 | 158.5 | 1.88x | 1.85-1.92x |
| cmp_natural vs digit-run compare | 14.9 | 28.3 | 1.90x | 1.84-1.91x |
| find_from (hit) vs find(pos) | 5.7 | 11.1 | 1.95x | 1.95-1.98x |
| find_from (miss) vs find(pos) | 5.0 | 12.7 | 2.54x | 2.38-2.56x |
| from_i32 vs to_string | 12.2 | 23.8 | 1.95x | 1.89-2.04x |
| new vs std::string | 4.3 | 8.4 | 1.95x | 1.79-2.02x |
| substr vs substr | 6.4 | 12.6 | 1.97x | 1.74-2.00x |
| push_str vs string() | 7.0 | 13.9 | 1.99x | 1.97-2.00x |
| cmp_nocase vs lexicographical_compare | 7.1 | 14.6 | 2.06x | 2.00-2.06x |
| hash vs std::hash | 6.3 | 13.2 | 2.10x | 2.06-2.14x |
| reverse vs string(rbegin, rend) | 7.0 | 14.8 | 2.11x | 2.11-2.23x |
| sub vs string_view::substr | 2.2 | 4.7 | 2.14x | 1.93-2.14x |
| to_lower vs std::transform | 7.8 | 17.3 | 2.22x | 2.14-2.22x |
| sub vs string_view::substr [Str] | 2.1 | 4.7 | 2.24x | 2.08-2.29x |
| cmp vs compare | 2.7 | 6.9 | 2.56x | 2.54-2.56x |
| rfind_char (hit) vs rfind(char) | 3.2 | 8.2 | 2.56x | 2.56-2.72x |
| rfind_char (miss) vs rfind(char) | 4.0 | 12.8 | 3.20x | 3.20-4.70x |
| cmp vs compare [Str] | 2.8 | 7.2 | 2.57x | 2.46-2.61x |
| from_slice vs string(string_view) | 6.4 | 17.8 | 2.78x | 2.78-3.80x |
| shakespeare load+split interned vs unordered_set | 48,580,600.0 | 139,189,200.0 | 2.87x | 2.83-2.99x |
| builder (reserved) vs += (reserved) | 2.4 | 6.9 | 2.88x | 2.80-2.88x |
| builder vs += | 2.4 | 6.9 | 2.88x | 2.71-2.88x |
| shakespeare split only interned vs unordered_set | 48,080,000.0 | 143,777,100.0 | 2.99x | 2.84-2.99x |
| find (hit) vs find | 4.1 | 12.8 | 3.12x | 3.05-3.12x |
| find (miss) vs find | 3.5 | 13.9 | 3.97x | 3.97-4.06x |
| find (hit) vs find [Str] | 4.1 | 12.8 | 3.12x | 3.05-3.12x |
| find (miss) vs find [Str] | 3.6 | 14.7 | 4.08x | 3.94-4.39x |
| fmt vs snprintf | 40.9 | 131.6 | 3.22x | 3.16-3.29x |
| rfind_any (hit) vs find_last_of | 3.4 | 11.1 | 3.25x | 3.05-3.46x |
| rfind_any (miss) vs find_last_of | 2.7 | 13.6 | 5.13x | 4.28-7.10x |
| contains (hit) vs contains | 3.8 | 13.0 | 3.42x | 3.39-3.42x |
| contains (miss) vs contains | 3.4 | 14.7 | 4.32x | 4.32-4.61x |
| rfind_any (hit) vs find_last_of [Str] | 3.1 | 11.2 | 3.61x | 3.61-3.66x |
| rfind_any (miss) vs find_last_of [Str] | 2.4 | 13.1 | 5.46x | 5.15-5.46x |
| find_any (hit) vs find_first_of | 4.0 | 15.4 | 3.85x | 3.07-3.85x |
| find_any (miss) vs find_first_of | 2.9 | 12.3 | 4.24x | 4.24-4.39x |
| rfind (hit) vs rfind | 3.9 | 15.3 | 3.92x | 3.76-4.00x |
| rfind (miss) vs rfind | 5.3 | 22.8 | 4.30x | 3.80-4.55x |
| eq vs == | 1.900 | 7.9 | 4.16x | 3.85-4.26x |
| to_i64 vs stoll [Str] | 11.0 | 46.3 | 4.21x | 4.21-4.60x |
| eq vs == [Str] | 1.800 | 7.7 | 4.28x | 3.95-4.28x |
| eq_cstr vs == const char* | 2.4 | 10.7 | 4.46x | 4.40-4.46x |
| fmt vs std::format | 40.1 | 185.2 | 4.62x | 4.54-4.67x |
| to_u64 vs stoull [Str] | 9.7 | 45.3 | 4.67x | 4.42-4.81x |
| to_i64 vs stoll | 9.9 | 46.4 | 4.69x | 4.69-5.03x |
| to_u64 vs stoull | 8.4 | 44.0 | 5.24x | 5.24-5.72x |
| slice_to_double vs from_chars | 18.1 | 122.7 | 6.78x | 6.70-7.43x |
| to_double vs from_chars | 18.5 | 125.7 | 6.79x | 6.76-6.86x |
| to_double vs stod | 17.5 | 142.2 | 8.13x | 8.03-8.39x |

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 143.8 | 256.7 | 1.79x | 1.71-1.79x |
| fields vs string_view loop | 74.5 | 148.0 | 1.99x | 1.89-1.99x |
| split_strs vs vector<string> | 130.8 | 331.1 | 2.53x | 2.44-2.56x |
| split_next vs find loop | 76.6 | 197.0 | 2.57x | 2.57-2.91x |
| trim_prefix (hit) vs compare | 3.3 | 10.5 | 3.18x | 3.12-4.34x |
| trim_prefix (miss) vs compare | 3.7 | 19.6 | 5.30x | 3.34-5.30x |
| split_strs intern vs unordered_set | 434.2 | 1,441.8 | 3.32x | 3.28-3.34x |
| rcut (hit) vs rfind + views | 13.2 | 43.9 | 3.33x | 3.11-3.58x |
| rcut (miss) vs rfind + views | 13.3 | 44.6 | 3.35x | 2.87-5.64x |
| lines vs string_view loop | 47.3 | 179.1 | 3.79x | 3.13-3.79x |
| split vs string_view split | 51.5 | 206.1 | 4.00x | 3.92-4.01x |
| trim_suffix (hit) vs compare | 4.2 | 24.5 | 5.83x | 4.03-5.83x |
| trim_suffix (miss) vs compare | 3.2 | 13.9 | 4.34x | 4.31-4.48x |
| replace_all (shrink) vs find/append | 318.0 | 1,390.1 | 4.37x | 4.08-4.37x |
| cut (hit) vs find + views | 6.9 | 36.4 | 5.28x | 5.07-5.31x |
| cut (miss) vs find + views | 7.8 | 35.3 | 4.53x | 4.40-4.58x |
| replace_all (grow) vs find/append | 42.7 | 195.2 | 4.57x | 3.83-5.61x |
| join vs reserve+append | 13.3 | 63.9 | 4.80x | 4.70-4.99x |
| intern_slice vs unordered_set | 17.5 | 96.1 | 5.49x | 5.37-7.73x |
| trim_chars vs find_first/last_not_of | 11.7 | 78.9 | 6.74x | 6.36-8.08x |
| replace_first vs find/replace | 23.4 | 167.9 | 7.18x | 6.43-9.35x |
| count vs find loop | 44.7 | 548.5 | 12.27x | 12.04-12.31x |
| trim_left vs string_view trim | 5.7 | 70.5 | 12.37x | 10.61-13.41x |
| trim_right vs string_view trim [Str] | 5.8 | 79.6 | 13.72x | 13.27-15.08x |
| trim vs string_view trim [Str] | 7.0 | 96.1 | 13.73x | 13.07-13.73x |
| trim_right vs string_view trim | 5.5 | 76.1 | 13.84x | 13.73-14.63x |
| trim_left vs string_view trim [Str] | 4.6 | 65.4 | 14.22x | 11.89-15.57x |
| trim vs string_view trim | 6.9 | 98.9 | 14.33x | 12.60-14.33x |
| slice_trim vs string_view trim | 6.1 | 100.1 | 16.41x | 15.41-16.72x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 17.2 | 18.2 | 1.06x | 0.75-1.26x |
| split vs string_view split | 23.4 | 26.7 | 1.14x | 1.14-1.15x |
| replace_all (shrink) vs find/append | 44.7 | 52.8 | 1.18x | 0.83-1.18x |
| lines vs string_view loop | 19.3 | 24.8 | 1.28x | 1.28-1.69x |
| replace_all (grow) vs find/append | 38.3 | 55.6 | 1.45x | 1.24-1.46x |
| split_strs vs vector<string> | 35.3 | 51.1 | 1.45x | 1.43-1.48x |
| intern vs std::unordered_set | 30.4 | 45.1 | 1.48x | 1.46-1.48x |
| trim_chars vs find_first/last_not_of | 17.2 | 26.5 | 1.54x | 1.34-1.61x |
| split_next vs find loop | 13.7 | 23.6 | 1.72x | 1.69-1.77x |
| replace_first vs find/replace | 11.9 | 21.4 | 1.80x | 1.74-1.81x |
| trim_prefix (hit) vs compare | 2.1 | 4.0 | 1.90x | 1.68-2.08x |
| trim_prefix (miss) vs compare | 1.800 | 3.3 | 1.83x | 1.65-2.09x |
| trim_suffix (hit) vs compare | 1.600 | 3.2 | 2.00x | 2.00-2.33x |
| trim_suffix (miss) vs compare | 1.600 | 3.4 | 2.12x | 2.12-2.33x |
| split_strs intern vs unordered_set | 96.1 | 244.8 | 2.55x | 2.48-2.57x |
| cut (hit) vs find + views | 4.9 | 12.6 | 2.57x | 2.52-2.57x |
| cut (miss) vs find + views | 4.8 | 12.9 | 2.69x | 2.63-2.79x |
| count vs find loop | 9.1 | 32.2 | 3.54x | 3.54-3.61x |
| rcut (hit) vs rfind + views | 3.3 | 13.0 | 3.94x | 3.80-3.97x |
| rcut (miss) vs rfind + views | 2.4 | 15.6 | 6.50x | 6.08-6.50x |
| join vs reserve+append | 4.3 | 20.1 | 4.67x | 4.67-4.80x |
| intern_slice vs unordered_set | 18.4 | 115.1 | 6.26x | 5.40-6.39x |
| trim_right vs string_view trim | 3.8 | 34.1 | 8.97x | 8.97-10.79x |
| trim vs string_view trim | 6.3 | 57.5 | 9.13x | 9.11-9.48x |
| trim vs string_view trim [Str] | 6.3 | 58.6 | 9.30x | 8.95-9.43x |
| trim_right vs string_view trim [Str] | 2.8 | 27.4 | 9.79x | 9.10-10.68x |
| trim_left vs string_view trim [Str] | 2.2 | 24.8 | 11.27x | 8.50-11.76x |
| trim_left vs string_view trim | 2.2 | 25.4 | 11.55x | 10.33-11.55x |
| slice_trim vs string_view trim | 4.1 | 57.4 | 14.00x | 14.00-18.81x |
