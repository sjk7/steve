# mystr vs std::string — Mac clang, C++23, median of 5 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on battery with Low Power
Mode on**. Absolute times are about 1.5x those of a mains-powered run, on
both sides alike; compare rows within this page, not against other pages.
Build tree `build/bench-clang-release-23`: Release, `-O3 -DNDEBUG`, LTO on,
`MYMEM_BENCH_CXX_STANDARD=23`; harness and library both optimised.
50,000 calls per row, best of 5 within a run; every cell is the **median of
five whole runs**, with the range across them.

Run-to-run note: at 200,000 calls per row the harness itself moves (whole
runs land in different cache states; `find` read 5.1 ns one run and 19.8 ns
the next for the same command). 50,000 calls per row is the stable
configuration, so that is what these numbers use.

Build: `mystr_len`, `mystr_cstr` and `mystr_slice_len` read in place;
views (`sub`, `trim*`, `split`) returned by value with no arena push;
short-haystack `find`; word copy for letterless `to_upper`/`to_lower`;
integer parsing without a per-digit divide; `split` reads a one-byte
separator without `strlen`.

## Length

| size | mystr | std | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| 8 B | 0.5 | 1.0 | 1.93x | 1.89-1.93x |
| 64 B | 1.2 | 1.0 | 0.83x | 0.68-0.84x |

Both sides are one load through the pointer; the 64 B gap is the pointer
chase into arena memory against a member inside std's object.

## Where mystr loses (median of 5)

### 8-byte pieces

`find`/`find_from`/`contains`/`rfind` are libc++'s inlined short-haystack
search against our out-of-line `find_bytes` call. `to_upper`/`to_lower`
copy plus a byte loop against an in-place loop on SSO memory. `split` still
trails `string_view` on 8-byte pieces. The view rows (`sub`, `trim*`) now
win: `sub` is 7.4x.

Every loss first, then every other row, all worst first:

| operation | mystr | std | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| contains vs contains | 10.1 | 4.7 | 0.46x | 0.37-0.47x |
| find vs find | 10.1 | 4.7 | 0.47x | 0.46-0.82x |
| find_from vs find(pos) | 10.0 | 5.2 | 0.52x | 0.48-0.59x |
| to_upper vs std::transform | 11.7 | 7.6 | 0.65x | 0.17-0.68x |
| rfind vs rfind | 6.2 | 4.1 | 0.66x | 0.66-0.70x |
| to_lower vs std::transform | 10.3 | 7.6 | 0.73x | 0.73-0.86x |
| split vs string_view split | 17.5 | 13.8 | 0.79x | 0.76-0.79x |
| read file vs std::string | 66658.4 | 66920.9 | 1.00x | 1.00-1.01x |
| new vs std::string | 3.1 | 3.1 | 1.01x | 1.00-1.04x |
| ends_with vs ends_with | 1.0 | 1.1 | 1.04x | 1.03-1.94x |
| hash vs std::hash | 4.4 | 4.6 | 1.04x | 1.01-1.06x |
| starts_with vs starts_with | 1.0 | 1.1 | 1.04x | 1.03-1.04x |
| rfind_char vs rfind(char) | 2.6 | 2.7 | 1.06x | 1.06-1.68x |
| sort (mystr_sort) vs std::sort | 70.2 | 80.9 | 1.15x | 1.14-1.17x |
| cmp_nocase vs lexicographical_compare | 6.2 | 7.2 | 1.17x | 0.69-1.18x |
| trim_right vs string_view trim | 3.7 | 4.4 | 1.20x | 1.17-1.21x |
| split_next vs find loop | 8.9 | 10.9 | 1.22x | 1.22-1.43x |
| eq_nocase vs std::equal | 4.7 | 5.9 | 1.26x | 1.25-1.57x |
| slice_trim vs string_view trim | 5.7 | 7.3 | 1.26x | 1.25-1.30x |
| trim vs string_view trim | 5.7 | 7.2 | 1.26x | 1.25-1.28x |
| from_u32 vs to_string | 11.4 | 14.5 | 1.27x | 1.22-1.27x |
| find_any vs find_first_of | 3.6 | 4.6 | 1.28x | 1.26-1.34x |
| intern vs std::unordered_set | 24.7 | 34.8 | 1.39x | 1.39-1.44x |
| push_str vs string() | 6.4 | 9.0 | 1.40x | 1.39-1.40x |
| find_char vs find(char) | 2.4 | 3.5 | 1.45x | 1.01-1.45x |
| sort (std::sort+cmp) vs std::sort | 55.4 | 80.7 | 1.45x | 1.45-1.46x |
| fmt vs std::format | 35.3 | 51.4 | 1.46x | 1.45-1.48x |
| to_u64 vs from_chars | 12.0 | 17.7 | 1.48x | 0.68-1.50x |
| trim_left vs string_view trim | 3.1 | 4.7 | 1.48x | 1.46-1.50x |
| eq_cstr vs == const char* | 4.9 | 7.4 | 1.52x | 1.51-1.53x |
| from_i64 vs to_string | 11.2 | 17.8 | 1.59x | 1.56-1.60x |
| from_i32 vs to_string | 10.2 | 16.3 | 1.60x | 1.56-1.63x |
| slice_to_u64 vs from_chars | 10.7 | 17.7 | 1.66x | 1.65-1.70x |
| slice_to_i64 vs from_chars | 12.5 | 21.6 | 1.73x | 1.32-1.75x |
| to_i64 vs from_chars | 12.3 | 21.7 | 1.76x | 1.63-1.77x |
| eq vs == | 2.2 | 3.9 | 1.80x | 1.77-1.81x |
| cmp_lex vs compare | 2.2 | 3.9 | 1.82x | 1.80-1.82x |
| cmp vs compare | 2.1 | 3.9 | 1.91x | 1.83-1.93x |
| slice_to_double vs from_chars | 18.3 | 36.0 | 1.97x | 1.91-2.00x |
| to_double vs from_chars | 18.1 | 35.9 | 1.98x | 1.97-2.02x |
| builder (reserved) vs += (reserved) | 2.1 | 4.6 | 2.22x | 1.78-2.32x |
| builder vs += | 2.1 | 4.7 | 2.22x | 2.21-2.24x |
| from_slice vs string(string_view) | 4.1 | 9.0 | 2.24x | 2.21-2.34x |
| concat vs to_string | 10.2 | 23.8 | 2.34x | 2.25-2.38x |
| substr vs substr | 3.5 | 8.2 | 2.36x | 2.31-4.14x |
| to_double vs stod | 18.3 | 55.3 | 3.02x | 2.87-3.05x |
| fmt vs snprintf | 35.1 | 106.7 | 3.05x | 3.04-3.10x |
| hash cached vs std::hash | 1.0 | 3.3 | 3.22x | 3.20-3.26x |
| to_i64 vs stoll | 12.3 | 41.7 | 3.38x | 0.73-3.45x |
| to_u64 vs stoull | 11.9 | 41.0 | 3.44x | 3.23-3.48x |
| count vs find loop | 7.8 | 31.3 | 3.99x | 3.11-4.10x |
| join vs reserve+append | 2.6 | 11.4 | 4.34x | 2.51-4.40x |
| intern_slice vs unordered_set | 15.8 | 84.0 | 5.35x | 5.22-5.50x |
| sub vs string_view::substr | 0.5 | 4.0 | 7.40x | 7.19-7.51x |

### 64-byte pieces

Only `find_char` (a call against an inlined `memchr`) and the length row
above lose. Everything else wins, up to 23x on `find`/`contains`.

| operation | mystr | std | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| find_char vs find(char) | 4.3 | 3.7 | 0.88x | 0.85-0.89x |
| read file vs std::string | 67700.0 | 67210.4 | 1.00x | 0.99-1.03x |
| trim_right vs string_view trim | 4.7 | 4.8 | 1.01x | 0.82-1.05x |
| cmp vs compare | 3.6 | 3.7 | 1.02x | 1.02-1.04x |
| cmp_lex vs compare | 3.6 | 3.7 | 1.03x | 1.02-1.04x |
| eq_cstr vs == const char* | 9.0 | 9.2 | 1.03x | 1.02-1.09x |
| trim_left vs string_view trim | 4.3 | 4.6 | 1.08x | 0.58-1.16x |
| builder (reserved) vs += (reserved) | 5.6 | 6.3 | 1.13x | 1.12-1.14x |
| intern vs std::unordered_set | 45.9 | 52.1 | 1.13x | 1.06-1.14x |
| builder vs += | 5.6 | 6.5 | 1.14x | 1.09-1.17x |
| ends_with vs ends_with | 1.4 | 1.6 | 1.14x | 1.11-2.34x |
| slice_trim vs string_view trim | 6.5 | 7.3 | 1.14x | 1.06-1.16x |
| to_u64 vs from_chars | 15.3 | 17.8 | 1.16x | 0.65-1.20x |
| slice_to_u64 vs from_chars | 15.1 | 17.7 | 1.17x | 1.03-1.20x |
| starts_with vs starts_with | 1.4 | 1.6 | 1.17x | 1.14-1.24x |
| trim vs string_view trim | 6.2 | 7.4 | 1.19x | 1.15-1.23x |
| cmp_nocase vs lexicographical_compare | 6.2 | 7.9 | 1.26x | 1.20-1.26x |
| find_any vs find_first_of | 3.7 | 4.7 | 1.26x | 1.25-1.31x |
| from_u32 vs to_string | 11.4 | 14.6 | 1.28x | 1.24-1.30x |
| slice_to_i64 vs from_chars | 16.9 | 21.9 | 1.29x | 0.82-1.33x |
| to_i64 vs from_chars | 16.4 | 21.6 | 1.32x | 0.68-1.35x |
| sort (mystr_sort) vs std::sort | 98.2 | 132.1 | 1.34x | 1.34-1.40x |
| eq_nocase vs std::equal | 4.7 | 6.6 | 1.39x | 1.38-1.41x |
| fmt vs std::format | 35.1 | 51.3 | 1.46x | 1.40-1.47x |
| split_next vs find loop | 119.1 | 187.7 | 1.57x | 1.56-3.24x |
| from_i64 vs to_string | 11.2 | 17.8 | 1.59x | 1.30-1.60x |
| from_i32 vs to_string | 10.1 | 16.4 | 1.61x | 1.57-1.63x |
| split vs string_view split | 121.2 | 199.5 | 1.64x | 1.63-1.66x |
| sort (std::sort+cmp) vs std::sort | 79.4 | 132.5 | 1.66x | 1.62-1.73x |
| to_double vs from_chars | 21.0 | 36.2 | 1.71x | 1.24-1.84x |
| eq vs == | 2.2 | 3.8 | 1.73x | 1.69-1.75x |
| from_slice vs string(string_view) | 5.0 | 9.0 | 1.80x | 1.75-1.93x |
| slice_to_double vs from_chars | 20.0 | 35.9 | 1.80x | 1.72-1.85x |
| rfind vs rfind | 11.9 | 22.7 | 1.89x | 1.88-1.98x |
| concat vs to_string | 10.0 | 24.0 | 2.40x | 1.31-2.43x |
| rfind_char vs rfind(char) | 8.6 | 21.1 | 2.48x | 2.43-2.63x |
| to_i64 vs stoll | 16.7 | 41.5 | 2.48x | 2.09-2.50x |
| to_upper vs std::transform | 18.7 | 47.3 | 2.53x | 2.49-3.46x |
| to_lower vs std::transform | 18.2 | 47.0 | 2.58x | 2.57-2.64x |
| to_u64 vs stoull | 15.8 | 41.1 | 2.61x | 1.51-2.82x |
| join vs reserve+append | 5.9 | 15.7 | 2.70x | 2.50-2.82x |
| to_double vs stod | 19.7 | 55.0 | 2.81x | 1.61-2.86x |
| fmt vs snprintf | 35.2 | 106.4 | 3.03x | 2.69-3.47x |
| sub vs string_view::substr | 1.2 | 3.9 | 3.16x | 3.09-3.20x |
| hash vs std::hash | 15.6 | 50.1 | 3.19x | 2.73-3.38x |
| push_str vs string() | 14.4 | 47.3 | 3.32x | 3.25-3.81x |
| substr vs substr | 10.5 | 39.2 | 3.74x | 3.72-3.77x |
| intern_slice vs unordered_set | 18.9 | 84.5 | 4.44x | 4.32-4.62x |
| new vs std::string | 9.2 | 40.2 | 4.50x | 4.36-6.41x |
| hash cached vs std::hash | 1.3 | 6.2 | 4.78x | 4.73-4.84x |
| count vs find loop | 50.6 | 867.2 | 17.23x | 17.03-17.39x |
| find_from vs find(pos) | 34.6 | 745.1 | 21.70x | 21.13-36.70x |
| contains vs contains | 32.6 | 740.7 | 22.85x | 19.42-23.03x |
| find vs find | 32.5 | 748.6 | 23.20x | 22.64-26.01x |

## What was tried and rejected (measured)

- Word-at-a-time `trim_range`: slower at 64 B; the compiler's byte loop
  already lays out well. Reverted.
- Word-at-a-time `to_upper`/`to_lower`: 2.1 ns byte loop against 5.5 ns word
  loop (0.38x). Reverted. (Strings with no letter are now a plain word
  copy; that one stayed.)
- libc `memmem` for substring search: 13.4 ns against 4.1 ns at 64 B (a call
  per short haystack), though it won 275 vs 467 ns on long ones. Reverted.
- A short-haystack gate before the two-byte-first/last loop: 5.5 to 6.2 ns;
  the extra branch costs more than it saves. Reverted. The short-haystack
  path that stayed checks the first and last byte, then the middle by
  `memcmp`, for haystacks too short for the word loop.
- `to_*` reading a NUL-terminated copy: 12.6 ns against 9.3 ns parsing in
  place. Reverted.

## Notes

- `write file` excluded (0.93-1.01x at 8 B, 0.89-1.06x at 64 B across runs; disk-bound).
- Mac clang, C++23 only; the C++17 and Windows columns were not rerun.
- Raw output: five runs of
  `.claude/skills/benchmark-toolchains/scripts/bench.sh --release clang 23`.
