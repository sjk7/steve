# mystr vs std::string: native Windows clang-cl, C++23, Release

Date 2026-12-13. Intel Core i7-3770K @ 3.50GHz, desktop on mains power. clang-cl 23.1.7 (LLVM) with the MSVC 19.52 headers and libraries (Visual Studio 18 Build Tools), lld-link, x64, C++23.
Library and harness commit 23140ea. Median of 5 whole runs.
Losses in bold; a dagger marks a loss that some run won (within noise).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.8 | 0.6 | **0.80x** | 0.79-0.81x |
| to_i64 vs from_chars | 10.6 | 15.0 | **0.96x** † | 0.90-2.50x |
| to_u64 vs from_chars | 9.8 | 9.5 | **0.97x** | 0.81-0.98x |
| slice_to_u64 vs from_chars | 9.6 | 9.5 | **0.99x** † | 0.93-1.03x |
| write file vs std::string | 5,916,360.0 | 5,880,165.0 | **0.99x** † | 0.98-1.02x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with_nocase (miss) vs std::equal | 2.6 | 2.5 | **0.96x** | 0.96-0.96x |
| starts_with_nocase (hit) vs std::equal | 1.7 | 1.6 | **0.96x** † | 0.89-1.02x |
| starts_with_nocase (miss) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.86-0.96x |
| ends_with_nocase (hit) vs std::equal | 2.5 | 2.5 | **0.98x** | 0.96-0.99x |
| to_u64 vs from_chars | 9.8 | 9.5 | **0.98x** † | 0.82-1.16x |
| read file vs std::string | 120,445.0 | 120,180.0 | **0.99x** † | 0.97-1.02x |
| to_i64 vs from_chars | 10.6 | 10.4 | **0.99x** † | 0.92-1.01x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.8 | 0.6 | **0.80x** | 0.79-0.81x |
| to_i64 vs from_chars | 10.6 | 15.0 | **0.96x** † | 0.90-2.50x |
| to_u64 vs from_chars | 9.8 | 9.5 | **0.97x** | 0.81-0.98x |
| slice_to_u64 vs from_chars | 9.6 | 9.5 | **0.99x** † | 0.93-1.03x |
| write file vs std::string | 5,916,360.0 | 5,880,165.0 | **0.99x** † | 0.98-1.02x |
| read file vs std::string | 122,560.0 | 122,525.0 | 1.00x | 0.98-1.02x |
| slice_to_i64 vs from_chars | 10.3 | 10.2 | 1.02x | 0.97-1.07x |
| builder vs += | 22.8 | 32.8 | 1.19x | 1.02-2.10x |
| builder (reserved) vs += (reserved) | 23.0 | 26.1 | 1.23x | 1.07-1.60x |
| from_u32 vs to_string | 12.3 | 18.5 | 1.50x | 1.12-2.13x |
| sub vs string_view::substr | 2.3 | 3.5 | 1.52x | 1.04-1.78x |
| from_i32 vs to_string | 11.9 | 20.3 | 1.65x | 1.08-1.74x |
| find_char (hit) vs find(char) | 5.1 | 9.6 | 1.69x | 1.59-4.16x |
| find_char (miss) vs find(char) | 8.6 | 23.5 | 2.77x | 2.25-3.41x |
| find_from (hit) vs find(pos) | 4.7 | 39.0 | 8.16x | 6.24-9.84x |
| find_from (miss) vs find(pos) | 43.7 | 75.1 | 1.72x | 1.68-3.45x |
| from_i64 vs to_string | 14.1 | 26.7 | 1.81x | 1.41-2.48x |
| find (hit) vs find | 4.4 | 27.2 | 6.29x | 4.14-6.60x |
| find (miss) vs find | 41.7 | 76.9 | 1.82x | 1.54-1.97x |
| starts_with_nocase (hit) vs std::equal | 3.4 | 6.9 | 1.92x | 1.40-2.21x |
| starts_with_nocase (miss) vs std::equal | 3.0 | 6.9 | 2.14x | 1.95-3.66x |
| find_not_any (hit) vs find_first_not_of | 4.2 | 29.8 | 7.03x | 6.40-9.09x |
| find_not_any (miss) vs find_first_not_of | 28.3 | 54.0 | 1.97x | 1.77-2.99x |
| rfind_char (hit) vs rfind(char) | 12.3 | 27.8 | 2.07x | 1.89-2.44x |
| rfind_char (miss) vs rfind(char) | 12.0 | 24.5 | 2.06x | 1.97-2.47x |
| starts_with (hit) vs starts_with | 2.8 | 6.4 | 2.26x | 1.97-4.73x |
| starts_with (miss) vs starts_with | 2.9 | 5.5 | 2.13x | 1.88-4.06x |
| rfind_not_any (hit) vs find_last_not_of | 10.1 | 61.9 | 5.75x | 4.63-6.35x |
| rfind_not_any (miss) vs find_last_not_of | 29.0 | 59.1 | 2.14x | 1.96-2.44x |
| sort (mystr_sort) vs std::sort | 159.0 | 355.3 | 2.24x | 1.95-2.47x |
| contains (hit) vs contains | 5.2 | 33.8 | 6.57x | 3.30-12.23x |
| contains (miss) vs contains | 40.0 | 97.3 | 2.29x | 1.79-2.76x |
| ends_with (hit) vs ends_with | 3.3 | 7.5 | 2.35x | 1.42-3.47x |
| ends_with (miss) vs ends_with | 2.9 | 8.2 | 2.48x | 2.25-3.96x |
| rfind (hit) vs rfind | 13.9 | 35.6 | 2.56x | 2.47-3.98x |
| rfind (miss) vs rfind | 15.6 | 34.2 | 2.45x | 2.08-2.52x |
| sort (std::sort+cmp) vs std::sort | 145.2 | 358.0 | 2.48x | 2.22-2.52x |
| ends_with_nocase (hit) vs std::equal | 4.2 | 12.3 | 3.08x | 1.31-4.96x |
| ends_with_nocase (miss) vs std::equal | 4.5 | 11.8 | 2.74x | 2.13-3.47x |
| eq_cstr vs == const char* | 13.7 | 39.3 | 2.76x | 2.40-2.96x |
| find_any (hit) vs find_first_of | 5.6 | 30.5 | 5.45x | 3.97-7.38x |
| find_any (miss) vs find_first_of | 19.4 | 54.4 | 2.81x | 2.42-2.95x |
| cmp_lex vs compare | 5.5 | 15.6 | 2.83x | 2.61-4.00x |
| fmt vs snprintf | 47.1 | 136.6 | 2.93x | 2.85-3.42x |
| fmt vs std::format | 47.5 | 151.8 | 3.07x | 2.87-3.60x |
| cmp_nocase vs lexicographical_compare | 8.7 | 29.5 | 3.11x | 2.81-4.84x |
| push_str vs string() | 58.9 | 184.2 | 3.13x | 2.24-3.33x |
| from_slice vs string(string_view) | 3.9 | 14.4 | 3.60x | 2.95-3.81x |
| rfind_any (hit) vs find_last_of | 14.4 | 52.4 | 3.64x | 3.07-3.73x |
| rfind_any (miss) vs find_last_of | 14.7 | 54.1 | 3.63x | 3.10-5.60x |
| cmp vs compare | 5.3 | 18.3 | 3.77x | 2.88-4.48x |
| hash vs std::hash | 64.0 | 254.3 | 3.98x | 3.42-4.89x |
| eq_nocase vs std::equal | 7.0 | 27.0 | 4.03x | 3.54-4.40x |
| to_double vs from_chars | 23.6 | 98.4 | 4.19x | 3.81-4.38x |
| new vs std::string | 55.7 | 205.0 | 4.35x | 2.84-4.79x |
| slice_to_double vs from_chars | 22.8 | 101.2 | 4.43x | 4.29-5.39x |
| to_i64 vs stoll | 17.1 | 81.6 | 4.56x | 3.09-7.17x |
| find_nocase (hit) vs std::search | 5.9 | 28.8 | 4.88x | 4.56-5.34x |
| find_nocase (miss) vs std::search | 32.5 | 183.7 | 5.65x | 4.94-5.91x |
| eq vs == | 3.9 | 21.1 | 5.38x | 4.24-12.24x |
| to_u64 vs stoull | 10.0 | 58.5 | 5.86x | 4.77-8.56x |
| to_double vs stod | 35.1 | 158.0 | 6.11x | 4.12-7.00x |
| to_lower vs std::transform | 23.1 | 265.6 | 8.40x | 5.73-18.76x |
| to_upper vs std::transform | 17.7 | 151.5 | 8.97x | 7.33-16.94x |
| reverse vs string(rbegin, rend) | 16.2 | 191.6 | 11.10x | 9.34-12.04x |
| substr vs substr | 10.4 | 142.6 | 13.65x | 9.08-17.04x |
| replace_char vs std::replace | 12.1 | 179.0 | 15.09x | 7.79-19.09x |
| hash cached vs std::hash | 1.7 | 92.1 | 51.05x | 36.65-53.17x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with_nocase (hit) vs std::equal | 2.5 | 2.5 | **0.98x** | 0.96-0.99x |
| ends_with_nocase (miss) vs std::equal | 2.6 | 2.5 | **0.96x** | 0.96-0.96x |
| starts_with_nocase (hit) vs std::equal | 1.7 | 1.6 | **0.96x** † | 0.89-1.02x |
| starts_with_nocase (miss) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.86-0.96x |
| to_u64 vs from_chars | 9.8 | 9.5 | **0.98x** † | 0.82-1.16x |
| read file vs std::string | 120,445.0 | 120,180.0 | **0.99x** † | 0.97-1.02x |
| to_i64 vs from_chars | 10.6 | 10.4 | **0.99x** † | 0.92-1.01x |
| write file vs std::string | 5,875,050.0 | 5,848,180.0 | 1.00x | 0.98-1.03x |
| slice_to_i64 vs from_chars | 10.0 | 10.1 | 1.01x | 0.96-1.02x |
| ends_with (hit) vs ends_with | 1.3 | 1.3 | 1.05x | 0.62-1.17x |
| ends_with (miss) vs ends_with | 1.3 | 1.3 | 1.04x | 0.89-1.05x |
| find_nocase (hit) vs std::search | 6.4 | 7.7 | 1.21x | 1.18-1.24x |
| find_nocase (miss) vs std::search | 8.2 | 9.0 | 1.11x | 0.90-1.14x |
| slice_to_u64 vs from_chars | 9.2 | 9.6 | 1.11x | 0.89-1.68x |
| starts_with (hit) vs starts_with | 1.1 | 1.3 | 1.15x | 0.95-1.15x |
| starts_with (miss) vs starts_with | 1.1 | 1.3 | 1.15x | 1.10-1.76x |
| eq_nocase vs std::equal | 5.9 | 7.1 | 1.19x | 1.18-1.78x |
| cmp_nocase vs lexicographical_compare | 7.4 | 9.0 | 1.21x | 1.16-1.41x |
| reverse vs string(rbegin, rend) | 14.7 | 11.2 | 1.23x | 0.73-1.26x |
| replace_char vs std::replace | 8.8 | 12.1 | 1.38x | 1.16-1.70x |
| to_lower vs std::transform | 6.4 | 9.5 | 1.47x | 0.93-1.56x |
| to_upper vs std::transform | 6.4 | 9.5 | 1.49x | 1.47-1.55x |
| from_u32 vs to_string | 12.4 | 18.9 | 1.50x | 1.33-1.94x |
| len vs size() (in cache) | 0.4 | 0.6 | 1.64x | 1.64-1.68x |
| find_any (hit) vs find_first_of | 3.4 | 5.5 | 1.71x | 1.54-2.03x |
| find_any (miss) vs find_first_of | 2.3 | 8.6 | 3.73x | 3.60-3.78x |
| from_i64 vs to_string | 13.6 | 23.7 | 1.73x | 1.53-1.74x |
| find_char (hit) vs find(char) | 4.3 | 7.5 | 1.74x | 1.25-1.98x |
| find_char (miss) vs find(char) | 4.9 | 9.3 | 1.77x | 1.74-2.04x |
| from_i32 vs to_string | 11.6 | 20.3 | 1.75x | 1.70-2.20x |
| sort (mystr_sort) vs std::sort | 73.1 | 139.7 | 1.81x | 1.49-1.97x |
| push_str vs string() | 12.3 | 25.1 | 1.91x | 0.95-4.22x |
| rfind_char (hit) vs rfind(char) | 3.8 | 7.4 | 1.93x | 1.56-2.73x |
| rfind_char (miss) vs rfind(char) | 3.8 | 9.2 | 2.41x | 2.06-2.53x |
| new vs std::string | 3.8 | 7.8 | 1.98x | 1.85-2.24x |
| rfind_any (hit) vs find_last_of | 3.0 | 6.0 | 2.03x | 1.78-2.08x |
| rfind_any (miss) vs find_last_of | 2.3 | 7.5 | 3.28x | 3.19-5.08x |
| hash vs std::hash | 5.6 | 11.7 | 2.05x | 1.93-2.73x |
| fmt vs snprintf | 72.7 | 150.6 | 2.07x | 1.64-3.17x |
| find_not_any (hit) vs find_first_not_of | 2.4 | 5.1 | 2.16x | 2.15-3.37x |
| find_not_any (miss) vs find_first_not_of | 7.1 | 24.2 | 3.42x | 2.14-3.88x |
| cmp_lex vs compare | 3.0 | 6.7 | 2.23x | 2.12-2.34x |
| builder vs += | 2.6 | 5.3 | 2.25x | 1.31-3.85x |
| substr vs substr | 4.5 | 10.7 | 2.32x | 2.25-2.98x |
| cmp vs compare | 2.8 | 6.5 | 2.36x | 2.18-4.77x |
| sort (std::sort+cmp) vs std::sort | 61.0 | 147.3 | 2.36x | 2.16-2.65x |
| find_from (hit) vs find(pos) | 5.0 | 12.2 | 2.37x | 2.00-2.48x |
| find_from (miss) vs find(pos) | 4.3 | 13.2 | 2.92x | 2.44-3.72x |
| rfind_not_any (hit) vs find_last_not_of | 2.2 | 5.5 | 2.55x | 1.85-2.65x |
| rfind_not_any (miss) vs find_last_not_of | 6.4 | 24.0 | 3.76x | 3.35-3.79x |
| eq vs == | 2.4 | 6.8 | 2.91x | 2.88-6.13x |
| sub vs string_view::substr | 1.2 | 3.8 | 3.01x | 2.86-4.19x |
| fmt vs std::format | 49.9 | 171.4 | 3.25x | 2.88-4.15x |
| contains (hit) vs contains | 4.0 | 14.1 | 3.37x | 3.06-4.17x |
| contains (miss) vs contains | 3.2 | 14.8 | 4.64x | 3.58-4.66x |
| find (hit) vs find | 3.9 | 13.9 | 3.61x | 2.17-3.79x |
| find (miss) vs find | 3.6 | 15.8 | 4.56x | 3.68-5.24x |
| from_slice vs string(string_view) | 3.7 | 13.8 | 3.85x | 3.57-3.88x |
| builder (reserved) vs += (reserved) | 2.5 | 9.5 | 3.88x | 2.11-6.20x |
| eq_cstr vs == const char* | 2.5 | 10.6 | 4.20x | 4.18-4.65x |
| to_double vs from_chars | 23.7 | 101.8 | 4.24x | 3.96-4.78x |
| to_i64 vs stoll | 10.7 | 47.4 | 4.60x | 3.84-9.39x |
| slice_to_double vs from_chars | 23.1 | 107.3 | 4.65x | 4.28-5.03x |
| to_u64 vs stoull | 9.8 | 47.1 | 4.83x | 4.51-8.37x |
| to_double vs stod | 25.2 | 150.2 | 5.68x | 5.21-9.36x |
| rfind (hit) vs rfind | 2.2 | 13.5 | 6.00x | 5.24-6.15x |
| rfind (miss) vs rfind | 1.6 | 14.1 | 9.07x | 8.64-13.20x |
| hash cached vs std::hash | 1.1 | 7.1 | 6.06x | 4.12-8.33x |

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | replace_first vs find/replace | 18.3 | 17.1 | **0.93x** | 0.85-0.98x |

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| split_next vs find loop | 102.8 | 181.2 | 1.73x | 1.64-1.84x |
| intern vs std::unordered_set | 141.4 | 248.7 | 1.84x | 1.55-2.07x |
| fields vs string_view loop | 64.9 | 156.0 | 2.37x | 2.30-2.88x |
| split_strs vs vector<string> | 120.4 | 295.1 | 2.41x | 1.67-2.63x |
| rcut (hit) vs rfind + views | 11.9 | 34.3 | 2.79x | 2.49-3.77x |
| rcut (miss) vs rfind + views | 11.5 | 32.8 | 2.89x | 2.59-2.99x |
| replace_all (shrink) vs find/append | 270.4 | 855.3 | 3.13x | 2.88-3.26x |
| lines vs string_view loop | 50.1 | 158.3 | 3.14x | 2.94-3.46x |
| trim_prefix (hit) vs compare | 3.5 | 10.9 | 3.28x | 2.34-5.53x |
| trim_prefix (miss) vs compare | 3.0 | 10.2 | 3.55x | 3.14-4.98x |
| cut (hit) vs find + views | 5.7 | 19.0 | 3.31x | 1.98-4.49x |
| cut (miss) vs find + views | 6.7 | 28.3 | 4.23x | 4.11-4.91x |
| trim_suffix (hit) vs compare | 3.6 | 11.7 | 3.50x | 2.48-5.19x |
| trim_suffix (miss) vs compare | 3.5 | 12.1 | 3.48x | 2.43-4.37x |
| split_strs intern vs unordered_set | 372.8 | 1,476.2 | 4.02x | 3.70-4.14x |
| replace_all (grow) vs find/append | 41.9 | 182.4 | 4.48x | 4.32-5.47x |
| join vs reserve+append | 11.2 | 53.3 | 4.56x | 2.92-5.98x |
| split vs string_view split | 42.5 | 201.4 | 4.79x | 4.31-4.84x |
| intern_slice vs unordered_set | 17.9 | 95.7 | 5.38x | 5.17-6.97x |
| replace_first vs find/replace | 28.8 | 157.1 | 5.63x | 5.15-7.66x |
| count vs find loop | 71.3 | 554.2 | 7.57x | 7.09-7.98x |
| trim_chars vs find_first/last_not_of | 7.7 | 76.6 | 9.68x | 8.43-10.37x |
| trim_left vs string_view trim | 4.6 | 63.7 | 11.49x | 9.45-15.40x |
| slice_trim vs string_view trim | 6.3 | 96.9 | 15.08x | 14.51-15.80x |
| trim vs string_view trim | 6.0 | 96.5 | 15.10x | 9.18-17.84x |
| trim_right vs string_view trim | 5.0 | 80.3 | 16.67x | 11.75-18.56x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| replace_first vs find/replace | 18.3 | 17.1 | **0.93x** | 0.85-0.98x |
| fields vs string_view loop | 15.9 | 16.7 | 1.03x | 0.77-1.31x |
| intern vs std::unordered_set | 30.5 | 36.1 | 1.18x | 1.12-1.26x |
| lines vs string_view loop | 13.2 | 16.9 | 1.28x | 1.22-1.32x |
| split_strs vs vector<string> | 31.0 | 41.3 | 1.33x | 1.22-2.08x |
| split_next vs find loop | 15.0 | 21.2 | 1.42x | 1.37-1.55x |
| trim_chars vs find_first/last_not_of | 8.7 | 12.3 | 1.44x | 1.22-1.59x |
| trim_prefix (hit) vs compare | 1.8 | 3.0 | 1.73x | 1.61-1.81x |
| trim_prefix (miss) vs compare | 1.6 | 2.7 | 1.63x | 1.40-1.65x |
| replace_all (grow) vs find/append | 25.0 | 42.2 | 1.70x | 1.69-2.01x |
| trim_suffix (hit) vs compare | 1.7 | 3.0 | 1.81x | 1.80-2.85x |
| trim_suffix (miss) vs compare | 1.7 | 3.0 | 1.79x | 1.50-1.80x |
| replace_all (shrink) vs find/append | 20.5 | 41.4 | 1.99x | 1.92-2.06x |
| cut (hit) vs find + views | 5.4 | 11.5 | 2.12x | 2.05-2.16x |
| cut (miss) vs find + views | 5.4 | 12.2 | 2.25x | 2.21-2.41x |
| split vs string_view split | 11.7 | 25.4 | 2.18x | 1.65-2.26x |
| rcut (hit) vs rfind + views | 4.1 | 11.6 | 2.77x | 2.69-3.30x |
| rcut (miss) vs rfind + views | 2.5 | 13.4 | 5.29x | 4.88-5.34x |
| count vs find loop | 10.7 | 32.0 | 2.95x | 2.88-3.05x |
| split_strs intern vs unordered_set | 132.6 | 416.2 | 3.11x | 1.95-5.51x |
| intern_slice vs unordered_set | 17.6 | 94.7 | 5.37x | 5.30-5.73x |
| join vs reserve+append | 3.0 | 16.2 | 5.40x | 4.02-5.71x |
| trim_left vs string_view trim | 3.2 | 27.6 | 8.54x | 4.23-10.75x |
| slice_trim vs string_view trim | 5.9 | 56.9 | 9.49x | 9.28-10.38x |
| trim_right vs string_view trim | 2.7 | 26.6 | 9.81x | 8.44-10.05x |
| trim vs string_view trim | 5.8 | 59.2 | 10.22x | 5.96-11.78x |
