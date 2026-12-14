# mystr C API vs std::string - clang-cl, native Windows, C++23

Date 2026-12-14 04:19. clang-cl Release, C++23, native Windows, x64. 50,000 calls per row. Pinned to core 3, the other benches running at the same time on their own cores. Desktop on mains power, High performance plan.
Runs made 2026-12-14 04:17:46 to 2026-12-14 04:19:03. Library and harness commit a048ee0 (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x |
| read file vs std::string | 139,150.0 | 138,740.0 | 1.00x | 0.95-1.06x |
| write file vs std::string | 2,313,895.0 | 2,399,110.0 | 1.04x | 0.97-1.18x |
| sub vs string_view::substr | 3.3 | 3.7 | 1.12x | 1.00-1.28x |
| to_i64 vs from_chars | 8.8 | 10.0 | 1.14x | 1.11-1.16x |
| to_i64 vs from_chars [Str] | 8.8 | 10.0 | 1.14x | 1.11-1.16x |
| sub vs string_view::substr [Str] | 3.2 | 3.7 | 1.16x | 0.87-1.33x |
| slice_to_i64 vs from_chars | 8.7 | 10.2 | 1.17x | 1.13-1.20x |
| builder vs += | 27.5 | 33.2 | 1.21x | 1.14-1.51x |
| sort_by (custom cmp) vs std::sort(cmp) | 557.5 | 688.3 | 1.23x | 1.05-1.35x |
| builder (reserved) vs += (reserved) | 22.1 | 29.4 | 1.33x | 1.30-1.42x |
| to_u64 vs from_chars | 9.0 | 12.0 | 1.33x | 1.24-1.36x |
| to_u64 vs from_chars [Str] | 8.8 | 11.8 | 1.34x | 1.34-1.34x |
| slice_to_u64 vs from_chars | 8.3 | 11.8 | 1.42x | 1.37-1.44x |
| from_u32 vs to_string | 12.2 | 17.6 | 1.44x | 1.36-1.47x |
| from_i32 vs to_string | 11.7 | 18.7 | 1.60x | 1.50-1.69x |
| from_i64 vs to_string | 13.4 | 22.9 | 1.71x | 1.63-1.82x |
| sort (qsort) vs std::sort | 204.9 | 381.7 | 1.86x | 1.83-1.89x |
| sort_desc vs std::sort greater | 198.3 | 383.7 | 1.93x | 1.68-2.17x |
| find_from (hit) vs find(pos) | 6.2 | 46.0 | 7.42x | 6.41-7.54x |
| find_from (miss) vs find(pos) | 40.5 | 81.0 | 2.00x | 1.91-2.15x |
| contains (hit) vs contains | 5.8 | 37.5 | 6.47x | 5.97-6.58x |
| contains (miss) vs contains | 36.5 | 79.0 | 2.16x | 2.15-2.82x |
| find_not_any (hit) vs find_first_not_of | 5.2 | 42.3 | 8.13x | 6.80-8.50x |
| find_not_any (miss) vs find_first_not_of | 27.8 | 60.4 | 2.17x | 2.09-2.19x |
| find (hit) vs find | 6.3 | 38.3 | 6.08x | 5.92-6.43x |
| find (miss) vs find | 36.8 | 81.1 | 2.20x | 2.16-2.27x |
| find (hit) vs find [Str] | 6.1 | 38.4 | 6.30x | 5.12-6.98x |
| find (miss) vs find [Str] | 36.5 | 81.1 | 2.22x | 2.19-2.32x |
| sort (mystr_sort) vs std::sort | 182.6 | 410.1 | 2.25x | 1.98-2.30x |
| eq_cstr vs == const char* | 17.4 | 41.0 | 2.36x | 2.19-2.48x |
| rfind_char (hit) vs rfind(char) | 12.1 | 28.6 | 2.36x | 2.24-3.06x |
| rfind_char (miss) vs rfind(char) | 11.9 | 28.7 | 2.41x | 2.29-2.54x |
| rfind_not_any (hit) vs find_last_not_of | 10.5 | 60.1 | 5.72x | 5.61-6.01x |
| rfind_not_any (miss) vs find_last_not_of | 25.3 | 59.8 | 2.36x | 2.23-2.66x |
| ends_with (hit) vs ends_with [Str] | 3.7 | 9.6 | 2.59x | 2.14-2.67x |
| ends_with (miss) vs ends_with [Str] | 3.7 | 9.3 | 2.51x | 2.38-2.79x |
| sort (std::sort+cmp) vs std::sort | 158.8 | 399.9 | 2.52x | 2.27-2.61x |
| ends_with (hit) vs ends_with | 3.6 | 9.4 | 2.61x | 2.54-3.72x |
| ends_with (miss) vs ends_with | 3.5 | 9.0 | 2.57x | 2.56-3.95x |
| starts_with (hit) vs starts_with | 3.3 | 8.5 | 2.58x | 2.45-3.69x |
| starts_with (miss) vs starts_with | 3.0 | 8.0 | 2.67x | 2.55-2.82x |
| from_slice vs string(string_view) | 5.4 | 14.7 | 2.72x | 2.50-3.26x |
| rfind (hit) vs rfind | 14.0 | 38.9 | 2.78x | 2.62-3.75x |
| rfind (miss) vs rfind | 13.4 | 38.1 | 2.84x | 2.72-3.95x |
| find_any (hit) vs find_first_of | 7.1 | 42.6 | 6.00x | 5.90-6.82x |
| find_any (miss) vs find_first_of | 19.7 | 59.4 | 3.02x | 2.87-3.11x |
| cmp vs compare [Str] | 6.0 | 18.5 | 3.08x | 3.00-3.24x |
| cmp_natural vs digit-run compare | 20.1 | 62.7 | 3.12x | 2.92-3.25x |
| starts_with_nocase (hit) vs std::equal | 4.1 | 15.7 | 3.83x | 2.71-4.29x |
| starts_with_nocase (miss) vs std::equal | 3.8 | 12.0 | 3.16x | 2.97-4.41x |
| push_str vs string() | 59.7 | 189.4 | 3.17x | 2.39-3.31x |
| cmp (operator<) vs compare [Str] | 6.2 | 19.7 | 3.18x | 3.00-4.52x |
| find_char (hit) vs find(char) | 6.0 | 20.2 | 3.37x | 3.21-3.47x |
| find_char (miss) vs find(char) | 7.1 | 28.8 | 4.06x | 3.58-4.88x |
| cmp vs compare | 6.0 | 20.8 | 3.47x | 3.00-4.33x |
| fmt vs snprintf | 36.1 | 129.0 | 3.57x | 3.57-4.09x |
| fmt vs std::format | 36.2 | 136.8 | 3.78x | 3.54-3.90x |
| cmp_nocase vs lexicographical_compare | 10.7 | 40.5 | 3.79x | 3.75-4.45x |
| hash vs std::hash | 67.0 | 257.1 | 3.84x | 3.36-3.97x |
| hash vs std::hash [Str] | 66.9 | 257.3 | 3.85x | 3.42-3.92x |
| rfind_any (hit) vs find_last_of | 15.0 | 60.4 | 4.03x | 3.60-4.34x |
| rfind_any (miss) vs find_last_of | 14.6 | 60.1 | 4.13x | 3.83-4.50x |
| rfind_any (hit) vs find_last_of [Str] | 15.1 | 61.3 | 4.06x | 4.01-4.69x |
| rfind_any (miss) vs find_last_of [Str] | 14.7 | 59.8 | 4.07x | 3.90-4.57x |
| ends_with_nocase (hit) vs std::equal | 4.4 | 19.2 | 4.36x | 4.00-5.43x |
| ends_with_nocase (miss) vs std::equal | 4.1 | 17.6 | 4.29x | 4.05-5.15x |
| new vs std::string [Str] | 43.2 | 192.5 | 4.46x | 3.68-4.62x |
| eq vs == | 4.4 | 20.7 | 4.70x | 4.17-5.00x |
| to_double vs from_chars | 20.9 | 99.1 | 4.74x | 4.67-4.87x |
| find_nocase (hit) vs std::search | 6.5 | 31.1 | 4.78x | 4.77-4.86x |
| find_nocase (miss) vs std::search | 31.8 | 186.6 | 5.87x | 5.77-6.00x |
| slice_to_double vs from_chars | 20.6 | 98.6 | 4.79x | 4.67-4.99x |
| new vs std::string | 43.2 | 207.4 | 4.80x | 3.81-4.90x |
| eq vs == [Str] | 4.2 | 20.7 | 4.93x | 4.36-5.00x |
| to_u64 vs stoull | 8.8 | 45.6 | 5.18x | 5.12-5.26x |
| to_u64 vs stoull [Str] | 8.5 | 44.8 | 5.27x | 5.17-5.28x |
| to_i64 vs stoll [Str] | 9.0 | 47.5 | 5.28x | 5.17-5.51x |
| to_i64 vs stoll | 8.9 | 47.1 | 5.29x | 4.93-5.39x |
| eq_nocase vs std::equal | 6.5 | 35.6 | 5.48x | 5.29-6.08x |
| to_double vs stod | 20.6 | 142.2 | 6.90x | 5.16-7.19x |
| to_lower vs std::transform | 21.8 | 167.7 | 7.69x | 6.83-9.57x |
| reverse vs string(rbegin, rend) | 18.6 | 156.7 | 8.42x | 7.02-9.64x |
| to_upper vs std::transform | 20.0 | 169.6 | 8.48x | 8.23-10.33x |
| replace_char vs std::replace | 16.9 | 192.1 | 11.37x | 11.26-15.51x |
| substr vs substr | 12.1 | 151.3 | 12.50x | 11.63-12.98x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.300 | 0.300 | 1.00x | 0.86-1.00x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.86-1.00x |
| write file vs std::string | 2,397,265.0 | 2,404,795.0 | 1.00x | 0.95-1.03x |
| read file vs std::string | 137,750.0 | 138,600.0 | 1.01x | 0.99-1.06x |
| sort_by (custom cmp) vs std::sort(cmp) | 161.4 | 165.6 | 1.03x | 0.96-1.07x |
| shakespeare split only (space) vs find loop | 27,179,300.0 | 29,113,700.0 | 1.07x | 1.05-1.13x |
| ends_with (hit) vs ends_with [Str] | 1.300 | 1.400 | 1.08x | 1.00-1.31x |
| ends_with (miss) vs ends_with [Str] | 1.300 | 1.400 | 1.08x | 1.00-1.08x |
| to_i64 vs from_chars | 8.8 | 9.9 | 1.12x | 1.08-1.15x |
| sort (qsort) vs std::sort | 116.3 | 133.0 | 1.14x | 1.11-1.25x |
| shakespeare load+split (space) vs std::string | 27,276,100.0 | 31,469,400.0 | 1.15x | 1.12-1.18x |
| to_i64 vs from_chars [Str] | 8.8 | 10.1 | 1.15x | 1.09-1.22x |
| ends_with (hit) vs ends_with | 1.200 | 1.400 | 1.17x | 1.17-1.28x |
| ends_with (miss) vs ends_with | 1.200 | 1.400 | 1.17x | 1.17-1.64x |
| shakespeare load+split (space) vs std::string [Str] | 26,571,100.0 | 31,088,400.0 | 1.17x | 1.16-1.27x |
| starts_with (hit) vs starts_with | 1.200 | 1.400 | 1.17x | 1.08-1.20x |
| starts_with (miss) vs starts_with | 1.200 | 1.400 | 1.17x | 1.17-1.54x |
| slice_to_i64 vs from_chars | 8.6 | 10.2 | 1.19x | 1.15-1.23x |
| cmp_natural vs digit-run compare | 17.1 | 21.2 | 1.24x | 1.21-1.30x |
| cmp_nocase vs lexicographical_compare | 7.4 | 9.5 | 1.28x | 1.28-1.28x |
| reverse vs string(rbegin, rend) | 8.7 | 11.2 | 1.29x | 0.94-1.31x |
| starts_with_nocase (hit) vs std::equal | 2.1 | 2.7 | 1.29x | 1.21-1.29x |
| starts_with_nocase (miss) vs std::equal | 1.900 | 2.6 | 1.37x | 1.27-1.42x |
| to_u64 vs from_chars | 8.6 | 11.6 | 1.35x | 1.31-1.36x |
| to_u64 vs from_chars [Str] | 8.6 | 11.6 | 1.35x | 1.30-1.36x |
| find_nocase (hit) vs std::search | 4.9 | 6.8 | 1.39x | 1.39-1.39x |
| find_nocase (miss) vs std::search | 6.9 | 9.4 | 1.36x | 1.32-1.38x |
| slice_to_u64 vs from_chars | 8.4 | 11.7 | 1.39x | 1.34-1.44x |
| from_u32 vs to_string | 12.5 | 18.1 | 1.45x | 1.36-1.47x |
| to_lower vs std::transform | 6.9 | 10.2 | 1.48x | 1.04-1.52x |
| eq_nocase vs std::equal | 4.7 | 7.1 | 1.51x | 1.44-1.65x |
| to_upper vs std::transform | 7.0 | 10.6 | 1.51x | 1.35-1.51x |
| replace_char vs std::replace | 8.4 | 12.8 | 1.52x | 1.49-1.60x |
| substr vs substr | 7.6 | 11.8 | 1.55x | 1.34-1.77x |
| find_char (hit) vs find(char) | 5.0 | 7.8 | 1.56x | 1.36-1.71x |
| find_char (miss) vs find(char) | 4.9 | 8.7 | 1.78x | 1.64-1.91x |
| sort (mystr_sort) vs std::sort | 83.3 | 131.8 | 1.58x | 1.58-1.67x |
| from_i32 vs to_string | 11.5 | 18.5 | 1.61x | 1.51-1.65x |
| sort_desc vs std::sort greater | 85.9 | 138.8 | 1.62x | 1.48-1.62x |
| shakespeare split to views (space) vs string_view find loop | 17,476,400.0 | 28,601,200.0 | 1.64x | 1.57-1.79x |
| push_str vs string() | 7.1 | 11.7 | 1.65x | 1.61-1.71x |
| from_i64 vs to_string | 13.5 | 23.0 | 1.70x | 1.62-1.72x |
| find_any (hit) vs find_first_of | 3.2 | 5.5 | 1.72x | 1.69-1.73x |
| find_any (miss) vs find_first_of | 2.3 | 7.1 | 3.09x | 3.00-3.09x |
| sort (std::sort+cmp) vs std::sort | 75.2 | 131.6 | 1.75x | 1.74-1.91x |
| ends_with_nocase (hit) vs std::equal | 2.4 | 4.4 | 1.83x | 1.56-1.83x |
| ends_with_nocase (miss) vs std::equal | 2.5 | 4.4 | 1.76x | 1.67-2.19x |
| new vs std::string [Str] | 4.0 | 7.2 | 1.80x | 1.66-1.80x |
| hash vs std::hash [Str] | 6.4 | 11.7 | 1.83x | 1.71-1.89x |
| new vs std::string | 3.9 | 7.4 | 1.90x | 1.63-2.05x |
| rfind_char (hit) vs rfind(char) | 3.7 | 7.1 | 1.92x | 1.61-1.95x |
| rfind_char (miss) vs rfind(char) | 3.6 | 8.7 | 2.42x | 2.15-2.42x |
| rfind_any (hit) vs find_last_of [Str] | 3.1 | 6.1 | 1.97x | 1.97-2.33x |
| rfind_any (miss) vs find_last_of [Str] | 2.2 | 7.2 | 3.27x | 3.00-3.52x |
| hash vs std::hash | 5.8 | 11.5 | 1.98x | 1.95-1.98x |
| rfind_any (hit) vs find_last_of | 3.0 | 6.1 | 2.00x | 1.74-2.48x |
| rfind_any (miss) vs find_last_of | 2.3 | 7.4 | 3.22x | 3.00-3.86x |
| find_from (hit) vs find(pos) | 5.4 | 11.2 | 2.07x | 1.88-2.24x |
| find_from (miss) vs find(pos) | 4.2 | 12.1 | 2.88x | 2.67-2.95x |
| find_not_any (hit) vs find_first_not_of | 2.5 | 5.2 | 2.08x | 2.04-2.42x |
| find_not_any (miss) vs find_first_not_of | 6.9 | 23.8 | 3.45x | 3.41-4.51x |
| builder (reserved) vs += (reserved) | 2.4 | 5.1 | 2.12x | 1.80-2.17x |
| cmp vs compare | 3.2 | 6.8 | 2.12x | 1.81-2.28x |
| builder vs += | 2.4 | 5.2 | 2.17x | 1.76-2.26x |
| cmp (operator<) vs compare [Str] | 3.0 | 6.8 | 2.27x | 2.19-2.28x |
| cmp vs compare [Str] | 3.0 | 6.8 | 2.27x | 2.20-2.28x |
| rfind_not_any (hit) vs find_last_not_of | 2.3 | 5.6 | 2.43x | 2.43-2.80x |
| rfind_not_any (miss) vs find_last_not_of | 6.4 | 23.6 | 3.69x | 3.63-3.78x |
| sub vs string_view::substr | 1.500 | 3.7 | 2.47x | 2.47-2.92x |
| eq vs == | 2.5 | 6.9 | 2.76x | 2.12-3.28x |
| sub vs string_view::substr [Str] | 1.300 | 3.6 | 2.77x | 2.40-3.00x |
| from_slice vs string(string_view) | 4.8 | 14.2 | 2.96x | 1.94-3.30x |
| shakespeare split only interned vs unordered_set | 48,870,800.0 | 144,446,700.0 | 2.96x | 2.81-3.38x |
| shakespeare load+split interned vs unordered_set | 51,961,000.0 | 154,197,100.0 | 2.97x | 2.72-3.21x |
| eq vs == [Str] | 2.1 | 6.8 | 3.24x | 2.26-3.40x |
| contains (hit) vs contains | 3.9 | 13.3 | 3.41x | 3.36-3.50x |
| contains (miss) vs contains | 3.3 | 14.8 | 4.48x | 4.47-4.59x |
| find (hit) vs find | 3.9 | 14.0 | 3.59x | 3.50-3.78x |
| find (miss) vs find | 3.5 | 15.4 | 4.40x | 4.31-4.56x |
| fmt vs snprintf | 36.2 | 132.8 | 3.67x | 3.57-3.71x |
| find (hit) vs find [Str] | 3.7 | 13.9 | 3.76x | 3.23-3.76x |
| find (miss) vs find [Str] | 3.4 | 15.2 | 4.47x | 4.00-4.53x |
| eq_cstr vs == const char* | 2.6 | 10.6 | 4.08x | 2.85-4.96x |
| fmt vs std::format | 36.4 | 165.8 | 4.55x | 4.17-5.50x |
| to_double vs from_chars | 20.7 | 96.8 | 4.68x | 4.63-4.81x |
| slice_to_double vs from_chars | 20.7 | 98.8 | 4.77x | 4.67-4.85x |
| to_u64 vs stoull [Str] | 8.9 | 46.1 | 5.18x | 5.08-8.59x |
| to_u64 vs stoull | 8.8 | 45.7 | 5.19x | 5.19-5.28x |
| to_i64 vs stoll [Str] | 8.9 | 46.5 | 5.22x | 5.21-5.26x |
| to_i64 vs stoll | 9.1 | 47.7 | 5.24x | 5.18-5.35x |
| rfind (hit) vs rfind | 2.4 | 13.4 | 5.58x | 5.40-6.09x |
| rfind (miss) vs rfind | 1.900 | 12.7 | 6.68x | 6.58-7.93x |
| to_double vs stod | 20.8 | 143.7 | 6.91x | 6.87-7.04x |

## Operations std::string has no single call for


### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| count (same find loop on mystr) vs find loop | 410.1 | 583.0 | 1.42x | 1.39-1.48x |
| intern vs std::unordered_set | 153.2 | 277.1 | 1.81x | 1.60-1.81x |
| split_next vs find loop | 95.5 | 189.6 | 1.99x | 1.92-2.18x |
| fields vs string_view loop | 63.1 | 154.9 | 2.45x | 2.34-2.45x |
| split_strs vs vector<string> | 118.0 | 293.2 | 2.48x | 2.42-2.54x |
| lines vs string_view loop | 49.0 | 154.2 | 3.15x | 2.80-3.21x |
| replace_all (shrink) vs find/append | 259.8 | 825.1 | 3.18x | 2.97-3.83x |
| rcut (hit) vs rfind + views | 12.6 | 40.7 | 3.23x | 3.08-3.52x |
| rcut (miss) vs rfind + views | 11.4 | 37.4 | 3.28x | 3.05-3.70x |
| trim_prefix (hit) vs compare | 4.4 | 14.9 | 3.39x | 3.17-5.70x |
| trim_prefix (miss) vs compare | 3.4 | 13.8 | 4.06x | 3.89-5.88x |
| split_strs intern vs unordered_set | 397.7 | 1,386.3 | 3.49x | 3.23-3.70x |
| trim_suffix (hit) vs compare | 3.9 | 15.6 | 4.00x | 3.90-5.90x |
| trim_suffix (miss) vs compare | 3.7 | 15.3 | 4.14x | 3.83-6.36x |
| replace_all (grow) vs find/append | 42.0 | 195.6 | 4.66x | 4.59-5.61x |
| split vs string_view split | 46.6 | 225.1 | 4.83x | 4.16-5.17x |
| cut (hit) vs find + views | 7.1 | 37.7 | 5.31x | 4.28-9.06x |
| cut (miss) vs find + views | 7.9 | 38.2 | 4.84x | 4.70-5.23x |
| join vs reserve+append | 13.6 | 67.4 | 4.96x | 4.50-5.06x |
| intern_slice vs unordered_set | 18.0 | 92.1 | 5.12x | 5.00-5.17x |
| replace_first vs find/replace | 24.6 | 174.2 | 7.08x | 6.13-8.04x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 13.7 | 106.0 | 7.74x | 7.09-8.00x |
| count vs find loop | 69.6 | 578.2 | 8.31x | 7.26-8.80x |
| trim_chars vs find_first/last_not_of | 8.2 | 79.3 | 9.67x | 8.85-9.95x |
| trim_left vs string_view trim [Str] | 7.1 | 70.9 | 9.99x | 9.69-11.15x |
| trim_left vs string_view trim | 6.6 | 70.4 | 10.67x | 8.54-12.69x |
| trim_right vs string_view trim | 7.0 | 78.7 | 11.24x | 11.08-12.68x |
| slice_trim vs string_view trim | 7.7 | 99.4 | 12.91x | 10.89-13.52x |
| trim vs string_view trim [Str] | 7.8 | 102.2 | 13.10x | 11.94-14.85x |
| trim_right vs string_view trim [Str] | 7.0 | 93.1 | 13.30x | 11.34-13.30x |
| trim vs string_view trim | 7.2 | 97.6 | 13.56x | 13.42-13.94x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 14.7 | 16.1 | 1.10x | 0.87-1.11x |
| intern vs std::unordered_set | 30.8 | 35.9 | 1.17x | 1.15-1.36x |
| count (same find loop on mystr) vs find loop | 26.3 | 32.4 | 1.23x | 1.04-1.23x |
| replace_first vs find/replace | 13.2 | 17.2 | 1.30x | 1.03-1.30x |
| split_strs vs vector<string> | 33.8 | 44.8 | 1.33x | 0.84-1.62x |
| split_next vs find loop | 15.5 | 21.1 | 1.36x | 0.97-1.36x |
| split vs string_view split | 18.8 | 26.0 | 1.38x | 1.38-1.39x |
| lines vs string_view loop | 11.7 | 16.4 | 1.40x | 1.40-1.42x |
| trim_chars vs find_first/last_not_of | 7.0 | 12.5 | 1.79x | 1.79-1.97x |
| replace_all (shrink) vs find/append | 20.4 | 42.5 | 2.08x | 2.03-2.10x |
| cut (hit) vs find + views | 5.1 | 11.3 | 2.22x | 2.20-2.24x |
| cut (miss) vs find + views | 5.2 | 12.2 | 2.35x | 1.58-2.35x |
| trim_prefix (hit) vs compare | 1.400 | 3.2 | 2.29x | 2.11-2.76x |
| trim_prefix (miss) vs compare | 1.300 | 2.9 | 2.23x | 2.16-2.73x |
| replace_all (grow) vs find/append | 23.7 | 53.2 | 2.24x | 1.86-2.33x |
| trim_suffix (hit) vs compare | 1.300 | 3.1 | 2.38x | 2.38-2.72x |
| trim_suffix (miss) vs compare | 1.300 | 3.1 | 2.38x | 2.14-2.88x |
| split_strs intern vs unordered_set | 80.3 | 233.2 | 2.90x | 2.77-3.07x |
| count vs find loop | 11.0 | 32.7 | 2.97x | 2.32-3.08x |
| rcut (hit) vs rfind + views | 3.8 | 11.4 | 3.00x | 3.00-3.33x |
| rcut (miss) vs rfind + views | 2.2 | 12.8 | 5.82x | 4.27-6.60x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 11.9 | 55.1 | 4.63x | 4.62-5.37x |
| join vs reserve+append | 3.3 | 16.9 | 5.12x | 4.66-6.24x |
| intern_slice vs unordered_set | 17.8 | 105.1 | 5.90x | 5.63-6.29x |
| trim_right vs string_view trim | 4.2 | 26.8 | 6.38x | 6.36-8.63x |
| trim_left vs string_view trim [Str] | 4.0 | 27.8 | 6.95x | 5.61-8.30x |
| trim_left vs string_view trim | 3.6 | 28.7 | 7.97x | 7.47-8.15x |
| trim_right vs string_view trim [Str] | 3.0 | 27.1 | 9.03x | 5.89-9.13x |
| slice_trim vs string_view trim | 6.1 | 58.4 | 9.57x | 7.89-9.73x |
| trim vs string_view trim | 5.8 | 56.4 | 9.72x | 8.97-10.13x |
| trim vs string_view trim [Str] | 5.8 | 56.9 | 9.81x | 8.83-10.20x |
