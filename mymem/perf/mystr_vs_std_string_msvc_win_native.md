# mystr vs std::string: native Windows MSVC, C++23, Release

Date 2026-12-13. Intel Core i7-3770K @ 3.50GHz, desktop on mains power.
MSVC 19.52 (cl.exe, Visual Studio 18 Build Tools), x64, C++23.
Library and harness commit 43b2777 plus the MSVC set-search fix (the next commit).
Median of 5 whole runs. Losses in bold; a dagger marks a loss that some run
won (within noise).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.8 | 0.6 | **0.74x** | 0.72-0.74x |
| slice_to_i64 vs from_chars | 12.0 | 10.7 | **0.90x** | 0.87-0.90x |
| sub vs string_view::substr | 3.3 | 3.2 | **0.97x** † | 0.86-1.17x |
| to_i64 vs from_chars | 10.7 | 10.7 | **0.99x** † | 0.79-1.01x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| slice_to_i64 vs from_chars | 11.9 | 10.7 | **0.90x** | 0.88-0.91x |
| glob (hit) vs fnmatch | 22.4 | 20.3 | **0.92x** † | 0.74-1.23x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.8 | 0.6 | **0.74x** | 0.72-0.74x |
| slice_to_i64 vs from_chars | 12.0 | 10.7 | **0.90x** | 0.87-0.90x |
| sub vs string_view::substr | 3.3 | 3.2 | **0.97x** † | 0.86-1.17x |
| to_i64 vs from_chars | 10.7 | 10.7 | **0.99x** † | 0.79-1.01x |
| read file vs std::string | 136,875.0 | 135,480.0 | 1.00x | 0.94-1.00x |
| write file vs std::string | 6,723,185.0 | 6,762,215.0 | 1.01x | 1.00-1.02x |
| rfind_not_any (hit) vs find_last_not_of | 12.1 | 55.7 | 4.47x | 3.82-5.69x |
| rfind_not_any (miss) vs find_last_not_of | 40.8 | 56.6 | 1.38x | 1.36-1.53x |
| slice_to_u64 vs from_chars | 10.2 | 15.2 | 1.45x | 1.41-1.56x |
| find_not_any (hit) vs find_first_not_of | 4.9 | 43.1 | 8.73x | 7.14-8.95x |
| find_not_any (miss) vs find_first_not_of | 36.0 | 53.9 | 1.51x | 1.41-1.60x |
| from_u32 vs to_string | 15.8 | 25.5 | 1.61x | 1.58-1.94x |
| from_i64 vs to_string | 16.9 | 27.7 | 1.63x | 1.51-2.06x |
| to_u64 vs from_chars | 8.6 | 14.5 | 1.68x | 1.26-1.75x |
| ends_with (hit) vs ends_with | 2.5 | 4.5 | 1.76x | 1.58-2.89x |
| ends_with (miss) vs ends_with | 2.4 | 5.3 | 2.00x | 1.71-2.53x |
| builder vs += | 20.6 | 36.8 | 1.79x | 1.28-2.72x |
| starts_with (hit) vs starts_with | 3.4 | 5.7 | 1.79x | 0.86-2.00x |
| starts_with (miss) vs starts_with | 2.0 | 3.9 | 1.88x | 1.47-2.71x |
| intern vs std::unordered_set | 139.9 | 261.3 | 1.86x | 1.73-1.94x |
| builder (reserved) vs += (reserved) | 18.7 | 34.0 | 1.95x | 1.18-2.00x |
| from_i32 vs to_string | 12.4 | 24.3 | 1.95x | 1.92-2.07x |
| fields vs string_view loop | 77.5 | 159.3 | 2.00x | 1.36-2.90x |
| starts_with_nocase (hit) vs std::equal | 3.2 | 6.6 | 2.05x | 1.38-2.77x |
| starts_with_nocase (miss) vs std::equal | 2.4 | 7.7 | 2.81x | 2.02-3.28x |
| rfind (hit) vs rfind | 15.3 | 35.6 | 2.33x | 2.13-2.41x |
| rfind (miss) vs rfind | 15.4 | 34.4 | 2.23x | 2.02-2.35x |
| split_next vs find loop | 85.9 | 192.3 | 2.25x | 2.16-2.46x |
| rfind_char (hit) vs rfind(char) | 12.4 | 28.5 | 2.28x | 1.98-2.31x |
| rfind_char (miss) vs rfind(char) | 12.7 | 29.1 | 2.26x | 1.63-3.28x |
| wrap 20 vs greedy loop | 119.9 | 267.6 | 2.27x | 2.11-2.38x |
| sort (mystr_sort) vs std::sort | 159.5 | 372.5 | 2.29x | 2.12-2.51x |
| ends_with_nocase (hit) vs std::equal | 3.1 | 8.7 | 2.80x | 2.58-3.01x |
| ends_with_nocase (miss) vs std::equal | 3.6 | 8.7 | 2.45x | 2.15-2.80x |
| find_char (hit) vs find(char) | 5.2 | 16.5 | 2.45x | 2.33-3.70x |
| find_char (miss) vs find(char) | 7.2 | 22.7 | 3.18x | 2.75-4.85x |
| sort (std::sort+cmp) vs std::sort | 154.2 | 380.8 | 2.47x | 1.59-2.79x |
| eq_cstr vs == const char* | 14.3 | 37.5 | 2.52x | 2.36-3.20x |
| split_strs vs vector<string> | 136.1 | 353.2 | 2.56x | 2.32-2.64x |
| rcut (hit) vs rfind + views | 12.8 | 35.2 | 2.70x | 2.52-3.11x |
| rcut (miss) vs rfind + views | 13.0 | 33.4 | 2.57x | 2.31-2.70x |
| cmp_lex vs compare | 5.0 | 16.9 | 2.65x | 2.56-3.56x |
| cmp_natural vs typical | 19.4 | 52.7 | 2.84x | 2.31-3.13x |
| trim_prefix (hit) vs compare | 3.2 | 9.2 | 2.84x | 2.18-7.16x |
| trim_prefix (miss) vs compare | 2.2 | 9.8 | 3.28x | 2.32-4.83x |
| url_encode vs loop | 122.8 | 350.3 | 2.85x | 2.76-3.00x |
| find (hit) vs find | 5.2 | 24.5 | 4.35x | 3.91-6.02x |
| find (miss) vs find | 24.1 | 70.9 | 2.90x | 2.85-3.52x |
| eq_nocase vs std::equal | 7.0 | 20.8 | 2.95x | 2.84-3.35x |
| concat vs to_string | 11.8 | 36.7 | 3.02x | 2.79-3.46x |
| find_from (hit) vs find(pos) | 5.7 | 39.5 | 6.59x | 5.39-10.94x |
| find_from (miss) vs find(pos) | 26.8 | 78.9 | 3.04x | 2.00-3.22x |
| rfind_any (hit) vs find_last_of | 18.6 | 57.0 | 3.04x | 2.49-3.22x |
| rfind_any (miss) vs find_last_of | 17.2 | 54.0 | 3.19x | 3.12-4.52x |
| find_any (hit) vs find_first_of | 5.5 | 39.9 | 7.07x | 4.38-8.97x |
| find_any (miss) vs find_first_of | 16.6 | 49.9 | 3.07x | 2.57-4.00x |
| push_str vs string() | 59.6 | 186.2 | 3.12x | 2.95-3.93x |
| fmt vs snprintf | 43.5 | 139.9 | 3.18x | 3.11-3.37x |
| from_slice vs string(string_view) | 5.6 | 17.9 | 3.20x | 3.06-4.15x |
| from_base64 vs table loop | 114.1 | 370.9 | 3.32x | 2.45-3.32x |
| cmp vs compare | 4.7 | 16.0 | 3.34x | 2.56-3.54x |
| contains (hit) vs contains | 5.2 | 32.6 | 6.25x | 3.57-9.72x |
| contains (miss) vs contains | 23.8 | 80.7 | 3.34x | 3.01-3.94x |
| split_strs intern vs unordered_set | 458.0 | 1,563.0 | 3.35x | 2.98-4.91x |
| cmp_nocase vs lexicographical_compare | 8.1 | 27.8 | 3.44x | 3.24-3.71x |
| cut (hit) vs find + views | 6.2 | 20.6 | 3.44x | 2.48-5.23x |
| cut (miss) vs find + views | 7.9 | 30.5 | 3.73x | 3.48-3.88x |
| replace_all (shrink) vs find/append | 277.9 | 998.8 | 3.59x | 3.50-3.82x |
| trim_suffix (hit) vs compare | 3.2 | 11.8 | 3.67x | 3.59-5.01x |
| trim_suffix (miss) vs compare | 3.1 | 12.4 | 3.99x | 2.31-5.95x |
| lines vs string_view loop | 48.4 | 175.5 | 3.75x | 3.18-3.75x |
| to_base64 vs table loop | 87.8 | 341.3 | 3.76x | 2.93-4.43x |
| fmt vs std::format | 43.2 | 161.1 | 3.87x | 3.25-4.02x |
| split vs string_view split | 54.5 | 215.5 | 3.95x | 3.22-4.18x |
| hash vs std::hash | 63.3 | 251.6 | 3.97x | 3.39-4.31x |
| find_nocase (hit) vs std::search | 7.2 | 29.0 | 4.05x | 3.92-4.17x |
| find_nocase (miss) vs std::search | 44.8 | 297.6 | 6.71x | 6.12-7.05x |
| to_i64 vs stoll | 10.7 | 47.0 | 4.39x | 4.31-4.47x |
| join vs reserve+append | 12.0 | 56.0 | 4.40x | 3.50-5.82x |
| eq vs == | 4.0 | 19.8 | 4.97x | 3.99-5.22x |
| from_hex vs table loop | 72.5 | 378.9 | 5.33x | 4.88-5.37x |
| utf8_len vs count_if | 18.2 | 101.7 | 5.39x | 4.29-12.23x |
| to_u64 vs stoull | 8.6 | 46.7 | 5.42x | 5.23-5.57x |
| intern_slice vs unordered_set | 18.1 | 100.5 | 5.47x | 5.38-5.60x |
| new vs std::string | 37.1 | 206.9 | 5.69x | 4.93-5.92x |
| replace_all (grow) vs find/append | 41.4 | 245.6 | 5.93x | 4.53-6.30x |
| escape_json (some) vs switch loop | 49.0 | 322.6 | 6.38x | 5.40-7.07x |
| trim_chars vs find_first/last_not_of | 12.2 | 81.0 | 6.38x | 5.70-6.76x |
| replace_first vs find/replace | 27.7 | 200.2 | 6.50x | 5.81-7.47x |
| to_double vs from_chars | 18.5 | 127.9 | 6.77x | 5.35-7.38x |
| slice_to_double vs from_chars | 19.0 | 129.2 | 6.91x | 5.99-7.99x |
| repeat x4 vs += loop | 41.4 | 317.8 | 7.68x | 4.68-8.57x |
| escape_json (none) vs switch loop | 35.9 | 290.8 | 7.80x | 7.59-10.19x |
| to_double vs stod | 18.8 | 150.9 | 8.05x | 7.03-8.96x |
| unescape_json vs switch loop | 31.8 | 291.3 | 9.08x | 8.89-10.22x |
| to_hex vs table loop | 45.4 | 442.3 | 9.33x | 4.80-10.01x |
| to_upper vs std::transform | 20.9 | 231.2 | 10.24x | 7.46-12.36x |
| reverse vs string(rbegin, rend) | 15.2 | 158.9 | 10.43x | 8.69-11.57x |
| to_lower vs std::transform | 21.0 | 226.0 | 10.77x | 9.68-11.36x |
| pad_left vs string(n, c) + s | 14.2 | 165.7 | 11.58x | 6.02-12.02x |
| url_decode vs loop | 23.6 | 266.4 | 11.90x | 11.20-12.27x |
| glob (hit) vs fnmatch | 19.0 | 238.3 | 12.40x | 9.99-14.85x |
| glob (miss) vs fnmatch | 5.8 | 170.4 | 29.27x | 26.93-32.19x |
| count vs find loop | 43.3 | 551.0 | 12.68x | 12.03-12.82x |
| substr vs substr | 10.8 | 131.6 | 12.98x | 8.99-13.49x |
| trim_left vs string_view trim | 3.9 | 51.6 | 13.12x | 9.68-18.30x |
| trim vs string_view trim | 6.5 | 98.0 | 15.91x | 12.50-18.47x |
| trim_right vs string_view trim | 4.2 | 65.6 | 16.93x | 12.77-17.34x |
| replace_char vs std::replace | 12.8 | 231.5 | 17.04x | 14.51-19.20x |
| slice_trim vs string_view trim | 5.2 | 97.8 | 19.73x | 15.85-24.34x |
| utf8_valid vs byte loop | 4.9 | 99.5 | 22.38x | 16.15-24.17x |
| hash cached vs std::hash | 1.8 | 96.7 | 51.69x | 29.28-58.61x |
| edit_distance vs vector row | 79.5 | 13,782.9 | 172.22x | 166.44-176.78x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| slice_to_i64 vs from_chars | 11.9 | 10.7 | **0.90x** | 0.88-0.91x |
| glob (hit) vs fnmatch | 22.4 | 20.3 | **0.92x** † | 0.74-1.23x |
| glob (miss) vs fnmatch | 5.1 | 18.2 | 3.55x | 3.04-3.72x |
| fields vs string_view loop | 16.4 | 16.2 | 1.00x | 0.89-1.11x |
| write file vs std::string | 6,753,805.0 | 6,775,355.0 | 1.00x | 0.99-1.01x |
| read file vs std::string | 128,110.0 | 127,195.0 | 1.02x | 0.98-1.12x |
| len vs size() (in cache) | 0.5 | 0.6 | 1.03x | 1.03-1.05x |
| split vs string_view split | 24.4 | 25.7 | 1.04x | 0.81-1.10x |
| to_i64 vs from_chars | 10.6 | 11.1 | 1.04x | 0.97-1.07x |
| starts_with (hit) vs starts_with | 1.4 | 1.5 | 1.05x | 0.57-1.09x |
| starts_with (miss) vs starts_with | 1.2 | 1.5 | 1.27x | 1.25-1.59x |
| ends_with (hit) vs ends_with | 1.4 | 1.5 | 1.08x | 1.08-1.34x |
| ends_with (miss) vs ends_with | 1.2 | 1.5 | 1.20x | 0.91-1.21x |
| starts_with_nocase (hit) vs std::equal | 1.4 | 1.5 | 1.09x | 1.08-1.16x |
| starts_with_nocase (miss) vs std::equal | 1.3 | 1.5 | 1.16x | 1.15-1.16x |
| replace_first vs find/replace | 18.4 | 20.6 | 1.18x | 1.03-1.19x |
| replace_char vs std::replace | 13.5 | 16.7 | 1.24x | 1.20-1.24x |
| find_nocase (hit) vs std::search | 7.5 | 15.3 | 2.06x | 1.77-2.21x |
| find_nocase (miss) vs std::search | 12.6 | 16.0 | 1.27x | 0.99-1.30x |
| rfind_not_any (hit) vs find_last_not_of | 2.6 | 6.8 | 2.55x | 2.50-2.94x |
| rfind_not_any (miss) vs find_last_not_of | 20.0 | 25.3 | 1.27x | 1.23-1.69x |
| replace_all (shrink) vs find/append | 43.4 | 55.0 | 1.28x | 1.23-1.44x |
| ends_with_nocase (hit) vs std::equal | 1.4 | 1.9 | 1.34x | 1.31-1.80x |
| ends_with_nocase (miss) vs std::equal | 1.5 | 1.9 | 1.29x | 0.90-1.29x |
| eq_nocase vs std::equal | 6.5 | 8.5 | 1.30x | 1.27-1.36x |
| slice_to_u64 vs from_chars | 10.2 | 14.4 | 1.41x | 1.17-1.52x |
| split_next vs find loop | 16.5 | 23.4 | 1.41x | 1.08-1.43x |
| split_strs vs vector<string> | 35.0 | 49.5 | 1.42x | 1.36-1.55x |
| find_not_any (hit) vs find_first_not_of | 3.3 | 6.6 | 1.99x | 1.28-3.42x |
| find_not_any (miss) vs find_first_not_of | 17.0 | 24.3 | 1.43x | 1.43-1.46x |
| replace_all (grow) vs find/append | 37.0 | 55.0 | 1.49x | 1.40-1.73x |
| from_u32 vs to_string | 15.8 | 25.5 | 1.57x | 1.17-2.12x |
| from_i64 vs to_string | 17.1 | 26.5 | 1.60x | 1.47-1.64x |
| intern vs std::unordered_set | 29.4 | 49.4 | 1.60x | 1.53-1.77x |
| find_char (hit) vs find(char) | 4.6 | 7.5 | 1.63x | 0.99-1.64x |
| find_char (miss) vs find(char) | 4.6 | 9.4 | 2.05x | 1.79-2.05x |
| lines vs string_view loop | 11.9 | 19.2 | 1.64x | 1.52-1.78x |
| cmp_natural vs typical | 17.6 | 29.5 | 1.67x | 1.62-1.73x |
| to_u64 vs from_chars | 8.6 | 14.4 | 1.70x | 1.67-1.75x |
| cmp_nocase vs lexicographical_compare | 7.4 | 12.8 | 1.71x | 1.62-1.90x |
| trim_prefix (hit) vs compare | 1.5 | 2.8 | 1.81x | 1.24-1.91x |
| trim_prefix (miss) vs compare | 1.4 | 2.6 | 1.81x | 1.23-2.63x |
| sort (std::sort+cmp) vs std::sort | 87.0 | 153.9 | 1.83x | 1.69-2.02x |
| trim_chars vs find_first/last_not_of | 11.6 | 21.3 | 1.84x | 1.77-3.86x |
| to_upper vs std::transform | 7.9 | 15.2 | 1.90x | 1.83-2.15x |
| new vs std::string | 4.7 | 8.7 | 1.91x | 1.84-2.01x |
| from_i32 vs to_string | 12.7 | 24.4 | 1.94x | 1.75-1.98x |
| sub vs string_view::substr | 1.6 | 3.0 | 1.94x | 1.85-2.06x |
| reverse vs string(rbegin, rend) | 7.5 | 14.5 | 1.97x | 1.86-2.62x |
| find_from (hit) vs find(pos) | 5.7 | 11.5 | 2.06x | 2.03-2.40x |
| find_from (miss) vs find(pos) | 4.9 | 13.4 | 2.71x | 2.10-2.90x |
| trim_suffix (hit) vs compare | 1.4 | 2.9 | 2.07x | 1.34-2.14x |
| trim_suffix (miss) vs compare | 1.2 | 2.9 | 2.42x | 2.33-2.43x |
| utf8_len vs count_if | 3.7 | 7.7 | 2.09x | 2.06-2.59x |
| sort (mystr_sort) vs std::sort | 77.2 | 161.6 | 2.10x | 1.83-2.65x |
| to_lower vs std::transform | 7.7 | 16.2 | 2.10x | 1.54-2.66x |
| cut (hit) vs find + views | 5.7 | 11.9 | 2.12x | 1.26-2.79x |
| cut (miss) vs find + views | 5.7 | 12.6 | 2.16x | 1.89-2.72x |
| substr vs substr | 6.1 | 12.8 | 2.13x | 2.03-3.01x |
| hash vs std::hash | 6.4 | 13.8 | 2.14x | 2.03-2.57x |
| push_str vs string() | 8.8 | 20.0 | 2.15x | 1.72-2.42x |
| to_base64 vs table loop | 18.1 | 41.7 | 2.31x | 2.10-2.35x |
| builder vs += | 3.2 | 8.1 | 2.40x | 1.40-5.62x |
| rfind_char (hit) vs rfind(char) | 3.1 | 7.8 | 2.50x | 2.43-2.67x |
| rfind_char (miss) vs rfind(char) | 2.4 | 10.2 | 4.17x | 3.69-4.41x |
| cmp_lex vs compare | 2.8 | 7.3 | 2.57x | 2.50-2.69x |
| split_strs intern vs unordered_set | 96.0 | 278.5 | 2.81x | 2.70-3.18x |
| builder (reserved) vs += (reserved) | 2.5 | 7.5 | 2.97x | 2.71-3.19x |
| concat vs to_string | 12.0 | 36.2 | 3.01x | 2.94-3.58x |
| cmp vs compare | 2.5 | 7.3 | 3.04x | 2.87-5.04x |
| from_base64 vs table loop | 25.3 | 79.1 | 3.15x | 2.08-3.28x |
| from_slice vs string(string_view) | 5.6 | 17.5 | 3.15x | 2.59-4.66x |
| rfind (hit) vs rfind | 4.4 | 14.3 | 3.38x | 2.57-3.96x |
| rfind (miss) vs rfind | 3.5 | 13.9 | 3.93x | 3.55-4.41x |
| find_any (hit) vs find_first_of | 3.9 | 13.4 | 3.41x | 3.36-4.10x |
| find_any (miss) vs find_first_of | 3.0 | 13.1 | 4.38x | 4.33-4.80x |
| wrap 20 vs greedy loop | 7.0 | 23.5 | 3.42x | 3.25-3.53x |
| find (hit) vs find | 4.3 | 14.8 | 3.43x | 2.84-3.61x |
| find (miss) vs find | 3.8 | 15.6 | 4.20x | 3.01-5.36x |
| fmt vs snprintf | 47.7 | 165.3 | 3.56x | 3.13-3.79x |
| contains (hit) vs contains | 4.1 | 14.6 | 3.58x | 3.43-3.61x |
| contains (miss) vs contains | 3.5 | 16.2 | 4.59x | 4.47-5.60x |
| rcut (hit) vs rfind + views | 3.5 | 12.6 | 3.58x | 3.47-3.92x |
| rcut (miss) vs rfind + views | 2.4 | 13.4 | 5.68x | 5.41-6.09x |
| eq vs == | 2.1 | 7.9 | 3.61x | 2.54-3.69x |
| rfind_any (hit) vs find_last_of | 3.2 | 11.7 | 3.72x | 3.41-4.82x |
| rfind_any (miss) vs find_last_of | 2.5 | 15.4 | 6.07x | 6.03-6.27x |
| count vs find loop | 8.3 | 30.8 | 3.75x | 3.32-4.35x |
| url_encode vs loop | 31.3 | 126.4 | 3.75x | 3.02-5.16x |
| url_decode vs loop | 21.3 | 85.5 | 3.99x | 3.82-4.17x |
| unescape_json vs switch loop | 24.9 | 107.3 | 4.16x | 3.30-5.15x |
| eq_cstr vs == const char* | 2.7 | 11.6 | 4.29x | 3.15-4.91x |
| to_i64 vs stoll | 10.6 | 47.2 | 4.45x | 2.66-4.65x |
| fmt vs std::format | 42.9 | 197.8 | 4.61x | 4.23-4.72x |
| from_hex vs table loop | 16.8 | 84.4 | 4.96x | 1.27-5.23x |
| to_u64 vs stoull | 8.6 | 45.4 | 5.28x | 4.10-5.37x |
| utf8_valid vs byte loop | 2.2 | 11.9 | 5.31x | 5.15-6.06x |
| hash cached vs std::hash | 1.0 | 5.4 | 5.34x | 5.29-8.01x |
| intern_slice vs unordered_set | 17.9 | 101.3 | 5.57x | 5.51-6.15x |
| join vs reserve+append | 4.0 | 23.6 | 5.78x | 4.61-8.59x |
| escape_json (some) vs switch loop | 25.0 | 175.4 | 6.83x | 6.46-7.28x |
| pad_left vs string(n, c) + s | 15.9 | 111.1 | 6.93x | 6.04-11.94x |
| to_double vs from_chars | 18.3 | 129.1 | 7.06x | 5.59-7.92x |
| slice_to_double vs from_chars | 18.0 | 135.7 | 7.41x | 7.05-9.86x |
| to_double vs stod | 18.2 | 156.7 | 8.22x | 6.37-9.27x |
| trim vs string_view trim | 6.5 | 59.7 | 9.08x | 7.89-10.26x |
| repeat x4 vs += loop | 14.8 | 148.7 | 10.06x | 4.79-10.85x |
| edit_distance vs vector row | 23.5 | 240.0 | 10.22x | 9.83-10.52x |
| to_hex vs table loop | 12.4 | 132.9 | 10.52x | 8.14-11.91x |
| trim_right vs string_view trim | 2.5 | 27.3 | 11.31x | 8.24-12.06x |
| trim_left vs string_view trim | 2.2 | 25.8 | 11.56x | 11.43-12.15x |
| escape_json (none) vs switch loop | 10.4 | 129.9 | 12.50x | 11.91-14.32x |
| slice_trim vs string_view trim | 4.0 | 59.6 | 15.50x | 11.85-16.49x |
