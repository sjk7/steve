# mystr::Str vs std::string - MSVC, native Windows, C++23

Date 2026-12-13 08:01. MSVC (cl.exe) Release, C++23, native Windows, x64. 50,000 calls per row.
Runs made 2026-12-13 07:58:40 to 2026-12-13 08:01:24. Library and harness commit 0bb0365 (E:\code\steve) + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all 5 runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.5 | 0.5 | 1.00x | 1.00-1.03x |
| len vs size() (in cache) [Str] | 0.5 | 0.5 | 1.00x | 0.54-1.01x |
| read file vs std::string | 126,019.9 | 125,980.0 | 1.00x | 0.98-1.02x |
| write file vs std::string | 6,700,825.0 | 6,681,250.0 | 1.00x | 0.98-1.01x |
| sub vs string_view::substr [Str] | 2.8 | 3.2 | 1.11x | 0.98-1.24x |
| slice_to_i64 vs from_chars | 11.3 | 13.6 | 1.19x | 0.89-1.26x |
| to_i64 vs from_chars | 11.0 | 13.3 | 1.22x | 1.17-1.42x |
| sub vs string_view::substr | 2.7 | 3.2 | 1.26x | 0.83-1.31x |
| to_u64 vs from_chars [Str] | 9.8 | 13.3 | 1.28x | 1.24-1.46x |
| to_i64 vs from_chars [Str] | 10.6 | 13.2 | 1.29x | 0.98-1.30x |
| sort_by (custom cmp) vs std::sort(cmp) | 511.1 | 684.5 | 1.32x | 0.92-1.59x |
| find_not_any (hit) vs find_first_not_of | 4.0 | 20.3 | 5.32x | 4.36-17.25x |
| find_not_any (miss) vs find_first_not_of | 35.5 | 47.9 | 1.41x | 1.31-1.68x |
| rfind_not_any (hit) vs find_last_not_of | 12.1 | 60.6 | 5.08x | 4.36-5.19x |
| rfind_not_any (miss) vs find_last_not_of | 36.7 | 52.2 | 1.42x | 1.38-1.65x |
| slice_to_u64 vs from_chars | 8.7 | 13.3 | 1.46x | 1.35-1.68x |
| to_u64 vs from_chars | 8.4 | 12.8 | 1.49x | 1.49-1.56x |
| from_i64 vs to_string | 17.1 | 26.4 | 1.55x | 1.51-1.60x |
| from_u32 vs to_string | 15.2 | 25.0 | 1.63x | 1.10-1.82x |
| ends_with_nocase (hit) vs std::equal | 3.0 | 4.9 | 1.90x | 1.57-5.64x |
| ends_with_nocase (miss) vs std::equal | 2.8 | 5.3 | 1.73x | 1.61-2.43x |
| sort_desc vs std::sort greater | 200.6 | 343.5 | 1.73x | 1.41-1.77x |
| builder (reserved) vs += (reserved) | 18.0 | 31.5 | 1.79x | 1.59-1.92x |
| from_i32 vs to_string | 12.1 | 21.7 | 1.79x | 1.73-2.33x |
| sort (qsort) vs std::sort | 183.4 | 353.9 | 1.85x | 1.66-2.13x |
| starts_with_nocase (hit) vs std::equal | 2.5 | 4.0 | 1.85x | 1.30-5.66x |
| starts_with_nocase (miss) vs std::equal | 2.3 | 3.9 | 1.89x | 1.66-3.76x |
| builder vs += | 16.8 | 32.0 | 1.88x | 1.69-2.48x |
| starts_with (hit) vs starts_with | 3.1 | 6.9 | 2.25x | 1.23-4.54x |
| starts_with (miss) vs starts_with | 2.2 | 4.1 | 1.88x | 1.61-4.16x |
| ends_with (hit) vs ends_with | 2.9 | 5.8 | 1.93x | 1.28-2.18x |
| ends_with (miss) vs ends_with | 2.9 | 6.6 | 2.27x | 1.40-3.33x |
| sort (mystr_sort) vs std::sort | 171.0 | 332.9 | 1.93x | 1.93-2.10x |
| rfind_char (hit) vs rfind(char) | 12.0 | 32.9 | 2.24x | 1.69-3.34x |
| rfind_char (miss) vs rfind(char) | 12.6 | 26.2 | 2.18x | 2.02-2.74x |
| rfind (hit) vs rfind | 15.6 | 33.1 | 2.24x | 1.87-3.57x |
| rfind (miss) vs rfind | 15.6 | 33.3 | 2.28x | 1.82-2.45x |
| sort (std::sort+cmp) vs std::sort | 145.4 | 344.6 | 2.30x | 1.53-2.49x |
| cmp (operator<) vs compare [Str] | 6.4 | 14.9 | 2.34x | 2.13-3.12x |
| find_char (hit) vs find(char) | 5.2 | 12.1 | 2.34x | 1.35-3.52x |
| find_char (miss) vs find(char) | 6.7 | 23.7 | 3.74x | 3.08-3.89x |
| cmp_natural vs digit-run compare | 17.7 | 47.2 | 2.61x | 2.35-3.16x |
| eq_cstr vs == const char* | 14.7 | 39.0 | 2.65x | 2.30-2.85x |
| fmt vs snprintf | 44.3 | 128.9 | 2.92x | 2.78-3.03x |
| rfind_any (hit) vs find_last_of [Str] | 18.8 | 60.8 | 3.33x | 2.86-3.68x |
| rfind_any (miss) vs find_last_of [Str] | 19.7 | 65.4 | 2.96x | 2.80-3.41x |
| find_from (hit) vs find(pos) | 5.4 | 35.6 | 6.73x | 5.69-8.81x |
| find_from (miss) vs find(pos) | 25.6 | 80.7 | 3.00x | 2.76-3.19x |
| contains (hit) vs contains | 5.3 | 33.7 | 6.72x | 5.28-11.65x |
| contains (miss) vs contains | 23.7 | 78.1 | 3.04x | 2.51-3.30x |
| rfind_any (hit) vs find_last_of | 17.1 | 52.0 | 3.04x | 2.65-3.83x |
| rfind_any (miss) vs find_last_of | 17.8 | 59.5 | 3.33x | 2.15-5.22x |
| cmp vs compare [Str] | 5.3 | 16.2 | 3.05x | 2.46-3.32x |
| find (hit) vs find [Str] | 5.7 | 37.3 | 6.10x | 3.51-7.47x |
| find (miss) vs find [Str] | 24.2 | 73.6 | 3.05x | 2.94-3.27x |
| from_slice vs string(string_view) | 5.5 | 16.4 | 3.06x | 2.08-3.10x |
| cmp vs compare | 5.3 | 15.1 | 3.08x | 2.44-5.61x |
| find (hit) vs find | 5.6 | 17.1 | 3.74x | 3.01-7.43x |
| find (miss) vs find | 23.7 | 76.5 | 3.23x | 2.78-3.32x |
| cmp_nocase vs lexicographical_compare | 8.4 | 29.5 | 3.24x | 2.31-3.64x |
| push_str vs string() | 52.3 | 175.8 | 3.31x | 3.18-3.62x |
| find_any (hit) vs find_first_of | 5.5 | 23.0 | 3.92x | 3.75-7.91x |
| find_any (miss) vs find_first_of | 16.3 | 55.4 | 3.43x | 2.81-3.98x |
| fmt vs std::format | 45.0 | 167.7 | 3.63x | 3.42-5.42x |
| eq_nocase vs std::equal | 6.7 | 26.5 | 3.93x | 2.62-4.22x |
| hash vs std::hash [Str] | 60.4 | 237.6 | 3.94x | 3.40-4.07x |
| hash vs std::hash | 59.9 | 241.6 | 4.05x | 3.24-4.19x |
| find_nocase (hit) vs std::search | 7.1 | 29.0 | 4.08x | 3.40-4.44x |
| find_nocase (miss) vs std::search | 43.7 | 293.2 | 6.71x | 6.37-8.71x |
| to_i64 vs stoll | 11.1 | 45.8 | 4.23x | 3.85-4.88x |
| eq vs == [Str] | 4.0 | 17.0 | 4.25x | 3.64-6.68x |
| new vs std::string | 40.5 | 175.6 | 4.36x | 2.37-4.94x |
| to_i64 vs stoll [Str] | 10.6 | 45.8 | 4.42x | 4.27-4.59x |
| to_u64 vs stoull [Str] | 9.6 | 43.7 | 4.47x | 4.23-4.60x |
| new vs std::string [Str] | 39.0 | 180.4 | 4.50x | 4.33-5.27x |
| to_u64 vs stoull | 8.6 | 43.4 | 5.06x | 4.67-5.37x |
| to_double vs from_chars | 18.1 | 128.4 | 6.89x | 5.10-7.52x |
| eq vs == | 2.8 | 19.8 | 6.91x | 5.01-8.24x |
| slice_to_double vs from_chars | 17.9 | 122.7 | 7.05x | 6.84-7.46x |
| to_double vs stod | 17.1 | 146.9 | 8.58x | 8.18-10.82x |
| to_upper vs std::transform | 20.6 | 196.5 | 9.51x | 7.76-11.49x |
| to_lower vs std::transform | 20.2 | 202.3 | 10.16x | 9.57-11.01x |
| reverse vs string(rbegin, rend) | 14.5 | 165.6 | 11.37x | 10.71-12.06x |
| substr vs substr | 11.3 | 133.7 | 12.16x | 11.26-12.71x |
| replace_char vs std::replace | 12.5 | 245.1 | 18.53x | 13.33-27.25x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.5 | 0.5 | 1.00x | 1.00-1.01x |
| read file vs std::string | 127,280.1 | 127,405.0 | 1.00x | 0.99-1.05x |
| len vs size() (in cache) [Str] | 0.5 | 0.5 | 1.01x | 0.96-1.83x |
| write file vs std::string | 6,533,045.0 | 6,638,800.0 | 1.01x | 1.00-1.02x |
| ends_with (hit) vs ends_with | 1.4 | 1.4 | 1.06x | 1.03-1.26x |
| ends_with (miss) vs ends_with | 1.4 | 1.4 | 1.06x | 1.06-1.09x |
| starts_with (hit) vs starts_with | 1.4 | 1.5 | 1.09x | 1.09-1.37x |
| starts_with (miss) vs starts_with | 1.2 | 1.5 | 1.27x | 1.27-1.27x |
| slice_to_i64 vs from_chars | 11.4 | 12.9 | 1.14x | 0.93-1.19x |
| starts_with_nocase (hit) vs std::equal | 1.2 | 1.3 | 1.14x | 1.14-1.15x |
| starts_with_nocase (miss) vs std::equal | 1.2 | 1.4 | 1.17x | 1.17-1.18x |
| to_i64 vs from_chars | 11.1 | 13.2 | 1.18x | 1.08-1.29x |
| ends_with_nocase (hit) vs std::equal | 1.5 | 1.8 | 1.29x | 1.17-1.29x |
| ends_with_nocase (miss) vs std::equal | 1.4 | 1.8 | 1.31x | 1.31-1.95x |
| to_i64 vs from_chars [Str] | 10.3 | 13.0 | 1.29x | 1.24-1.33x |
| to_u64 vs from_chars [Str] | 9.6 | 12.5 | 1.30x | 1.11-1.64x |
| new vs std::string [Str] | 6.1 | 8.1 | 1.33x | 1.29-1.38x |
| sort_by (custom cmp) vs std::sort(cmp) | 171.2 | 226.2 | 1.33x | 1.29-1.34x |
| replace_char vs std::replace | 11.7 | 16.6 | 1.38x | 0.67-1.42x |
| sort_desc vs std::sort greater | 122.1 | 163.7 | 1.38x | 1.34-1.40x |
| sort (qsort) vs std::sort | 113.0 | 156.7 | 1.39x | 1.33-1.49x |
| find_not_any (hit) vs find_first_not_of | 3.1 | 5.9 | 1.92x | 1.86-2.23x |
| find_not_any (miss) vs find_first_not_of | 16.7 | 23.3 | 1.41x | 1.33-1.51x |
| cmp (operator<) vs compare [Str] | 5.1 | 7.3 | 1.43x | 1.36-2.75x |
| find_nocase (hit) vs std::search | 7.9 | 17.5 | 2.23x | 2.05-2.43x |
| find_nocase (miss) vs std::search | 12.4 | 18.5 | 1.45x | 1.25-1.52x |
| rfind_not_any (hit) vs find_last_not_of | 2.5 | 6.3 | 2.55x | 2.43-2.82x |
| rfind_not_any (miss) vs find_last_not_of | 16.5 | 24.2 | 1.48x | 1.35-1.53x |
| slice_to_u64 vs from_chars | 8.8 | 12.8 | 1.49x | 1.39-1.59x |
| to_u64 vs from_chars | 8.4 | 13.5 | 1.49x | 1.19-1.66x |
| push_str vs string() | 9.0 | 13.8 | 1.53x | 1.08-1.64x |
| sub vs string_view::substr [Str] | 1.7 | 2.6 | 1.58x | 1.45-1.58x |
| from_i64 vs to_string | 16.6 | 27.6 | 1.59x | 1.51-1.68x |
| from_u32 vs to_string | 16.1 | 25.6 | 1.60x | 1.04-1.71x |
| hash vs std::hash [Str] | 8.4 | 13.7 | 1.67x | 1.63-1.90x |
| eq_nocase vs std::equal | 5.9 | 10.3 | 1.71x | 1.33-1.80x |
| sort (std::sort+cmp) vs std::sort | 90.7 | 161.1 | 1.76x | 1.70-1.95x |
| cmp_natural vs digit-run compare | 15.9 | 28.4 | 1.78x | 1.67-1.83x |
| to_upper vs std::transform | 8.7 | 14.7 | 1.78x | 1.13-1.90x |
| from_i32 vs to_string | 12.1 | 21.6 | 1.79x | 1.67-3.10x |
| cmp vs compare [Str] | 3.9 | 6.9 | 1.85x | 1.74-1.89x |
| sub vs string_view::substr | 1.4 | 2.6 | 1.86x | 1.86-1.87x |
| sort (mystr_sort) vs std::sort | 85.5 | 162.0 | 1.87x | 1.29-1.94x |
| find_from (hit) vs find(pos) | 5.9 | 11.2 | 1.88x | 1.77-2.00x |
| find_from (miss) vs find(pos) | 5.0 | 14.5 | 2.43x | 2.10-3.28x |
| new vs std::string | 4.4 | 8.3 | 1.89x | 1.80-2.07x |
| find_char (hit) vs find(char) | 4.3 | 7.9 | 1.93x | 1.81-2.03x |
| find_char (miss) vs find(char) | 4.1 | 9.6 | 2.22x | 2.13-2.48x |
| cmp_nocase vs lexicographical_compare | 7.2 | 14.0 | 1.94x | 1.83-1.95x |
| substr vs substr | 6.2 | 13.4 | 2.08x | 1.95-2.30x |
| reverse vs string(rbegin, rend) | 6.9 | 14.7 | 2.12x | 1.95-2.18x |
| hash vs std::hash | 6.3 | 14.0 | 2.15x | 1.48-2.51x |
| to_lower vs std::transform | 7.5 | 16.7 | 2.29x | 2.22-2.86x |
| cmp vs compare | 2.9 | 7.1 | 2.44x | 2.13-3.01x |
| eq vs == [Str] | 2.8 | 7.6 | 2.57x | 2.57-3.72x |
| find (hit) vs find [Str] | 5.0 | 13.3 | 2.62x | 2.35-2.74x |
| find (miss) vs find [Str] | 3.4 | 14.8 | 4.15x | 3.33-4.38x |
| rfind_char (hit) vs rfind(char) | 3.1 | 8.5 | 2.78x | 1.86-2.80x |
| rfind_char (miss) vs rfind(char) | 2.4 | 10.9 | 4.63x | 2.85-4.71x |
| builder (reserved) vs += (reserved) | 2.4 | 6.8 | 2.85x | 2.76-2.88x |
| fmt vs snprintf | 45.1 | 132.6 | 2.93x | 2.90-3.18x |
| rfind_any (hit) vs find_last_of [Str] | 3.8 | 11.2 | 2.93x | 2.91-3.22x |
| rfind_any (miss) vs find_last_of [Str] | 2.9 | 15.4 | 5.14x | 4.88-5.82x |
| builder vs += | 2.4 | 7.0 | 2.95x | 2.69-2.98x |
| from_slice vs string(string_view) | 5.3 | 17.4 | 3.23x | 3.00-3.57x |
| find (hit) vs find | 4.1 | 13.7 | 3.30x | 2.17-3.34x |
| find (miss) vs find | 3.6 | 14.5 | 3.99x | 3.06-4.27x |
| eq vs == | 2.2 | 7.5 | 3.36x | 2.96-3.48x |
| contains (hit) vs contains | 4.0 | 13.4 | 3.38x | 3.26-3.46x |
| contains (miss) vs contains | 3.3 | 14.4 | 4.31x | 4.29-4.47x |
| find_any (hit) vs find_first_of | 3.8 | 13.3 | 3.38x | 2.24-3.71x |
| find_any (miss) vs find_first_of | 2.9 | 12.4 | 4.25x | 3.93-6.51x |
| rfind_any (hit) vs find_last_of | 3.0 | 11.3 | 3.71x | 3.44-3.85x |
| rfind_any (miss) vs find_last_of | 2.4 | 15.2 | 6.06x | 5.22-8.35x |
| rfind (hit) vs rfind | 4.1 | 16.0 | 3.88x | 3.39-3.97x |
| rfind (miss) vs rfind | 3.3 | 15.0 | 4.43x | 3.25-4.60x |
| fmt vs std::format | 44.9 | 187.1 | 4.21x | 3.77-5.13x |
| to_i64 vs stoll | 10.8 | 45.4 | 4.24x | 4.02-4.46x |
| to_i64 vs stoll [Str] | 10.1 | 45.4 | 4.48x | 4.06-4.63x |
| eq_cstr vs == const char* | 2.4 | 11.4 | 4.53x | 4.04-5.75x |
| to_u64 vs stoull [Str] | 9.6 | 44.3 | 4.62x | 2.80-4.69x |
| to_u64 vs stoull | 8.2 | 44.9 | 5.37x | 4.97-5.55x |
| slice_to_double vs from_chars | 18.6 | 122.6 | 6.58x | 4.36-7.87x |
| to_double vs from_chars | 17.3 | 119.3 | 6.95x | 6.36-8.32x |
| to_double vs stod | 17.2 | 143.2 | 8.18x | 7.92-9.88x |

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 132.2 | 251.4 | 1.86x | 1.58-2.02x |
| fields vs string_view loop | 73.8 | 148.0 | 2.00x | 1.96-2.03x |
| split_next vs find loop | 89.5 | 201.0 | 2.22x | 2.18-2.88x |
| split_strs vs vector<string> | 134.5 | 311.5 | 2.35x | 2.22-2.46x |
| rcut (hit) vs rfind + views | 12.6 | 37.3 | 3.06x | 2.59-4.74x |
| rcut (miss) vs rfind + views | 12.6 | 32.3 | 2.54x | 2.42-2.69x |
| trim_suffix (hit) vs compare | 2.8 | 8.2 | 3.32x | 2.93-4.56x |
| trim_suffix (miss) vs compare | 2.4 | 11.9 | 5.25x | 1.50-8.35x |
| trim_prefix (hit) vs compare | 2.3 | 7.3 | 3.36x | 2.82-5.78x |
| trim_prefix (miss) vs compare | 2.1 | 8.0 | 3.52x | 2.96-10.04x |
| split_strs intern vs unordered_set | 419.2 | 1,488.7 | 3.56x | 3.46-4.44x |
| replace_all (shrink) vs find/append | 274.1 | 1,043.0 | 3.68x | 3.23-4.29x |
| lines vs string_view loop | 48.0 | 176.6 | 3.71x | 3.45-4.20x |
| split vs string_view split | 54.7 | 215.2 | 3.96x | 2.81-4.10x |
| cut (hit) vs find + views | 5.3 | 29.0 | 5.67x | 2.22-8.91x |
| cut (miss) vs find + views | 7.3 | 36.0 | 4.76x | 3.91-5.19x |
| join vs reserve+append | 11.5 | 55.3 | 4.78x | 4.68-7.57x |
| intern_slice vs unordered_set | 17.7 | 107.2 | 5.80x | 5.27-8.18x |
| replace_all (grow) vs find/append | 42.9 | 229.9 | 5.98x | 4.15-9.11x |
| trim_chars vs find_first/last_not_of | 12.1 | 81.2 | 6.01x | 3.34-8.10x |
| replace_first vs find/replace | 28.2 | 206.5 | 7.35x | 6.81-8.18x |
| trim_left vs string_view trim | 3.6 | 29.9 | 8.18x | 7.38-23.11x |
| count vs find loop | 47.6 | 565.7 | 11.86x | 8.52-12.64x |
| trim vs string_view trim [Str] | 6.8 | 92.6 | 13.15x | 11.35-18.22x |
| trim_left vs string_view trim [Str] | 3.6 | 44.3 | 13.26x | 8.80-21.94x |
| slice_trim vs string_view trim | 6.4 | 95.9 | 14.77x | 13.90-15.16x |
| trim_right vs string_view trim | 3.3 | 61.8 | 14.81x | 13.27-18.92x |
| trim_right vs string_view trim [Str] | 4.0 | 61.5 | 15.80x | 11.01-20.29x |
| trim vs string_view trim | 4.6 | 88.4 | 20.09x | 10.40-25.38x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 15.8 | 14.6 | 0.92x † | 0.89-1.01x |
| replace_all (shrink) vs find/append | 44.2 | 51.6 | 1.17x | 1.14-1.20x |
| split vs string_view split | 23.2 | 27.1 | 1.17x | 1.02-1.17x |
| replace_first vs find/replace | 17.4 | 20.5 | 1.18x | 1.10-1.30x |
| split_strs vs vector<string> | 36.2 | 49.7 | 1.35x | 1.08-1.43x |
| split_next vs find loop | 17.0 | 22.6 | 1.36x | 1.32-1.40x |
| intern vs std::unordered_set | 30.4 | 46.5 | 1.48x | 1.40-1.61x |
| replace_all (grow) vs find/append | 36.2 | 53.7 | 1.48x | 1.35-1.60x |
| lines vs string_view loop | 11.1 | 19.8 | 1.78x | 1.75-1.87x |
| trim_chars vs find_first/last_not_of | 11.6 | 20.6 | 1.78x | 1.69-1.90x |
| trim_prefix (hit) vs compare | 1.3 | 2.5 | 1.96x | 1.89-2.02x |
| trim_prefix (miss) vs compare | 1.2 | 2.5 | 2.11x | 1.83-2.12x |
| trim_suffix (hit) vs compare | 1.3 | 2.9 | 2.15x | 2.15-2.15x |
| trim_suffix (miss) vs compare | 1.2 | 2.8 | 2.44x | 2.27-2.47x |
| cut (hit) vs find + views | 4.9 | 12.3 | 2.47x | 2.11-2.55x |
| cut (miss) vs find + views | 4.7 | 12.5 | 2.66x | 2.58-2.72x |
| split_strs intern vs unordered_set | 96.2 | 248.5 | 2.57x | 2.36-2.67x |
| count vs find loop | 9.3 | 32.2 | 3.47x | 3.38-3.96x |
| rcut (hit) vs rfind + views | 3.5 | 12.2 | 3.51x | 3.49-3.74x |
| rcut (miss) vs rfind + views | 2.3 | 15.2 | 6.71x | 6.19-7.16x |
| intern_slice vs unordered_set | 17.2 | 97.3 | 5.43x | 5.38-5.67x |
| join vs reserve+append | 4.0 | 22.2 | 5.73x | 5.46-6.02x |
| trim vs string_view trim [Str] | 6.5 | 56.6 | 8.69x | 7.26-8.86x |
| slice_trim vs string_view trim | 6.1 | 56.1 | 9.13x | 8.86-9.15x |
| trim_right vs string_view trim [Str] | 2.6 | 26.0 | 10.10x | 8.78-10.17x |
| trim_left vs string_view trim [Str] | 2.1 | 24.4 | 11.44x | 11.41-11.66x |
| trim_left vs string_view trim | 2.1 | 25.0 | 11.53x | 6.97-12.48x |
| trim_right vs string_view trim | 2.3 | 27.0 | 11.68x | 11.17-12.16x |
| trim vs string_view trim | 4.5 | 56.6 | 13.06x | 8.17-14.75x |
**†** a loss within noise: the median is under 1x but some run reached it.
