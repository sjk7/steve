# mystr vs std::string: native Windows clang-cl, C++23, Release

Date 2026-12-13. Intel Core i7-3770K @ 3.50GHz, desktop on mains power.
clang-cl 23.1.7 (LLVM) with the MSVC 19.52 headers and libraries (Visual
Studio 18 Build Tools), lld-link, x64, C++23. Library and harness commit
43b2777. Median of 5 whole runs. Losses in bold; a
dagger marks a loss that some run won (within noise).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.7 | 0.6 | **0.80x** | 0.79-0.81x |
| to_i64 vs from_chars | 12.5 | 10.2 | **0.81x** | 0.67-0.83x |
| slice_to_i64 vs from_chars | 13.1 | 10.2 | **0.85x** | 0.76-0.93x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| glob (hit) vs fnmatch | 26.7 | 21.3 | **0.80x** | 0.66-0.87x |
| slice_to_i64 vs from_chars | 12.5 | 10.3 | **0.82x** | 0.78-0.83x |
| to_i64 vs from_chars | 12.5 | 10.2 | **0.82x** † | 0.77-1.51x |
| replace_all (shrink) vs find/append | 42.6 | 39.3 | **0.95x** † | 0.91-1.19x |
| ends_with_nocase (miss) vs std::equal | 2.6 | 2.5 | **0.96x** † | 0.87-1.01x |
| starts_with_nocase (hit) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.93-0.96x |
| starts_with_nocase (miss) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.63-0.96x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.7 | 0.6 | **0.80x** | 0.79-0.81x |
| to_i64 vs from_chars | 12.5 | 10.2 | **0.81x** | 0.67-0.83x |
| slice_to_i64 vs from_chars | 13.1 | 10.2 | **0.85x** | 0.76-0.93x |
| read file vs std::string | 130,825.0 | 132,695.0 | 1.01x | 0.99-1.02x |
| write file vs std::string | 6,851,945.0 | 6,909,985.0 | 1.01x | 1.00-1.01x |
| sub vs string_view::substr | 3.3 | 3.5 | 1.05x | 0.74-1.46x |
| to_u64 vs from_chars | 10.4 | 11.9 | 1.15x | 1.04-1.18x |
| slice_to_u64 vs from_chars | 9.3 | 12.4 | 1.32x | 1.29-1.40x |
| builder vs += | 19.0 | 25.5 | 1.39x | 1.28-1.77x |
| starts_with_nocase (hit) vs std::equal | 3.7 | 5.0 | 1.46x | 1.29-2.74x |
| starts_with_nocase (miss) vs std::equal | 2.7 | 7.1 | 2.53x | 1.92-9.55x |
| from_u32 vs to_string | 12.0 | 18.6 | 1.50x | 1.39-1.63x |
| from_i32 vs to_string | 12.1 | 18.2 | 1.51x | 1.47-1.62x |
| builder (reserved) vs += (reserved) | 17.9 | 29.8 | 1.67x | 1.17-2.13x |
| from_i64 vs to_string | 13.6 | 23.8 | 1.71x | 1.67-1.76x |
| split_next vs find loop | 99.7 | 179.7 | 1.80x | 1.67-1.86x |
| find_not_any (hit) vs find_first_not_of | 4.3 | 29.8 | 8.06x | 3.79-8.97x |
| find_not_any (miss) vs find_first_not_of | 27.8 | 59.0 | 1.82x | 1.61-2.67x |
| ends_with_nocase (hit) vs std::equal | 3.8 | 7.4 | 2.02x | 1.72-3.67x |
| ends_with_nocase (miss) vs std::equal | 3.8 | 7.1 | 1.85x | 1.82-2.86x |
| starts_with (hit) vs starts_with | 3.0 | 6.3 | 2.08x | 1.56-3.18x |
| starts_with (miss) vs starts_with | 2.8 | 4.9 | 1.85x | 1.76-3.19x |
| intern vs std::unordered_set | 129.5 | 246.0 | 1.89x | 1.69-2.03x |
| find (hit) vs find | 5.2 | 28.7 | 6.41x | 3.78-6.83x |
| find (miss) vs find | 37.5 | 72.7 | 1.94x | 1.71-2.90x |
| ends_with (hit) vs ends_with | 2.9 | 6.5 | 2.35x | 1.72-2.46x |
| ends_with (miss) vs ends_with | 2.6 | 4.7 | 1.95x | 1.62-2.53x |
| find_from (hit) vs find(pos) | 6.2 | 37.8 | 6.88x | 5.51-7.21x |
| find_from (miss) vs find(pos) | 39.0 | 75.4 | 1.96x | 1.81-2.47x |
| contains (hit) vs contains | 5.6 | 34.8 | 5.81x | 3.59-6.21x |
| contains (miss) vs contains | 36.4 | 73.0 | 2.03x | 1.92-2.11x |
| sort (mystr_sort) vs std::sort | 167.4 | 332.4 | 2.04x | 1.81-2.61x |
| rfind_char (hit) vs rfind(char) | 11.8 | 26.2 | 2.14x | 1.84-2.98x |
| rfind_char (miss) vs rfind(char) | 11.6 | 25.2 | 2.21x | 1.92-2.95x |
| rfind_not_any (hit) vs find_last_not_of | 10.2 | 52.3 | 5.24x | 4.04-7.15x |
| rfind_not_any (miss) vs find_last_not_of | 25.6 | 56.0 | 2.14x | 1.91-2.31x |
| wrap 20 vs greedy loop | 116.7 | 254.0 | 2.16x | 2.13-2.28x |
| cmp_natural vs typical | 21.4 | 48.1 | 2.25x | 1.95-2.38x |
| fields vs string_view loop | 64.1 | 150.4 | 2.32x | 1.94-2.68x |
| sort (std::sort+cmp) vs std::sort | 140.6 | 350.3 | 2.36x | 2.28-2.54x |
| eq_cstr vs == const char* | 14.7 | 35.7 | 2.38x | 1.63-3.14x |
| split_strs vs vector<string> | 120.6 | 292.7 | 2.41x | 2.36-2.47x |
| rfind (hit) vs rfind | 13.4 | 33.5 | 2.55x | 2.27-4.23x |
| rfind (miss) vs rfind | 12.9 | 35.8 | 2.78x | 2.58-3.88x |
| concat vs to_string | 11.5 | 30.3 | 2.59x | 2.51-2.89x |
| find_char (hit) vs find(char) | 5.2 | 17.0 | 2.59x | 1.62-3.52x |
| find_char (miss) vs find(char) | 7.1 | 24.3 | 3.78x | 3.21-6.63x |
| cut (hit) vs find + views | 6.1 | 14.2 | 2.70x | 1.33-6.60x |
| cut (miss) vs find + views | 7.2 | 31.4 | 3.75x | 3.00-8.10x |
| find_any (hit) vs find_first_of | 5.7 | 40.2 | 7.07x | 2.83-7.64x |
| find_any (miss) vs find_first_of | 19.3 | 53.5 | 2.79x | 2.55-3.24x |
| rcut (hit) vs rfind + views | 12.5 | 34.6 | 2.79x | 2.63-3.85x |
| rcut (miss) vs rfind + views | 11.4 | 32.5 | 2.88x | 1.81-2.98x |
| cmp_lex vs compare | 5.3 | 15.9 | 3.00x | 2.56-4.03x |
| lines vs string_view loop | 50.0 | 153.2 | 3.02x | 2.99-3.45x |
| replace_all (shrink) vs find/append | 267.0 | 794.3 | 3.06x | 2.92-3.32x |
| cmp vs compare | 5.1 | 16.4 | 3.21x | 3.05-3.30x |
| from_base64 vs table loop | 107.7 | 352.3 | 3.27x | 3.17-3.48x |
| trim_prefix (hit) vs compare | 3.1 | 10.7 | 3.51x | 2.44-4.05x |
| trim_prefix (miss) vs compare | 2.5 | 7.9 | 3.27x | 2.83-3.49x |
| trim_suffix (hit) vs compare | 2.8 | 9.0 | 3.27x | 2.95-6.97x |
| trim_suffix (miss) vs compare | 2.8 | 9.3 | 3.31x | 3.11-3.50x |
| from_slice vs string(string_view) | 4.0 | 13.9 | 3.37x | 2.67-4.43x |
| push_str vs string() | 53.9 | 193.1 | 3.51x | 2.85-3.63x |
| rfind_any (hit) vs find_last_of | 14.8 | 53.5 | 3.62x | 3.47-4.02x |
| rfind_any (miss) vs find_last_of | 14.8 | 55.5 | 3.68x | 3.52-4.27x |
| fmt vs std::format | 34.7 | 128.9 | 3.70x | 3.28-3.79x |
| fmt vs snprintf | 34.9 | 134.9 | 3.78x | 3.66-3.98x |
| cmp_nocase vs lexicographical_compare | 8.3 | 31.5 | 3.85x | 3.39-4.04x |
| hash vs std::hash | 58.2 | 239.3 | 3.87x | 3.58-4.46x |
| split_strs intern vs unordered_set | 386.2 | 1,502.9 | 3.94x | 3.71-4.09x |
| to_i64 vs stoll | 12.2 | 51.0 | 4.00x | 3.58-4.76x |
| to_base64 vs table loop | 82.7 | 341.5 | 4.09x | 3.69-4.64x |
| eq_nocase vs std::equal | 6.9 | 28.7 | 4.14x | 3.72-6.51x |
| join vs reserve+append | 11.3 | 50.2 | 4.30x | 2.25-4.90x |
| to_u64 vs stoull | 10.6 | 46.8 | 4.33x | 4.20-4.61x |
| to_double vs from_chars | 22.3 | 99.8 | 4.38x | 2.99-4.47x |
| slice_to_double vs from_chars | 23.0 | 101.8 | 4.39x | 4.17-5.14x |
| split vs string_view split | 43.0 | 196.5 | 4.45x | 4.07-4.99x |
| url_encode vs loop | 76.8 | 354.1 | 4.58x | 4.32-4.77x |
| new vs std::string | 37.9 | 197.8 | 4.83x | 4.42-5.52x |
| from_hex vs table loop | 65.2 | 330.9 | 5.02x | 4.76-5.76x |
| find_nocase (hit) vs std::search | 6.1 | 29.6 | 5.03x | 3.54-6.33x |
| find_nocase (miss) vs std::search | 33.2 | 187.7 | 5.66x | 4.87-6.66x |
| intern_slice vs unordered_set | 17.5 | 90.4 | 5.10x | 3.38-5.27x |
| replace_all (grow) vs find/append | 42.0 | 228.4 | 5.26x | 4.40-5.76x |
| eq vs == | 4.1 | 22.0 | 5.27x | 3.21-7.03x |
| utf8_len vs count_if | 11.8 | 74.0 | 5.92x | 4.38-6.66x |
| escape_json (some) vs switch loop | 48.3 | 300.4 | 6.05x | 4.64-7.31x |
| replace_first vs find/replace | 27.9 | 187.3 | 6.24x | 4.67-6.87x |
| to_double vs stod | 23.0 | 146.5 | 6.34x | 6.24-6.95x |
| unescape_json vs switch loop | 35.9 | 272.3 | 7.54x | 7.29-9.01x |
| count vs find loop | 73.3 | 571.8 | 7.77x | 7.03-8.27x |
| repeat x4 vs += loop | 37.5 | 311.3 | 7.98x | 7.74-8.31x |
| escape_json (none) vs switch loop | 33.8 | 297.7 | 8.64x | 6.64-9.27x |
| reverse vs string(rbegin, rend) | 15.4 | 134.4 | 8.73x | 6.54-9.53x |
| to_upper vs std::transform | 17.7 | 182.3 | 9.50x | 8.35-11.43x |
| trim_chars vs find_first/last_not_of | 7.7 | 75.3 | 9.71x | 7.69-11.48x |
| to_lower vs std::transform | 17.7 | 184.9 | 10.47x | 8.23-12.94x |
| glob (hit) vs fnmatch | 19.9 | 218.2 | 10.86x | 10.70-11.05x |
| glob (miss) vs fnmatch | 10.2 | 191.9 | 18.85x | 10.33-18.96x |
| trim_left vs string_view trim | 4.6 | 60.8 | 11.29x | 6.50-18.40x |
| url_decode vs loop | 23.6 | 262.8 | 11.49x | 10.32-12.17x |
| trim_right vs string_view trim | 5.1 | 60.4 | 12.57x | 7.84-15.75x |
| to_hex vs table loop | 36.1 | 462.9 | 12.68x | 12.34-13.00x |
| pad_left vs string(n, c) + s | 12.8 | 163.6 | 13.03x | 7.59-15.20x |
| replace_char vs std::replace | 12.6 | 179.8 | 14.35x | 9.40-19.68x |
| substr vs substr | 9.2 | 132.9 | 14.66x | 14.02-15.00x |
| slice_trim vs string_view trim | 6.4 | 90.2 | 14.77x | 12.91-16.36x |
| trim vs string_view trim | 5.9 | 90.9 | 15.31x | 11.43-26.39x |
| utf8_valid vs byte loop | 5.5 | 79.9 | 15.36x | 14.37-15.73x |
| hash cached vs std::hash | 3.0 | 92.4 | 29.06x | 28.15-33.99x |
| edit_distance vs vector row | 83.8 | 9,236.3 | 108.50x | 104.13-118.76x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| glob (hit) vs fnmatch | 26.7 | 21.3 | **0.80x** | 0.66-0.87x |
| glob (miss) vs fnmatch | 9.8 | 21.4 | 2.18x | 2.08-2.33x |
| slice_to_i64 vs from_chars | 12.5 | 10.3 | **0.82x** | 0.78-0.83x |
| to_i64 vs from_chars | 12.5 | 10.2 | **0.82x** † | 0.77-1.51x |
| replace_all (shrink) vs find/append | 42.6 | 39.3 | **0.95x** † | 0.91-1.19x |
| ends_with_nocase (hit) vs std::equal | 2.6 | 2.6 | 1.00x | 0.59-1.15x |
| ends_with_nocase (miss) vs std::equal | 2.6 | 2.5 | **0.96x** † | 0.87-1.01x |
| starts_with_nocase (hit) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.93-0.96x |
| starts_with_nocase (miss) vs std::equal | 1.7 | 1.6 | **0.96x** | 0.63-0.96x |
| replace_first vs find/replace | 16.5 | 16.4 | 1.01x | 0.58-1.50x |
| write file vs std::string | 6,933,295.0 | 7,004,215.0 | 1.02x | 0.99-1.03x |
| read file vs std::string | 129,225.0 | 130,310.0 | 1.03x | 0.99-1.04x |
| ends_with (hit) vs ends_with | 1.2 | 1.3 | 1.05x | 1.05-1.45x |
| ends_with (miss) vs ends_with | 1.3 | 1.3 | 1.04x | 0.94-1.06x |
| replace_all (grow) vs find/append | 39.1 | 42.4 | 1.06x | 1.03-1.13x |
| fields vs string_view loop | 15.2 | 16.2 | 1.07x | 1.00-1.08x |
| cmp_natural vs typical | 18.9 | 21.1 | 1.12x | 1.00-1.29x |
| to_u64 vs from_chars | 10.7 | 12.2 | 1.12x | 1.08-1.29x |
| find_nocase (hit) vs std::search | 6.4 | 7.5 | 1.21x | 1.12-1.22x |
| find_nocase (miss) vs std::search | 8.2 | 9.3 | 1.14x | 1.10-1.17x |
| starts_with (hit) vs starts_with | 1.1 | 1.3 | 1.15x | 1.14-1.18x |
| starts_with (miss) vs starts_with | 1.1 | 1.2 | 1.15x | 1.15-1.25x |
| intern vs std::unordered_set | 31.9 | 36.9 | 1.18x | 1.11-1.37x |
| eq_nocase vs std::equal | 5.9 | 7.0 | 1.19x | 1.16-1.20x |
| cmp_nocase vs lexicographical_compare | 7.4 | 8.8 | 1.20x | 1.19-1.82x |
| reverse vs string(rbegin, rend) | 8.6 | 10.7 | 1.23x | 0.80-1.30x |
| split_next vs find loop | 16.7 | 21.0 | 1.26x | 1.21-1.31x |
| slice_to_u64 vs from_chars | 9.4 | 11.7 | 1.27x | 1.22-1.42x |
| lines vs string_view loop | 12.8 | 16.6 | 1.32x | 1.29-1.33x |
| split_strs vs vector<string> | 30.9 | 40.9 | 1.33x | 1.31-1.40x |
| replace_char vs std::replace | 8.6 | 12.2 | 1.37x | 1.36-1.59x |
| to_base64 vs table loop | 21.9 | 30.1 | 1.37x | 1.27-1.64x |
| to_lower vs std::transform | 6.3 | 9.3 | 1.45x | 1.20-1.56x |
| from_u32 vs to_string | 12.3 | 18.6 | 1.49x | 1.43-2.02x |
| to_upper vs std::transform | 6.3 | 9.3 | 1.49x | 1.42-1.58x |
| url_decode vs loop | 22.3 | 35.1 | 1.54x | 1.49-2.07x |
| find_char (hit) vs find(char) | 4.9 | 7.5 | 1.55x | 1.54-1.68x |
| find_char (miss) vs find(char) | 5.1 | 8.8 | 1.71x | 1.62-1.96x |
| new vs std::string | 4.2 | 7.0 | 1.59x | 1.40-1.89x |
| trim_chars vs find_first/last_not_of | 8.0 | 12.4 | 1.59x | 1.42-1.84x |
| trim_prefix (hit) vs compare | 1.9 | 3.2 | 1.68x | 1.00-1.96x |
| trim_prefix (miss) vs compare | 1.6 | 2.7 | 1.62x | 1.03-1.66x |
| len vs size() (in cache) | 0.4 | 0.6 | 1.63x | 0.91-1.68x |
| from_i32 vs to_string | 12.7 | 18.6 | 1.64x | 1.07-2.56x |
| push_str vs string() | 7.5 | 11.7 | 1.68x | 0.71-2.60x |
| utf8_len vs count_if | 3.0 | 5.0 | 1.69x | 1.66-1.72x |
| find_any (hit) vs find_first_of | 3.1 | 5.4 | 1.75x | 1.71-1.83x |
| find_any (miss) vs find_first_of | 2.3 | 8.6 | 3.62x | 2.30-3.82x |
| utf8_valid vs byte loop | 4.9 | 8.6 | 1.76x | 1.69-1.77x |
| unescape_json vs switch loop | 22.4 | 43.4 | 1.78x | 1.73-1.94x |
| trim_suffix (hit) vs compare | 1.7 | 3.0 | 1.80x | 1.73-1.83x |
| trim_suffix (miss) vs compare | 1.6 | 3.0 | 1.80x | 1.70-1.83x |
| sort (mystr_sort) vs std::sort | 74.5 | 137.8 | 1.91x | 1.72-2.08x |
| from_i64 vs to_string | 14.2 | 25.4 | 1.92x | 1.51-2.50x |
| rfind_char (hit) vs rfind(char) | 3.7 | 7.2 | 1.95x | 1.38-2.16x |
| rfind_char (miss) vs rfind(char) | 3.8 | 8.7 | 2.36x | 2.15-2.62x |
| hash vs std::hash | 5.4 | 11.0 | 2.02x | 1.96-2.93x |
| rfind_any (hit) vs find_last_of | 3.0 | 6.0 | 2.05x | 2.03-2.58x |
| rfind_any (miss) vs find_last_of | 2.7 | 7.4 | 2.74x | 1.95-3.12x |
| cut (hit) vs find + views | 5.7 | 11.6 | 2.07x | 1.25-2.18x |
| cut (miss) vs find + views | 5.7 | 12.1 | 2.08x | 2.05-2.13x |
| from_base64 vs table loop | 21.0 | 42.8 | 2.08x | 2.04-2.31x |
| find_not_any (hit) vs find_first_not_of | 2.4 | 5.1 | 2.13x | 1.64-2.16x |
| find_not_any (miss) vs find_first_not_of | 6.9 | 24.1 | 3.47x | 3.44-3.57x |
| split vs string_view split | 11.7 | 25.5 | 2.17x | 2.02-2.27x |
| builder (reserved) vs += (reserved) | 2.3 | 5.1 | 2.19x | 1.66-3.70x |
| builder vs += | 2.3 | 5.3 | 2.21x | 1.97-3.44x |
| find_from (hit) vs find(pos) | 5.0 | 11.2 | 2.21x | 2.14-2.31x |
| find_from (miss) vs find(pos) | 4.3 | 12.5 | 2.92x | 2.88-3.00x |
| sort (std::sort+cmp) vs std::sort | 61.6 | 142.3 | 2.27x | 1.78-2.80x |
| cmp vs compare | 2.8 | 6.3 | 2.31x | 2.27-3.13x |
| substr vs substr | 4.5 | 10.2 | 2.31x | 1.40-2.37x |
| rfind_not_any (hit) vs find_last_not_of | 2.2 | 5.5 | 2.48x | 2.37-2.55x |
| rfind_not_any (miss) vs find_last_not_of | 6.3 | 24.0 | 3.79x | 3.76-5.04x |
| sub vs string_view::substr | 1.4 | 3.5 | 2.60x | 2.51-2.65x |
| cmp_lex vs compare | 2.9 | 7.5 | 2.63x | 2.23-3.67x |
| eq vs == | 3.0 | 6.8 | 2.75x | 1.89-2.89x |
| concat vs to_string | 11.5 | 32.5 | 2.76x | 2.61-3.08x |
| rcut (hit) vs rfind + views | 4.1 | 11.4 | 2.77x | 2.29-2.91x |
| rcut (miss) vs rfind + views | 2.6 | 12.6 | 4.79x | 4.73-5.11x |
| from_hex vs table loop | 14.3 | 42.4 | 2.86x | 2.66-3.03x |
| count vs find loop | 10.3 | 31.9 | 3.05x | 2.95-3.26x |
| wrap 20 vs greedy loop | 6.5 | 21.1 | 3.26x | 2.14-5.81x |
| split_strs intern vs unordered_set | 76.4 | 248.1 | 3.27x | 3.03-3.38x |
| contains (hit) vs contains | 4.0 | 13.4 | 3.38x | 2.09-3.99x |
| contains (miss) vs contains | 3.1 | 14.5 | 4.63x | 4.55-4.78x |
| from_slice vs string(string_view) | 3.8 | 13.6 | 3.51x | 3.32-5.22x |
| find (hit) vs find | 3.9 | 13.9 | 3.62x | 3.57-3.83x |
| find (miss) vs find | 3.6 | 15.4 | 4.33x | 3.81-4.66x |
| fmt vs snprintf | 39.3 | 157.4 | 3.86x | 3.52-4.27x |
| to_i64 vs stoll | 12.1 | 46.4 | 3.93x | 3.65-5.09x |
| url_encode vs loop | 29.5 | 121.3 | 4.00x | 2.58-4.28x |
| eq_cstr vs == const char* | 2.5 | 10.3 | 4.11x | 4.00-4.33x |
| to_double vs from_chars | 23.0 | 97.7 | 4.19x | 3.73-4.44x |
| slice_to_double vs from_chars | 22.4 | 99.1 | 4.35x | 3.83-4.56x |
| to_u64 vs stoull | 10.5 | 45.8 | 4.44x | 2.94-4.70x |
| fmt vs std::format | 35.4 | 162.6 | 4.59x | 4.19-4.98x |
| hash cached vs std::hash | 1.0 | 5.0 | 4.88x | 3.73-6.17x |
| intern_slice vs unordered_set | 17.7 | 91.6 | 5.17x | 4.76-5.37x |
| join vs reserve+append | 2.9 | 16.6 | 5.66x | 5.40-5.85x |
| escape_json (some) vs switch loop | 24.3 | 146.2 | 6.01x | 5.74-6.54x |
| to_double vs stod | 23.0 | 145.8 | 6.33x | 5.83-6.89x |
| rfind (hit) vs rfind | 2.1 | 13.7 | 6.43x | 5.81-7.06x |
| rfind (miss) vs rfind | 1.6 | 13.5 | 8.68x | 8.34-10.44x |
| edit_distance vs vector row | 27.0 | 222.8 | 8.25x | 7.01-9.62x |
| trim_left vs string_view trim | 3.2 | 27.4 | 8.69x | 8.31-9.01x |
| repeat x4 vs += loop | 13.4 | 129.8 | 9.44x | 6.64-10.22x |
| trim_right vs string_view trim | 2.7 | 25.9 | 9.51x | 8.37-12.29x |
| slice_trim vs string_view trim | 5.9 | 56.6 | 9.72x | 8.80-10.62x |
| trim vs string_view trim | 5.5 | 56.7 | 10.05x | 9.94-10.80x |
| to_hex vs table loop | 12.6 | 126.5 | 10.26x | 9.71-10.44x |
| escape_json (none) vs switch loop | 10.2 | 123.9 | 12.06x | 8.17-13.86x |
| pad_left vs string(n, c) + s | 9.1 | 107.0 | 12.18x | 11.15-14.04x |
