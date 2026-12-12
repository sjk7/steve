# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Build tree `build/bench-clang-release-23`: Release, `-O3
-DNDEBUG`, LTO on, C++23 only; harness and library both optimised. 50,000
calls per row, median of 5 runs within a run, **median of five whole runs**,
with the range across them; 113 rows per piece size. `--checks` passes.
Library at `cfbfb4c`, harness at `0f244bb`.

Searches are timed twice: `(hit)`, where the needle is found, and
`(miss)`, where it is not. Each hit row sits directly above its miss row,
the pair placed by the worse of the two, so the table is still worst first.
Losses (under 1x) are in bold; a **†** after a loss means some of the
five runs won, so that loss is within noise. The page opens with its
losses, largest loss first, then the full tables. The comparison with
rapidstring is on its own page, `mystr_vs_rapidstring_mac_macros.md`.

## Losses, largest first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| rcut (hit) vs rfind + views | 2.1 | 2.0 | **0.95x** | 0.91-0.95x |
| read file vs std::string | 41,045.8 | 41,168.8 | **1.00x** † | 1.00-1.01x |

One row is left under 1x and loses in every run: `rcut (hit)` at 8 B
(0.95x). `read file` is 0.9988x, shown as 1.00x: a tie. At 64 B nothing is
under 1x.

## 64-byte pieces (std::string on the heap), worst first

Nothing is under 1x at 64 B. The ties are `read file` (1.00x, bound by the
disk and the copy). The closest wins are `len` (1.17x), `intern` (1.26x)
and `trim_chars` (1.28x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 41,045.8 | 41,168.8 | **1.00x** † | 1.00-1.01x |
| write file vs std::string | 581,685.4 | 622,193.8 | 1.03x | 0.69-1.15x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.17x | 1.17-1.17x |
| trim_chars vs find_first/last_not_of | 3.7 | 4.5 | 1.22x | 1.20-1.22x |
| from_u32 vs to_string | 7.1 | 9.1 | 1.28x | 1.27-1.34x |
| slice_trim vs string_view trim | 3.5 | 4.6 | 1.31x | 1.29-1.42x |
| sort (mystr_sort) vs std::sort | 76.3 | 102.5 | 1.34x | 1.26-1.41x |
| builder (reserved) vs += (reserved) | 11.2 | 15.2 | 1.34x | 1.00-1.74x |
| trim vs string_view trim | 3.5 | 4.9 | 1.37x | 1.14-1.40x |
| builder vs += | 9.7 | 14.9 | 1.39x | 1.14-1.89x |
| intern vs std::unordered_set | 39.8 | 52.6 | 1.40x | 1.06-1.44x |
| trim_right vs string_view trim | 2.3 | 3.3 | 1.42x | 1.39-1.57x |
| wrap 20 vs greedy loop | 77.3 | 110.8 | 1.43x | 1.37-1.99x |
| fmt vs std::format | 23.3 | 34.4 | 1.47x | 1.45-1.48x |
| trim_left vs string_view trim | 1.9 | 3.0 | 1.53x | 0.83-1.60x |
| split_strs vs vector<string> | 111.8 | 177.1 | 1.59x | 1.57-1.60x |
| sort (std::sort+cmp) vs std::sort | 65.6 | 104.4 | 1.60x | 1.50-1.66x |
| from_i32 vs to_string | 6.3 | 10.6 | 1.67x | 1.62-1.70x |
| split_next vs find loop | 75.4 | 127.7 | 1.71x | 1.64-1.84x |
| sub vs string_view::substr | 0.8 | 1.4 | 1.75x | 1.75-2.75x |
| eq_cstr vs == const char* | 7.2 | 13.3 | 1.81x | 1.64-2.65x |
| from_i64 vs to_string | 7.6 | 13.5 | 1.81x | 1.76-1.86x |
| from_base64 vs table loop | 107.6 | 209.2 | 1.90x | 1.87-2.19x |
| to_u64 vs from_chars | 5.8 | 11.1 | 1.90x | 1.88-2.14x |
| slice_to_u64 vs from_chars | 6.0 | 11.1 | 1.91x | 1.76-1.96x |
| cmp_natural vs typical | 10.7 | 20.7 | 1.95x | 1.90-2.24x |
| to_double vs from_chars | 11.2 | 22.3 | 1.99x | 1.96-2.96x |
| slice_to_double vs from_chars | 11.2 | 22.3 | 1.99x | 1.99-2.32x |
| fields vs string_view loop | 37.9 | 75.7 | 2.03x | 1.92-2.12x |
| hash vs std::hash | 26.8 | 51.0 | 2.03x | 1.71-2.32x |
| slice_to_i64 vs from_chars | 6.8 | 13.7 | 2.04x | 1.73-2.11x |
| push_str vs string() | 23.2 | 47.7 | 2.06x | 1.88-2.11x |
| new vs std::string | 21.4 | 44.9 | 2.11x | 2.08-2.28x |
| to_i64 vs from_chars | 6.5 | 13.8 | 2.12x | 2.06-2.26x |
| from_slice vs string(string_view) | 2.2 | 5.6 | 2.55x | 2.43-2.64x |
| concat vs to_string | 5.4 | 14.9 | 2.75x | 2.74-2.76x |
| replace_all (shrink) vs find/append | 139.7 | 403.6 | 2.84x | 2.58-2.90x |
| fmt vs snprintf | 23.7 | 70.4 | 2.97x | 2.86-3.18x |
| to_double vs stod | 11.3 | 34.3 | 3.05x | 2.13-3.07x |
| find_not_any (hit) vs find_first_not_of | 1.4 | 7.6 | 5.43x | 4.43-5.79x |
| find_not_any (miss) vs find_first_not_of | 44.0 | 141.2 | 3.25x | 3.20-3.55x |
| cmp_nocase vs lexicographical_compare | 3.9 | 13.2 | 3.38x | 3.08-3.67x |
| utf8_len vs count_if | 6.9 | 23.6 | 3.42x | 3.19-5.80x |
| cmp vs compare | 2.2 | 8.3 | 3.61x | 3.45-5.43x |
| cmp_lex vs compare | 2.3 | 8.4 | 3.61x | 1.75-4.41x |
| eq_nocase vs std::equal | 2.9 | 10.7 | 3.69x | 2.20-4.07x |
| rfind_not_any (hit) vs find_last_not_of | 4.6 | 40.8 | 8.33x | 6.20-10.33x |
| rfind_not_any (miss) vs find_last_not_of | 41.9 | 157.0 | 3.69x | 3.60-3.75x |
| cut (hit) vs find + views | 1.9 | 8.5 | 4.72x | 4.47-7.05x |
| cut (miss) vs find + views | 2.9 | 12.2 | 3.70x | 3.24-4.52x |
| ends_with (hit) vs ends_with | 0.9 | 3.4 | 3.78x | 2.78-5.44x |
| ends_with (miss) vs ends_with | 0.9 | 3.4 | 3.78x | 2.89-5.10x |
| starts_with (hit) vs starts_with | 0.9 | 3.5 | 3.89x | 2.56-5.67x |
| starts_with (miss) vs starts_with | 0.9 | 3.6 | 4.00x | 2.67-6.00x |
| replace_all (grow) vs find/append | 19.2 | 75.2 | 3.92x | 3.26-4.18x |
| to_i64 vs stoll | 6.5 | 25.9 | 3.98x | 3.97-3.98x |
| find_char (hit) vs find(char) | 1.3 | 7.5 | 5.77x | 5.38-7.77x |
| find_char (miss) vs find(char) | 2.4 | 9.7 | 4.22x | 3.88-4.58x |
| split_strs intern vs unordered_set | 180.9 | 790.7 | 4.22x | 4.21-4.61x |
| repeat x4 vs += loop | 13.7 | 65.4 | 4.32x | 3.01-4.99x |
| to_u64 vs stoull | 5.8 | 25.7 | 4.43x | 4.40-4.76x |
| to_base64 vs table loop | 45.3 | 217.2 | 4.78x | 4.77-5.08x |
| replace_first vs find/replace | 11.7 | 60.3 | 4.86x | 3.92-6.07x |
| find_nocase (hit) vs std::search | 2.6 | 12.8 | 4.92x | 4.30-5.85x |
| find_nocase (miss) vs std::search | 18.1 | 146.4 | 8.12x | 7.96-9.09x |
| to_upper vs std::transform | 10.3 | 51.3 | 4.93x | 4.25-6.36x |
| to_lower vs std::transform | 10.4 | 51.3 | 4.93x | 4.03-6.15x |
| url_encode vs loop | 37.6 | 185.4 | 4.96x | 4.56-5.22x |
| ends_with_nocase (hit) vs std::equal | 1.2 | 6.5 | 5.25x | 4.83-5.85x |
| ends_with_nocase (miss) vs std::equal | 1.2 | 6.3 | 5.25x | 5.17-7.92x |
| find_any (hit) vs find_first_of | 1.7 | 9.0 | 5.28x | 4.94-5.41x |
| find_any (miss) vs find_first_of | 7.2 | 48.6 | 6.75x | 4.74-8.26x |
| intern_slice vs unordered_set | 9.8 | 53.0 | 5.42x | 5.06-5.52x |
| starts_with_nocase (hit) vs std::equal | 0.9 | 4.9 | 5.44x | 4.67-8.78x |
| starts_with_nocase (miss) vs std::equal | 0.9 | 5.1 | 5.67x | 5.00-6.00x |
| reverse vs string(rbegin, rend) | 7.8 | 44.0 | 5.50x | 5.13-6.13x |
| contains (hit) vs contains | 1.5 | 8.4 | 5.60x | 5.40-6.50x |
| contains (miss) vs contains | 18.7 | 476.3 | 25.75x | 24.74-27.88x |
| substr vs substr | 6.4 | 36.5 | 5.61x | 5.07-9.39x |
| find_from (hit) vs find(pos) | 1.7 | 9.5 | 5.71x | 5.00-6.94x |
| find_from (miss) vs find(pos) | 20.2 | 480.3 | 23.78x | 21.64-25.69x |
| split vs string_view split | 22.1 | 133.2 | 6.06x | 5.81-7.45x |
| find (hit) vs find | 1.6 | 9.4 | 6.13x | 5.53-6.50x |
| find (miss) vs find | 19.0 | 482.5 | 24.93x | 24.17-25.66x |
| from_hex vs table loop | 32.2 | 210.0 | 6.54x | 6.40-6.55x |
| pad_left vs string(n, c) + s | 8.2 | 54.5 | 6.57x | 5.84-15.81x |
| rcut (hit) vs rfind + views | 6.1 | 42.2 | 6.63x | 4.70-9.05x |
| rcut (miss) vs rfind + views | 5.5 | 41.7 | 7.58x | 5.61-10.29x |
| rfind_char (hit) vs rfind(char) | 5.4 | 36.4 | 6.74x | 5.72-10.94x |
| rfind_char (miss) vs rfind(char) | 4.9 | 45.0 | 8.49x | 6.71-13.37x |
| eq vs == | 1.4 | 9.5 | 6.79x | 5.57-8.00x |
| lines vs string_view loop | 25.8 | 176.5 | 6.83x | 6.63-6.93x |
| join vs reserve+append | 3.6 | 24.9 | 6.92x | 6.03-7.29x |
| trim_suffix (hit) vs compare | 0.9 | 7.4 | 7.44x | 5.29-8.78x |
| trim_suffix (miss) vs compare | 0.9 | 7.3 | 8.11x | 7.33-12.50x |
| rfind_any (hit) vs find_last_of | 7.4 | 55.5 | 7.50x | 6.62-9.85x |
| rfind_any (miss) vs find_last_of | 7.2 | 74.3 | 10.32x | 7.20-10.64x |
| trim_prefix (hit) vs compare | 0.9 | 7.0 | 7.78x | 7.11-8.40x |
| trim_prefix (miss) vs compare | 0.9 | 7.6 | 8.44x | 7.44-9.11x |
| rfind (hit) vs rfind | 5.6 | 47.9 | 8.55x | 5.25-10.83x |
| rfind (miss) vs rfind | 5.4 | 53.0 | 9.89x | 8.59-10.50x |
| escape_json (some) vs switch loop | 19.3 | 206.5 | 10.73x | 10.47-11.04x |
| replace_char vs std::replace | 5.6 | 72.0 | 13.09x | 10.00-17.04x |
| url_decode vs loop | 12.0 | 167.0 | 13.71x | 13.54-14.27x |
| escape_json (none) vs switch loop | 13.8 | 195.0 | 14.10x | 14.01-14.70x |
| unescape_json vs switch loop | 12.2 | 172.8 | 14.16x | 13.72-14.68x |
| hash cached vs std::hash | 0.9 | 12.9 | 14.67x | 12.67-16.67x |
| utf8_valid vs byte loop | 2.4 | 35.3 | 14.71x | 12.17-23.38x |
| count vs find loop | 31.7 | 564.6 | 17.27x | 17.06-18.60x |
| to_hex vs table loop | 16.5 | 308.5 | 18.55x | 17.25-18.96x |
| glob (hit) vs fnmatch | 15.4 | 932.7 | 60.57x | 59.41-65.53x |
| glob (miss) vs fnmatch | 7.4 | 640.6 | 87.67x | 86.47-87.85x |
| edit_distance vs vector row | 43.7 | 5,890.4 | 135.07x | 127.29-138.77x |

## 8-byte pieces (std::string in its SSO buffer), worst first

Nothing loses at 8 B any more. `cut` is 1.37x (hit) and 1.50x (miss) and
`rcut (miss)` 1.50x, against 0.75-0.96x before a one-byte separator took
`find_byte` directly instead of going through `find_in`'s out-of-line
dispatch. `rcut (hit)` (0.95x) and `replace_first` (1.56x) are the closest
to a tie and a win respectively; `replace_first` was 0.97x before
`small_len`.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| rcut (hit) vs rfind + views | 2.1 | 2.0 | **0.95x** | 0.91-0.95x |
| rcut (miss) vs rfind + views | 1.6 | 2.4 | 1.50x | 1.50-1.56x |
| new vs std::string | 1.9 | 1.9 | 1.00x | 1.00-1.00x |
| read file vs std::string | 41,118.8 | 41,491.7 | 1.00x | 1.00-1.01x |
| write file vs std::string | 668,825.0 | 712,343.8 | 1.04x | 0.87-1.15x |
| hash vs std::hash | 2.7 | 2.8 | 1.04x | 1.04-1.04x |
| split_strs vs vector<string> | 21.1 | 22.1 | 1.05x | 1.04-1.06x |
| rfind_char (hit) vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.05-1.06x |
| rfind_char (miss) vs rfind(char) | 1.7 | 2.4 | 1.48x | 1.41-1.50x |
| find_not_any (hit) vs find_first_not_of | 1.5 | 1.6 | 1.07x | 1.07-1.07x |
| find_not_any (miss) vs find_first_not_of | 5.8 | 20.1 | 3.45x | 3.24-3.47x |
| ends_with_nocase (hit) vs std::equal | 1.1 | 1.2 | 1.09x | 1.00-1.18x |
| ends_with_nocase (miss) vs std::equal | 1.1 | 1.2 | 1.09x | 1.09-1.18x |
| to_lower vs std::transform | 4.1 | 4.6 | 1.12x | 1.10-1.17x |
| cmp_natural vs typical | 10.4 | 11.8 | 1.13x | 1.10-1.14x |
| to_upper vs std::transform | 4.1 | 4.7 | 1.14x | 1.10-1.15x |
| starts_with_nocase (hit) vs std::equal | 0.7 | 0.8 | 1.14x | 1.14-1.14x |
| starts_with_nocase (miss) vs std::equal | 0.7 | 0.8 | 1.14x | 1.14-1.14x |
| sort (mystr_sort) vs std::sort | 43.6 | 50.2 | 1.15x | 1.12-1.17x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.17x | 1.00-1.17x |
| ends_with (hit) vs ends_with | 0.6 | 0.7 | 1.17x | 1.00-1.17x |
| ends_with (miss) vs ends_with | 0.6 | 0.7 | 1.17x | 1.00-1.17x |
| lines vs string_view loop | 6.3 | 7.4 | 1.17x | 1.16-1.30x |
| cmp_nocase vs lexicographical_compare | 3.9 | 4.6 | 1.18x | 1.15-1.20x |
| starts_with (hit) vs starts_with | 0.5 | 0.6 | 1.20x | 1.14-1.40x |
| starts_with (miss) vs starts_with | 0.5 | 0.6 | 1.20x | 1.14-1.40x |
| trim_chars vs find_first/last_not_of | 3.7 | 4.5 | 1.22x | 1.22-1.25x |
| reverse vs string(rbegin, rend) | 4.3 | 5.2 | 1.24x | 1.17-1.25x |
| split_next vs find loop | 5.4 | 6.7 | 1.24x | 1.22-1.28x |
| eq_nocase vs std::equal | 2.9 | 3.7 | 1.24x | 1.15-1.34x |
| fields vs string_view loop | 7.1 | 9.0 | 1.27x | 1.14-1.29x |
| split vs string_view split | 5.8 | 7.3 | 1.28x | 1.22-1.31x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.29x | 1.28-1.29x |
| from_u32 vs to_string | 7.1 | 9.1 | 1.30x | 1.28-1.32x |
| utf8_len vs count_if | 1.7 | 2.3 | 1.33x | 1.29-1.35x |
| trim vs string_view trim | 3.6 | 4.7 | 1.34x | 1.31-1.39x |
| cut (hit) vs find + views | 1.9 | 2.7 | 1.37x | 1.35-1.42x |
| cut (miss) vs find + views | 1.6 | 2.4 | 1.50x | 1.50-2.06x |
| rfind_not_any (hit) vs find_last_not_of | 1.3 | 1.7 | 1.38x | 1.31-1.42x |
| rfind_not_any (miss) vs find_last_not_of | 5.8 | 20.4 | 3.52x | 3.46-3.58x |
| find_from (hit) vs find(pos) | 2.3 | 3.2 | 1.39x | 1.38-1.40x |
| find_from (miss) vs find(pos) | 2.2 | 3.3 | 1.50x | 1.45-1.55x |
| from_base64 vs table loop | 16.8 | 23.7 | 1.40x | 1.36-1.50x |
| trim_right vs string_view trim | 2.2 | 3.1 | 1.41x | 1.35-1.41x |
| fmt vs std::format | 22.4 | 32.8 | 1.45x | 1.42-1.49x |
| replace_char vs std::replace | 4.4 | 6.3 | 1.47x | 1.43-1.52x |
| utf8_valid vs byte loop | 2.5 | 3.8 | 1.52x | 1.44-1.56x |
| intern vs std::unordered_set | 16.5 | 25.0 | 1.52x | 1.49-1.57x |
| find_any (hit) vs find_first_of | 1.9 | 2.9 | 1.53x | 1.50-1.53x |
| find_any (miss) vs find_first_of | 1.4 | 4.5 | 3.07x | 3.07-3.21x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.53x | 1.53-1.53x |
| sort (std::sort+cmp) vs std::sort | 32.9 | 50.4 | 1.53x | 1.53-1.57x |
| find_nocase (hit) vs std::search | 4.1 | 6.3 | 1.54x | 1.50-1.54x |
| find_nocase (miss) vs std::search | 6.3 | 10.3 | 1.63x | 1.62-1.63x |
| replace_first vs find/replace | 10.8 | 17.2 | 1.56x | 1.02-1.62x |
| find_char (hit) vs find(char) | 1.4 | 2.2 | 1.57x | 1.57-1.64x |
| find_char (miss) vs find(char) | 1.1 | 2.1 | 1.91x | 1.91-2.00x |
| contains (hit) vs contains | 1.7 | 2.6 | 1.59x | 1.53-1.62x |
| contains (miss) vs contains | 1.4 | 3.1 | 2.07x | 2.00-2.21x |
| replace_all (shrink) vs find/append | 19.7 | 31.9 | 1.61x | 1.58-1.64x |
| trim_prefix (hit) vs compare | 0.8 | 1.3 | 1.62x | 1.62-1.62x |
| trim_prefix (miss) vs compare | 0.8 | 1.3 | 1.62x | 1.62-1.62x |
| push_str vs string() | 3.4 | 5.6 | 1.65x | 1.59-1.73x |
| from_i32 vs to_string | 6.3 | 10.5 | 1.66x | 1.62-1.70x |
| rfind (hit) vs rfind | 1.5 | 2.6 | 1.73x | 1.67-1.79x |
| rfind (miss) vs rfind | 1.3 | 2.9 | 2.12x | 2.08-2.38x |
| rfind_any (hit) vs find_last_of | 1.5 | 2.6 | 1.73x | 1.62-1.73x |
| rfind_any (miss) vs find_last_of | 1.3 | 4.3 | 3.31x | 3.31-4.46x |
| trim_suffix (hit) vs compare | 0.8 | 1.4 | 1.75x | 1.75-1.75x |
| trim_suffix (miss) vs compare | 0.8 | 1.4 | 1.75x | 1.75-1.88x |
| eq vs == | 1.4 | 2.5 | 1.79x | 1.79-1.92x |
| find (hit) vs find | 1.8 | 3.3 | 1.88x | 1.78-1.94x |
| find (miss) vs find | 1.6 | 3.1 | 1.81x | 1.72-1.94x |
| from_i64 vs to_string | 7.5 | 13.7 | 1.83x | 1.78-2.04x |
| cmp_lex vs compare | 1.4 | 2.5 | 1.86x | 1.71-1.92x |
| pad_left vs string(n, c) + s | 5.5 | 10.2 | 1.87x | 1.69-1.94x |
| to_u64 vs from_chars | 5.9 | 11.1 | 1.88x | 1.86-1.91x |
| slice_to_u64 vs from_chars | 5.9 | 11.1 | 1.89x | 1.83-1.91x |
| cmp vs compare | 1.3 | 2.5 | 1.92x | 1.85-1.92x |
| to_double vs from_chars | 11.4 | 22.2 | 1.95x | 1.93-1.98x |
| slice_to_double vs from_chars | 11.3 | 22.2 | 1.98x | 1.95-1.99x |
| replace_all (grow) vs find/append | 16.0 | 32.0 | 2.00x | 1.99-2.02x |
| slice_to_i64 vs from_chars | 6.5 | 13.7 | 2.09x | 1.90-2.11x |
| to_i64 vs from_chars | 6.5 | 13.7 | 2.11x | 2.06-2.12x |
| substr vs substr | 2.2 | 5.2 | 2.32x | 2.26-2.36x |
| builder vs += | 1.3 | 3.2 | 2.46x | 2.43-2.62x |
| builder (reserved) vs += (reserved) | 1.3 | 3.2 | 2.46x | 2.43-2.46x |
| url_decode vs loop | 9.0 | 23.4 | 2.52x | 2.42-3.08x |
| from_slice vs string(string_view) | 2.2 | 5.6 | 2.59x | 2.55-2.71x |
| url_encode vs loop | 14.5 | 40.0 | 2.72x | 2.53-2.77x |
| concat vs to_string | 5.5 | 15.0 | 2.72x | 2.68-2.82x |
| fmt vs snprintf | 22.2 | 67.7 | 3.00x | 2.93-3.18x |
| to_double vs stod | 11.2 | 34.4 | 3.07x | 3.06-3.11x |
| hash cached vs std::hash | 0.6 | 1.9 | 3.17x | 2.71-3.17x |
| eq_cstr vs == const char* | 1.4 | 4.8 | 3.29x | 3.25-3.43x |
| escape_json (some) vs switch loop | 10.4 | 37.3 | 3.45x | 3.04-3.71x |
| split_strs intern vs unordered_set | 38.3 | 134.6 | 3.53x | 2.75-3.63x |
| count vs find loop | 5.2 | 19.0 | 3.65x | 3.38-3.67x |
| from_hex vs table loop | 6.9 | 25.7 | 3.68x | 3.64-3.72x |
| repeat x4 vs += loop | 9.0 | 35.3 | 3.93x | 3.83-3.97x |
| to_i64 vs stoll | 6.5 | 25.9 | 3.98x | 3.88-4.02x |
| wrap 20 vs greedy loop | 3.1 | 12.2 | 4.07x | 3.70-4.16x |
| escape_json (none) vs switch loop | 4.8 | 19.8 | 4.12x | 3.96-4.17x |
| sub vs string_view::substr | 0.3 | 1.3 | 4.33x | 4.33-4.67x |
| to_u64 vs stoull | 5.8 | 25.5 | 4.40x | 4.32-4.41x |
| unescape_json vs switch loop | 8.4 | 38.6 | 4.56x | 4.51-4.61x |
| glob (hit) vs fnmatch | 18.5 | 86.5 | 4.68x | 4.59-4.89x |
| glob (miss) vs fnmatch | 7.4 | 88.7 | 12.15x | 11.91-12.64x |
| to_base64 vs table loop | 8.6 | 41.5 | 4.71x | 4.36-4.83x |
| join vs reserve+append | 1.6 | 7.9 | 5.06x | 4.88-5.27x |
| intern_slice vs unordered_set | 9.7 | 52.7 | 5.43x | 5.10-5.51x |
| to_hex vs table loop | 7.5 | 47.8 | 6.36x | 5.36-6.49x |
| edit_distance vs vector row | 15.3 | 116.1 | 7.53x | 7.49-8.12x |

## Notes

- `cut`/`rcut` with a one-byte separator no longer call `find_in` (the
  compiler left it out of line): they take `find_byte`/`rfind_byte`
  directly, and read `sep[1]` rather than call `strlen`.
- `parse_digits19` validates and accumulates in one pass, which moved
  `to_i64` from 1.83x to 2.11x at 8 B and `to_u64` from 1.51x to 1.88x.
- `small_len` counts a short separator, replacement or glob pattern
  without calling `strlen`: `replace_first` went from 0.97x to 1.56x.
- The trim rows read the `std::string` directly (the harness no longer goes
  through its C string): 1.13-1.53x at 8 B, 1.41-2.45x at 64 B.
- `len` reads the first 1,024 strings over and over on both sides, so the
  row times the length read: one load per call on each side.
- The harness reads mystr string i from an array of pointers kept in an
  arena; walking the arena with `mystr_next` put a 5 ns floor under every
  row, because each step waits for the last string's length to load.
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang, C++23 only.
- Raw output: five runs of
  `build/bench-clang-release-23/bindings/cpp/mystr_bench_test`
  (`build/clang-bench-run.txt`).
