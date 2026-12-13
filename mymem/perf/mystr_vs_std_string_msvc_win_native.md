# mystr vs std::string: native Windows MSVC, C++23, Release

Date 2026-12-13. Intel Core i7-3770K @ 3.50GHz, desktop on mains power.
MSVC 19.52 (cl.exe, Visual Studio 18 Build Tools), x64, C++23.
Library and harness commit 5cfb4d1.
Median of 5 whole runs. Losses in bold; a dagger marks a loss that some run
won (within noise).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| sub vs string_view::substr | 3.4 | 3.4 | **0.98x** † | 0.92-1.23x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| glob (hit) vs fnmatch | 23.4 | 19.8 | **0.84x** † | 0.77-1.12x |
| fields vs string_view loop | 16.0 | 15.6 | **0.99x** † | 0.94-1.51x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| sub vs string_view::substr | 3.4 | 3.4 | **0.98x** † | 0.92-1.23x |
| read file vs std::string | 134,460.0 | 134,655.0 | 1.00x | 0.95-1.01x |
| write file vs std::string | 6,694,925.0 | 6,718,160.0 | 1.00x | 0.98-1.01x |
| len vs size() (in cache) | 0.8 | 0.8 | 1.06x | 1.00-1.07x |
| slice_to_i64 vs from_chars | 11.9 | 14.3 | 1.19x | 1.16-1.22x |
| slice_to_u64 vs from_chars | 10.5 | 13.5 | 1.30x | 1.25-1.46x |
| find_not_any (hit) vs find_first_not_of | 4.8 | 22.1 | 5.82x | 4.05-8.64x |
| find_not_any (miss) vs find_first_not_of | 36.2 | 50.6 | 1.31x | 1.25-1.57x |
| to_i64 vs from_chars | 10.6 | 14.2 | 1.34x | 1.32-1.36x |
| rfind_not_any (hit) vs find_last_not_of | 12.3 | 55.1 | 4.39x | 3.43-4.76x |
| rfind_not_any (miss) vs find_last_not_of | 39.5 | 56.9 | 1.43x | 1.36-1.62x |
| to_u64 vs from_chars | 8.6 | 13.2 | 1.53x | 1.49-1.70x |
| from_i64 vs to_string | 17.5 | 27.6 | 1.56x | 1.46-1.65x |
| find_char (hit) vs find(char) | 5.2 | 8.3 | 1.63x | 1.52-3.24x |
| find_char (miss) vs find(char) | 6.4 | 24.9 | 3.70x | 3.17-4.31x |
| starts_with_nocase (hit) vs std::equal | 3.2 | 5.7 | 1.68x | 1.44-2.46x |
| starts_with_nocase (miss) vs std::equal | 2.2 | 5.2 | 2.44x | 1.79-5.86x |
| from_u32 vs to_string | 15.6 | 26.3 | 1.70x | 1.58-1.86x |
| builder vs += | 20.2 | 35.1 | 1.75x | 1.41-1.95x |
| ends_with_nocase (hit) vs std::equal | 2.7 | 5.1 | 1.93x | 0.82-2.71x |
| ends_with_nocase (miss) vs std::equal | 2.8 | 5.1 | 1.79x | 1.70-2.81x |
| intern vs std::unordered_set | 144.0 | 258.1 | 1.79x | 1.66-1.90x |
| ends_with (hit) vs ends_with | 3.2 | 5.7 | 1.80x | 1.69-2.58x |
| ends_with (miss) vs ends_with | 3.0 | 6.7 | 2.00x | 1.77-2.43x |
| from_i32 vs to_string | 12.6 | 23.2 | 1.85x | 1.71-1.93x |
| builder (reserved) vs += (reserved) | 17.1 | 35.2 | 2.05x | 1.57-2.27x |
| fields vs string_view loop | 75.0 | 158.4 | 2.14x | 2.01-2.22x |
| rfind (hit) vs rfind | 15.5 | 35.2 | 2.21x | 2.13-3.01x |
| rfind (miss) vs rfind | 15.4 | 33.6 | 2.17x | 1.97-2.31x |
| sort (mystr_sort) vs std::sort | 174.3 | 370.7 | 2.19x | 1.79-2.27x |
| starts_with (hit) vs starts_with | 3.3 | 8.4 | 2.56x | 1.68-2.79x |
| starts_with (miss) vs starts_with | 3.0 | 7.0 | 2.25x | 1.91-2.40x |
| rfind_char (hit) vs rfind(char) | 12.0 | 28.0 | 2.32x | 2.15-2.41x |
| rfind_char (miss) vs rfind(char) | 12.7 | 28.9 | 2.28x | 2.21-2.38x |
| sort (std::sort+cmp) vs std::sort | 160.7 | 395.9 | 2.32x | 2.21-2.89x |
| wrap 20 vs greedy loop | 116.9 | 270.6 | 2.32x | 2.25-3.75x |
| split_next vs find loop | 84.9 | 199.5 | 2.38x | 2.34-2.54x |
| rcut (hit) vs rfind + views | 12.6 | 35.0 | 2.74x | 2.15-3.43x |
| rcut (miss) vs rfind + views | 13.0 | 33.1 | 2.55x | 2.38-2.81x |
| split_strs vs vector<string> | 135.7 | 343.8 | 2.58x | 2.40-2.65x |
| eq_cstr vs == const char* | 15.2 | 39.9 | 2.62x | 2.16-2.99x |
| url_encode vs loop | 118.3 | 341.5 | 2.82x | 1.64-3.03x |
| find_from (hit) vs find(pos) | 5.7 | 37.5 | 6.75x | 5.96-7.02x |
| find_from (miss) vs find(pos) | 26.6 | 75.5 | 2.89x | 2.67-2.91x |
| concat vs to_string | 12.8 | 37.7 | 2.91x | 2.18-3.90x |
| cmp_natural vs typical | 18.2 | 52.9 | 2.96x | 2.83-3.04x |
| from_slice vs string(string_view) | 5.8 | 17.7 | 3.05x | 3.02-3.56x |
| find (hit) vs find | 5.0 | 28.1 | 5.07x | 4.24-7.06x |
| find (miss) vs find | 24.1 | 74.9 | 3.11x | 3.04-3.34x |
| rfind_any (hit) vs find_last_of | 17.1 | 56.2 | 3.20x | 3.00-3.68x |
| rfind_any (miss) vs find_last_of | 17.3 | 53.8 | 3.12x | 2.89-3.39x |
| contains (hit) vs contains | 5.2 | 33.0 | 6.39x | 3.56-6.45x |
| contains (miss) vs contains | 23.6 | 74.7 | 3.18x | 2.93-3.37x |
| find_any (hit) vs find_first_of | 5.5 | 38.3 | 6.85x | 3.96-7.52x |
| find_any (miss) vs find_first_of | 16.7 | 53.3 | 3.18x | 3.02-3.55x |
| from_base64 vs table loop | 111.9 | 366.7 | 3.28x | 3.19-3.36x |
| push_str vs string() | 57.7 | 190.3 | 3.30x | 2.32-3.52x |
| eq_nocase vs std::equal | 7.2 | 23.9 | 3.35x | 2.95-3.92x |
| split_strs intern vs unordered_set | 440.2 | 1,455.2 | 3.37x | 3.18-3.63x |
| trim_prefix (hit) vs compare | 3.2 | 10.1 | 3.54x | 2.39-4.23x |
| trim_prefix (miss) vs compare | 2.4 | 9.0 | 3.37x | 3.01-4.70x |
| fmt vs snprintf | 41.0 | 141.0 | 3.44x | 3.30-3.60x |
| cmp vs compare | 5.0 | 19.9 | 3.50x | 3.11-6.06x |
| lines vs string_view loop | 48.4 | 174.5 | 3.53x | 3.45-3.73x |
| trim_suffix (hit) vs compare | 3.2 | 11.9 | 3.65x | 3.54-4.13x |
| trim_suffix (miss) vs compare | 2.9 | 11.1 | 4.11x | 2.96-7.47x |
| cut (hit) vs find + views | 6.3 | 29.5 | 3.85x | 2.24-5.04x |
| cut (miss) vs find + views | 7.9 | 31.2 | 3.83x | 3.03-5.28x |
| to_base64 vs table loop | 88.3 | 338.5 | 3.83x | 3.66-4.27x |
| split vs string_view split | 54.7 | 212.6 | 3.89x | 2.83-3.93x |
| replace_all (shrink) vs find/append | 255.7 | 1,020.7 | 3.96x | 3.86-4.15x |
| fmt vs std::format | 41.0 | 163.6 | 3.97x | 3.91-4.24x |
| find_nocase (hit) vs std::search | 7.1 | 27.7 | 4.04x | 1.58-4.06x |
| find_nocase (miss) vs std::search | 44.8 | 293.7 | 6.56x | 6.38-6.77x |
| cmp_nocase vs lexicographical_compare | 8.4 | 35.4 | 4.15x | 2.16-4.94x |
| hash vs std::hash | 62.6 | 275.0 | 4.37x | 3.77-6.31x |
| to_i64 vs stoll | 10.8 | 48.0 | 4.48x | 4.36-4.60x |
| join vs reserve+append | 12.1 | 56.8 | 4.70x | 2.54-4.89x |
| cmp_lex vs compare | 5.1 | 24.0 | 4.74x | 3.23-5.08x |
| new vs std::string | 36.6 | 186.4 | 5.29x | 4.56-5.42x |
| utf8_len vs count_if | 17.6 | 95.8 | 5.33x | 4.90-5.68x |
| from_hex vs table loop | 71.0 | 382.5 | 5.37x | 5.15-5.99x |
| replace_all (grow) vs find/append | 43.7 | 240.8 | 5.54x | 3.67-5.73x |
| to_u64 vs stoull | 10.5 | 52.7 | 5.69x | 4.26-7.80x |
| eq vs == | 3.1 | 17.8 | 5.75x | 4.26-9.60x |
| intern_slice vs unordered_set | 17.9 | 104.7 | 5.93x | 5.19-6.36x |
| slice_to_double vs from_chars | 20.0 | 130.5 | 6.31x | 4.88-6.70x |
| to_double vs from_chars | 20.4 | 131.1 | 6.44x | 6.21-7.72x |
| escape_json (some) vs switch loop | 47.7 | 332.4 | 6.73x | 3.98-7.92x |
| trim_chars vs find_first/last_not_of | 11.3 | 78.7 | 6.75x | 6.44-9.40x |
| replace_first vs find/replace | 28.3 | 198.9 | 7.14x | 5.64-7.48x |
| repeat x4 vs += loop | 41.0 | 300.8 | 7.30x | 6.55-8.05x |
| to_double vs stod | 19.8 | 151.4 | 7.58x | 7.45-9.03x |
| escape_json (none) vs switch loop | 35.4 | 278.8 | 7.92x | 7.23-9.07x |
| unescape_json vs switch loop | 31.1 | 291.1 | 9.32x | 9.24-10.71x |
| to_hex vs table loop | 44.0 | 429.1 | 9.85x | 9.28-10.37x |
| to_lower vs std::transform | 20.7 | 237.6 | 10.05x | 8.96-12.47x |
| reverse vs string(rbegin, rend) | 15.0 | 155.4 | 10.54x | 10.03-13.19x |
| to_upper vs std::transform | 20.8 | 225.3 | 10.81x | 9.65-12.50x |
| pad_left vs string(n, c) + s | 15.1 | 163.2 | 11.07x | 9.68-11.57x |
| url_decode vs loop | 22.7 | 267.1 | 11.87x | 11.58-12.42x |
| count vs find loop | 46.9 | 556.5 | 11.88x | 9.79-12.08x |
| substr vs substr | 11.3 | 138.1 | 12.53x | 9.45-13.62x |
| glob (hit) vs fnmatch | 17.8 | 231.1 | 13.03x | 12.34-13.31x |
| glob (miss) vs fnmatch | 5.5 | 167.1 | 30.17x | 27.46-32.23x |
| trim vs string_view trim | 6.8 | 96.4 | 14.06x | 13.20-14.43x |
| trim_left vs string_view trim | 4.0 | 57.4 | 14.72x | 10.76-15.41x |
| trim_right vs string_view trim | 4.7 | 71.4 | 15.33x | 8.87-22.34x |
| replace_char vs std::replace | 12.7 | 230.6 | 16.86x | 15.86-21.42x |
| slice_trim vs string_view trim | 5.1 | 92.7 | 18.61x | 17.51-18.90x |
| utf8_valid vs byte loop | 4.9 | 95.8 | 20.42x | 18.83-23.42x |
| hash cached vs std::hash | 2.3 | 96.1 | 40.19x | 31.68-54.36x |
| edit_distance vs vector row | 79.1 | 13,689.1 | 172.95x | 164.03-180.91x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| glob (hit) vs fnmatch | 23.4 | 19.8 | **0.84x** † | 0.77-1.12x |
| glob (miss) vs fnmatch | 5.2 | 17.8 | 3.36x | 2.42-3.49x |
| fields vs string_view loop | 16.0 | 15.6 | **0.99x** † | 0.94-1.51x |
| write file vs std::string | 6,714,100.0 | 6,731,065.0 | 1.00x | 0.99-1.02x |
| read file vs std::string | 130,019.9 | 129,565.0 | 1.01x | 0.99-1.01x |
| starts_with_nocase (hit) vs std::equal | 1.4 | 1.4 | 1.05x | 1.05-1.07x |
| starts_with_nocase (miss) vs std::equal | 1.3 | 1.5 | 1.21x | 1.20-1.40x |
| starts_with (hit) vs starts_with | 1.4 | 1.5 | 1.07x | 1.06-1.16x |
| starts_with (miss) vs starts_with | 1.2 | 1.5 | 1.27x | 1.25-1.32x |
| ends_with (hit) vs ends_with | 1.4 | 1.5 | 1.08x | 0.75-1.08x |
| ends_with (miss) vs ends_with | 1.2 | 1.5 | 1.22x | 0.75-1.30x |
| replace_all (shrink) vs find/append | 47.6 | 53.2 | 1.11x | 0.66-1.17x |
| split vs string_view split | 23.9 | 26.8 | 1.13x | 1.11-1.16x |
| replace_first vs find/replace | 18.8 | 21.8 | 1.16x | 1.11-1.17x |
| slice_to_i64 vs from_chars | 11.9 | 13.9 | 1.19x | 1.16-1.20x |
| ends_with_nocase (hit) vs std::equal | 1.4 | 2.0 | 1.33x | 1.05-2.09x |
| ends_with_nocase (miss) vs std::equal | 1.5 | 1.9 | 1.24x | 1.20-1.26x |
| rfind_not_any (hit) vs find_last_not_of | 2.6 | 6.5 | 2.53x | 2.40-2.58x |
| rfind_not_any (miss) vs find_last_not_of | 20.0 | 25.1 | 1.25x | 1.23-1.28x |
| find_nocase (hit) vs std::search | 7.5 | 15.2 | 2.01x | 2.00-2.04x |
| find_nocase (miss) vs std::search | 12.7 | 16.0 | 1.26x | 1.19-1.30x |
| slice_to_u64 vs from_chars | 10.7 | 13.7 | 1.28x | 1.20-1.37x |
| eq_nocase vs std::equal | 6.5 | 8.5 | 1.30x | 1.29-1.37x |
| replace_char vs std::replace | 12.5 | 16.7 | 1.34x | 1.31-1.37x |
| to_i64 vs from_chars | 10.6 | 14.3 | 1.34x | 0.85-1.40x |
| split_strs vs vector<string> | 36.7 | 50.2 | 1.39x | 1.31-1.44x |
| replace_all (grow) vs find/append | 40.2 | 55.4 | 1.40x | 1.17-1.43x |
| find_not_any (hit) vs find_first_not_of | 3.2 | 6.7 | 2.06x | 1.89-2.65x |
| find_not_any (miss) vs find_first_not_of | 17.1 | 24.2 | 1.42x | 1.36-1.45x |
| split_next vs find loop | 16.2 | 24.0 | 1.48x | 1.41-1.48x |
| len vs size() (in cache) | 0.6 | 0.8 | 1.50x | 1.45-1.50x |
| to_u64 vs from_chars | 8.6 | 13.7 | 1.50x | 1.23-1.72x |
| from_i64 vs to_string | 17.6 | 27.5 | 1.57x | 1.48-1.63x |
| intern vs std::unordered_set | 29.4 | 45.9 | 1.57x | 1.40-1.58x |
| from_u32 vs to_string | 15.9 | 25.6 | 1.59x | 1.51-1.61x |
| cmp_natural vs typical | 17.3 | 29.6 | 1.61x | 1.16-1.73x |
| lines vs string_view loop | 11.8 | 19.7 | 1.67x | 1.65-1.69x |
| cmp_nocase vs lexicographical_compare | 7.2 | 12.5 | 1.72x | 1.72-1.76x |
| push_str vs string() | 9.0 | 15.4 | 1.73x | 1.08-2.44x |
| sort (std::sort+cmp) vs std::sort | 87.0 | 153.4 | 1.75x | 1.25-1.79x |
| find_char (hit) vs find(char) | 4.3 | 7.8 | 1.79x | 1.74-1.81x |
| find_char (miss) vs find(char) | 4.3 | 9.4 | 2.17x | 1.73-2.23x |
| trim_prefix (hit) vs compare | 1.5 | 2.8 | 1.88x | 1.81-1.91x |
| trim_prefix (miss) vs compare | 1.4 | 2.6 | 1.79x | 1.75-1.82x |
| new vs std::string | 4.7 | 8.6 | 1.80x | 1.78-1.84x |
| trim_chars vs find_first/last_not_of | 11.7 | 21.6 | 1.85x | 1.38-2.09x |
| from_i32 vs to_string | 12.4 | 23.5 | 1.89x | 1.87-2.51x |
| reverse vs string(rbegin, rend) | 7.3 | 14.0 | 1.91x | 1.76-2.11x |
| to_upper vs std::transform | 7.7 | 15.2 | 1.95x | 1.88-2.31x |
| sub vs string_view::substr | 1.5 | 3.0 | 1.96x | 1.91-2.10x |
| substr vs substr | 6.5 | 12.8 | 1.98x | 1.90-2.45x |
| find_from (hit) vs find(pos) | 5.6 | 11.6 | 2.02x | 1.72-2.12x |
| find_from (miss) vs find(pos) | 5.0 | 13.1 | 2.61x | 1.58-2.83x |
| utf8_len vs count_if | 3.7 | 7.6 | 2.05x | 1.95-2.06x |
| trim_suffix (hit) vs compare | 1.4 | 3.0 | 2.09x | 2.01-2.41x |
| trim_suffix (miss) vs compare | 1.3 | 3.0 | 2.23x | 1.38-2.59x |
| to_lower vs std::transform | 7.8 | 16.3 | 2.10x | 1.22-2.42x |
| sort (mystr_sort) vs std::sort | 73.7 | 154.5 | 2.11x | 2.01-2.47x |
| hash vs std::hash | 6.5 | 13.6 | 2.14x | 1.46-2.19x |
| to_base64 vs table loop | 18.7 | 43.0 | 2.33x | 2.23-2.40x |
| cut (hit) vs find + views | 5.4 | 12.7 | 2.34x | 1.65-2.37x |
| cut (miss) vs find + views | 5.4 | 13.4 | 2.49x | 2.46-2.61x |
| cmp_lex vs compare | 2.9 | 7.3 | 2.55x | 2.04-2.58x |
| split_strs intern vs unordered_set | 94.8 | 252.0 | 2.62x | 2.57-2.76x |
| rfind_char (hit) vs rfind(char) | 3.1 | 8.2 | 2.66x | 2.60-3.17x |
| rfind_char (miss) vs rfind(char) | 2.5 | 11.4 | 4.61x | 3.05-4.64x |
| fmt vs snprintf | 55.0 | 143.5 | 2.72x | 1.96-3.45x |
| builder (reserved) vs += (reserved) | 2.5 | 7.3 | 2.82x | 2.16-6.49x |
| from_base64 vs table loop | 26.1 | 75.6 | 2.91x | 2.84-2.95x |
| from_slice vs string(string_view) | 5.8 | 17.7 | 2.97x | 1.81-3.32x |
| find (hit) vs find | 4.6 | 15.0 | 2.99x | 2.33-3.62x |
| find (miss) vs find | 3.7 | 15.0 | 3.95x | 3.39-5.51x |
| cmp vs compare | 2.4 | 7.3 | 3.02x | 2.91-4.45x |
| builder vs += | 2.7 | 8.4 | 3.08x | 2.50-5.50x |
| contains (hit) vs contains | 4.1 | 13.7 | 3.34x | 3.22-3.43x |
| contains (miss) vs contains | 3.5 | 15.1 | 4.27x | 4.24-4.36x |
| find_any (hit) vs find_first_of | 3.9 | 13.2 | 3.36x | 3.12-3.47x |
| find_any (miss) vs find_first_of | 3.0 | 13.2 | 4.35x | 4.27-6.00x |
| concat vs to_string | 12.1 | 41.3 | 3.39x | 2.89-4.26x |
| wrap 20 vs greedy loop | 7.1 | 24.0 | 3.40x | 3.20-3.55x |
| eq vs == | 2.2 | 8.1 | 3.48x | 3.43-3.80x |
| rfind_any (hit) vs find_last_of | 3.2 | 11.8 | 3.59x | 3.53-4.06x |
| rfind_any (miss) vs find_last_of | 2.6 | 15.4 | 5.95x | 5.71-6.40x |
| url_encode vs loop | 34.6 | 124.1 | 3.60x | 3.00-3.74x |
| rcut (hit) vs rfind + views | 3.5 | 13.3 | 3.76x | 3.68-3.89x |
| rcut (miss) vs rfind + views | 2.4 | 15.3 | 6.48x | 2.93-7.62x |
| count vs find loop | 8.8 | 33.1 | 3.77x | 2.60-3.88x |
| rfind (hit) vs rfind | 4.1 | 15.7 | 3.81x | 3.79-4.98x |
| rfind (miss) vs rfind | 3.5 | 15.4 | 4.43x | 4.08-4.51x |
| url_decode vs loop | 21.6 | 84.1 | 3.83x | 3.69-4.55x |
| eq_cstr vs == const char* | 2.8 | 11.6 | 4.14x | 3.63-4.16x |
| to_i64 vs stoll | 12.2 | 47.3 | 4.30x | 3.23-6.32x |
| hash cached vs std::hash | 1.2 | 5.4 | 4.47x | 4.26-6.95x |
| fmt vs std::format | 41.3 | 188.3 | 4.56x | 4.29-5.33x |
| unescape_json vs switch loop | 23.1 | 106.1 | 4.68x | 4.56-4.97x |
| from_hex vs table loop | 17.1 | 83.4 | 4.83x | 3.38-5.08x |
| join vs reserve+append | 4.0 | 20.0 | 5.08x | 4.85-5.40x |
| utf8_valid vs byte loop | 2.3 | 11.9 | 5.25x | 4.92-5.27x |
| to_u64 vs stoull | 8.6 | 45.6 | 5.31x | 4.73-5.39x |
| intern_slice vs unordered_set | 17.9 | 102.4 | 5.74x | 5.52-5.98x |
| slice_to_double vs from_chars | 19.5 | 125.1 | 6.43x | 6.34-6.80x |
| escape_json (some) vs switch loop | 25.4 | 166.7 | 6.47x | 6.25-6.79x |
| to_double vs from_chars | 19.0 | 125.2 | 6.55x | 5.63-6.78x |
| to_double vs stod | 19.7 | 147.8 | 7.54x | 6.77-7.96x |
| pad_left vs string(n, c) + s | 12.0 | 116.0 | 8.96x | 8.42-23.00x |
| trim vs string_view trim | 6.5 | 61.1 | 9.58x | 9.21-9.65x |
| repeat x4 vs += loop | 14.9 | 144.4 | 9.68x | 9.60-11.02x |
| edit_distance vs vector row | 23.5 | 243.2 | 10.14x | 9.55-10.66x |
| trim_right vs string_view trim | 2.5 | 27.4 | 10.90x | 10.47-12.71x |
| trim_left vs string_view trim | 2.3 | 25.7 | 11.09x | 10.73-11.79x |
| escape_json (none) vs switch loop | 10.3 | 124.1 | 11.64x | 9.32-12.76x |
| to_hex vs table loop | 10.9 | 123.7 | 11.71x | 11.27-19.29x |
| slice_trim vs string_view trim | 4.1 | 59.3 | 14.63x | 12.39-17.41x |
