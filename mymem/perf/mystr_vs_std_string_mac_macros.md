# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-11, Apple M1, Apple clang 21. Build tree
`build/bench-clang-release-23`: Release, `-O3 -DNDEBUG`, LTO on,
`MYMEM_BENCH_CXX_STANDARD=23`; harness and library both optimised.
50,000 calls per row, best of 5 within a run; every cell is the **median of
five whole runs**, with the range across them.

Run-to-run note: at 200,000 calls per row the harness itself moves (whole
runs land in different cache states; `find` read 5.1 ns one run and 19.8 ns
the next for the same command). 50,000 calls per row is the stable
configuration, so that is what these numbers use.

Build: `mystr_len`, `mystr_cstr` and `mystr_slice_len` read in place,
nullable predicates, `uint32_t` truth values, no `<stdbool.h>`.

## Length

| size | mystr | std | speedup |
|---|---:|---:|---:|
| 8 B | 0.3 | 0.6 | 2.00x |
| 64 B | 0.8 | 0.6 | 0.75x |

Both sides are one load through the pointer; the 64 B gap is the pointer
chase into arena memory against a member inside std's object. Against the
old out-of-line `mystr_len`, the macro measured **2.40 vs 0.65 ns (3.7x)**
in a one-session A/B, with and without LTO.

## Where mystr loses (median of 5)

### 8-byte pieces

`find`/`find_from`/`rfind`/`contains` are std's short-haystack search.
`sub`, `trim*` and `split` are an arena push per view against a
`string_view` returned in registers. `to_upper`/`to_lower` copy plus a byte
loop against an in-place loop on SSO memory.

Every loss first, then every other row, all worst first:

| operation | mystr | std | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_from vs find(pos) | 6.0 | 3.4 | 0.57x | 0.55-0.57x |
| sub vs string_view::substr | 4.0 | 2.5 | 0.62x | 0.60-0.64x |
| rfind vs rfind | 4.0 | 2.6 | 0.65x | 0.65-0.68x |
| trim_right vs string_view trim | 4.0 | 2.7 | 0.68x | 0.66-0.68x |
| find vs find | 4.4 | 3.1 | 0.70x | 0.66-0.71x |
| trim_left vs string_view trim | 4.1 | 2.9 | 0.71x | 0.69-0.71x |
| contains vs contains | 4.2 | 3.1 | 0.74x | 0.69-0.76x |
| split vs string_view split | 11.3 | 8.6 | 0.76x | 0.75-0.79x |
| to_lower vs std::transform | 6.1 | 4.7 | 0.77x | 0.76-0.80x |
| to_upper vs std::transform | 6.0 | 4.7 | 0.78x | 0.76-0.78x |
| trim vs string_view trim | 5.3 | 4.5 | 0.85x | 0.83-0.87x |
| slice_trim vs string_view trim | 4.6 | 4.5 | 0.98x | 0.92-0.98x |
| read file vs std::string | 40835.4 | 40800.0 | 1.00x | 0.99-1.01x |
| new vs std::string | 1.9 | 1.9 | 1.00x | 0.95-1.11x |
| ends_with vs ends_with | 0.7 | 0.7 | 1.00x | 1.00-1.17x |
| hash vs std::hash | 2.7 | 2.8 | 1.04x | 1.04-1.04x |
| rfind_char vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.05-1.06x |
| cmp_nocase vs lexicographical_compare | 3.9 | 4.5 | 1.15x | 1.15-1.18x |
| sort (mystr_sort) vs std::sort | 43.7 | 50.7 | 1.16x | 1.14-1.18x |
| starts_with vs starts_with | 0.6 | 0.7 | 1.17x | 1.00-1.17x |
| split_next vs find loop | 5.5 | 6.8 | 1.24x | 1.10-1.26x |
| eq_nocase vs std::equal | 2.9 | 3.6 | 1.24x | 1.24-1.28x |
| find_any vs find_first_of | 2.3 | 2.9 | 1.26x | 1.25-1.32x |
| from_u32 vs to_string | 7.1 | 9.1 | 1.28x | 1.24-1.33x |
| to_u64 vs from_chars | 8.1 | 11.0 | 1.36x | 1.34-1.88x |
| intern vs std::unordered_set | 15.5 | 21.6 | 1.39x | 1.37-1.42x |
| push_str vs string() | 4.0 | 5.6 | 1.40x | 1.40-1.43x |
| slice_to_u64 vs from_chars | 7.7 | 11.1 | 1.44x | 1.43-1.44x |
| fmt vs std::format | 21.9 | 31.9 | 1.46x | 1.44-1.47x |
| find_char vs find(char) | 1.5 | 2.2 | 1.47x | 1.44-1.47x |
| sort (std::sort+cmp) vs std::sort | 34.4 | 50.5 | 1.47x | 1.43-1.47x |
| from_i32 vs to_string | 6.4 | 9.8 | 1.53x | 1.53-1.60x |
| to_i64 vs from_chars | 8.5 | 13.5 | 1.59x | 1.54-1.61x |
| slice_to_i64 vs from_chars | 8.3 | 13.5 | 1.63x | 1.61-1.67x |
| from_i64 vs to_string | 7.0 | 11.5 | 1.64x | 1.61-1.70x |
| eq_cstr vs == const char* | 2.7 | 4.7 | 1.74x | 1.68-1.78x |
| slice_to_double vs from_chars | 11.8 | 22.4 | 1.90x | 1.90-1.97x |
| eq vs == | 1.3 | 2.5 | 1.92x | 1.79-1.92x |
| cmp_lex vs compare | 1.3 | 2.5 | 1.92x | 1.79-1.92x |
| to_double vs from_chars | 11.6 | 22.5 | 1.94x | 1.86-1.95x |
| len vs size() | 0.3 | 0.6 | 2.00x | 2.00-2.33x |
| cmp vs compare | 1.3 | 2.6 | 2.00x | 1.85-2.00x |
| from_slice vs string(string_view) | 2.8 | 5.6 | 2.00x | 1.87-2.00x |
| builder vs += | 1.3 | 2.9 | 2.23x | 2.07-2.31x |
| builder (reserved) vs += (reserved) | 1.3 | 2.9 | 2.23x | 2.23-2.31x |
| substr vs substr | 2.2 | 5.1 | 2.32x | 2.32-2.35x |
| concat vs to_string | 6.3 | 14.8 | 2.35x | 2.31-2.40x |
| to_double vs stod | 11.5 | 34.5 | 3.00x | 2.96-3.00x |
| to_i64 vs stoll | 8.5 | 25.9 | 3.05x | 2.94-3.06x |
| fmt vs snprintf | 22.0 | 68.2 | 3.10x | 3.00-3.69x |
| to_u64 vs stoull | 8.0 | 25.6 | 3.20x | 3.15-3.23x |
| hash cached vs std::hash | 0.6 | 2.0 | 3.33x | 3.33-3.50x |
| count vs find loop | 5.0 | 19.5 | 3.90x | 3.64-4.06x |
| join vs reserve+append | 1.6 | 7.0 | 4.38x | 4.38-4.56x |
| intern_slice vs unordered_set | 9.7 | 52.6 | 5.42x | 4.94-5.57x |

### 64-byte pieces

The view rows again, LLVM's inlined `memcmp` in `cmp_lex`, a call in
`find_char`, and the length row above. Everything else wins, up to 26x on
`find`/`contains`.

| operation | mystr | std | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| sub vs string_view::substr | 4.0 | 2.5 | 0.62x | 0.60-0.62x |
| len vs size() | 0.8 | 0.6 | 0.75x | 0.75-0.87x |
| trim_left vs string_view trim | 5.0 | 4.0 | 0.80x | 0.74-0.82x |
| to_u64 vs from_chars | 13.9 | 11.6 | 0.83x | 0.39-0.98x |
| slice_to_u64 vs from_chars | 13.5 | 11.5 | 0.85x | 0.65-1.03x |
| trim vs string_view trim | 5.8 | 5.0 | 0.86x | 0.84-0.90x |
| slice_trim vs string_view trim | 5.6 | 4.9 | 0.88x | 0.73-0.89x |
| find_char vs find(char) | 2.6 | 2.3 | 0.88x | 0.85-0.89x |
| cmp_lex vs compare | 2.6 | 2.3 | 0.88x | 0.88-0.92x |
| trim_right vs string_view trim | 4.6 | 4.1 | 0.89x | 0.85-0.91x |
| slice_to_i64 vs from_chars | 15.0 | 14.3 | 0.95x | 0.58-1.12x |
| read file vs std::string | 41766.7 | 41539.6 | 0.99x | 0.99-1.01x |
| cmp vs compare | 2.3 | 2.3 | 1.00x | 1.00-1.05x |
| to_i64 vs from_chars | 14.3 | 14.4 | 1.01x | 0.47-1.15x |
| eq_cstr vs == const char* | 5.6 | 5.7 | 1.02x | 1.00-1.05x |
| builder (reserved) vs += (reserved) | 3.6 | 4.0 | 1.11x | 1.11-1.16x |
| starts_with vs starts_with | 0.9 | 1.0 | 1.11x | 1.11-1.22x |
| intern vs std::unordered_set | 28.7 | 33.1 | 1.15x | 1.11-1.15x |
| builder vs += | 3.5 | 4.1 | 1.17x | 1.08-1.20x |
| to_double vs stod | 29.8 | 36.4 | 1.22x | 1.18-2.23x |
| ends_with vs ends_with | 0.9 | 1.1 | 1.22x | 1.10-1.22x |
| cmp_nocase vs lexicographical_compare | 3.9 | 4.9 | 1.26x | 1.17-1.31x |
| find_any vs find_first_of | 2.3 | 2.9 | 1.26x | 1.22-1.26x |
| from_u32 vs to_string | 7.1 | 9.0 | 1.27x | 1.25-1.32x |
| sort (mystr_sort) vs std::sort | 61.7 | 81.9 | 1.33x | 1.31-1.37x |
| from_slice vs string(string_view) | 4.2 | 5.6 | 1.33x | 1.28-1.35x |
| eq_nocase vs std::equal | 2.9 | 4.1 | 1.41x | 1.38-1.48x |
| fmt vs std::format | 21.9 | 32.2 | 1.47x | 1.44-1.48x |
| split_next vs find loop | 75.5 | 116.7 | 1.55x | 1.52-1.57x |
| from_i32 vs to_string | 6.4 | 10.0 | 1.56x | 1.51-1.62x |
| slice_to_double vs from_chars | 13.5 | 22.2 | 1.64x | 1.45-1.73x |
| from_i64 vs to_string | 6.9 | 11.4 | 1.65x | 1.64-1.68x |
| sort (std::sort+cmp) vs std::sort | 50.0 | 82.7 | 1.65x | 1.62-1.71x |
| split vs string_view split | 75.5 | 126.3 | 1.67x | 1.63-1.95x |
| to_double vs from_chars | 13.2 | 22.5 | 1.70x | 1.41-1.74x |
| eq vs == | 1.4 | 2.4 | 1.71x | 1.53-1.79x |
| rfind vs rfind | 7.4 | 13.8 | 1.86x | 1.82-2.04x |
| to_u64 vs stoull | 12.5 | 27.7 | 2.22x | 0.99-2.70x |
| to_i64 vs stoll | 11.5 | 26.1 | 2.27x | 0.91-2.32x |
| concat vs to_string | 6.2 | 14.8 | 2.39x | 2.28-2.42x |
| rfind_char vs rfind(char) | 5.3 | 12.9 | 2.43x | 2.43-2.62x |
| to_upper vs std::transform | 10.8 | 29.4 | 2.72x | 2.70-2.90x |
| join vs reserve+append | 3.7 | 10.1 | 2.73x | 2.57-2.76x |
| to_lower vs std::transform | 10.8 | 29.6 | 2.74x | 2.72-2.87x |
| fmt vs snprintf | 21.9 | 68.1 | 3.11x | 3.05-3.16x |
| hash vs std::hash | 9.8 | 31.2 | 3.18x | 3.12-3.34x |
| push_str vs string() | 9.0 | 29.4 | 3.27x | 3.22-3.32x |
| substr vs substr | 6.5 | 24.4 | 3.75x | 3.62-3.86x |
| intern_slice vs unordered_set | 12.1 | 52.4 | 4.33x | 4.24-4.53x |
| new vs std::string | 5.7 | 25.4 | 4.46x | 4.36-4.49x |
| hash cached vs std::hash | 0.8 | 3.9 | 4.88x | 4.75-5.00x |
| count vs find loop | 31.5 | 539.8 | 17.14x | 16.81-17.44x |
| find_from vs find(pos) | 18.8 | 462.3 | 24.59x | 23.02-24.63x |
| find vs find | 17.8 | 458.2 | 25.74x | 25.60-26.21x |
| contains vs contains | 17.7 | 461.2 | 26.06x | 25.70-26.33x |

## What was tried and rejected (measured)

- Word-at-a-time `trim_range`: slower at 64 B; the compiler's byte loop
  already lays out well. Reverted.
- Word-at-a-time `to_upper`/`to_lower`: 2.1 ns byte loop against 5.5 ns word
  loop (0.38x). Reverted.
- libc `memmem` for substring search: 13.4 ns against 4.1 ns at 64 B (a call
  per short haystack), though it won 275 vs 467 ns on long ones. Reverted.
- A short-haystack gate before the two-byte-first/last loop: 5.5 to 6.2 ns;
  the extra branch costs more than it saves. Reverted. The remaining gap to
  libc++ is its inlined whole-needle `memcmp` against our out-of-line
  `find_bytes` call plus a two-test candidate check.
- `to_*` reading a NUL-terminated copy: 12.6 ns against 9.3 ns parsing in
  place; the arena copy is the whole gap to `from_chars` (8-9 vs 11 ns).

## Notes

- `write file` excluded (0.52-1.26x across runs, disk-bound).
- Mac clang, C++23 only; the C++17 and Windows columns were not rerun.
