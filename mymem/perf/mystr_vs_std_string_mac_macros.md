# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on battery with Low Power
Mode on**. Absolute times are about 1.5x those of a mains-powered run, on
both sides alike; compare rows within this page, not against other pages.
Build tree `build/bench-clang-release-23`: Release, `-O3 -DNDEBUG`, LTO on,
C++23 only; harness and library both optimised. 50,000 calls per row, best
of 5 within a run; every cell is the **median of five whole runs**, with the
range across them. `--checks` passes. Library at commit 0126f96.

Searches are timed twice, once where the needle is found (hit) and once
where it is not (miss). Losses (under 1x) are in bold. The comparison with
rapidstring is on its own page, `mystr_vs_rapidstring_mac_macros.md`.

## 64-byte pieces (std::string on the heap), worst first

Not yet a clear win at 64 B:

- `len` (0.83x): both sides are one load, but the length is read from the
  mystr header next to its bytes, so 50,000 strings of 64 bytes are about
  4 MB of memory to touch, against std's 24-byte objects in one vector
  (about 1.2 MB). The time is cache footprint, not code. The loop is two
  loads and an add per string, unrolled four times. Plain C reading one word
  every 80 bytes through an array of pointers, with no mystr code at all,
  takes 1.24 ns on this machine: one new cache line per string. Against
  2,000 strings (in cache) the row ties, and against 1,000 it is 3.0x.
- `eq_cstr` (0.97x, range 0.92-1.10x): a tie within noise.
- `read file`/`write file` (1.00x): bound by the disk and the copy, the
  same on both sides.
- `builder` and `builder (reserved)` (1.02-1.03x), `intern` (1.11x) and
  `cmp` (1.17x, range 0.85-1.99x): wins, but not clear ones.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| **len vs size()** | 1.2 | 1.0 | **0.83x** | 0.81-0.83x |
| **eq_cstr vs == const char*** | 10.0 | 9.6 | **0.97x** | 0.92-1.10x |
| read file vs std::string | 66422.9 | 66379.1 | 1.00x | 1.00-1.02x |
| write file vs std::string | 535979.2 | 547387.5 | 1.00x | 0.99-1.02x |
| builder (reserved) vs += (reserved) | 7.1 | 7.1 | 1.02x | 0.99-1.12x |
| builder vs += | 6.9 | 7.2 | 1.03x | 0.99-1.23x |
| intern vs std::unordered_set | 47.4 | 52.9 | 1.11x | 1.11-1.12x |
| cmp vs compare | 3.6 | 4.6 | 1.17x | 0.85-1.99x |
| from_u32 vs to_string | 11.3 | 14.6 | 1.29x | 1.28-1.32x |
| slice_trim vs string_view trim | 5.7 | 7.4 | 1.30x | 1.24-1.38x |
| trim vs string_view trim | 5.6 | 7.3 | 1.30x | 1.29-1.37x |
| cmp_lex vs compare | 3.6 | 4.8 | 1.33x | 1.19-1.42x |
| sort (mystr_sort) vs std::sort | 98.4 | 132.4 | 1.34x | 1.34-1.36x |
| trim_right vs string_view trim | 3.6 | 4.9 | 1.36x | 1.32-1.37x |
| fmt vs std::format | 35.1 | 51.1 | 1.46x | 1.45-1.46x |
| ends_with (miss) vs ends_with | 1.4 | 2.2 | 1.49x | 1.34-1.81x |
| starts_with (hit) vs starts_with | 1.4 | 2.2 | 1.52x | 1.44-1.70x |
| to_u64 vs from_chars | 11.7 | 17.8 | 1.52x | 1.51-1.53x |
| cmp_nocase vs lexicographical_compare | 6.2 | 9.6 | 1.53x | 1.44-1.61x |
| starts_with (miss) vs starts_with | 1.4 | 2.1 | 1.54x | 1.34-2.13x |
| from_i32 vs to_string | 10.2 | 15.8 | 1.55x | 1.49-1.56x |
| trim_left vs string_view trim | 3.1 | 4.7 | 1.55x | 1.51-1.64x |
| split_next vs find loop | 114.6 | 187.1 | 1.63x | 1.62-1.64x |
| ends_with (hit) vs ends_with | 1.4 | 2.4 | 1.64x | 1.47-1.77x |
| sort (std::sort+cmp) vs std::sort | 79.7 | 131.9 | 1.65x | 1.65-1.67x |
| slice_to_u64 vs from_chars | 10.7 | 17.8 | 1.67x | 1.65-1.67x |
| find_char (miss) vs find(char) | 3.6 | 6.5 | 1.79x | 1.75-1.83x |
| from_i64 vs to_string | 12.0 | 21.6 | 1.79x | 1.67-1.81x |
| slice_to_i64 vs from_chars | 12.1 | 22.0 | 1.81x | 1.79-1.84x |
| to_i64 vs from_chars | 12.0 | 21.9 | 1.82x | 1.80-1.85x |
| find_any (hit) vs find_first_of | 2.8 | 5.2 | 1.89x | 1.76-1.94x |
| eq_nocase vs std::equal | 4.7 | 9.1 | 1.92x | 1.89-1.99x |
| to_double vs from_chars | 18.0 | 35.4 | 1.97x | 1.92-1.97x |
| slice_to_double vs from_chars | 18.0 | 35.6 | 1.98x | 1.96-1.99x |
| find_from (hit) vs find(pos) | 2.7 | 5.5 | 2.08x | 1.96-2.32x |
| contains (hit) vs contains | 2.4 | 5.5 | 2.24x | 2.03-2.38x |
| find_char (hit) vs find(char) | 2.0 | 4.6 | 2.29x | 2.21-2.86x |
| concat vs to_string | 10.0 | 23.8 | 2.39x | 2.29-2.42x |
| find (hit) vs find | 2.4 | 5.8 | 2.39x | 2.20-2.62x |
| eq vs == | 2.2 | 5.3 | 2.43x | 1.89-5.09x |
| rfind_char (hit) vs rfind(char) | 8.4 | 21.4 | 2.51x | 2.48-2.55x |
| rfind (hit) vs rfind | 8.9 | 22.7 | 2.54x | 2.51-2.55x |
| from_slice vs string(string_view) | 3.4 | 9.0 | 2.63x | 2.60-2.64x |
| rfind (miss) vs rfind | 8.4 | 22.9 | 2.72x | 2.61-2.74x |
| to_lower vs std::transform | 16.7 | 46.7 | 2.81x | 2.71-2.88x |
| to_upper vs std::transform | 16.6 | 46.7 | 2.82x | 2.76-2.83x |
| join vs reserve+append | 5.8 | 16.3 | 2.84x | 2.76-2.93x |
| rfind_char (miss) vs rfind(char) | 7.9 | 22.5 | 2.85x | 2.81-2.88x |
| fmt vs snprintf | 35.2 | 106.3 | 3.04x | 3.01-3.05x |
| to_double vs stod | 18.0 | 55.1 | 3.06x | 2.99-3.07x |
| sub vs string_view::substr | 1.2 | 3.9 | 3.12x | 3.09-3.14x |
| hash vs std::hash | 15.5 | 51.0 | 3.29x | 2.01-3.31x |
| to_i64 vs stoll | 12.0 | 41.6 | 3.46x | 3.46-3.52x |
| to_u64 vs stoull | 11.7 | 40.9 | 3.50x | 3.49-3.50x |
| push_str vs string() | 13.4 | 46.8 | 3.52x | 3.40-3.53x |
| substr vs substr | 10.9 | 40.0 | 3.74x | 3.58-3.94x |
| find_any (miss) vs find_first_of | 11.8 | 50.8 | 4.29x | 4.25-4.43x |
| new vs std::string | 9.4 | 40.7 | 4.35x | 4.28-4.54x |
| hash cached vs std::hash | 1.4 | 6.9 | 5.07x | 4.68-5.32x |
| split vs string_view split | 35.6 | 194.4 | 5.47x | 5.44-5.54x |
| intern_slice vs unordered_set | 15.0 | 83.7 | 5.56x | 5.32-5.99x |
| count vs find loop | 50.3 | 859.2 | 17.07x | 16.94-17.12x |
| find_from (miss) vs find(pos) | 32.3 | 743.9 | 23.01x | 22.71-23.27x |
| find (miss) vs find | 29.7 | 743.0 | 24.95x | 19.07-25.13x |
| contains (miss) vs contains | 29.8 | 742.3 | 24.99x | 24.87-25.00x |


## 8-byte pieces (std::string in its SSO buffer), worst first

No row loses at 8 B. The closest are `read file` (1.00x, disk-bound),
`new` and `split` (1.02x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 65402.1 | 65483.3 | 1.00x | 0.99-1.00x |
| new vs std::string | 3.0 | 3.1 | 1.02x | 1.01-1.03x |
| split vs string_view split | 11.4 | 11.6 | 1.02x | 1.02-1.21x |
| ends_with (hit) vs ends_with | 1.0 | 1.1 | 1.03x | 1.02-1.04x |
| write file vs std::string | 548916.7 | 565622.9 | 1.03x | 1.01-1.05x |
| ends_with (miss) vs ends_with | 1.0 | 1.1 | 1.04x | 1.02-1.04x |
| hash vs std::hash | 4.3 | 4.5 | 1.06x | 1.05-1.07x |
| rfind_char (hit) vs rfind(char) | 2.6 | 2.7 | 1.06x | 1.05-1.07x |
| split_next vs find loop | 9.7 | 10.8 | 1.11x | 1.11-1.11x |
| to_lower vs std::transform | 6.6 | 7.4 | 1.12x | 1.11-1.13x |
| to_upper vs std::transform | 6.6 | 7.4 | 1.13x | 1.12-1.15x |
| sort (mystr_sort) vs std::sort | 68.6 | 80.8 | 1.17x | 1.16-1.18x |
| cmp_nocase vs lexicographical_compare | 6.2 | 7.2 | 1.18x | 1.16-1.18x |
| trim_right vs string_view trim | 3.6 | 4.4 | 1.21x | 1.18-1.23x |
| eq_nocase vs std::equal | 4.6 | 5.8 | 1.26x | 1.26-1.26x |
| slice_trim vs string_view trim | 5.6 | 7.2 | 1.27x | 1.27-1.27x |
| trim vs string_view trim | 5.6 | 7.2 | 1.27x | 1.27-1.29x |
| starts_with (hit) vs starts_with | 0.8 | 1.0 | 1.28x | 1.26-1.29x |
| from_u32 vs to_string | 11.3 | 14.6 | 1.29x | 1.14-1.39x |
| starts_with (miss) vs starts_with | 0.8 | 1.0 | 1.29x | 1.25-1.29x |
| find_from (hit) vs find(pos) | 3.7 | 5.1 | 1.40x | 1.40-1.44x |
| intern vs std::unordered_set | 24.7 | 34.4 | 1.40x | 1.36-1.41x |
| fmt vs std::format | 35.0 | 51.4 | 1.47x | 1.45-1.48x |
| sort (std::sort+cmp) vs std::sort | 54.1 | 80.7 | 1.49x | 1.47-1.51x |
| find_from (miss) vs find(pos) | 3.4 | 5.1 | 1.50x | 1.50-1.58x |
| rfind_char (miss) vs rfind(char) | 2.6 | 3.8 | 1.50x | 1.50-1.50x |
| trim_left vs string_view trim | 3.1 | 4.6 | 1.50x | 1.50-1.50x |
| to_u64 vs from_chars | 11.7 | 17.8 | 1.51x | 1.51-1.53x |
| find_any (hit) vs find_first_of | 3.0 | 4.6 | 1.52x | 1.52-1.52x |
| contains (hit) vs contains | 2.6 | 4.1 | 1.55x | 1.55-1.55x |
| from_i32 vs to_string | 10.1 | 15.9 | 1.56x | 1.51-1.57x |
| find_char (hit) vs find(char) | 2.2 | 3.5 | 1.61x | 1.61-1.62x |
| slice_to_u64 vs from_chars | 10.7 | 17.7 | 1.66x | 1.62-1.69x |
| push_str vs string() | 5.4 | 9.0 | 1.67x | 1.66-1.68x |
| eq_cstr vs == const char* | 4.3 | 7.4 | 1.70x | 1.70-1.71x |
| find (hit) vs find | 2.7 | 4.6 | 1.72x | 1.70-1.72x |
| rfind (hit) vs rfind | 2.4 | 4.1 | 1.72x | 1.71-1.78x |
| from_i64 vs to_string | 12.0 | 21.7 | 1.81x | 1.78-2.03x |
| to_i64 vs from_chars | 12.0 | 21.9 | 1.81x | 1.74-1.88x |
| cmp_lex vs compare | 2.2 | 3.9 | 1.82x | 1.79-1.82x |
| slice_to_i64 vs from_chars | 12.1 | 22.2 | 1.83x | 1.81-1.87x |
| eq vs == | 2.1 | 4.0 | 1.86x | 1.84-1.86x |
| find (miss) vs find | 2.5 | 4.7 | 1.88x | 1.81-1.88x |
| cmp vs compare | 2.1 | 3.9 | 1.91x | 1.91-1.92x |
| len vs size() | 0.5 | 1.0 | 1.93x | 1.91-1.93x |
| find_char (miss) vs find(char) | 1.7 | 3.3 | 1.94x | 1.92-1.97x |
| slice_to_double vs from_chars | 18.2 | 35.6 | 1.95x | 0.97-1.98x |
| to_double vs from_chars | 18.0 | 35.7 | 1.98x | 1.96-2.10x |
| contains (miss) vs contains | 2.3 | 4.7 | 2.04x | 2.04-2.07x |
| rfind (miss) vs rfind | 2.0 | 4.4 | 2.15x | 2.13-2.17x |
| builder vs += | 2.1 | 4.6 | 2.24x | 2.24-2.24x |
| builder (reserved) vs += (reserved) | 2.1 | 4.6 | 2.25x | 2.19-2.25x |
| substr vs substr | 3.5 | 8.2 | 2.36x | 2.33-2.40x |
| concat vs to_string | 10.0 | 23.8 | 2.39x | 2.33-2.40x |
| from_slice vs string(string_view) | 3.4 | 9.2 | 2.65x | 2.61-2.70x |
| fmt vs snprintf | 35.2 | 106.6 | 3.04x | 3.03-3.15x |
| to_double vs stod | 18.0 | 55.1 | 3.06x | 3.05-3.08x |
| find_any (miss) vs find_first_of | 2.2 | 6.9 | 3.09x | 3.08-3.10x |
| hash cached vs std::hash | 1.0 | 3.2 | 3.18x | 3.17-3.22x |
| to_i64 vs stoll | 12.0 | 41.7 | 3.44x | 3.33-3.48x |
| to_u64 vs stoull | 11.8 | 40.9 | 3.46x | 3.33-3.55x |
| count vs find loop | 7.8 | 30.4 | 3.89x | 3.84-3.92x |
| join vs reserve+append | 2.5 | 12.5 | 5.03x | 4.99-5.14x |
| intern_slice vs unordered_set | 15.3 | 83.4 | 5.52x | 4.90-5.69x |
| sub vs string_view::substr | 0.5 | 4.0 | 7.44x | 7.26-7.57x |


## Notes

- The harness reads mystr string i from an array of pointers kept in an
  arena. Walking the arena with `mystr_next` was tried and measured: each
  step waits for the last string's length to load, which put a 5 ns floor
  under every row (`len` 0.5 to 4.9 ns at 8 B). Indexing lets the loads
  overlap.
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang, C++23 only.
- Raw output: five runs of `build/bench-clang-release-23/bindings/cpp/mystr_bench_test`.
