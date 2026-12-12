# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on battery with Low Power
Mode on**. Absolute times are about 1.5x those of a mains-powered run, on
both sides alike; compare rows within this page, not against other pages.
Build tree `build/bench-clang-release-23`: Release, `-O3 -DNDEBUG`, LTO on,
C++23 only; harness and library both optimised. 50,000 calls per row, best
of 5 within a run; every cell is the **median of five whole runs**, with the
range across them. `--checks` passes. Library at commit ef2868c.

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
- `read file`/`write file` (1.00-1.01x): bound by the disk and the copy,
  the same on both sides.
- `intern` (1.12x): a win, not a wide one. Each call hashes 64 bytes, and
  mystr's 64-byte hash alone is about level with libc++'s.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| **len vs size()** | 1.2 | 1.0 | **0.83x** | 0.83-0.84x |
| read file vs std::string | 66864.6 | 66837.5 | 1.00x | 0.99-1.01x |
| write file vs std::string | 544502.1 | 551864.6 | 1.01x | 0.98-1.06x |
| intern vs std::unordered_set | 56.2 | 60.0 | 1.12x | 1.03-1.14x |
| sort (mystr_sort) vs std::sort | 109.7 | 139.5 | 1.27x | 1.20-1.36x |
| from_u32 vs to_string | 11.2 | 14.6 | 1.30x | 1.29-1.30x |
| builder (reserved) vs += (reserved) | 10.6 | 14.5 | 1.32x | 1.00-1.50x |
| builder vs += | 10.4 | 15.6 | 1.41x | 1.01-1.52x |
| fmt vs std::format | 35.7 | 51.8 | 1.45x | 1.44-1.46x |
| eq_cstr vs == const char* | 7.1 | 11.0 | 1.48x | 1.21-1.70x |
| to_u64 vs from_chars | 11.7 | 17.7 | 1.52x | 1.51-1.53x |
| sort (std::sort+cmp) vs std::sort | 90.6 | 138.8 | 1.55x | 1.52-2.05x |
| from_i32 vs to_string | 10.1 | 16.2 | 1.60x | 1.60-1.63x |
| cmp_lex vs compare | 3.7 | 6.5 | 1.67x | 1.35-2.67x |
| slice_to_u64 vs from_chars | 10.4 | 17.8 | 1.71x | 1.68-1.73x |
| split_next vs find loop | 114.8 | 201.6 | 1.76x | 1.63-1.78x |
| to_i64 vs from_chars | 12.2 | 21.8 | 1.78x | 1.76-1.79x |
| cmp vs compare | 3.6 | 6.4 | 1.79x | 1.27-2.00x |
| ends_with (hit) vs ends_with | 1.4 | 2.7 | 1.80x | 1.48-3.17x |
| from_i64 vs to_string | 12.0 | 21.7 | 1.80x | 1.79-1.81x |
| slice_to_i64 vs from_chars | 12.1 | 22.0 | 1.81x | 1.79-1.82x |
| ends_with (miss) vs ends_with | 1.4 | 2.6 | 1.83x | 1.41-2.09x |
| starts_with (miss) vs starts_with | 1.4 | 2.6 | 1.85x | 1.43-2.02x |
| starts_with (hit) vs starts_with | 1.4 | 2.7 | 1.92x | 1.43-2.20x |
| cmp_nocase vs lexicographical_compare | 6.3 | 12.5 | 1.96x | 1.56-2.44x |
| slice_to_double vs from_chars | 18.0 | 35.7 | 1.99x | 1.99-2.00x |
| to_double vs from_chars | 18.0 | 35.7 | 1.99x | 1.97-1.99x |
| trim vs string_view trim | 5.6 | 12.0 | 2.12x | 1.30-2.96x |
| hash vs std::hash | 25.7 | 54.5 | 2.15x | 1.93-3.31x |
| trim_right vs string_view trim | 3.6 | 7.8 | 2.17x | 1.57-2.49x |
| slice_trim vs string_view trim | 5.6 | 12.6 | 2.22x | 1.29-2.99x |
| find_char (miss) vs find(char) | 3.6 | 8.1 | 2.23x | 1.75-2.53x |
| find_any (hit) vs find_first_of | 2.8 | 6.4 | 2.31x | 1.92-2.48x |
| push_str vs string() | 23.9 | 55.8 | 2.32x | 2.21-3.60x |
| eq_nocase vs std::equal | 4.7 | 10.9 | 2.33x | 1.81-2.49x |
| concat vs to_string | 10.1 | 23.9 | 2.37x | 2.26-2.44x |
| new vs std::string | 19.9 | 47.7 | 2.39x | 2.34-4.56x |
| trim_left vs string_view trim | 3.1 | 7.5 | 2.44x | 1.51-4.51x |
| from_slice vs string(string_view) | 3.4 | 9.0 | 2.61x | 2.60-2.64x |
| contains (hit) vs contains | 2.4 | 6.8 | 2.79x | 2.18-3.68x |
| find_char (hit) vs find(char) | 2.0 | 5.9 | 2.89x | 2.74-3.70x |
| eq vs == | 2.2 | 6.5 | 2.95x | 2.75-3.21x |
| fmt vs snprintf | 35.6 | 106.4 | 2.99x | 2.96-6.38x |
| find_from (hit) vs find(pos) | 2.6 | 7.9 | 3.01x | 2.13-5.36x |
| to_lower vs std::transform | 16.7 | 51.1 | 3.04x | 2.78-3.17x |
| to_upper vs std::transform | 16.7 | 51.4 | 3.05x | 2.83-3.28x |
| to_double vs stod | 18.0 | 54.9 | 3.06x | 2.93-3.07x |
| sub vs string_view::substr | 1.3 | 3.9 | 3.10x | 3.07-3.14x |
| to_i64 vs stoll | 12.1 | 41.4 | 3.42x | 3.41-3.47x |
| to_u64 vs stoull | 11.7 | 41.1 | 3.50x | 3.41-3.53x |
| rfind_char (hit) vs rfind(char) | 8.5 | 30.5 | 3.57x | 2.58-6.47x |
| rfind (hit) vs rfind | 8.9 | 32.5 | 3.62x | 2.52-4.75x |
| find (hit) vs find | 2.4 | 9.4 | 3.88x | 2.77-5.25x |
| rfind (miss) vs rfind | 8.5 | 32.9 | 3.91x | 2.67-5.77x |
| rfind_char (miss) vs rfind(char) | 7.9 | 33.4 | 4.20x | 2.87-4.27x |
| substr vs substr | 10.4 | 46.5 | 4.45x | 3.71-4.90x |
| join vs reserve+append | 5.8 | 25.7 | 4.47x | 3.18-6.27x |
| find_any (miss) vs find_first_of | 11.7 | 60.6 | 5.13x | 4.31-6.01x |
| intern_slice vs unordered_set | 14.9 | 84.3 | 5.65x | 5.53-5.68x |
| split vs string_view split | 35.6 | 206.2 | 5.84x | 5.44-5.85x |
| hash cached vs std::hash | 1.4 | 10.7 | 7.86x | 4.71-16.90x |
| count vs find loop | 51.1 | 874.8 | 17.07x | 16.95-17.13x |
| find_from (miss) vs find(pos) | 32.5 | 763.3 | 23.50x | 22.89-23.66x |
| find (miss) vs find | 30.3 | 756.2 | 24.91x | 24.51-25.21x |
| contains (miss) vs contains | 29.9 | 758.3 | 25.42x | 24.92-25.58x |

## 8-byte pieces (std::string in its SSO buffer), worst first

Only `write file` (0.99x, disk-bound) is under 1x at 8 B. The closest
after it are `read file` (1.00x) and `split` and `new` (1.02-1.03x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| **write file vs std::string** | 553160.4 | 548522.9 | **0.99x** | 0.99-1.01x |
| read file vs std::string | 65697.9 | 65902.1 | 1.00x | 0.99-1.01x |
| split vs string_view split | 11.4 | 11.6 | 1.02x | 0.89-1.02x |
| new vs std::string | 3.0 | 3.1 | 1.03x | 1.02-1.04x |
| ends_with (hit) vs ends_with | 1.0 | 1.1 | 1.04x | 1.03-1.04x |
| ends_with (miss) vs ends_with | 1.0 | 1.1 | 1.04x | 1.00-1.04x |
| hash vs std::hash | 4.3 | 4.5 | 1.06x | 1.06-1.07x |
| rfind_char (hit) vs rfind(char) | 2.6 | 2.7 | 1.06x | 1.06-1.06x |
| split_next vs find loop | 9.7 | 10.8 | 1.11x | 1.11-1.26x |
| to_lower vs std::transform | 6.6 | 7.4 | 1.12x | 1.07-1.12x |
| to_upper vs std::transform | 6.6 | 7.4 | 1.12x | 1.09-1.14x |
| sort (mystr_sort) vs std::sort | 68.9 | 80.5 | 1.17x | 1.05-1.18x |
| cmp_nocase vs lexicographical_compare | 6.2 | 7.2 | 1.18x | 1.18-1.18x |
| eq_nocase vs std::equal | 4.6 | 5.8 | 1.26x | 1.25-1.26x |
| slice_trim vs string_view trim | 5.6 | 7.2 | 1.27x | 1.27-1.29x |
| trim vs string_view trim | 5.6 | 7.2 | 1.27x | 1.27-1.44x |
| starts_with (hit) vs starts_with | 0.8 | 1.0 | 1.28x | 1.25-1.29x |
| starts_with (miss) vs starts_with | 0.8 | 1.0 | 1.28x | 1.20-1.29x |
| from_u32 vs to_string | 11.3 | 14.5 | 1.29x | 1.27-1.29x |
| trim_right vs string_view trim | 3.6 | 4.6 | 1.29x | 1.28-1.29x |
| intern vs std::unordered_set | 24.9 | 34.1 | 1.37x | 1.34-1.38x |
| find_from (hit) vs find(pos) | 3.7 | 5.1 | 1.40x | 1.40-1.58x |
| fmt vs std::format | 35.5 | 51.8 | 1.46x | 1.45-1.66x |
| find_from (miss) vs find(pos) | 3.4 | 5.2 | 1.50x | 0.95-1.58x |
| rfind_char (miss) vs rfind(char) | 2.6 | 3.8 | 1.50x | 1.49-1.50x |
| trim_left vs string_view trim | 3.1 | 4.6 | 1.50x | 1.50-1.52x |
| find_any (hit) vs find_first_of | 3.0 | 4.6 | 1.52x | 1.52-1.52x |
| sort (std::sort+cmp) vs std::sort | 52.8 | 80.5 | 1.52x | 1.52-1.54x |
| to_u64 vs from_chars | 11.7 | 17.8 | 1.52x | 1.49-1.53x |
| contains (hit) vs contains | 2.6 | 4.1 | 1.55x | 1.55-1.57x |
| from_i32 vs to_string | 10.1 | 16.2 | 1.60x | 1.60-1.61x |
| find_char (hit) vs find(char) | 2.2 | 3.5 | 1.62x | 1.60-2.87x |
| rfind (hit) vs rfind | 2.4 | 4.1 | 1.71x | 1.71-1.98x |
| slice_to_u64 vs from_chars | 10.4 | 17.7 | 1.71x | 1.68-1.95x |
| find (hit) vs find | 2.7 | 4.6 | 1.72x | 1.72-2.95x |
| push_str vs string() | 5.4 | 9.5 | 1.76x | 1.75-1.95x |
| to_i64 vs from_chars | 12.3 | 21.9 | 1.78x | 1.72-1.89x |
| slice_to_i64 vs from_chars | 12.2 | 21.9 | 1.80x | 1.77-1.81x |
| cmp_lex vs compare | 2.2 | 3.9 | 1.82x | 1.80-1.83x |
| from_i64 vs to_string | 12.0 | 21.7 | 1.82x | 1.77-1.86x |
| eq vs == | 2.1 | 4.0 | 1.86x | 1.78-1.86x |
| find (miss) vs find | 2.5 | 4.7 | 1.88x | 1.87-1.88x |
| cmp vs compare | 2.1 | 3.9 | 1.91x | 1.91-1.91x |
| find_char (miss) vs find(char) | 1.7 | 3.3 | 1.93x | 0.90-1.95x |
| len vs size() | 0.5 | 1.0 | 1.93x | 1.91-1.93x |
| slice_to_double vs from_chars | 18.0 | 36.0 | 1.99x | 1.98-2.00x |
| to_double vs from_chars | 18.1 | 36.0 | 1.99x | 1.95-2.00x |
| contains (miss) vs contains | 2.3 | 4.7 | 2.04x | 1.99-2.05x |
| rfind (miss) vs rfind | 2.0 | 4.3 | 2.15x | 1.05-2.15x |
| builder vs += | 2.1 | 4.6 | 2.24x | 2.24-2.25x |
| builder (reserved) vs += (reserved) | 2.0 | 4.6 | 2.25x | 2.24-2.30x |
| substr vs substr | 3.5 | 8.3 | 2.37x | 2.32-2.39x |
| concat vs to_string | 10.0 | 23.9 | 2.39x | 2.34-2.41x |
| from_slice vs string(string_view) | 3.4 | 9.0 | 2.64x | 2.63-2.72x |
| hash cached vs std::hash | 1.0 | 3.1 | 3.01x | 3.00-3.01x |
| fmt vs snprintf | 35.5 | 107.9 | 3.04x | 2.99-3.31x |
| to_double vs stod | 17.9 | 55.0 | 3.06x | 3.05-3.07x |
| find_any (miss) vs find_first_of | 2.2 | 6.9 | 3.09x | 3.06-3.10x |
| eq_cstr vs == const char* | 2.2 | 7.4 | 3.31x | 3.31-3.37x |
| to_i64 vs stoll | 12.0 | 41.5 | 3.45x | 3.39-3.47x |
| to_u64 vs stoull | 11.7 | 40.9 | 3.50x | 3.47-3.59x |
| count vs find loop | 8.3 | 31.1 | 3.75x | 3.75-3.77x |
| join vs reserve+append | 2.5 | 12.5 | 5.03x | 5.00-5.24x |
| intern_slice vs unordered_set | 14.9 | 84.2 | 5.70x | 4.81-5.71x |
| sub vs string_view::substr | 0.5 | 3.9 | 7.36x | 7.31-7.38x |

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
