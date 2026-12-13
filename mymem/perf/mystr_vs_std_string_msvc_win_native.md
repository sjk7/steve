# mystr vs std::string: native Windows MSVC, C++23, Release

Date 2026-12-13. Intel Core i7-3770K @ 3.50GHz, desktop on mains power. MSVC 19.52 (cl.exe, Visual Studio 18 Build Tools), x64, C++23.
Library and harness commit 2171c82. Median of 5 whole runs.
Losses in bold; a dagger marks a loss that some run won (within noise).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 128,340.0 | 128,555.0 | 1.00x | 0.97-1.02x |
| write file vs std::string | 5,864,565.0 | 5,866,395.0 | 1.00x | 0.98-1.00x |
| len vs size() (in cache) | 0.8 | 0.8 | 1.05x | 0.81-1.71x |
| slice_to_i64 vs from_chars | 11.9 | 14.0 | 1.17x | 1.14-1.74x |
| slice_to_u64 vs from_chars | 10.3 | 14.2 | 1.25x | 0.87-1.39x |
| to_i64 vs from_chars | 10.7 | 13.7 | 1.28x | 1.20-1.61x |
| sub vs string_view::substr | 2.6 | 3.3 | 1.33x | 1.20-2.09x |
| rfind_not_any (hit) vs find_last_not_of | 12.7 | 57.4 | 4.59x | 4.27-5.28x |
| rfind_not_any (miss) vs find_last_not_of | 39.2 | 57.7 | 1.42x | 1.03-1.54x |
| find_not_any (hit) vs find_first_not_of | 5.1 | 32.5 | 5.67x | 4.25-13.21x |
| find_not_any (miss) vs find_first_not_of | 36.6 | 54.8 | 1.54x | 0.82-1.63x |
| from_i64 vs to_string | 18.0 | 28.0 | 1.56x | 1.27-1.65x |
| from_u32 vs to_string | 15.8 | 26.0 | 1.64x | 1.54-1.83x |
| to_u64 vs from_chars | 8.6 | 14.1 | 1.64x | 1.61-1.64x |
| builder (reserved) vs += (reserved) | 19.5 | 34.7 | 1.72x | 1.61-2.29x |
| builder vs += | 18.7 | 32.9 | 1.85x | 1.21-2.57x |
| from_i32 vs to_string | 12.6 | 24.7 | 1.96x | 1.82-2.93x |
| rfind (hit) vs rfind | 15.6 | 34.4 | 2.22x | 1.77-2.62x |
| rfind (miss) vs rfind | 16.3 | 35.6 | 2.19x | 2.13-2.92x |
| sort (mystr_sort) vs std::sort | 165.4 | 375.1 | 2.28x | 2.14-2.44x |
| rfind_char (hit) vs rfind(char) | 12.6 | 30.2 | 2.30x | 1.89-2.39x |
| rfind_char (miss) vs rfind(char) | 12.6 | 29.6 | 2.35x | 2.04-3.13x |
| ends_with_nocase (hit) vs std::equal | 3.3 | 7.4 | 2.32x | 1.32-3.07x |
| ends_with_nocase (miss) vs std::equal | 3.0 | 7.6 | 2.32x | 1.31-4.57x |
| starts_with (hit) vs starts_with | 3.3 | 8.7 | 2.83x | 2.16-4.79x |
| starts_with (miss) vs starts_with | 3.1 | 7.3 | 2.41x | 2.18-3.45x |
| starts_with_nocase (hit) vs std::equal | 2.3 | 6.2 | 2.41x | 1.90-3.22x |
| starts_with_nocase (miss) vs std::equal | 2.4 | 6.3 | 2.61x | 1.94-5.26x |
| find_char (hit) vs find(char) | 5.2 | 14.5 | 2.49x | 1.57-3.31x |
| find_char (miss) vs find(char) | 6.9 | 22.3 | 3.24x | 2.75-3.81x |
| sort (std::sort+cmp) vs std::sort | 155.5 | 390.1 | 2.49x | 2.40-2.76x |
| ends_with (hit) vs ends_with | 3.5 | 12.0 | 3.07x | 1.71-5.98x |
| ends_with (miss) vs ends_with | 2.9 | 9.3 | 2.60x | 2.02-3.80x |
| find_from (hit) vs find(pos) | 5.6 | 37.6 | 6.48x | 5.46-7.42x |
| find_from (miss) vs find(pos) | 26.9 | 78.7 | 2.93x | 2.77-3.33x |
| find_any (hit) vs find_first_of | 5.6 | 33.4 | 5.56x | 3.81-6.71x |
| find_any (miss) vs find_first_of | 16.6 | 49.4 | 2.97x | 2.65-3.82x |
| from_slice vs string(string_view) | 5.8 | 17.5 | 3.04x | 3.01-3.15x |
| fmt vs snprintf | 44.8 | 141.1 | 3.10x | 2.23-3.41x |
| rfind_any (hit) vs find_last_of | 19.5 | 67.7 | 3.10x | 3.04-3.48x |
| rfind_any (miss) vs find_last_of | 17.5 | 60.7 | 3.15x | 2.92-4.26x |
| eq_nocase vs std::equal | 7.2 | 24.0 | 3.15x | 2.55-3.86x |
| push_str vs string() | 57.7 | 186.0 | 3.24x | 2.80-3.54x |
| find (hit) vs find | 4.7 | 26.5 | 4.39x | 2.72-7.23x |
| find (miss) vs find | 23.7 | 77.6 | 3.28x | 2.99-3.56x |
| find_nocase (hit) vs std::search | 10.1 | 32.6 | 3.36x | 2.93-4.56x |
| find_nocase (miss) vs std::search | 47.6 | 293.1 | 6.16x | 5.47-7.13x |
| contains (hit) vs contains | 5.1 | 26.3 | 4.34x | 3.37-5.94x |
| contains (miss) vs contains | 24.0 | 83.4 | 3.45x | 3.18-5.24x |
| cmp_lex vs compare | 5.1 | 15.8 | 3.47x | 2.98-3.73x |
| cmp vs compare | 4.7 | 16.3 | 3.51x | 3.03-3.94x |
| fmt vs std::format | 48.8 | 171.1 | 3.55x | 2.09-7.63x |
| cmp_nocase vs lexicographical_compare | 8.5 | 30.5 | 3.60x | 3.24-5.08x |
| eq_cstr vs == const char* | 15.4 | 49.6 | 3.65x | 2.60-5.19x |
| hash vs std::hash | 62.9 | 254.6 | 4.03x | 3.84-4.26x |
| eq vs == | 3.6 | 18.6 | 4.51x | 3.24-6.53x |
| to_i64 vs stoll | 11.0 | 48.8 | 4.55x | 4.45-5.85x |
| new vs std::string | 38.0 | 185.3 | 4.89x | 3.44-5.35x |
| to_u64 vs stoull | 8.9 | 46.3 | 5.12x | 3.22-7.50x |
| slice_to_double vs from_chars | 18.2 | 130.5 | 6.89x | 6.30-7.26x |
| to_double vs from_chars | 17.9 | 123.7 | 7.02x | 4.74-7.27x |
| to_double vs stod | 18.7 | 150.6 | 7.95x | 7.70-8.32x |
| to_upper vs std::transform | 21.4 | 201.3 | 9.25x | 7.68-11.28x |
| to_lower vs std::transform | 21.0 | 205.2 | 9.77x | 9.15-20.94x |
| substr vs substr | 11.9 | 138.9 | 12.25x | 9.97-12.77x |
| reverse vs string(rbegin, rend) | 15.2 | 201.9 | 13.32x | 12.81-14.18x |
| replace_char vs std::replace | 15.0 | 230.2 | 15.51x | 10.07-40.41x |
| hash cached vs std::hash | 2.0 | 96.7 | 47.98x | 31.07-56.77x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 126,135.0 | 126,235.0 | 1.01x | 0.97-1.05x |
| write file vs std::string | 5,788,795.0 | 5,883,560.0 | 1.01x | 0.99-1.02x |
| starts_with (hit) vs starts_with | 1.4 | 1.4 | 1.06x | 1.06-1.20x |
| starts_with (miss) vs starts_with | 1.2 | 1.4 | 1.24x | 1.24-1.25x |
| starts_with_nocase (hit) vs std::equal | 1.9 | 2.1 | 1.10x | 0.99-1.56x |
| starts_with_nocase (miss) vs std::equal | 1.3 | 1.5 | 1.16x | 0.81-1.56x |
| ends_with (hit) vs ends_with | 1.4 | 1.5 | 1.11x | 1.11-1.12x |
| ends_with (miss) vs ends_with | 1.2 | 1.5 | 1.30x | 0.97-1.41x |
| slice_to_i64 vs from_chars | 12.6 | 13.6 | 1.11x | 0.91-1.51x |
| slice_to_u64 vs from_chars | 11.7 | 14.9 | 1.22x | 1.08-1.47x |
| replace_char vs std::replace | 13.5 | 16.8 | 1.24x | 1.03-1.28x |
| rfind_not_any (hit) vs find_last_not_of | 2.5 | 6.7 | 2.58x | 2.16-2.71x |
| rfind_not_any (miss) vs find_last_not_of | 20.8 | 25.8 | 1.26x | 1.21-1.51x |
| find_nocase (hit) vs std::search | 11.0 | 16.4 | 2.00x | 1.49-2.38x |
| find_nocase (miss) vs std::search | 16.6 | 17.2 | 1.27x | 1.04-1.47x |
| ends_with_nocase (hit) vs std::equal | 1.7 | 2.0 | 1.28x | 1.09-1.44x |
| ends_with_nocase (miss) vs std::equal | 1.5 | 2.6 | 1.56x | 1.04-1.98x |
| push_str vs string() | 13.1 | 16.8 | 1.28x | 0.86-2.22x |
| to_i64 vs from_chars | 10.7 | 13.7 | 1.28x | 0.80-1.47x |
| eq_nocase vs std::equal | 6.6 | 8.5 | 1.29x | 0.70-1.30x |
| find_not_any (hit) vs find_first_not_of | 3.2 | 6.6 | 2.03x | 1.86-2.08x |
| find_not_any (miss) vs find_first_not_of | 17.0 | 24.3 | 1.43x | 1.41-1.64x |
| len vs size() (in cache) | 0.6 | 0.8 | 1.50x | 1.46-1.51x |
| to_u64 vs from_chars | 8.7 | 14.4 | 1.56x | 1.02-1.69x |
| from_i64 vs to_string | 17.4 | 28.2 | 1.62x | 1.58-1.70x |
| from_u32 vs to_string | 15.9 | 25.8 | 1.62x | 1.58-2.39x |
| sort (std::sort+cmp) vs std::sort | 90.1 | 151.8 | 1.68x | 1.65-2.11x |
| cmp_nocase vs lexicographical_compare | 8.0 | 14.6 | 1.72x | 1.39-2.02x |
| new vs std::string | 4.8 | 13.9 | 1.80x | 1.67-3.06x |
| from_i32 vs to_string | 12.6 | 22.8 | 1.82x | 1.75-1.88x |
| find_char (hit) vs find(char) | 4.6 | 8.6 | 1.83x | 1.75-1.98x |
| find_char (miss) vs find(char) | 4.6 | 9.7 | 2.10x | 2.04-2.32x |
| reverse vs string(rbegin, rend) | 7.3 | 14.2 | 1.93x | 0.99-1.99x |
| substr vs substr | 6.6 | 13.1 | 1.95x | 1.81-2.65x |
| to_upper vs std::transform | 7.9 | 15.2 | 1.96x | 1.89-2.47x |
| sub vs string_view::substr | 1.4 | 2.8 | 2.05x | 2.04-2.24x |
| find_from (hit) vs find(pos) | 5.6 | 11.5 | 2.06x | 1.96-2.73x |
| find_from (miss) vs find(pos) | 4.9 | 13.2 | 2.68x | 2.67-3.06x |
| sort (mystr_sort) vs std::sort | 75.8 | 159.3 | 2.10x | 2.02-2.26x |
| to_lower vs std::transform | 7.7 | 16.5 | 2.10x | 1.64-2.14x |
| hash vs std::hash | 6.4 | 13.9 | 2.15x | 2.08-2.82x |
| cmp_lex vs compare | 3.0 | 7.5 | 2.37x | 1.27-2.86x |
| rfind_char (hit) vs rfind(char) | 3.1 | 7.9 | 2.60x | 2.58-3.56x |
| rfind_char (miss) vs rfind(char) | 2.4 | 9.7 | 3.96x | 3.85-4.26x |
| fmt vs snprintf | 62.4 | 163.9 | 2.63x | 1.45-4.78x |
| builder (reserved) vs += (reserved) | 2.5 | 8.3 | 2.92x | 1.89-5.53x |
| cmp vs compare | 2.4 | 7.3 | 3.04x | 3.04-3.78x |
| from_slice vs string(string_view) | 5.6 | 17.3 | 3.07x | 2.29-4.13x |
| find (hit) vs find | 4.4 | 13.9 | 3.12x | 2.18-3.34x |
| find (miss) vs find | 3.8 | 17.1 | 4.19x | 2.88-5.03x |
| find_any (hit) vs find_first_of | 3.9 | 12.2 | 3.13x | 2.86-3.54x |
| find_any (miss) vs find_first_of | 3.0 | 14.9 | 4.99x | 4.95-6.85x |
| rfind (hit) vs rfind | 4.1 | 14.7 | 3.58x | 2.82-4.30x |
| rfind (miss) vs rfind | 5.7 | 13.8 | 3.69x | 2.20-4.58x |
| eq vs == | 2.2 | 8.1 | 3.59x | 3.07-3.68x |
| rfind_any (hit) vs find_last_of | 3.3 | 11.8 | 3.60x | 3.40-6.27x |
| rfind_any (miss) vs find_last_of | 2.5 | 15.7 | 6.28x | 6.09-8.44x |
| contains (hit) vs contains | 4.0 | 14.4 | 3.68x | 3.64-3.74x |
| contains (miss) vs contains | 3.5 | 16.0 | 4.55x | 4.44-4.58x |
| builder vs += | 2.6 | 14.4 | 4.03x | 2.65-6.92x |
| fmt vs std::format | 44.7 | 187.3 | 4.07x | 3.42-5.91x |
| to_i64 vs stoll | 11.2 | 47.2 | 4.45x | 2.86-5.60x |
| eq_cstr vs == const char* | 2.6 | 11.4 | 4.51x | 4.27-8.54x |
| hash cached vs std::hash | 1.0 | 5.4 | 5.35x | 5.11-5.71x |
| to_u64 vs stoull | 8.6 | 45.5 | 5.36x | 4.99-6.94x |
| to_double vs from_chars | 18.8 | 131.5 | 6.71x | 3.79-7.59x |
| slice_to_double vs from_chars | 18.1 | 130.2 | 7.10x | 6.78-7.21x |
| to_double vs stod | 18.5 | 151.9 | 8.23x | 7.87-11.49x |

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | split vs string_view split | 30.1 | 26.2 | **0.89x** † | 0.77-1.08x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 142.6 | 258.0 | 1.79x | 0.98-1.85x |
| fields vs string_view loop | 77.7 | 151.6 | 1.93x | 0.69-2.00x |
| split_next vs find loop | 87.0 | 198.1 | 2.23x | 2.06-2.39x |
| split_strs vs vector<string> | 136.6 | 359.0 | 2.53x | 2.09-2.69x |
| rcut (hit) vs rfind + views | 16.4 | 46.5 | 3.48x | 1.37-3.77x |
| rcut (miss) vs rfind + views | 13.4 | 33.9 | 2.58x | 1.61-6.47x |
| split_strs intern vs unordered_set | 473.7 | 1,624.0 | 3.29x | 3.10-3.89x |
| cut (hit) vs find + views | 5.8 | 22.9 | 4.08x | 2.79-11.62x |
| cut (miss) vs find + views | 8.3 | 30.2 | 3.66x | 3.16-5.39x |
| trim_suffix (hit) vs compare | 2.8 | 12.0 | 3.67x | 3.13-8.19x |
| trim_suffix (miss) vs compare | 3.0 | 13.3 | 4.45x | 3.04-7.69x |
| lines vs string_view loop | 46.5 | 174.8 | 3.78x | 3.19-5.83x |
| replace_all (shrink) vs find/append | 280.4 | 1,025.3 | 3.83x | 3.30-4.15x |
| split vs string_view split | 55.2 | 216.6 | 3.83x | 3.11-4.07x |
| trim_prefix (hit) vs compare | 3.1 | 9.8 | 4.14x | 2.71-13.32x |
| trim_prefix (miss) vs compare | 2.3 | 10.8 | 4.87x | 3.53-15.66x |
| join vs reserve+append | 12.3 | 57.3 | 4.73x | 4.58-5.04x |
| replace_all (grow) vs find/append | 41.6 | 230.4 | 5.54x | 4.72-6.17x |
| intern_slice vs unordered_set | 17.7 | 113.7 | 6.26x | 6.14-7.19x |
| trim_chars vs find_first/last_not_of | 11.9 | 88.1 | 6.67x | 6.21-10.14x |
| replace_first vs find/replace | 27.8 | 203.4 | 7.07x | 5.71-10.73x |
| count vs find loop | 44.2 | 583.1 | 12.95x | 5.96-14.02x |
| trim vs string_view trim | 6.7 | 103.2 | 15.45x | 12.50-16.08x |
| trim_left vs string_view trim | 3.7 | 54.9 | 15.56x | 13.46-18.14x |
| trim_right vs string_view trim | 4.0 | 76.4 | 18.94x | 13.81-29.29x |
| slice_trim vs string_view trim | 4.9 | 98.1 | 19.52x | 18.51-26.18x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| split vs string_view split | 30.1 | 26.2 | **0.89x** † | 0.77-1.08x |
| fields vs string_view loop | 16.5 | 16.9 | 1.04x | 0.90-1.30x |
| replace_first vs find/replace | 18.9 | 21.6 | 1.12x | 1.00-1.19x |
| replace_all (shrink) vs find/append | 44.2 | 53.7 | 1.21x | 1.19-1.23x |
| split_next vs find loop | 16.7 | 22.4 | 1.33x | 1.11-1.38x |
| split_strs vs vector<string> | 42.1 | 65.2 | 1.37x | 1.31-2.70x |
| replace_all (grow) vs find/append | 37.2 | 54.6 | 1.46x | 1.43-1.56x |
| intern vs std::unordered_set | 30.0 | 46.4 | 1.53x | 1.49-1.58x |
| lines vs string_view loop | 11.9 | 20.5 | 1.76x | 1.60-2.17x |
| trim_prefix (hit) vs compare | 1.4 | 2.6 | 1.91x | 1.82-1.91x |
| trim_prefix (miss) vs compare | 1.4 | 2.5 | 1.82x | 1.80-1.83x |
| trim_chars vs find_first/last_not_of | 11.7 | 21.4 | 1.84x | 1.80-2.97x |
| cut (hit) vs find + views | 5.7 | 11.9 | 2.09x | 2.09-2.93x |
| cut (miss) vs find + views | 5.7 | 12.4 | 2.18x | 1.51-2.27x |
| trim_suffix (hit) vs compare | 1.4 | 2.9 | 2.15x | 2.13-2.18x |
| trim_suffix (miss) vs compare | 1.2 | 3.0 | 2.43x | 2.14-4.04x |
| split_strs intern vs unordered_set | 103.9 | 268.9 | 2.48x | 1.81-2.88x |
| rcut (hit) vs rfind + views | 3.5 | 12.4 | 3.57x | 3.47-3.66x |
| rcut (miss) vs rfind + views | 2.4 | 13.6 | 5.45x | 2.53-6.23x |
| count vs find loop | 8.2 | 32.2 | 3.98x | 1.67-4.03x |
| join vs reserve+append | 4.2 | 23.1 | 4.86x | 4.46-15.18x |
| intern_slice vs unordered_set | 17.8 | 119.8 | 6.73x | 5.86-8.22x |
| trim vs string_view trim | 6.5 | 59.3 | 9.17x | 9.14-10.73x |
| trim_right vs string_view trim | 2.4 | 27.5 | 11.27x | 10.97-11.39x |
| trim_left vs string_view trim | 2.2 | 26.0 | 12.02x | 12.00-22.90x |
| slice_trim vs string_view trim | 4.1 | 59.7 | 14.66x | 12.96-14.96x |
