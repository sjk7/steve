# mystr::Str vs std::string - clang-cl, native Windows, C++23

Date 2026-12-13 08:06. clang-cl (LLVM 23) Release, C++23, native Windows, x64. 50,000 calls per row.
Runs made 2026-12-13 08:03:55 to 2026-12-13 08:06:31. Library and harness commit ac4a160 (E:\code\steve). Median of 5 whole runs.
A loss is a row under 1x in all 5 runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 10.6 | 9.7 | **0.92x** | 0.86-0.94x |
| len vs size() (in cache) | 0.3 | 0.3 | **0.97x** | 0.96-0.97x |
| len vs size() (in cache) [Str] | 0.3 | 0.3 | **0.97x** | 0.94-0.98x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with | 1.4 | 1.2 | **0.92x** | 0.88-0.92x |
| ends_with_nocase (hit) vs std::equal | 2.5 | 2.4 | **0.96x** | 0.95-0.96x |
| starts_with_nocase (hit) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.88-0.99x |
| len vs size() (in cache) | 0.3 | 0.3 | **0.98x** | 0.98-0.99x |
| len vs size() (in cache) [Str] | 0.3 | 0.3 | **0.98x** | 0.98-0.98x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 10.6 | 9.7 | **0.92x** | 0.86-0.94x |
| len vs size() (in cache) | 0.3 | 0.3 | **0.97x** | 0.96-0.97x |
| len vs size() (in cache) [Str] | 0.3 | 0.3 | **0.97x** | 0.94-0.98x |
| to_i64 vs from_chars | 10.1 | 9.7 | 0.97x † | 0.94-1.03x |
| slice_to_i64 vs from_chars | 10.0 | 10.2 | 0.99x † | 0.67-1.08x |
| write file vs std::string | 6,467,615.0 | 6,498,475.0 | 1.00x | 1.00-1.01x |
| read file vs std::string | 126,239.9 | 126,720.0 | 1.01x | 1.00-1.01x |
| to_u64 vs from_chars [Str] | 10.4 | 11.4 | 1.11x | 0.81-1.29x |
| sort_by (custom cmp) vs std::sort(cmp) | 517.1 | 596.7 | 1.15x | 1.08-1.25x |
| to_u64 vs from_chars | 9.2 | 11.1 | 1.21x | 1.07-1.21x |
| slice_to_u64 vs from_chars | 9.1 | 12.0 | 1.28x | 1.21-1.45x |
| starts_with (hit) vs starts_with | 2.8 | 3.6 | 1.29x | 0.93-1.76x |
| starts_with (miss) vs starts_with | 1.9 | 3.6 | 1.81x | 1.69-2.45x |
| sub vs string_view::substr [Str] | 2.7 | 3.4 | 1.30x | 1.02-1.47x |
| starts_with_nocase (hit) vs std::equal | 3.7 | 4.7 | 1.36x | 0.95-3.04x |
| starts_with_nocase (miss) vs std::equal | 2.7 | 4.6 | 1.73x | 1.57-2.49x |
| builder vs += | 19.2 | 25.2 | 1.39x | 1.10-1.64x |
| builder (reserved) vs += (reserved) | 17.4 | 24.9 | 1.40x | 1.34-1.69x |
| ends_with (hit) vs ends_with | 2.5 | 3.7 | 1.47x | 1.40-1.51x |
| ends_with (miss) vs ends_with | 2.6 | 3.9 | 1.42x | 1.29-2.14x |
| from_u32 vs to_string | 11.7 | 17.1 | 1.46x | 1.31-1.58x |
| find_char (hit) vs find(char) | 5.1 | 8.2 | 1.59x | 1.55-2.69x |
| find_char (miss) vs find(char) | 6.1 | 25.4 | 4.23x | 3.77-5.88x |
| from_i32 vs to_string | 11.7 | 18.3 | 1.60x | 1.51-1.69x |
| sub vs string_view::substr | 2.0 | 3.3 | 1.62x | 1.48-1.64x |
| find_from (hit) vs find(pos) | 4.8 | 37.6 | 7.33x | 5.68-23.88x |
| find_from (miss) vs find(pos) | 43.9 | 78.0 | 1.64x | 1.00-2.13x |
| sort (qsort) vs std::sort | 192.0 | 327.3 | 1.71x | 1.59-1.79x |
| from_i64 vs to_string | 13.0 | 23.8 | 1.75x | 1.67-2.19x |
| contains (hit) vs contains | 4.9 | 18.4 | 3.77x | 3.45-4.14x |
| contains (miss) vs contains | 38.8 | 72.0 | 1.78x | 1.70-1.88x |
| ends_with_nocase (hit) vs std::equal | 3.5 | 6.4 | 1.79x | 1.76-1.84x |
| ends_with_nocase (miss) vs std::equal | 3.5 | 6.3 | 1.78x | 1.70-2.19x |
| find (hit) vs find [Str] | 4.5 | 22.3 | 4.28x | 3.17-10.02x |
| find (miss) vs find [Str] | 37.8 | 67.8 | 1.79x | 1.73-2.30x |
| sort_desc vs std::sort greater | 168.5 | 305.9 | 1.79x | 1.74-2.56x |
| find_not_any (hit) vs find_first_not_of | 4.1 | 20.3 | 5.05x | 4.81-11.59x |
| find_not_any (miss) vs find_first_not_of | 27.3 | 48.3 | 1.80x | 1.69-2.24x |
| rfind_not_any (hit) vs find_last_not_of | 9.5 | 48.3 | 4.86x | 4.74-5.23x |
| rfind_not_any (miss) vs find_last_not_of | 26.2 | 49.4 | 1.81x | 1.56-2.13x |
| find (hit) vs find | 4.6 | 23.0 | 4.78x | 3.01-7.35x |
| find (miss) vs find | 39.2 | 71.8 | 1.83x | 1.66-1.89x |
| sort (mystr_sort) vs std::sort | 163.3 | 317.8 | 1.92x | 1.88-2.21x |
| rfind_char (hit) vs rfind(char) | 11.3 | 24.1 | 2.17x | 2.03-3.15x |
| rfind_char (miss) vs rfind(char) | 12.1 | 24.3 | 2.06x | 1.91-2.57x |
| sort (std::sort+cmp) vs std::sort | 153.1 | 321.1 | 2.09x | 1.91-2.33x |
| cmp_natural vs digit-run compare | 20.5 | 45.4 | 2.25x | 2.13-3.05x |
| rfind (hit) vs rfind | 13.8 | 32.4 | 2.36x | 1.75-3.72x |
| rfind (miss) vs rfind | 13.2 | 34.9 | 2.48x | 1.52-2.67x |
| cmp vs compare [Str] | 5.7 | 14.4 | 2.52x | 2.19-2.87x |
| eq_cstr vs == const char* | 12.9 | 34.4 | 2.61x | 1.63-3.37x |
| cmp (operator<) vs compare [Str] | 5.9 | 15.7 | 2.66x | 2.02-3.24x |
| find_any (hit) vs find_first_of | 5.4 | 19.4 | 3.63x | 3.45-9.29x |
| find_any (miss) vs find_first_of | 18.9 | 55.8 | 2.83x | 2.29-3.49x |
| cmp vs compare | 4.9 | 16.0 | 3.03x | 2.56-3.99x |
| push_str vs string() | 57.1 | 173.8 | 3.04x | 2.97-3.34x |
| rfind_any (hit) vs find_last_of [Str] | 15.7 | 56.8 | 3.54x | 3.22-3.74x |
| rfind_any (miss) vs find_last_of [Str] | 15.7 | 49.0 | 3.07x | 2.90-3.26x |
| cmp_nocase vs lexicographical_compare | 7.9 | 27.7 | 3.09x | 2.97-5.09x |
| rfind_any (hit) vs find_last_of | 14.0 | 50.5 | 3.62x | 3.27-3.75x |
| rfind_any (miss) vs find_last_of | 14.0 | 49.9 | 3.50x | 3.15-4.22x |
| from_slice vs string(string_view) | 3.7 | 13.4 | 3.51x | 2.51-3.63x |
| fmt vs snprintf | 36.3 | 134.5 | 3.71x | 3.50-3.99x |
| fmt vs std::format | 35.1 | 129.1 | 3.76x | 3.44-3.93x |
| hash vs std::hash [Str] | 59.6 | 236.9 | 4.13x | 3.81-4.62x |
| eq vs == [Str] | 4.0 | 16.7 | 4.15x | 3.95-4.38x |
| eq_nocase vs std::equal | 6.6 | 27.2 | 4.18x | 3.19-4.75x |
| to_double vs from_chars | 22.8 | 96.0 | 4.22x | 4.06-4.52x |
| find_nocase (hit) vs std::search | 5.6 | 24.5 | 4.27x | 4.15-4.42x |
| find_nocase (miss) vs std::search | 31.9 | 174.9 | 5.48x | 5.27-5.63x |
| hash vs std::hash | 55.0 | 238.4 | 4.29x | 3.84-4.87x |
| slice_to_double vs from_chars | 21.9 | 94.5 | 4.29x | 4.23-4.66x |
| to_u64 vs stoull [Str] | 10.0 | 46.7 | 4.31x | 4.06-4.84x |
| eq vs == | 3.0 | 13.9 | 4.57x | 4.25-6.24x |
| to_i64 vs stoll | 10.2 | 45.9 | 4.61x | 3.32-4.94x |
| to_i64 vs stoll [Str] | 10.3 | 47.4 | 4.62x | 2.99-4.78x |
| new vs std::string [Str] | 39.9 | 188.9 | 4.73x | 4.15-5.79x |
| to_u64 vs stoull | 9.6 | 45.2 | 4.74x | 4.31-5.98x |
| new vs std::string | 35.8 | 181.7 | 4.98x | 3.51-5.62x |
| to_double vs stod | 22.2 | 141.6 | 6.35x | 5.82-6.56x |
| to_lower vs std::transform | 17.8 | 178.6 | 10.06x | 7.53-11.62x |
| to_upper vs std::transform | 16.9 | 177.0 | 10.69x | 8.47-11.04x |
| reverse vs string(rbegin, rend) | 14.5 | 179.3 | 12.33x | 9.11-12.63x |
| substr vs substr | 9.8 | 134.0 | 13.13x | 12.62-15.04x |
| replace_char vs std::replace | 11.8 | 201.4 | 16.76x | 10.05-17.32x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with | 1.4 | 1.2 | **0.92x** | 0.88-0.92x |
| ends_with (miss) vs ends_with | 1.3 | 1.5 | 0.99x † | 0.95-1.24x |
| ends_with_nocase (hit) vs std::equal | 2.5 | 2.4 | **0.96x** | 0.95-0.96x |
| ends_with_nocase (miss) vs std::equal | 2.5 | 2.4 | 0.96x † | 0.96-1.16x |
| starts_with_nocase (hit) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.88-0.99x |
| starts_with_nocase (miss) vs std::equal | 1.7 | 1.6 | 0.96x † | 0.93-1.46x |
| to_i64 vs from_chars [Str] | 10.3 | 10.0 | 0.97x † | 0.89-1.13x |
| len vs size() (in cache) | 0.3 | 0.3 | **0.98x** | 0.98-0.99x |
| len vs size() (in cache) [Str] | 0.3 | 0.3 | **0.98x** | 0.98-0.98x |
| sort_by (custom cmp) vs std::sort(cmp) | 156.3 | 150.4 | 0.98x † | 0.96-1.02x |
| to_i64 vs from_chars | 9.9 | 9.7 | 0.98x † | 0.94-1.00x |
| read file vs std::string | 128,315.1 | 127,349.9 | 0.99x † | 0.98-1.03x |
| write file vs std::string | 6,461,550.0 | 6,460,810.0 | 1.00x | 0.99-1.01x |
| slice_to_i64 vs from_chars | 9.6 | 9.7 | 1.01x | 0.95-1.07x |
| to_u64 vs from_chars [Str] | 10.0 | 11.1 | 1.11x | 1.07-1.14x |
| find_nocase (hit) vs std::search | 6.2 | 7.3 | 1.20x | 1.14-1.24x |
| find_nocase (miss) vs std::search | 7.7 | 8.8 | 1.14x | 1.11-1.23x |
| starts_with (hit) vs starts_with | 1.1 | 1.3 | 1.15x | 1.11-1.15x |
| starts_with (miss) vs starts_with | 1.1 | 1.2 | 1.15x | 1.12-1.18x |
| to_u64 vs from_chars | 9.7 | 11.1 | 1.15x | 1.11-1.21x |
| sort (qsort) vs std::sort | 109.8 | 131.0 | 1.16x | 1.04-1.21x |
| cmp_natural vs digit-run compare | 19.1 | 21.4 | 1.18x | 1.05-1.36x |
| reverse vs string(rbegin, rend) | 8.5 | 10.0 | 1.18x | 1.00-1.24x |
| eq_nocase vs std::equal | 5.6 | 6.7 | 1.22x | 1.19-1.34x |
| slice_to_u64 vs from_chars | 9.2 | 11.4 | 1.23x | 1.06-1.30x |
| cmp_nocase vs lexicographical_compare | 7.3 | 9.2 | 1.29x | 1.20-1.43x |
| from_u32 vs to_string | 11.9 | 18.0 | 1.48x | 1.35-1.65x |
| to_upper vs std::transform | 6.2 | 9.2 | 1.48x | 1.40-1.58x |
| to_lower vs std::transform | 6.0 | 9.0 | 1.49x | 0.91-1.50x |
| replace_char vs std::replace | 7.7 | 11.5 | 1.51x | 1.44-1.57x |
| from_i32 vs to_string | 11.5 | 18.2 | 1.60x | 1.52-1.71x |
| sort_desc vs std::sort greater | 81.8 | 132.7 | 1.61x | 1.55-1.80x |
| new vs std::string [Str] | 3.9 | 6.4 | 1.62x | 1.60-1.70x |
| push_str vs string() | 6.7 | 10.8 | 1.62x | 1.57-1.81x |
| sort (mystr_sort) vs std::sort | 76.3 | 128.2 | 1.69x | 1.51-1.78x |
| find_any (hit) vs find_first_of | 3.2 | 5.5 | 1.70x | 1.67-2.15x |
| find_any (miss) vs find_first_of | 2.3 | 8.6 | 3.74x | 3.55-3.90x |
| find_char (hit) vs find(char) | 4.3 | 7.3 | 1.70x | 1.59-1.79x |
| find_char (miss) vs find(char) | 4.7 | 8.3 | 1.73x | 1.46-1.80x |
| hash vs std::hash [Str] | 6.4 | 10.6 | 1.71x | 1.26-1.85x |
| cmp (operator<) vs compare [Str] | 3.7 | 6.6 | 1.74x | 1.60-1.80x |
| cmp vs compare [Str] | 3.7 | 6.4 | 1.74x | 1.73-1.80x |
| rfind_any (hit) vs find_last_of [Str] | 3.4 | 6.0 | 1.75x | 1.41-1.79x |
| rfind_any (miss) vs find_last_of [Str] | 2.6 | 9.2 | 3.50x | 3.19-3.97x |
| sort (std::sort+cmp) vs std::sort | 72.2 | 129.1 | 1.77x | 1.73-1.81x |
| new vs std::string | 3.6 | 6.6 | 1.83x | 1.19-1.85x |
| from_i64 vs to_string | 13.4 | 24.9 | 1.86x | 1.71-3.01x |
| substr vs substr | 5.1 | 12.0 | 2.00x | 1.87-2.54x |
| hash vs std::hash | 5.3 | 10.8 | 2.05x | 2.01-2.38x |
| rfind_char (hit) vs rfind(char) | 3.6 | 7.5 | 2.06x | 2.00-2.29x |
| rfind_char (miss) vs rfind(char) | 3.6 | 10.5 | 2.83x | 2.68-2.97x |
| find_from (hit) vs find(pos) | 4.9 | 10.2 | 2.09x | 1.99-2.16x |
| find_from (miss) vs find(pos) | 4.2 | 11.6 | 2.70x | 2.25-2.84x |
| rfind_any (hit) vs find_last_of | 2.8 | 6.3 | 2.13x | 1.83-2.36x |
| rfind_any (miss) vs find_last_of | 2.2 | 8.9 | 4.17x | 3.78-4.70x |
| find_not_any (hit) vs find_first_not_of | 2.3 | 5.0 | 2.16x | 2.15-2.30x |
| find_not_any (miss) vs find_first_not_of | 6.9 | 23.3 | 3.41x | 3.28-3.57x |
| builder vs += | 2.3 | 5.0 | 2.21x | 2.01-2.37x |
| builder (reserved) vs += (reserved) | 2.3 | 5.1 | 2.26x | 2.14-4.14x |
| cmp vs compare | 2.8 | 6.4 | 2.30x | 2.30-2.31x |
| sub vs string_view::substr [Str] | 1.4 | 3.4 | 2.37x | 2.37-2.38x |
| eq vs == [Str] | 2.5 | 6.4 | 2.59x | 2.56-2.65x |
| rfind_not_any (hit) vs find_last_not_of | 2.1 | 5.3 | 2.60x | 2.55-2.64x |
| rfind_not_any (miss) vs find_last_not_of | 6.2 | 28.7 | 4.62x | 4.49-5.28x |
| find (hit) vs find [Str] | 4.5 | 12.3 | 2.74x | 2.25-2.86x |
| find (miss) vs find [Str] | 4.1 | 13.8 | 3.45x | 2.29-3.58x |
| eq vs == | 2.3 | 6.4 | 2.85x | 2.80-6.36x |
| contains (hit) vs contains | 4.0 | 12.1 | 2.98x | 2.90-3.03x |
| contains (miss) vs contains | 3.2 | 13.6 | 4.24x | 3.81-4.64x |
| sub vs string_view::substr | 1.1 | 3.4 | 3.00x | 2.98-3.24x |
| find (hit) vs find | 3.7 | 12.6 | 3.31x | 2.48-3.46x |
| find (miss) vs find | 3.2 | 13.4 | 4.11x | 4.05-4.15x |
| from_slice vs string(string_view) | 3.5 | 12.6 | 3.61x | 3.60-4.25x |
| fmt vs snprintf | 35.0 | 130.7 | 3.75x | 3.54-3.95x |
| eq_cstr vs == const char* | 2.5 | 10.5 | 4.19x | 4.08-5.18x |
| slice_to_double vs from_chars | 21.5 | 92.8 | 4.31x | 4.15-4.44x |
| to_i64 vs stoll [Str] | 10.9 | 45.7 | 4.33x | 3.65-4.79x |
| to_double vs from_chars | 21.6 | 94.1 | 4.34x | 4.14-4.37x |
| to_i64 vs stoll | 10.3 | 45.6 | 4.42x | 3.44-4.80x |
| fmt vs std::format | 34.7 | 163.8 | 4.54x | 2.70-5.07x |
| to_u64 vs stoull [Str] | 11.1 | 46.7 | 4.54x | 2.13-5.22x |
| to_u64 vs stoull | 9.7 | 46.0 | 4.84x | 4.57-10.65x |
| to_double vs stod | 21.6 | 145.2 | 6.53x | 6.27-6.96x |
| rfind (hit) vs rfind | 2.1 | 13.8 | 6.67x | 6.48-9.81x |
| rfind (miss) vs rfind | 1.5 | 14.3 | 9.29x | 6.56-11.25x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | replace_first vs find/replace | 18.3 | 15.6 | **0.86x** | 0.73-0.89x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| split_next vs find loop | 96.8 | 187.1 | 1.81x | 1.62-1.95x |
| intern vs std::unordered_set | 123.0 | 232.4 | 1.88x | 1.72-1.90x |
| cut (hit) vs find + views | 5.3 | 12.2 | 2.29x | 2.06-2.64x |
| cut (miss) vs find + views | 6.7 | 26.8 | 4.06x | 3.94-4.70x |
| fields vs string_view loop | 63.1 | 146.7 | 2.33x | 2.20-2.41x |
| split_strs vs vector<string> | 107.5 | 282.8 | 2.63x | 2.61-2.76x |
| rcut (hit) vs rfind + views | 11.8 | 33.3 | 2.72x | 2.56-3.17x |
| rcut (miss) vs rfind + views | 10.7 | 30.6 | 2.86x | 2.77-3.19x |
| replace_all (shrink) vs find/append | 283.3 | 850.1 | 2.86x | 2.68-3.01x |
| trim_suffix (hit) vs compare | 2.6 | 8.0 | 3.07x | 2.21-5.07x |
| trim_suffix (miss) vs compare | 2.6 | 8.0 | 3.01x | 2.91-4.15x |
| lines vs string_view loop | 47.9 | 147.1 | 3.08x | 2.53-3.47x |
| trim_prefix (hit) vs compare | 2.4 | 7.5 | 3.20x | 2.38-6.38x |
| trim_prefix (miss) vs compare | 2.3 | 7.2 | 3.16x | 2.95-4.82x |
| split_strs intern vs unordered_set | 354.4 | 1,314.7 | 3.72x | 3.66-3.79x |
| join vs reserve+append | 10.5 | 49.5 | 4.74x | 4.27-5.75x |
| split vs string_view split | 40.8 | 199.7 | 4.84x | 4.52-5.19x |
| intern_slice vs unordered_set | 16.9 | 91.0 | 5.15x | 5.14-7.67x |
| replace_all (grow) vs find/append | 40.7 | 207.1 | 5.29x | 3.79-6.09x |
| replace_first vs find/replace | 28.0 | 178.2 | 6.63x | 5.93-7.71x |
| count vs find loop | 69.7 | 552.1 | 8.26x | 7.85-8.57x |
| trim_left vs string_view trim [Str] | 3.4 | 28.9 | 8.55x | 8.25-15.60x |
| trim_left vs string_view trim | 4.3 | 34.7 | 8.61x | 6.82-10.78x |
| trim_chars vs find_first/last_not_of | 6.7 | 64.3 | 9.59x | 7.91-11.27x |
| trim_right vs string_view trim | 4.3 | 57.1 | 11.23x | 10.42-14.94x |
| trim_right vs string_view trim [Str] | 5.2 | 71.3 | 11.30x | 8.21-15.85x |
| slice_trim vs string_view trim | 6.1 | 85.4 | 12.56x | 10.83-15.07x |
| trim vs string_view trim [Str] | 6.4 | 83.8 | 12.69x | 12.41-15.85x |
| trim vs string_view trim | 5.8 | 80.8 | 13.13x | 7.66-14.32x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| replace_first vs find/replace | 18.3 | 15.6 | **0.86x** | 0.73-0.89x |
| fields vs string_view loop | 14.7 | 16.0 | 1.08x | 1.04-1.13x |
| intern vs std::unordered_set | 29.2 | 34.9 | 1.21x | 1.17-1.77x |
| split_strs vs vector<string> | 29.0 | 37.0 | 1.27x | 1.21-1.37x |
| lines vs string_view loop | 11.8 | 15.8 | 1.38x | 1.29-1.44x |
| split_next vs find loop | 14.2 | 19.5 | 1.38x | 1.31-1.43x |
| trim_chars vs find_first/last_not_of | 8.2 | 11.7 | 1.51x | 1.38-1.81x |
| trim_prefix (hit) vs compare | 1.6 | 2.8 | 1.81x | 1.68-1.82x |
| trim_prefix (miss) vs compare | 1.6 | 2.6 | 1.63x | 1.62-1.64x |
| replace_all (grow) vs find/append | 23.7 | 39.9 | 1.64x | 1.46-1.73x |
| trim_suffix (hit) vs compare | 1.6 | 2.8 | 1.80x | 1.12-1.80x |
| trim_suffix (miss) vs compare | 1.6 | 2.8 | 1.80x | 1.79-2.05x |
| replace_all (shrink) vs find/append | 19.8 | 37.0 | 1.90x | 1.73-1.97x |
| cut (hit) vs find + views | 5.2 | 10.7 | 2.08x | 1.46-2.23x |
| cut (miss) vs find + views | 5.2 | 11.6 | 2.25x | 1.99-2.25x |
| split vs string_view split | 11.1 | 25.1 | 2.27x | 2.06-2.29x |
| rcut (hit) vs rfind + views | 3.9 | 11.2 | 2.85x | 2.80-2.92x |
| rcut (miss) vs rfind + views | 2.4 | 13.5 | 5.62x | 5.54-5.85x |
| count vs find loop | 10.5 | 30.7 | 2.87x | 1.73-3.01x |
| split_strs intern vs unordered_set | 73.6 | 224.5 | 3.13x | 2.90-3.20x |
| intern_slice vs unordered_set | 17.2 | 87.9 | 5.09x | 4.82-5.18x |
| join vs reserve+append | 3.0 | 16.0 | 5.63x | 5.21-7.60x |
| trim_left vs string_view trim [Str] | 3.2 | 26.8 | 8.52x | 7.56-8.80x |
| trim_left vs string_view trim | 3.1 | 26.2 | 8.53x | 8.32-11.36x |
| trim_right vs string_view trim [Str] | 3.1 | 26.3 | 8.55x | 8.24-8.74x |
| trim vs string_view trim [Str] | 6.0 | 57.0 | 9.43x | 9.07-9.81x |
| slice_trim vs string_view trim | 5.6 | 55.3 | 9.69x | 9.51-10.01x |
| trim_right vs string_view trim | 2.6 | 26.0 | 10.08x | 9.79-11.00x |
| trim vs string_view trim | 5.6 | 58.2 | 10.34x | 9.48-11.21x |
