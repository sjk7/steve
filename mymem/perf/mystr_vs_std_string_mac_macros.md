# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Build tree `build/bench-clang-release-23`: Release, `-O3
-DNDEBUG`, LTO on, C++23 only; harness and library both optimised. 50,000
calls per row, median of 5 runs within a run, **median of five whole runs**,
with the range across them; 113 rows per piece size. `--checks` passes.
Library at `48b3afc`, harness at `a5a87f9`.

Searches are timed twice: `(hit)`, where the needle is found, and
`(miss)`, where it is not. Each hit row sits directly above its miss row,
the pair placed by the worse of the two, so the table is still worst first.
Losses (under 1x) are in bold; a **†** after a loss means some of the five
runs won, so that loss is within noise. The page opens with its losses,
largest loss first, then the full tables. The comparison with rapidstring
is on its own page, `mystr_vs_rapidstring_mac_macros.md`.

## Losses, largest first

| pieces | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | cut (miss) vs find + views | 3.2 | 2.4 | **0.75x** | 0.73-0.78x |
| 8 B | rcut (hit) vs rfind + views | 2.1 | 2.0 | **0.95x** † | 0.91-1.00x |
| 8 B | cut (hit) vs find + views | 2.8 | 2.7 | **0.96x** † | 0.82-1.00x |
| 8 B | replace_first vs find/replace | 12.5 | 12.1 | **0.97x** † | 0.91-1.41x |
| 8 B | write file vs std::string | 488,527.0 | 490,156.2 | **0.98x** † | 0.92-1.01x |

Every loss is at 8 bytes; at 64 bytes nothing is under 1x. `cut (miss)`
is the one clear loss (0.75x); `rcut (hit)` (0.95x), `cut (hit)` (0.96x),
`replace_first` (0.97x) and `write file` (0.98x) have ranges that reach
1.00x or above, so they are ties in practice.

## 64-byte pieces (std::string on the heap), worst first

Nothing is under 1x at 64 B. The ties are `read file`/`write file`
(1.00x, bound by the disk and the copy, the same on both sides). The
closest wins are `len` (1.17x), `intern` (1.26x), `trim_chars` (1.28x)
and `from_u32` (1.29x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 42,191.7 | 42,006.2 | 1.00x | 1.00-1.01x |
| write file vs std::string | 491,956.2 | 481,093.8 | 1.00x | 0.97-1.01x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.17x | 1.17-1.17x |
| intern vs std::unordered_set | 47.7 | 59.1 | 1.26x | 0.91-1.42x |
| trim_chars vs find_first/last_not_of | 3.9 | 4.9 | 1.28x | 1.20-1.29x |
| from_u32 vs to_string | 7.2 | 9.3 | 1.29x | 1.29-1.31x |
| slice_trim vs string_view trim | 3.6 | 4.9 | 1.36x | 1.28-1.44x |
| wrap 20 vs greedy loop | 78.9 | 110.0 | 1.38x | 1.33-1.44x |
| eq_cstr vs == const char* | 8.7 | 12.2 | 1.40x | 1.14-1.81x |
| trim vs string_view trim | 3.6 | 5.3 | 1.41x | 1.39-1.50x |
| fmt vs std::format | 23.1 | 32.8 | 1.42x | 1.42-1.48x |
| sort (mystr_sort) vs std::sort | 77.5 | 113.9 | 1.45x | 1.31-1.64x |
| builder vs += | 12.5 | 17.0 | 1.46x | 1.12-1.61x |
| to_u64 vs from_chars | 7.4 | 11.3 | 1.51x | 1.51-1.54x |
| builder (reserved) vs += (reserved) | 10.1 | 16.3 | 1.54x | 1.20-1.75x |
| split_strs vs vector<string> | 115.8 | 177.9 | 1.58x | 1.49-1.60x |
| from_i32 vs to_string | 6.4 | 10.3 | 1.61x | 1.58-1.61x |
| slice_to_u64 vs from_chars | 6.6 | 11.3 | 1.70x | 1.70-1.97x |
| split_next vs find loop | 76.4 | 138.1 | 1.72x | 1.66-1.84x |
| sort (std::sort+cmp) vs std::sort | 66.0 | 114.3 | 1.73x | 1.57-1.88x |
| sub vs string_view::substr | 0.8 | 1.4 | 1.75x | 1.67-1.88x |
| cmp_natural vs typical | 10.8 | 19.9 | 1.79x | 1.54-3.28x |
| from_i64 vs to_string | 7.6 | 13.7 | 1.80x | 1.76-1.83x |
| slice_to_i64 vs from_chars | 7.7 | 13.9 | 1.81x | 1.77-1.84x |
| to_i64 vs from_chars | 7.6 | 13.9 | 1.83x | 1.80-1.83x |
| trim_right vs string_view trim | 2.3 | 4.7 | 1.88x | 1.43-4.00x |
| from_base64 vs table loop | 111.2 | 211.1 | 1.90x | 1.80-2.09x |
| slice_to_double vs from_chars | 11.4 | 22.7 | 1.98x | 1.94-1.99x |
| to_double vs from_chars | 11.4 | 22.8 | 1.98x | 1.76-2.00x |
| fields vs string_view loop | 39.4 | 79.8 | 2.02x | 1.93-2.04x |
| push_str vs string() | 23.9 | 53.5 | 2.24x | 1.94-2.51x |
| cut (hit) vs find + views | 2.7 | 9.2 | 3.41x | 2.88-4.29x |
| cut (miss) vs find + views | 4.4 | 10.1 | 2.30x | 1.81-4.16x |
| hash vs std::hash | 28.4 | 64.0 | 2.31x | 1.98-2.85x |
| new vs std::string | 22.2 | 54.8 | 2.43x | 2.04-3.21x |
| trim_left vs string_view trim | 1.9 | 4.9 | 2.45x | 1.58-3.18x |
| from_slice vs string(string_view) | 2.2 | 5.7 | 2.59x | 2.55-2.90x |
| replace_all (shrink) vs find/append | 153.9 | 412.9 | 2.67x | 2.63-2.76x |
| concat vs to_string | 5.5 | 15.0 | 2.73x | 2.71-2.76x |
| to_double vs stod | 11.3 | 34.9 | 3.08x | 3.06-3.10x |
| fmt vs snprintf | 23.0 | 71.2 | 3.08x | 3.03-3.30x |
| find_not_any (hit) vs find_first_not_of | 1.4 | 7.9 | 5.64x | 4.07-8.71x |
| find_not_any (miss) vs find_first_not_of | 45.9 | 149.6 | 3.21x | 2.95-3.45x |
| cmp_lex vs compare | 2.3 | 7.8 | 3.22x | 3.03-3.96x |
| rfind_not_any (hit) vs find_last_not_of | 4.7 | 40.1 | 8.53x | 5.13-15.43x |
| rfind_not_any (miss) vs find_last_not_of | 50.9 | 168.2 | 3.25x | 3.07-3.46x |
| to_i64 vs stoll | 7.6 | 26.3 | 3.45x | 3.32-3.46x |
| to_u64 vs stoull | 7.4 | 26.0 | 3.50x | 3.46-3.51x |
| cmp vs compare | 2.3 | 8.2 | 3.57x | 3.43-3.70x |
| replace_all (grow) vs find/append | 21.7 | 80.5 | 3.68x | 3.06-4.29x |
| cmp_nocase vs lexicographical_compare | 3.9 | 14.9 | 3.82x | 2.72-5.70x |
| utf8_len vs count_if | 7.0 | 27.6 | 3.83x | 3.00-6.93x |
| split_strs intern vs unordered_set | 184.7 | 781.7 | 4.22x | 4.11-4.32x |
| starts_with (hit) vs starts_with | 0.9 | 4.4 | 4.89x | 3.11-5.33x |
| starts_with (miss) vs starts_with | 0.9 | 4.0 | 4.44x | 3.11-5.11x |
| eq_nocase vs std::equal | 2.9 | 13.0 | 4.48x | 3.24-5.72x |
| find_char (hit) vs find(char) | 1.3 | 7.8 | 6.00x | 4.92-7.19x |
| find_char (miss) vs find(char) | 2.3 | 10.4 | 4.52x | 3.92-7.35x |
| ends_with (hit) vs ends_with | 0.9 | 4.2 | 4.67x | 3.11-5.33x |
| ends_with (miss) vs ends_with | 0.9 | 4.1 | 4.56x | 3.11-4.67x |
| url_encode vs loop | 38.8 | 182.5 | 4.64x | 4.63-5.10x |
| replace_first vs find/replace | 14.5 | 69.1 | 4.77x | 3.32-6.17x |
| find_any (hit) vs find_first_of | 1.8 | 8.6 | 4.78x | 4.06-6.78x |
| find_any (miss) vs find_first_of | 7.2 | 56.6 | 7.86x | 5.06-9.99x |
| find_nocase (hit) vs std::search | 2.7 | 13.0 | 4.81x | 4.11-8.79x |
| find_nocase (miss) vs std::search | 18.4 | 126.6 | 6.92x | 6.86-7.46x |
| to_base64 vs table loop | 47.5 | 231.1 | 4.95x | 4.73-6.72x |
| repeat x4 vs += loop | 13.7 | 73.8 | 5.31x | 4.39-6.19x |
| ends_with_nocase (hit) vs std::equal | 1.2 | 6.4 | 5.33x | 4.00-8.23x |
| ends_with_nocase (miss) vs std::equal | 1.3 | 7.0 | 5.83x | 3.05-8.31x |
| reverse vs string(rbegin, rend) | 7.7 | 42.6 | 5.53x | 5.00-6.20x |
| intern_slice vs unordered_set | 9.5 | 53.7 | 5.64x | 5.02-5.65x |
| split vs string_view split | 22.7 | 132.9 | 5.67x | 5.38-6.50x |
| starts_with_nocase (hit) vs std::equal | 0.9 | 5.2 | 5.78x | 4.33-7.11x |
| starts_with_nocase (miss) vs std::equal | 0.9 | 5.2 | 5.78x | 4.00-7.78x |
| eq vs == | 1.4 | 8.2 | 5.79x | 5.73-6.00x |
| contains (hit) vs contains | 1.5 | 8.7 | 5.80x | 4.62-9.00x |
| contains (miss) vs contains | 18.8 | 488.6 | 25.99x | 25.37-26.13x |
| find_from (hit) vs find(pos) | 1.7 | 9.9 | 5.82x | 5.06-6.59x |
| find_from (miss) vs find(pos) | 20.6 | 492.0 | 23.98x | 22.58-24.03x |
| find (hit) vs find | 1.6 | 9.1 | 5.87x | 5.24-7.56x |
| find (miss) vs find | 19.3 | 489.3 | 25.26x | 24.09-25.80x |
| substr vs substr | 6.8 | 43.2 | 6.01x | 4.71-7.62x |
| from_hex vs table loop | 32.6 | 215.0 | 6.60x | 6.58-6.92x |
| to_upper vs std::transform | 10.5 | 69.1 | 6.64x | 4.11-7.69x |
| to_lower vs std::transform | 10.5 | 70.0 | 6.65x | 4.29-8.11x |
| join vs reserve+append | 3.7 | 25.0 | 6.89x | 6.61-7.08x |
| lines vs string_view loop | 25.8 | 182.7 | 7.01x | 6.97-7.52x |
| pad_left vs string(n, c) + s | 8.4 | 60.9 | 7.34x | 6.29-7.93x |
| rfind (hit) vs rfind | 5.6 | 42.1 | 7.52x | 5.00-11.71x |
| rfind (miss) vs rfind | 5.3 | 46.9 | 8.85x | 6.75-14.22x |
| rfind_any (hit) vs find_last_of | 7.5 | 59.4 | 7.92x | 4.45-9.56x |
| rfind_any (miss) vs find_last_of | 7.4 | 61.9 | 8.60x | 5.30-13.01x |
| trim_suffix (hit) vs compare | 1.0 | 8.8 | 8.80x | 7.11-11.70x |
| trim_suffix (miss) vs compare | 0.9 | 9.3 | 9.40x | 6.67-14.90x |
| trim_prefix (hit) vs compare | 0.9 | 10.2 | 11.33x | 6.78-11.56x |
| trim_prefix (miss) vs compare | 0.9 | 9.2 | 9.20x | 6.78-11.89x |
| rfind_char (hit) vs rfind(char) | 5.4 | 53.1 | 10.02x | 4.48-12.30x |
| rfind_char (miss) vs rfind(char) | 5.0 | 53.4 | 10.68x | 6.22-15.80x |
| rcut (hit) vs rfind + views | 6.4 | 65.2 | 10.19x | 3.90-11.29x |
| rcut (miss) vs rfind + views | 5.7 | 66.0 | 11.58x | 6.82-13.37x |
| escape_json (some) vs switch loop | 19.6 | 212.5 | 10.79x | 4.63-10.94x |
| hash cached vs std::hash | 0.9 | 12.1 | 13.44x | 12.67-16.67x |
| url_decode vs loop | 12.3 | 169.5 | 13.77x | 13.46-14.34x |
| unescape_json vs switch loop | 12.4 | 179.1 | 14.47x | 14.10-15.51x |
| escape_json (none) vs switch loop | 14.2 | 203.5 | 14.54x | 14.08-14.97x |
| utf8_valid vs byte loop | 2.5 | 39.1 | 15.64x | 13.44-27.65x |
| count vs find loop | 32.3 | 553.7 | 17.17x | 17.09-17.41x |
| replace_char vs std::replace | 5.7 | 101.9 | 17.88x | 10.82-18.60x |
| to_hex vs table loop | 16.6 | 317.3 | 19.12x | 18.75-20.04x |
| glob (hit) vs fnmatch | 15.3 | 959.4 | 62.22x | 61.32-62.86x |
| glob (miss) vs fnmatch | 6.8 | 666.4 | 96.74x | 83.30-112.22x |
| edit_distance vs vector row | 42.8 | 6,111.0 | 143.11x | 141.63-144.47x |

## 8-byte pieces (std::string in its SSO buffer), worst first

One row loses clearly at 8 B: `cut (miss)` (0.75x), against an inlined
`find` plus `substr` views; `cut (hit)` (0.96x) and `rcut (hit)` (0.95x)
are ties with one run winning. At 64 B the same rows win 2.30x, 3.41x and
10.19x. The closest wins are `ends_with` (1.00x, a tie), `split` (1.01x),
`split_strs` (1.04x), `new` (1.05x) and `lines` (1.06x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| cut (hit) vs find + views | 2.8 | 2.7 | **0.96x** † | 0.82-1.00x |
| cut (miss) vs find + views | 3.2 | 2.4 | **0.75x** | 0.73-0.78x |
| rcut (hit) vs rfind + views | 2.1 | 2.0 | **0.95x** † | 0.91-1.00x |
| rcut (miss) vs rfind + views | 1.6 | 2.4 | 1.50x | 1.50-1.56x |
| replace_first vs find/replace | 12.5 | 12.1 | **0.97x** † | 0.91-1.41x |
| write file vs std::string | 488,527.0 | 490,156.2 | **0.98x** † | 0.92-1.01x |
| ends_with (hit) vs ends_with | 0.7 | 0.7 | 1.00x | 1.00-1.00x |
| ends_with (miss) vs ends_with | 0.7 | 0.7 | 1.00x | 1.00-1.00x |
| read file vs std::string | 41,860.4 | 41,931.2 | 1.00x | 1.00-1.00x |
| split vs string_view split | 7.5 | 7.4 | 1.01x | 0.99-1.04x |
| split_strs vs vector<string> | 21.3 | 22.2 | 1.04x | 1.04-1.19x |
| new vs std::string | 1.9 | 2.0 | 1.05x | 1.05-2.52x |
| lines vs string_view loop | 7.1 | 7.5 | 1.06x | 1.01-1.08x |
| hash vs std::hash | 2.7 | 2.9 | 1.07x | 1.04-1.11x |
| to_lower vs std::transform | 4.2 | 4.7 | 1.12x | 1.10-1.12x |
| to_upper vs std::transform | 4.2 | 4.7 | 1.12x | 1.10-1.14x |
| cmp_natural vs typical | 10.6 | 12.0 | 1.13x | 1.13-1.14x |
| find_not_any (hit) vs find_first_not_of | 1.5 | 1.7 | 1.13x | 1.07-1.13x |
| find_not_any (miss) vs find_first_not_of | 5.9 | 20.4 | 3.46x | 2.40-3.54x |
| starts_with_nocase (hit) vs std::equal | 0.7 | 0.8 | 1.14x | 1.14-1.14x |
| starts_with_nocase (miss) vs std::equal | 0.7 | 0.8 | 1.14x | 1.14-1.14x |
| fields vs string_view loop | 7.9 | 9.1 | 1.15x | 1.12-1.19x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.17x | 1.00-1.17x |
| sort (mystr_sort) vs std::sort | 43.4 | 51.0 | 1.18x | 1.17-1.20x |
| cmp_nocase vs lexicographical_compare | 3.9 | 4.6 | 1.18x | 1.15-1.21x |
| ends_with_nocase (hit) vs std::equal | 1.1 | 1.3 | 1.18x | 1.08-1.18x |
| ends_with_nocase (miss) vs std::equal | 1.1 | 1.3 | 1.18x | 1.08-1.18x |
| starts_with (hit) vs starts_with | 0.5 | 0.7 | 1.20x | 1.17-1.40x |
| starts_with (miss) vs starts_with | 0.5 | 0.6 | 1.20x | 1.20-1.40x |
| trim_chars vs find_first/last_not_of | 3.7 | 4.6 | 1.22x | 1.21-1.30x |
| reverse vs string(rbegin, rend) | 4.3 | 5.3 | 1.23x | 1.08-1.26x |
| split_next vs find loop | 5.5 | 6.8 | 1.24x | 1.13-1.24x |
| rfind_char (hit) vs rfind(char) | 1.6 | 2.0 | 1.25x | 1.18-1.25x |
| rfind_char (miss) vs rfind(char) | 1.6 | 2.4 | 1.50x | 1.47-1.50x |
| slice_trim vs string_view trim | 3.7 | 4.5 | 1.25x | 1.07-1.27x |
| eq_nocase vs std::equal | 2.9 | 3.7 | 1.28x | 1.26-1.28x |
| from_u32 vs to_string | 7.2 | 9.3 | 1.29x | 1.27-1.31x |
| trim_right vs string_view trim | 2.3 | 3.1 | 1.35x | 1.33-1.39x |
| utf8_len vs count_if | 1.7 | 2.3 | 1.35x | 1.35-1.35x |
| trim vs string_view trim | 3.6 | 4.9 | 1.36x | 1.35-1.36x |
| find_nocase (hit) vs std::search | 4.2 | 6.5 | 1.52x | 1.51-1.59x |
| find_nocase (miss) vs std::search | 6.0 | 8.3 | 1.38x | 1.38-1.43x |
| from_base64 vs table loop | 17.0 | 24.1 | 1.41x | 1.39-1.42x |
| find_from (hit) vs find(pos) | 2.4 | 3.4 | 1.42x | 1.39-1.43x |
| find_from (miss) vs find(pos) | 2.2 | 3.4 | 1.55x | 1.50-1.62x |
| rfind_not_any (hit) vs find_last_not_of | 1.2 | 1.7 | 1.42x | 1.31-1.50x |
| rfind_not_any (miss) vs find_last_not_of | 5.9 | 20.8 | 3.51x | 3.47-3.69x |
| replace_char vs std::replace | 4.4 | 6.5 | 1.48x | 1.43-1.50x |
| fmt vs std::format | 22.2 | 32.8 | 1.48x | 1.44-1.49x |
| sort (std::sort+cmp) vs std::sort | 34.0 | 50.9 | 1.50x | 1.49-1.51x |
| utf8_valid vs byte loop | 2.6 | 3.9 | 1.50x | 1.21-1.54x |
| to_u64 vs from_chars | 7.4 | 11.2 | 1.51x | 1.45-1.53x |
| replace_all (shrink) vs find/append | 21.4 | 32.5 | 1.52x | 1.50-1.52x |
| find_any (hit) vs find_first_of | 1.9 | 2.9 | 1.53x | 1.53-1.58x |
| find_any (miss) vs find_first_of | 1.4 | 4.4 | 3.14x | 3.07-3.21x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.53x | 1.43-1.53x |
| contains (hit) vs contains | 1.7 | 2.6 | 1.53x | 1.50-1.53x |
| contains (miss) vs contains | 1.5 | 2.9 | 2.07x | 1.38-2.14x |
| intern vs std::unordered_set | 16.3 | 25.7 | 1.56x | 1.48-1.59x |
| from_i32 vs to_string | 6.4 | 10.3 | 1.61x | 1.57-1.62x |
| trim_prefix (hit) vs compare | 0.8 | 1.3 | 1.62x | 1.62-1.62x |
| trim_prefix (miss) vs compare | 0.8 | 1.3 | 1.62x | 1.62-1.62x |
| find_char (hit) vs find(char) | 1.4 | 2.3 | 1.64x | 1.57-2.00x |
| find_char (miss) vs find(char) | 1.1 | 2.1 | 1.91x | 1.91-2.00x |
| find (hit) vs find | 1.8 | 3.0 | 1.67x | 1.67-1.76x |
| find (miss) vs find | 1.6 | 3.1 | 1.94x | 1.82-1.94x |
| push_str vs string() | 3.4 | 5.7 | 1.68x | 1.62-1.74x |
| rfind_any (hit) vs find_last_of | 1.6 | 2.7 | 1.69x | 1.62-1.69x |
| rfind_any (miss) vs find_last_of | 1.3 | 4.4 | 3.38x | 3.14-3.38x |
| slice_to_u64 vs from_chars | 6.5 | 11.3 | 1.72x | 1.71-1.74x |
| rfind (hit) vs rfind | 1.5 | 2.6 | 1.73x | 1.69-1.80x |
| rfind (miss) vs rfind | 1.3 | 2.9 | 2.23x | 2.08-2.31x |
| trim_suffix (hit) vs compare | 0.8 | 1.4 | 1.75x | 1.75-1.75x |
| trim_suffix (miss) vs compare | 0.8 | 1.4 | 1.75x | 1.75-1.88x |
| cmp_lex vs compare | 1.4 | 2.5 | 1.79x | 1.79-1.86x |
| slice_to_i64 vs from_chars | 7.6 | 13.8 | 1.82x | 1.81-1.87x |
| to_i64 vs from_chars | 7.6 | 13.9 | 1.83x | 1.82-1.87x |
| from_i64 vs to_string | 7.5 | 14.2 | 1.84x | 1.81-1.93x |
| pad_left vs string(n, c) + s | 5.5 | 10.3 | 1.85x | 1.39-2.15x |
| replace_all (grow) vs find/append | 17.3 | 32.6 | 1.88x | 1.87-1.89x |
| cmp vs compare | 1.3 | 2.5 | 1.92x | 1.92-2.00x |
| eq vs == | 1.3 | 2.5 | 1.92x | 1.79-1.92x |
| to_double vs from_chars | 11.4 | 22.6 | 1.99x | 1.97-2.04x |
| slice_to_double vs from_chars | 11.4 | 22.7 | 2.01x | 1.97-2.06x |
| substr vs substr | 2.2 | 5.2 | 2.36x | 2.35-2.36x |
| builder (reserved) vs += (reserved) | 1.3 | 3.2 | 2.46x | 2.29-2.46x |
| builder vs += | 1.3 | 3.3 | 2.46x | 2.43-2.54x |
| from_slice vs string(string_view) | 2.2 | 5.7 | 2.59x | 2.57-2.68x |
| url_decode vs loop | 9.2 | 27.1 | 2.70x | 2.43-3.14x |
| concat vs to_string | 5.5 | 15.0 | 2.71x | 2.63-2.75x |
| url_encode vs loop | 14.7 | 40.6 | 2.74x | 2.72-3.14x |
| split_strs intern vs unordered_set | 49.3 | 138.6 | 2.77x | 2.75-3.54x |
| to_double vs stod | 11.8 | 34.8 | 3.00x | 2.92-3.06x |
| fmt vs snprintf | 22.2 | 67.9 | 3.05x | 2.91-3.12x |
| eq_cstr vs == const char* | 1.4 | 4.7 | 3.36x | 3.13-3.43x |
| to_i64 vs stoll | 7.6 | 26.3 | 3.45x | 3.30-3.47x |
| hash cached vs std::hash | 0.6 | 2.1 | 3.50x | 3.14-3.50x |
| to_u64 vs stoull | 7.4 | 26.0 | 3.51x | 3.42-3.51x |
| escape_json (some) vs switch loop | 10.5 | 37.8 | 3.60x | 2.96-3.63x |
| from_hex vs table loop | 7.0 | 25.8 | 3.69x | 3.61-3.73x |
| count vs find loop | 5.3 | 19.8 | 3.74x | 3.68-3.81x |
| repeat x4 vs += loop | 9.1 | 35.8 | 3.93x | 3.91-4.09x |
| wrap 20 vs greedy loop | 3.0 | 12.4 | 4.13x | 4.00-4.17x |
| escape_json (none) vs switch loop | 4.8 | 20.0 | 4.15x | 4.08-4.17x |
| sub vs string_view::substr | 0.3 | 1.3 | 4.33x | 3.25-4.33x |
| unescape_json vs switch loop | 8.6 | 38.7 | 4.49x | 4.48-4.55x |
| glob (hit) vs fnmatch | 18.5 | 87.6 | 4.73x | 4.71-4.76x |
| glob (miss) vs fnmatch | 6.8 | 89.6 | 13.15x | 11.95-13.44x |
| to_base64 vs table loop | 8.7 | 42.2 | 4.84x | 4.69-4.86x |
| join vs reserve+append | 1.6 | 7.9 | 4.94x | 4.76-5.25x |
| intern_slice vs unordered_set | 9.8 | 53.8 | 5.58x | 5.28-5.76x |
| to_hex vs table loop | 7.6 | 48.6 | 6.39x | 5.83-6.42x |
| edit_distance vs vector row | 15.6 | 119.1 | 7.63x | 7.54-8.22x |

## Notes

- `cut`/`rcut` at 8 B: `mystr_cut` is an exported call that, on a miss,
  still builds both views over the whole string, while the std side inlines
  `find` over 8 bytes and returns early. At 64 B the scan dominates and
  mystr wins 2.30x (`cut miss`) and 11.58x (`rcut miss`).
- The trim rows read the `std::string` directly (the harness no longer goes
  through its C string), so they moved a little from the previous page:
  1.35-1.53x at 8 B, 1.41-2.45x at 64 B.
- `len` reads the first 1,024 strings over and over (string `i & 1023`),
  on both sides, so the strings stay in cache and the row times the length
  read. The disassembly shows one load per call on each side, with nothing
  hoisted. Read over all 50,000 strings instead, the row timed the layouts:
  std's size sits in the 24-byte objects of its vector, mystr's in each
  string's header next to its bytes, so at 64 bytes every mystr string is a
  new cache line (about 4 MB against 1.2 MB). That measured 0.83x, the same
  as plain C reading one word every 80 bytes through an array of pointers.
- The harness reads mystr string i from an array of pointers kept in an
  arena. Walking the arena with `mystr_next` was tried and measured: each
  step waits for the last string's length to load, which put a 5 ns floor
  under every row (`len` 0.5 to 4.9 ns at 8 B). Indexing lets the loads
  overlap.
- `intern` at 64 B is 1.26x with a range of 0.91-1.42x: one run lost, so
  treat it as a tie at 64 B; at 8 B it is 1.56x and consistent.
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang, C++23 only.
- Raw output: five runs of
  `build/bench-clang-release-23/bindings/cpp/mystr_bench_test`
  (`build/clang-bench-run.txt`).
