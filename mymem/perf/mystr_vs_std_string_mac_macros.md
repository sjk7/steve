# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Build tree `build/bench-clang-release-23`: Release, `-O3
-DNDEBUG`, LTO on, C++23 only; harness and library both optimised. 50,000
calls per row, best of 5 within a run; every cell is the **median of five
whole runs**, with the range across them. `--checks` passes. Library at commit 73683ee, harness at 4fe4f30.

Searches are timed twice: `(hit)`, where the needle is found, and
`(miss)`, where it is not. Each hit row sits directly above its miss row,
the pair placed by the worse of the two, so the table is still worst first. Losses (under 1x) are in bold. The comparison with
rapidstring is on its own page, `mystr_vs_rapidstring_mac_macros.md`.

## 64-byte pieces (std::string on the heap), worst first

Every row wins or ties at 64 B. The ties:

- `read file`/`write file` (0.99-1.00x): bound by the disk and the copy,
  the same on both sides.

The closest wins are `len` (1.10x, strings in cache), `eq_cstr` (1.12x,
range 1.04-1.41x) and the builder rows (1.17-1.20x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| **write file vs std::string** | 485504.2 | 485368.8 | **0.99x** | 0.81-1.00x |
| read file vs std::string | 40656.2 | 40689.6 | 1.00x | 0.99-1.00x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.10x | 1.08-1.13x |
| eq_cstr vs == const char* | 5.2 | 5.9 | 1.12x | 1.04-1.41x |
| builder vs += | 3.5 | 4.0 | 1.17x | 1.11-1.42x |
| builder (reserved) vs += (reserved) | 3.5 | 4.3 | 1.20x | 1.18-1.35x |
| cmp vs compare | 2.2 | 2.9 | 1.28x | 1.28-1.68x |
| from_u32 vs to_string | 7.0 | 9.0 | 1.29x | 1.27-1.29x |
| slice_trim vs string_view trim | 3.5 | 4.6 | 1.30x | 1.30-1.31x |
| trim vs string_view trim | 3.5 | 4.6 | 1.31x | 1.29-1.31x |
| trim_right vs string_view trim | 2.2 | 2.9 | 1.31x | 1.31-1.33x |
| sort (mystr_sort) vs std::sort | 60.6 | 81.6 | 1.35x | 1.33-1.36x |
| intern vs std::unordered_set | 24.2 | 34.2 | 1.41x | 1.35-1.42x |
| cmp_lex vs compare | 2.2 | 3.3 | 1.43x | 1.36-1.98x |
| fmt vs std::format | 22.2 | 32.2 | 1.45x | 1.45-1.46x |
| to_u64 vs from_chars | 7.3 | 11.1 | 1.51x | 1.46-1.64x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.51x | 1.51-1.52x |
| ends_with (hit) vs ends_with | 0.9 | 1.4 | 1.58x | 1.45-1.84x |
| ends_with (miss) vs ends_with | 0.9 | 1.4 | 1.57x | 1.45-1.62x |
| starts_with (hit) vs starts_with | 0.9 | 1.4 | 1.66x | 1.49-1.87x |
| starts_with (miss) vs starts_with | 0.9 | 1.4 | 1.59x | 1.49-1.67x |
| cmp_nocase vs lexicographical_compare | 3.9 | 6.6 | 1.60x | 1.52-1.81x |
| from_i32 vs to_string | 6.3 | 10.2 | 1.60x | 1.55-1.61x |
| split_next vs find loop | 71.3 | 115.9 | 1.63x | 1.60-1.67x |
| sort (std::sort+cmp) vs std::sort | 49.1 | 81.4 | 1.66x | 1.64-1.68x |
| slice_to_u64 vs from_chars | 6.5 | 11.1 | 1.72x | 1.71-1.73x |
| find_char (hit) vs find(char) | 1.2 | 3.1 | 2.46x | 2.20-2.97x |
| find_char (miss) vs find(char) | 2.3 | 4.0 | 1.80x | 1.76-1.84x |
| from_i64 vs to_string | 7.5 | 13.9 | 1.81x | 1.79-1.86x |
| slice_to_i64 vs from_chars | 7.6 | 13.7 | 1.81x | 1.78-1.81x |
| to_i64 vs from_chars | 8.0 | 13.7 | 1.81x | 1.72-1.87x |
| find_any (hit) vs find_first_of | 1.7 | 3.4 | 1.92x | 1.86-2.09x |
| find_any (miss) vs find_first_of | 7.1 | 31.3 | 4.39x | 4.10-4.44x |
| slice_to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.97-1.99x |
| to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.96-2.00x |
| find_from (hit) vs find(pos) | 1.6 | 3.5 | 2.14x | 2.06-2.39x |
| find_from (miss) vs find(pos) | 20.4 | 461.3 | 22.56x | 22.48-22.94x |
| eq vs == | 1.4 | 3.0 | 2.19x | 2.09-2.60x |
| contains (hit) vs contains | 1.5 | 3.4 | 2.20x | 2.16-2.41x |
| contains (miss) vs contains | 18.8 | 459.7 | 24.38x | 24.36-24.69x |
| eq_nocase vs std::equal | 2.9 | 6.6 | 2.26x | 2.18-2.57x |
| concat vs to_string | 6.2 | 14.7 | 2.40x | 2.38-2.44x |
| find (hit) vs find | 1.6 | 4.1 | 2.42x | 2.12-3.60x |
| find (miss) vs find | 20.1 | 454.8 | 23.03x | 18.08-23.92x |
| rfind_char (hit) vs rfind(char) | 5.3 | 13.0 | 2.48x | 2.46-2.54x |
| rfind_char (miss) vs rfind(char) | 4.9 | 13.8 | 2.79x | 2.77-2.82x |
| rfind (hit) vs rfind | 5.6 | 14.1 | 2.53x | 2.52-2.56x |
| rfind (miss) vs rfind | 5.3 | 14.1 | 2.67x | 2.59-2.74x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.62x | 2.47-2.64x |
| join vs reserve+append | 3.6 | 10.2 | 2.84x | 2.66-2.94x |
| to_upper vs std::transform | 10.7 | 31.2 | 2.90x | 2.84-3.27x |
| fmt vs snprintf | 22.2 | 66.2 | 2.98x | 2.86-2.99x |
| to_lower vs std::transform | 10.8 | 32.3 | 3.01x | 2.76-3.12x |
| to_double vs stod | 11.8 | 36.2 | 3.07x | 2.94-3.10x |
| sub vs string_view::substr | 0.8 | 2.4 | 3.12x | 3.10-3.17x |
| hash vs std::hash | 9.5 | 31.6 | 3.33x | 3.20-3.43x |
| to_i64 vs stoll | 8.0 | 27.5 | 3.45x | 3.39-3.47x |
| to_u64 vs stoull | 7.8 | 27.2 | 3.49x | 3.39-3.52x |
| push_str vs string() | 8.4 | 29.8 | 3.55x | 3.40-3.57x |
| substr vs substr | 6.5 | 25.2 | 3.81x | 3.79-4.00x |
| new vs std::string | 5.8 | 25.1 | 4.38x | 4.04-4.57x |
| hash cached vs std::hash | 0.8 | 4.2 | 4.89x | 4.84-7.00x |
| split vs string_view split | 22.7 | 120.7 | 5.31x | 4.68-5.44x |
| intern_slice vs unordered_set | 9.5 | 52.3 | 5.53x | 5.40-5.53x |
| count vs find loop | 30.7 | 534.2 | 17.39x | 17.33-17.64x |


## 8-byte pieces (std::string in its SSO buffer), worst first

No row is under 1x at 8 B. The closest are `read file` and `write file`
(1.00-1.01x, disk-bound), `split` and `new` (1.02-1.03x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 40675.0 | 40868.8 | 1.00x | 1.00-1.01x |
| write file vs std::string | 470389.5 | 476264.5 | 1.01x | 1.00-1.02x |
| split vs string_view split | 7.1 | 7.2 | 1.02x | 1.01-1.03x |
| new vs std::string | 1.9 | 1.9 | 1.03x | 1.02-1.04x |
| ends_with (hit) vs ends_with | 0.6 | 0.7 | 1.04x | 1.03-1.05x |
| ends_with (miss) vs ends_with | 0.6 | 0.7 | 1.04x | 0.96-1.04x |
| split_next vs find loop | 6.4 | 6.8 | 1.05x | 1.05-1.06x |
| hash vs std::hash | 2.7 | 2.8 | 1.06x | 1.05-1.10x |
| rfind_char (hit) vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.04-1.06x |
| rfind_char (miss) vs rfind(char) | 1.6 | 2.4 | 1.50x | 1.49-1.53x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.10x | 0.63-1.10x |
| to_lower vs std::transform | 4.1 | 4.6 | 1.12x | 1.11-1.13x |
| to_upper vs std::transform | 4.1 | 4.6 | 1.12x | 1.11-1.13x |
| sort (mystr_sort) vs std::sort | 42.6 | 50.1 | 1.17x | 1.08-1.18x |
| cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.18x | 1.17-1.19x |
| trim_right vs string_view trim | 2.2 | 2.7 | 1.21x | 1.19-1.22x |
| eq_nocase vs std::equal | 2.9 | 3.6 | 1.25x | 1.22-1.26x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.27x | 1.25-1.28x |
| trim vs string_view trim | 3.5 | 4.5 | 1.27x | 1.27-1.28x |
| starts_with (hit) vs starts_with | 0.5 | 0.6 | 1.29x | 1.27-1.29x |
| starts_with (miss) vs starts_with | 0.5 | 0.6 | 1.28x | 1.27-1.29x |
| from_u32 vs to_string | 7.0 | 9.1 | 1.29x | 1.28-1.36x |
| intern vs std::unordered_set | 16.2 | 21.5 | 1.32x | 1.31-1.36x |
| find_from (hit) vs find(pos) | 2.3 | 3.2 | 1.40x | 1.39-1.42x |
| find_from (miss) vs find(pos) | 2.2 | 3.2 | 1.51x | 1.48-1.52x |
| fmt vs std::format | 22.3 | 32.3 | 1.45x | 1.44-1.47x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.49x | 1.45-1.51x |
| to_u64 vs from_chars | 7.3 | 11.0 | 1.51x | 1.50-1.52x |
| find_any (hit) vs find_first_of | 1.9 | 2.8 | 1.52x | 1.49-1.53x |
| find_any (miss) vs find_first_of | 1.4 | 4.3 | 3.08x | 2.91-3.11x |
| sort (std::sort+cmp) vs std::sort | 33.1 | 50.1 | 1.52x | 1.50-1.53x |
| contains (hit) vs contains | 1.6 | 2.6 | 1.55x | 1.55-1.57x |
| contains (miss) vs contains | 1.4 | 2.9 | 2.04x | 2.04-2.08x |
| from_i32 vs to_string | 6.3 | 10.1 | 1.61x | 1.60-1.63x |
| find_char (hit) vs find(char) | 1.4 | 2.3 | 1.62x | 1.59-1.68x |
| find_char (miss) vs find(char) | 1.1 | 2.1 | 1.94x | 1.93-1.96x |
| rfind (hit) vs rfind | 1.5 | 2.5 | 1.71x | 1.69-1.73x |
| rfind (miss) vs rfind | 1.3 | 2.7 | 2.14x | 2.03-2.15x |
| slice_to_u64 vs from_chars | 6.5 | 11.1 | 1.71x | 1.70-1.72x |
| find (hit) vs find | 1.8 | 3.0 | 1.72x | 1.71-1.73x |
| find (miss) vs find | 1.6 | 3.0 | 1.88x | 1.73-1.93x |
| push_str vs string() | 3.3 | 5.9 | 1.76x | 1.76-1.79x |
| from_i64 vs to_string | 7.5 | 13.4 | 1.78x | 1.74-1.82x |
| cmp_lex vs compare | 1.3 | 2.4 | 1.81x | 1.79-1.88x |
| slice_to_i64 vs from_chars | 7.5 | 13.7 | 1.81x | 1.80-1.83x |
| to_i64 vs from_chars | 7.5 | 13.7 | 1.84x | 1.83-1.85x |
| eq vs == | 1.3 | 2.5 | 1.86x | 1.76-1.87x |
| cmp vs compare | 1.3 | 2.4 | 1.91x | 1.87-1.91x |
| slice_to_double vs from_chars | 11.2 | 22.3 | 1.99x | 1.97-2.02x |
| to_double vs from_chars | 11.2 | 22.3 | 1.99x | 1.97-2.01x |
| builder (reserved) vs += (reserved) | 1.3 | 2.9 | 2.23x | 2.22-2.31x |
| builder vs += | 1.3 | 2.9 | 2.26x | 2.19-2.36x |
| substr vs substr | 2.2 | 5.1 | 2.37x | 2.35-2.38x |
| concat vs to_string | 6.2 | 14.8 | 2.39x | 2.29-2.41x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.65x | 2.63-2.69x |
| fmt vs snprintf | 22.1 | 66.2 | 2.99x | 2.87-3.03x |
| hash cached vs std::hash | 0.6 | 1.9 | 3.01x | 1.47-3.07x |
| to_double vs stod | 11.2 | 34.2 | 3.06x | 3.03-3.11x |
| eq_cstr vs == const char* | 1.4 | 4.7 | 3.31x | 3.31-3.34x |
| to_i64 vs stoll | 7.5 | 25.8 | 3.45x | 3.44-3.47x |
| to_u64 vs stoull | 7.3 | 25.5 | 3.48x | 3.42-3.56x |
| count vs find loop | 5.5 | 19.4 | 3.54x | 3.48-3.56x |
| join vs reserve+append | 1.5 | 7.7 | 4.99x | 4.78-5.06x |
| intern_slice vs unordered_set | 9.6 | 52.5 | 5.46x | 5.20-5.54x |
| sub vs string_view::substr | 0.3 | 2.4 | 7.36x | 7.25-7.52x |


## Notes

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
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang, C++23 only.
- Raw output: five runs of `build/bench-clang-release-23/bindings/cpp/mystr_bench_test`.
