# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-13, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Build tree `build/bench-clang-release-23`: Release, `-O3
-DNDEBUG`, LTO on, C++23 only; harness and library both optimised. 50,000
calls per row, median of 5 runs within a run, **median of five whole runs**,
with the range across them; 113 rows per piece size. `--checks` passes.
Library at `4e2407c`, harness at `0f244bb`.

Searches are timed twice: `(hit)`, where the needle is found, and
`(miss)`, where it is not. Each hit row sits directly above its miss row,
the pair placed by the worse of the two, so the table is still worst first.
Losses (under 1x) are in bold; a **†** after a loss means some of the
five runs won, so that loss is within noise. The page opens with its
losses, largest loss first, then the full tables. The comparison with
rapidstring is on its own page, `mystr_vs_rapidstring_mac_macros.md`.

## Losses, largest first

| size | operation | mystr ns | std ns | speedup | range (5 runs) |
|---:|---|---:|---:|---:|---:|
| 8 B | rcut (hit) vs rfind + views | 2.1 | 2.0 | **0.93x** | 0.08-0.94x |
| 64 B | write file vs std::string | 661,908.3 | 650,281.2 | **0.96x** † | 0.69-1.09x |

Two rows are under 1x:

- `rcut (hit)` at 8 B (0.93x, 2.1 against 2.0 ns) loses in every run.
  The whole call is inlined, and the 0.1 ns is one dependent load. The
  harness holds a `MyStr*`, so mystr loads the pointer and then the
  length through it, while `std::string_view` keeps its pointer and
  length side by side in the array. Run 1's 0.08x (44.5 ns) was a one-off
  stall; the other four runs give 0.92-0.94x.
- `write file` at 64 B (0.96x †) is bound by the disk, and ranges
  0.69-1.09x across the runs: noise.

## 64-byte pieces (std::string on the heap), worst first

Only `write file` is under 1x at 64 B, and it is within noise. `read
file` is a tie (1.00x, bound by the disk and the copy). The closest real
wins are `len` (1.10x), `trim_chars` (1.23x) and `intern` (1.27x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 661,908.3 | 650,281.2 | **0.96x** † | 0.69-1.09x |
| read file vs std::string | 44,543.8 | 44,222.9 | 1.00x | 0.99-1.03x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.10x | 1.06-2.98x |
| trim_chars vs find_first/last_not_of | 3.7 | 4.5 | 1.23x | 1.21-1.24x |
| intern vs std::unordered_set | 51.8 | 65.7 | 1.27x | 1.06-1.38x |
| from_u32 vs to_string | 7.2 | 9.4 | 1.29x | 1.14-1.31x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.30x | 1.28-1.33x |
| builder (reserved) vs += (reserved) | 11.2 | 18.1 | 1.31x | 1.28-1.74x |
| trim vs string_view trim | 3.5 | 4.9 | 1.39x | 1.37-1.43x |
| builder vs += | 12.9 | 17.7 | 1.42x | 1.14-1.70x |
| wrap 20 vs greedy loop | 76.1 | 108.7 | 1.43x | 1.36-2.12x |
| sort (mystr_sort) vs std::sort | 83.7 | 112.9 | 1.46x | 1.19-1.72x |
| fmt vs std::format | 23.7 | 34.5 | 1.47x | 1.43-1.51x |
| trim_right vs string_view trim | 2.2 | 3.3 | 1.48x | 1.40-1.49x |
| sort (std::sort+cmp) vs std::sort | 68.5 | 111.9 | 1.52x | 1.44-1.70x |
| trim_left vs string_view trim | 1.9 | 3.0 | 1.57x | 1.50-1.72x |
| from_i32 vs to_string | 6.7 | 11.0 | 1.64x | 1.25-1.85x |
| eq_cstr vs == const char* | 8.2 | 15.0 | 1.68x | 1.58-2.47x |
| split_next vs find loop | 74.2 | 128.1 | 1.70x | 1.62-1.79x |
| hash vs std::hash | 28.9 | 54.7 | 1.74x | 1.69-2.51x |
| sub vs string_view::substr | 0.8 | 1.4 | 1.77x | 1.74-1.86x |
| from_i64 vs to_string | 7.9 | 14.4 | 1.81x | 1.24-1.87x |
| from_base64 vs table loop | 106.4 | 201.1 | 1.89x | 1.66-1.94x |
| to_u64 vs from_chars | 5.9 | 11.1 | 1.90x | 1.89-1.95x |
| slice_to_u64 vs from_chars | 5.8 | 11.0 | 1.91x | 1.88-2.55x |
| to_double vs from_chars | 11.2 | 22.0 | 1.95x | 1.90-1.99x |
| cmp_natural vs typical | 10.8 | 21.4 | 1.98x | 1.90-2.63x |
| slice_to_double vs from_chars | 11.2 | 22.3 | 2.00x | 1.94-2.06x |
| push_str vs string() | 24.9 | 49.7 | 2.02x | 1.67-2.14x |
| fields vs string_view loop | 36.1 | 75.4 | 2.07x | 1.98-2.45x |
| new vs std::string | 23.3 | 47.4 | 2.07x | 1.92-2.48x |
| slice_to_i64 vs from_chars | 6.6 | 13.7 | 2.10x | 2.06-2.21x |
| to_i64 vs from_chars | 6.5 | 13.7 | 2.10x | 2.08-2.25x |
| from_slice vs string(string_view) | 2.2 | 5.7 | 2.63x | 2.62-2.65x |
| concat vs to_string | 5.7 | 15.7 | 2.77x | 2.73-3.02x |
| replace_all (shrink) vs find/append | 136.3 | 389.1 | 2.86x | 2.76-3.11x |
| split_strs vs vector<string> | 60.0 | 173.1 | 2.91x | 2.87-2.92x |
| to_double vs stod | 11.4 | 34.2 | 3.01x | 2.97-3.06x |
| fmt vs snprintf | 22.5 | 70.0 | 3.11x | 2.99-3.21x |
| find_not_any (hit) vs find_first_not_of | 1.4 | 6.9 | 4.96x | 4.28-5.76x |
| find_not_any (miss) vs find_first_not_of | 42.8 | 140.3 | 3.28x | 3.27-3.35x |
| cmp_nocase vs lexicographical_compare | 3.9 | 12.9 | 3.35x | 2.56-4.02x |
| ends_with (hit) vs ends_with | 0.9 | 3.7 | 3.97x | 3.04-5.04x |
| ends_with (miss) vs ends_with | 0.9 | 3.4 | 3.48x | 3.15-5.37x |
| cut (hit) vs find + views | 1.8 | 8.7 | 4.76x | 4.10-5.61x |
| cut (miss) vs find + views | 2.8 | 10.2 | 3.61x | 2.80-5.70x |
| replace_all (grow) vs find/append | 20.1 | 73.3 | 3.65x | 3.20-4.27x |
| eq_nocase vs std::equal | 2.9 | 10.6 | 3.69x | 3.22-8.54x |
| starts_with (hit) vs starts_with | 0.9 | 3.5 | 4.05x | 2.87-6.46x |
| starts_with (miss) vs starts_with | 0.9 | 3.2 | 3.71x | 2.97-5.13x |
| cmp_lex vs compare | 2.2 | 8.5 | 3.86x | 3.45-4.28x |
| rfind_not_any (hit) vs find_last_not_of | 4.5 | 40.5 | 9.02x | 6.38-9.86x |
| rfind_not_any (miss) vs find_last_not_of | 41.2 | 158.9 | 3.86x | 3.57-3.95x |
| to_i64 vs stoll | 6.6 | 26.0 | 3.96x | 3.86-4.05x |
| utf8_len vs count_if | 6.9 | 28.6 | 4.02x | 3.10-4.84x |
| split_strs intern vs unordered_set | 181.9 | 771.5 | 4.21x | 4.20-4.35x |
| cmp vs compare | 2.2 | 10.1 | 4.34x | 3.69-15.10x |
| to_u64 vs stoull | 5.8 | 25.4 | 4.37x | 4.34-4.42x |
| url_encode vs loop | 37.2 | 174.3 | 4.51x | 4.44-4.93x |
| find_char (hit) vs find(char) | 1.2 | 8.1 | 6.51x | 5.45-8.72x |
| find_char (miss) vs find(char) | 2.2 | 10.4 | 4.67x | 3.85-5.24x |
| to_base64 vs table loop | 45.4 | 214.9 | 4.69x | 4.68-5.02x |
| starts_with_nocase (hit) vs std::equal | 0.9 | 4.5 | 4.86x | 3.69-5.95x |
| starts_with_nocase (miss) vs std::equal | 0.9 | 5.1 | 5.32x | 3.72-6.47x |
| repeat x4 vs += loop | 14.1 | 70.6 | 5.02x | 4.45-6.48x |
| to_lower vs std::transform | 10.3 | 56.5 | 5.19x | 4.14-6.79x |
| find_any (hit) vs find_first_of | 1.7 | 9.0 | 5.27x | 4.51-7.48x |
| find_any (miss) vs find_first_of | 7.2 | 62.8 | 8.76x | 5.39-9.41x |
| ends_with_nocase (hit) vs std::equal | 1.3 | 7.4 | 5.70x | 4.06-6.57x |
| ends_with_nocase (miss) vs std::equal | 1.2 | 6.7 | 5.32x | 4.31-6.09x |
| to_upper vs std::transform | 10.2 | 54.4 | 5.32x | 4.27-7.07x |
| replace_first vs find/replace | 11.3 | 62.8 | 5.44x | 4.96-6.59x |
| intern_slice vs unordered_set | 10.1 | 52.8 | 5.46x | 5.17-5.56x |
| find_nocase (hit) vs std::search | 2.7 | 14.7 | 5.48x | 4.07-7.37x |
| find_nocase (miss) vs std::search | 18.1 | 145.4 | 8.02x | 7.90-8.25x |
| contains (hit) vs contains | 1.5 | 8.7 | 5.80x | 5.35-6.31x |
| contains (miss) vs contains | 18.9 | 465.7 | 24.65x | 23.76-25.63x |
| reverse vs string(rbegin, rend) | 7.8 | 46.2 | 5.84x | 5.15-6.84x |
| rcut (hit) vs rfind + views | 6.0 | 35.8 | 6.02x | 5.31-9.18x |
| rcut (miss) vs rfind + views | 5.4 | 49.3 | 9.22x | 4.88-10.40x |
| split vs string_view split | 22.0 | 134.4 | 6.15x | 5.53-6.32x |
| find_from (hit) vs find(pos) | 1.7 | 10.1 | 6.30x | 5.71-9.53x |
| find_from (miss) vs find(pos) | 20.0 | 471.0 | 23.14x | 10.83-23.82x |
| rfind_any (hit) vs find_last_of | 7.2 | 46.1 | 6.35x | 5.23-7.15x |
| rfind_any (miss) vs find_last_of | 7.0 | 69.2 | 9.91x | 8.69-10.83x |
| from_hex vs table loop | 31.9 | 207.9 | 6.49x | 6.39-6.58x |
| pad_left vs string(n, c) + s | 8.0 | 53.7 | 6.71x | 6.01-7.88x |
| eq vs == | 1.4 | 14.7 | 6.78x | 5.92-10.68x |
| find (hit) vs find | 1.6 | 10.8 | 6.80x | 5.07-13.73x |
| find (miss) vs find | 23.5 | 467.9 | 19.77x | 16.25-25.45x |
| lines vs string_view loop | 24.7 | 171.4 | 6.97x | 6.77-7.21x |
| substr vs substr | 6.4 | 46.9 | 7.33x | 5.72-10.59x |
| join vs reserve+append | 3.6 | 26.4 | 7.52x | 6.46-8.71x |
| trim_prefix (hit) vs compare | 0.9 | 7.5 | 8.60x | 6.87-8.88x |
| trim_prefix (miss) vs compare | 0.9 | 7.0 | 8.04x | 7.65-9.23x |
| trim_suffix (hit) vs compare | 0.9 | 7.3 | 8.17x | 6.69-8.32x |
| trim_suffix (miss) vs compare | 0.9 | 7.7 | 8.64x | 7.13-9.01x |
| rfind_char (hit) vs rfind(char) | 5.3 | 43.3 | 8.23x | 5.31-11.00x |
| rfind_char (miss) vs rfind(char) | 4.9 | 47.1 | 9.77x | 6.43-11.65x |
| rfind (hit) vs rfind | 5.5 | 51.1 | 9.30x | 4.67-11.69x |
| rfind (miss) vs rfind | 5.2 | 49.4 | 9.61x | 7.03-11.45x |
| escape_json (some) vs switch loop | 19.6 | 207.7 | 10.62x | 10.18-10.94x |
| replace_char vs std::replace | 5.5 | 72.9 | 13.27x | 10.81-18.24x |
| unescape_json vs switch loop | 12.6 | 174.1 | 13.82x | 13.72-14.16x |
| escape_json (none) vs switch loop | 13.9 | 194.3 | 14.03x | 13.93-14.51x |
| url_decode vs loop | 11.9 | 164.5 | 14.16x | 13.63-14.89x |
| hash cached vs std::hash | 0.9 | 14.7 | 16.19x | 15.13-76.92x |
| count vs find loop | 31.3 | 533.6 | 17.05x | 16.44-17.68x |
| to_hex vs table loop | 16.3 | 305.8 | 18.74x | 17.92-19.49x |
| utf8_valid vs byte loop | 2.5 | 49.9 | 21.11x | 11.07-22.33x |
| glob (hit) vs fnmatch | 9.8 | 925.9 | 95.55x | 92.67-99.34x |
| glob (miss) vs fnmatch | 5.1 | 635.5 | 124.39x | 122.67-127.30x |
| edit_distance vs vector row | 42.2 | 5,768.7 | 136.67x | 129.69-138.73x |

## 8-byte pieces (std::string in its SSO buffer), worst first

`rcut (hit)` is the one loss (see above). `read file`, `write file`
and `new` are ties; `ends_with` (1.03x) and `hash` (1.06x) are the
closest wins.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| rcut (hit) vs rfind + views | 2.1 | 2.0 | **0.93x** | 0.08-0.94x |
| rcut (miss) vs rfind + views | 1.6 | 2.4 | 1.51x | 1.05-1.54x |
| read file vs std::string | 43,358.3 | 43,179.2 | 1.00x | 0.99-1.01x |
| new vs std::string | 2.0 | 2.0 | 1.02x | 0.98-1.04x |
| write file vs std::string | 560,322.9 | 559,641.7 | 1.02x | 0.79-1.13x |
| ends_with (hit) vs ends_with | 0.7 | 0.7 | 1.03x | 1.00-1.03x |
| ends_with (miss) vs ends_with | 0.6 | 0.7 | 1.03x | 1.03-1.04x |
| hash vs std::hash | 2.7 | 2.8 | 1.06x | 1.04-1.10x |
| rfind_char (hit) vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.04-1.15x |
| rfind_char (miss) vs rfind(char) | 1.6 | 2.4 | 1.50x | 1.14-1.53x |
| find_not_any (hit) vs find_first_not_of | 1.5 | 1.6 | 1.07x | 0.38-1.08x |
| find_not_any (miss) vs find_first_not_of | 5.8 | 20.0 | 3.43x | 1.91-3.47x |
| ends_with_nocase (hit) vs std::equal | 1.1 | 1.3 | 1.10x | 1.05-1.17x |
| ends_with_nocase (miss) vs std::equal | 1.1 | 1.2 | 1.08x | 1.06-1.12x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.10x | 1.09-1.14x |
| starts_with_nocase (hit) vs std::equal | 0.7 | 0.8 | 1.10x | 1.08-1.14x |
| starts_with_nocase (miss) vs std::equal | 0.7 | 0.8 | 1.14x | 1.13-1.14x |
| cmp_natural vs typical | 10.7 | 11.9 | 1.11x | 0.78-1.14x |
| to_lower vs std::transform | 4.1 | 4.6 | 1.12x | 0.81-1.12x |
| lines vs string_view loop | 6.4 | 7.3 | 1.13x | 1.13-1.47x |
| to_upper vs std::transform | 4.1 | 4.7 | 1.13x | 1.12-1.14x |
| sort (mystr_sort) vs std::sort | 43.0 | 50.4 | 1.17x | 1.12-1.18x |
| cmp_nocase vs lexicographical_compare | 3.8 | 4.6 | 1.19x | 1.17-1.20x |
| trim_chars vs find_first/last_not_of | 3.6 | 4.5 | 1.23x | 1.03-1.24x |
| reverse vs string(rbegin, rend) | 4.5 | 5.4 | 1.24x | 0.48-1.25x |
| split_next vs find loop | 5.5 | 6.7 | 1.24x | 1.23-1.41x |
| split vs string_view split | 5.9 | 7.3 | 1.26x | 1.14-1.57x |
| eq_nocase vs std::equal | 2.9 | 3.7 | 1.27x | 1.26-1.89x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.27x | 1.25-1.28x |
| starts_with (hit) vs starts_with | 0.5 | 0.6 | 1.29x | 1.28-1.36x |
| starts_with (miss) vs starts_with | 0.5 | 0.6 | 1.27x | 1.26-1.29x |
| fields vs string_view loop | 6.9 | 9.1 | 1.29x | 0.94-1.33x |
| from_u32 vs to_string | 7.1 | 9.3 | 1.30x | 1.23-1.35x |
| trim vs string_view trim | 3.5 | 4.7 | 1.33x | 1.31-1.39x |
| utf8_len vs count_if | 1.7 | 2.3 | 1.35x | 1.33-1.40x |
| trim_right vs string_view trim | 2.2 | 3.1 | 1.37x | 1.35-1.41x |
| cut (hit) vs find + views | 1.9 | 2.7 | 1.38x | 1.38-1.40x |
| cut (miss) vs find + views | 1.6 | 2.4 | 1.49x | 1.41-1.55x |
| find_from (hit) vs find(pos) | 2.2 | 3.2 | 1.41x | 1.36-1.50x |
| find_from (miss) vs find(pos) | 2.0 | 3.3 | 1.57x | 1.53-1.63x |
| from_base64 vs table loop | 17.0 | 24.1 | 1.41x | 1.34-1.47x |
| rfind_not_any (hit) vs find_last_not_of | 1.2 | 1.7 | 1.45x | 1.41-1.52x |
| rfind_not_any (miss) vs find_last_not_of | 5.7 | 20.3 | 3.58x | 3.52-4.62x |
| replace_char vs std::replace | 4.4 | 6.4 | 1.47x | 1.45-1.48x |
| replace_first vs find/replace | 7.6 | 11.2 | 1.47x | 1.46-2.51x |
| fmt vs std::format | 22.6 | 33.1 | 1.48x | 1.45-1.51x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.49x | 1.48-1.52x |
| utf8_valid vs byte loop | 2.6 | 3.9 | 1.50x | 1.49-1.54x |
| find_nocase (hit) vs std::search | 4.1 | 6.2 | 1.51x | 1.48-1.65x |
| find_nocase (miss) vs std::search | 6.2 | 10.2 | 1.62x | 1.61-2.31x |
| find_any (hit) vs find_first_of | 1.9 | 2.9 | 1.52x | 1.50-1.64x |
| find_any (miss) vs find_first_of | 1.4 | 4.4 | 3.09x | 3.07-3.21x |
| sort (std::sort+cmp) vs std::sort | 32.7 | 50.0 | 1.53x | 1.51-1.59x |
| contains (hit) vs contains | 1.6 | 2.6 | 1.56x | 1.55-1.70x |
| contains (miss) vs contains | 1.4 | 2.9 | 2.05x | 2.04-2.08x |
| intern vs std::unordered_set | 16.7 | 26.3 | 1.56x | 1.50-1.77x |
| replace_all (shrink) vs find/append | 20.1 | 31.9 | 1.60x | 1.49-1.68x |
| split_strs vs vector<string> | 13.7 | 22.0 | 1.61x | 1.45-1.62x |
| find_char (hit) vs find(char) | 1.4 | 2.2 | 1.62x | 1.55-2.15x |
| find_char (miss) vs find(char) | 1.1 | 2.1 | 1.91x | 1.90-2.03x |
| from_i32 vs to_string | 6.7 | 10.6 | 1.64x | 1.38-1.66x |
| push_str vs string() | 3.4 | 5.7 | 1.66x | 1.63-1.67x |
| rfind_any (hit) vs find_last_of | 1.5 | 2.6 | 1.69x | 1.69-1.75x |
| rfind_any (miss) vs find_last_of | 1.3 | 4.3 | 3.33x | 3.26-3.48x |
| trim_prefix (hit) vs compare | 0.8 | 1.3 | 1.69x | 0.33-1.80x |
| trim_prefix (miss) vs compare | 0.8 | 1.3 | 1.76x | 1.70-2.98x |
| rfind (hit) vs rfind | 1.5 | 2.5 | 1.71x | 1.63-1.77x |
| rfind (miss) vs rfind | 1.2 | 2.7 | 2.16x | 2.07-2.22x |
| eq vs == | 1.4 | 2.5 | 1.80x | 1.73-1.83x |
| from_i64 vs to_string | 7.6 | 13.8 | 1.81x | 1.78-1.82x |
| cmp_lex vs compare | 1.4 | 2.5 | 1.82x | 1.81-1.83x |
| pad_left vs string(n, c) + s | 5.6 | 10.2 | 1.82x | 1.73-1.86x |
| trim_suffix (hit) vs compare | 0.8 | 1.4 | 1.84x | 1.45-1.89x |
| trim_suffix (miss) vs compare | 0.8 | 1.4 | 1.84x | 1.84-2.23x |
| find (hit) vs find | 1.7 | 3.3 | 1.88x | 1.85-1.91x |
| find (miss) vs find | 1.5 | 2.9 | 1.89x | 1.81-2.00x |
| to_u64 vs from_chars | 5.9 | 11.3 | 1.89x | 1.37-1.92x |
| cmp vs compare | 1.3 | 2.5 | 1.90x | 1.84-1.94x |
| slice_to_u64 vs from_chars | 5.8 | 11.0 | 1.90x | 1.88-1.97x |
| to_double vs from_chars | 11.4 | 22.3 | 1.94x | 1.83-2.07x |
| slice_to_double vs from_chars | 11.3 | 22.2 | 1.97x | 1.96-2.02x |
| replace_all (grow) vs find/append | 16.2 | 32.1 | 1.98x | 1.98-2.12x |
| slice_to_i64 vs from_chars | 6.6 | 13.6 | 2.08x | 2.03-2.43x |
| to_i64 vs from_chars | 6.7 | 13.8 | 2.11x | 2.07-2.14x |
| substr vs substr | 2.2 | 5.1 | 2.33x | 2.28-2.39x |
| builder vs += | 1.3 | 3.3 | 2.45x | 2.39-2.61x |
| builder (reserved) vs += (reserved) | 1.3 | 3.3 | 2.51x | 2.46-2.51x |
| from_slice vs string(string_view) | 2.2 | 5.6 | 2.62x | 2.55-2.68x |
| concat vs to_string | 5.5 | 15.1 | 2.74x | 2.72-2.85x |
| url_encode vs loop | 14.9 | 42.6 | 2.86x | 2.49-3.30x |
| fmt vs snprintf | 22.6 | 67.4 | 2.95x | 2.57-2.98x |
| hash cached vs std::hash | 0.6 | 1.9 | 3.01x | 3.01-3.09x |
| url_decode vs loop | 9.6 | 28.3 | 3.03x | 2.96-3.32x |
| to_double vs stod | 11.2 | 34.0 | 3.04x | 3.00-3.06x |
| eq_cstr vs == const char* | 1.4 | 4.6 | 3.32x | 3.30-3.37x |
| split_strs intern vs unordered_set | 38.8 | 134.0 | 3.48x | 3.43-3.85x |
| escape_json (some) vs switch loop | 10.7 | 37.8 | 3.57x | 3.53-3.97x |
| from_hex vs table loop | 6.9 | 25.7 | 3.67x | 2.43-3.72x |
| count vs find loop | 5.2 | 19.0 | 3.68x | 3.41-3.74x |
| repeat x4 vs += loop | 9.3 | 36.1 | 3.80x | 2.84-3.86x |
| sub vs string_view::substr | 0.3 | 1.3 | 3.87x | 3.80-4.02x |
| to_i64 vs stoll | 6.5 | 25.8 | 3.97x | 3.90-4.40x |
| wrap 20 vs greedy loop | 3.1 | 12.5 | 4.04x | 4.01-5.66x |
| escape_json (none) vs switch loop | 4.9 | 19.7 | 4.13x | 4.03-6.42x |
| to_u64 vs stoull | 5.8 | 25.6 | 4.39x | 4.38-4.55x |
| unescape_json vs switch loop | 8.8 | 38.6 | 4.42x | 3.32-4.59x |
| to_base64 vs table loop | 8.8 | 41.4 | 4.74x | 4.54-5.97x |
| join vs reserve+append | 1.5 | 7.8 | 5.06x | 5.03-5.99x |
| intern_slice vs unordered_set | 9.9 | 52.7 | 5.48x | 5.31-5.92x |
| to_hex vs table loop | 7.5 | 47.9 | 6.34x | 5.84-6.43x |
| glob (hit) vs fnmatch | 12.4 | 86.9 | 7.00x | 5.35-7.08x |
| glob (miss) vs fnmatch | 5.1 | 88.2 | 17.24x | 17.20-23.32x |
| edit_distance vs vector row | 15.7 | 115.2 | 7.47x | 6.75-7.74x |

## Notes

- Since the last page: `split_strs` writes every piece in one push after
  one scan, `fields` pairs start and end masks and keeps its counting pass
  out of line, `replace_first` with an equal-length replacement is a copy
  with each match overwritten, and `glob` finds its `*`s with plain
  loops.
- `cut`/`rcut` with a one-byte separator take `find_byte`/`rfind_byte`
  directly and read `sep[1]` rather than call `strlen`.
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
