# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Build tree `build/bench-clang-release-23`: Release, `-O3
-DNDEBUG`, LTO on, C++23 only; harness and library both optimised. 50,000
calls per row, best of 5 within a run; every cell is the **median of five
whole runs**, with the range across them. `--checks` passes. Library at
commit ef2868c, harness at 4fe4f30.

Searches are timed twice, once where the needle is found (hit) and once
where it is not (miss). Losses (under 1x) are in bold. The comparison with
rapidstring is on its own page, `mystr_vs_rapidstring_mac_macros.md`.

## 64-byte pieces (std::string on the heap), worst first

Not yet a clear win at 64 B:

- `builder` and `builder (reserved)` (0.98-1.00x): both sides append
  50,000 pieces of 64 bytes, 3.2 MB, into one string; the copy is all the
  work, and both are bound by the memory it writes. One run of five was
  slow for mystr (0.47x for the reserved row), the rest 0.98-1.09x.
- `read file`/`write file` (1.00-1.01x): bound by the disk and the copy,
  the same on both sides.
- `intern` (1.12x): a win, not a wide one. Each call hashes 64 bytes, and
  mystr's 64-byte hash alone is about level with libc++'s.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| **builder vs +=** | 5.0 | 4.6 | **0.98x** | 0.74-1.07x |
| builder (reserved) vs += (reserved) | 4.6 | 5.1 | 1.00x | 0.47-1.09x |
| read file vs std::string | 40727.1 | 40731.2 | 1.00x | 0.99-1.00x |
| write file vs std::string | 489314.5 | 498462.5 | 1.01x | 0.96-1.04x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.10x | 1.08-1.10x |
| intern vs std::unordered_set | 29.2 | 32.9 | 1.12x | 1.09-1.19x |
| eq_cstr vs == const char* | 4.7 | 5.8 | 1.25x | 1.04-1.34x |
| cmp vs compare | 2.2 | 2.8 | 1.26x | 1.18-1.28x |
| cmp_lex vs compare | 2.2 | 2.9 | 1.30x | 1.21-1.37x |
| from_u32 vs to_string | 7.0 | 9.1 | 1.30x | 1.26-1.32x |
| trim vs string_view trim | 3.6 | 4.6 | 1.31x | 1.28-1.43x |
| slice_trim vs string_view trim | 3.5 | 4.6 | 1.33x | 1.29-1.40x |
| sort (mystr_sort) vs std::sort | 60.5 | 81.8 | 1.35x | 1.34-1.36x |
| fmt vs std::format | 22.1 | 32.1 | 1.45x | 1.45-1.48x |
| ends_with (miss) vs ends_with | 0.9 | 1.3 | 1.48x | 1.40-1.86x |
| cmp_nocase vs lexicographical_compare | 3.9 | 5.9 | 1.50x | 1.27-1.57x |
| to_u64 vs from_chars | 7.5 | 11.7 | 1.52x | 1.46-1.73x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.52x | 1.40-1.60x |
| starts_with (miss) vs starts_with | 0.9 | 1.3 | 1.53x | 1.40-1.56x |
| starts_with (hit) vs starts_with | 0.9 | 1.3 | 1.56x | 1.45-1.83x |
| trim_right vs string_view trim | 2.3 | 3.5 | 1.58x | 1.48-1.62x |
| from_i32 vs to_string | 6.3 | 10.1 | 1.60x | 1.58-1.67x |
| split_next vs find loop | 70.7 | 115.2 | 1.63x | 1.62-1.64x |
| sort (std::sort+cmp) vs std::sort | 49.3 | 81.6 | 1.66x | 1.64-1.68x |
| slice_to_u64 vs from_chars | 6.5 | 11.0 | 1.69x | 1.57-1.72x |
| find_char (miss) vs find(char) | 2.3 | 4.0 | 1.70x | 1.64-1.79x |
| to_i64 vs from_chars | 8.2 | 14.3 | 1.75x | 1.69-1.79x |
| slice_to_i64 vs from_chars | 7.8 | 13.9 | 1.78x | 1.71-1.84x |
| ends_with (hit) vs ends_with | 0.9 | 1.6 | 1.79x | 1.48-1.87x |
| from_i64 vs to_string | 7.5 | 13.5 | 1.81x | 1.78-1.85x |
| eq_nocase vs std::equal | 2.9 | 5.5 | 1.87x | 1.81-2.40x |
| find_any (hit) vs find_first_of | 1.8 | 3.3 | 1.88x | 1.74-2.18x |
| slice_to_double vs from_chars | 11.3 | 22.4 | 1.99x | 1.91-2.05x |
| to_double vs from_chars | 11.1 | 22.4 | 2.00x | 1.98-2.02x |
| eq vs == | 1.4 | 2.8 | 2.04x | 1.96-2.29x |
| find_from (hit) vs find(pos) | 1.6 | 3.4 | 2.11x | 1.98-3.19x |
| contains (hit) vs contains | 1.5 | 3.3 | 2.14x | 2.04-2.55x |
| find_char (hit) vs find(char) | 1.3 | 2.9 | 2.30x | 2.07-2.72x |
| concat vs to_string | 6.2 | 14.8 | 2.39x | 2.29-2.47x |
| rfind_char (hit) vs rfind(char) | 5.3 | 13.2 | 2.49x | 2.46-2.52x |
| rfind (hit) vs rfind | 5.5 | 13.7 | 2.50x | 2.44-2.71x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.60x | 2.59-2.70x |
| find (hit) vs find | 1.5 | 3.9 | 2.65x | 2.24-3.02x |
| rfind (miss) vs rfind | 5.2 | 14.0 | 2.67x | 2.55-2.74x |
| rfind_char (miss) vs rfind(char) | 4.9 | 13.9 | 2.81x | 2.66-2.85x |
| to_upper vs std::transform | 10.8 | 32.4 | 2.99x | 2.75-3.18x |
| to_double vs stod | 12.0 | 36.4 | 3.00x | 2.97-3.08x |
| fmt vs snprintf | 22.2 | 67.1 | 3.01x | 2.89-3.07x |
| join vs reserve+append | 3.7 | 11.0 | 3.10x | 2.75-3.46x |
| to_lower vs std::transform | 10.7 | 32.9 | 3.10x | 2.87-4.71x |
| sub vs string_view::substr | 0.8 | 2.4 | 3.11x | 2.96-3.35x |
| hash vs std::hash | 9.7 | 31.7 | 3.26x | 3.24-3.41x |
| to_i64 vs stoll | 8.1 | 27.6 | 3.40x | 2.67-3.60x |
| to_u64 vs stoull | 7.8 | 27.2 | 3.50x | 3.19-5.92x |
| push_str vs string() | 8.6 | 29.6 | 3.51x | 3.26-3.58x |
| substr vs substr | 6.4 | 25.5 | 4.05x | 3.86-5.72x |
| new vs std::string | 6.4 | 25.6 | 4.06x | 3.91-4.54x |
| find_any (miss) vs find_first_of | 7.2 | 30.9 | 4.31x | 4.29-4.34x |
| hash cached vs std::hash | 0.8 | 4.1 | 4.80x | 4.64-5.60x |
| split vs string_view split | 22.3 | 120.0 | 5.47x | 5.34-6.82x |
| intern_slice vs unordered_set | 9.4 | 51.7 | 5.48x | 5.15-5.58x |
| count vs find loop | 31.2 | 531.7 | 17.03x | 16.89-17.63x |
| find_from (miss) vs find(pos) | 20.0 | 461.6 | 23.02x | 22.68-23.71x |
| find (miss) vs find | 19.4 | 464.4 | 23.94x | 23.37-24.77x |
| contains (miss) vs contains | 18.4 | 463.6 | 24.75x | 24.58-25.73x |


## 8-byte pieces (std::string in its SSO buffer), worst first

No row is under 1x at 8 B. The closest are `read file` (1.00x, disk-bound)
and `new`, `write file` and `split` (1.02-1.03x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 40658.3 | 40504.2 | 1.00x | 0.99-1.01x |
| new vs std::string | 1.9 | 1.9 | 1.02x | 1.00-1.04x |
| write file vs std::string | 490639.5 | 495150.0 | 1.02x | 1.00-1.07x |
| split vs string_view split | 7.1 | 7.2 | 1.03x | 1.01-1.05x |
| ends_with (hit) vs ends_with | 0.7 | 0.7 | 1.04x | 0.97-1.04x |
| ends_with (miss) vs ends_with | 0.6 | 0.7 | 1.04x | 1.03-1.04x |
| rfind_char (hit) vs rfind(char) | 1.7 | 1.8 | 1.06x | 1.03-1.06x |
| hash vs std::hash | 2.7 | 2.9 | 1.08x | 1.03-1.49x |
| split_next vs find loop | 6.0 | 6.6 | 1.09x | 1.08-1.11x |
| len vs size() (in cache) | 0.6 | 0.7 | 1.10x | 1.06-1.14x |
| to_lower vs std::transform | 4.1 | 4.6 | 1.11x | 1.07-1.16x |
| to_upper vs std::transform | 4.1 | 4.6 | 1.12x | 1.10-1.16x |
| cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.17x | 1.16-1.17x |
| sort (mystr_sort) vs std::sort | 42.7 | 50.3 | 1.18x | 1.14-1.19x |
| eq_nocase vs std::equal | 2.9 | 3.6 | 1.26x | 1.26-1.27x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.27x | 1.25-1.32x |
| trim vs string_view trim | 3.5 | 4.5 | 1.27x | 1.23-1.34x |
| trim_right vs string_view trim | 2.2 | 2.9 | 1.28x | 1.26-1.33x |
| from_u32 vs to_string | 7.0 | 9.1 | 1.29x | 1.28-1.33x |
| starts_with (hit) vs starts_with | 0.5 | 0.7 | 1.29x | 1.28-1.34x |
| starts_with (miss) vs starts_with | 0.5 | 0.6 | 1.29x | 1.28-1.29x |
| intern vs std::unordered_set | 15.4 | 21.1 | 1.38x | 1.35-1.42x |
| find_from (hit) vs find(pos) | 2.6 | 3.6 | 1.40x | 1.40-1.45x |
| find_from (miss) vs find(pos) | 2.3 | 3.7 | 1.44x | 1.43-1.57x |
| fmt vs std::format | 21.8 | 32.2 | 1.46x | 1.45-1.48x |
| trim_left vs string_view trim | 1.9 | 2.9 | 1.50x | 1.48-1.58x |
| rfind_char (miss) vs rfind(char) | 1.7 | 2.5 | 1.51x | 1.48-1.58x |
| find_any (hit) vs find_first_of | 2.0 | 3.0 | 1.52x | 1.47-1.61x |
| sort (std::sort+cmp) vs std::sort | 32.8 | 49.8 | 1.52x | 1.52-1.55x |
| to_u64 vs from_chars | 7.2 | 11.0 | 1.54x | 1.45-1.58x |
| contains (hit) vs contains | 1.7 | 2.6 | 1.55x | 1.51-1.56x |
| from_i32 vs to_string | 6.3 | 10.2 | 1.61x | 1.60-1.63x |
| find_char (hit) vs find(char) | 1.4 | 2.3 | 1.62x | 1.58-1.62x |
| rfind (hit) vs rfind | 1.7 | 2.7 | 1.71x | 1.63-1.75x |
| slice_to_u64 vs from_chars | 6.5 | 11.0 | 1.71x | 1.68-1.74x |
| find (hit) vs find | 2.0 | 3.3 | 1.72x | 1.60-1.72x |
| push_str vs string() | 3.4 | 5.9 | 1.76x | 1.73-1.77x |
| slice_to_i64 vs from_chars | 7.5 | 13.5 | 1.77x | 1.72-1.82x |
| to_i64 vs from_chars | 7.5 | 13.5 | 1.78x | 1.77-1.80x |
| from_i64 vs to_string | 7.4 | 13.3 | 1.80x | 1.76-1.81x |
| cmp_lex vs compare | 1.3 | 2.4 | 1.82x | 1.79-1.83x |
| eq vs == | 1.3 | 2.5 | 1.85x | 1.79-1.93x |
| find (miss) vs find | 1.8 | 3.3 | 1.88x | 1.87-1.93x |
| cmp vs compare | 1.3 | 2.4 | 1.91x | 1.81-1.91x |
| find_char (miss) vs find(char) | 1.1 | 2.2 | 1.94x | 1.93-1.94x |
| slice_to_double vs from_chars | 11.2 | 22.4 | 2.00x | 1.96-2.13x |
| contains (miss) vs contains | 1.4 | 2.9 | 2.04x | 2.04-2.04x |
| to_double vs from_chars | 11.0 | 22.4 | 2.04x | 2.02-2.08x |
| rfind (miss) vs rfind | 1.3 | 2.9 | 2.16x | 2.15-2.19x |
| builder vs += | 1.3 | 2.9 | 2.24x | 2.16-2.32x |
| builder (reserved) vs += (reserved) | 1.3 | 2.9 | 2.25x | 2.24-2.36x |
| substr vs substr | 2.1 | 5.1 | 2.38x | 2.36-2.43x |
| concat vs to_string | 6.2 | 14.9 | 2.42x | 2.30-2.45x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.57x | 2.52-2.62x |
| fmt vs snprintf | 22.1 | 66.7 | 3.01x | 2.89-3.04x |
| hash cached vs std::hash | 0.6 | 1.9 | 3.01x | 2.90-3.09x |
| find_any (miss) vs find_first_of | 1.4 | 4.4 | 3.06x | 2.87-3.10x |
| to_double vs stod | 11.1 | 33.8 | 3.06x | 3.01-3.08x |
| eq_cstr vs == const char* | 1.4 | 4.6 | 3.31x | 3.28-3.35x |
| to_i64 vs stoll | 7.3 | 25.5 | 3.47x | 3.40-3.55x |
| to_u64 vs stoull | 7.2 | 25.1 | 3.49x | 3.47-3.51x |
| count vs find loop | 5.2 | 19.5 | 3.71x | 3.63-3.79x |
| join vs reserve+append | 1.5 | 7.8 | 5.06x | 5.04-5.15x |
| intern_slice vs unordered_set | 9.3 | 52.1 | 5.62x | 5.08-5.68x |
| sub vs string_view::substr | 0.3 | 2.4 | 7.40x | 6.98-7.48x |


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
