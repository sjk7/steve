# mystr vs std::string — Windows MSVC, C++23, median of 5 runs

Generated 2026-12-12 on an Apple M1, **on mains power, Low Power Mode off**,
with the real MSVC compiler (cl 19.52, Visual Studio 2022 17.14) running
under Wine 11.23 on Windows-on-ARM emulation: timings are Windows x64 code
emulated on the M1's ARM cores, not Apple-silicon-optimised code. Library
and harness both built by cl itself, `cl /O2 /Ob2 /DNDEBUG` with link-time
code generation (`/GL /LTCG`) and the static runtime (`/MT`), Release.
**No clang-cl**: MSVC's own front end and back end. Build tree
`build/msvc-wine-release`, C++23 only (`MYMEM_BENCH_CXX_STANDARD=23`).

50,000 calls per row, median of 5 within a run, **median of five whole
runs**, with the range across them; 113 rows per piece size. `--checks`
passes: both sides make the same bytes. Library at `cfbfb4c`, harness at
`0f244bb`.

The comparison is against **std::string in MSVC's STL**: a 15-byte
small-string buffer, so 8 bytes stay in the object and 64 bytes go to the
heap. Losses (under 1x) are in bold. A **†** after a loss means some of
the five runs won, so that loss is within noise. Each page opens with its
losses, largest loss first, then the full table; the other piece size is
its own page.

## Losses, largest first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 631,395.0 | 640,440.0 | **0.98x** † | 0.89-1.07x |

## 64-byte pieces (std::string on the heap), worst first

At 64 bytes std::string allocates on the heap for every piece, and that
allocation dominates the rows that make a string: `new` (3.8x), `concat`
(3.7x), `push_str` (2.3x) and `builder` (1.6x) are all mostly "mystr takes
it from the arena, std calls operator new". The one loss left is the file
write, and it is within noise.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 631,395.0 | 640,440.0 | **0.98x** † | 0.89-1.07x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.00x | 1.00-1.00x |
| read file vs std::string | 115,035.0 | 114,120.0 | 1.00x | 0.98-1.01x |
| slice_to_u64 vs from_chars | 5.9 | 6.4 | 1.10x | 1.08-1.10x |
| to_i64 vs from_chars | 6.7 | 7.6 | 1.13x | 1.13-1.13x |
| slice_to_i64 vs from_chars | 6.7 | 7.7 | 1.13x | 1.13-1.15x |
| split_strs vs vector<string> | 209.7 | 251.1 | 1.19x | 1.17-1.24x |
| to_u64 vs from_chars | 5.3 | 6.4 | 1.21x | 1.21-1.23x |
| ends_with_nocase (hit) vs std::equal | 2.3 | 3.1 | 1.30x | 1.24-1.35x |
| ends_with_nocase (miss) vs std::equal | 2.3 | 3.1 | 1.30x | 1.29-1.35x |
| fields vs string_view loop | 69.0 | 96.5 | 1.39x | 1.37-1.44x |
| wrap 20 vs greedy loop | 106.5 | 150.3 | 1.41x | 1.34-1.46x |
| cmp_natural vs typical | 13.1 | 20.7 | 1.56x | 1.41-1.66x |
| builder vs += | 11.7 | 19.5 | 1.58x | 1.49-1.80x |
| split_next vs find loop | 111.2 | 178.5 | 1.60x | 1.57-1.66x |
| sort (mystr_sort) vs std::sort | 100.2 | 164.0 | 1.67x | 1.62-1.68x |
| sub vs string_view::substr | 1.0 | 1.7 | 1.70x | 1.70-1.70x |
| from_u32 vs to_string | 13.3 | 23.1 | 1.74x | 1.74-1.78x |
| sort (std::sort+cmp) vs std::sort | 94.8 | 167.2 | 1.75x | 1.71-1.81x |
| find_char (hit) vs find(char) | 3.5 | 6.6 | 1.80x | 1.74-2.26x |
| find_char (miss) vs find(char) | 6.6 | 16.8 | 2.51x | 2.48-2.74x |
| builder (reserved) vs += (reserved) | 10.2 | 18.3 | 1.81x | 1.71-2.10x |
| rfind_char (hit) vs rfind(char) | 8.0 | 14.8 | 1.85x | 1.80-1.94x |
| rfind_char (miss) vs rfind(char) | 7.4 | 14.4 | 1.95x | 1.78-2.08x |
| rfind (hit) vs rfind | 10.3 | 19.2 | 1.86x | 1.84-2.02x |
| rfind (miss) vs rfind | 9.5 | 19.7 | 2.07x | 1.97-2.27x |
| starts_with_nocase (hit) vs std::equal | 1.2 | 2.3 | 1.92x | 1.83-2.08x |
| starts_with_nocase (miss) vs std::equal | 1.2 | 2.3 | 1.92x | 1.83-2.18x |
| from_i64 vs to_string | 11.2 | 22.0 | 1.97x | 1.94-1.98x |
| from_slice vs string(string_view) | 4.8 | 9.5 | 1.98x | 1.65-2.18x |
| fmt vs snprintf | 38.8 | 79.4 | 2.01x | 1.94-2.10x |
| eq_nocase vs std::equal | 4.1 | 8.4 | 2.02x | 1.95-2.05x |
| cmp_nocase vs lexicographical_compare | 6.1 | 12.3 | 2.03x | 2.02-2.13x |
| cmp_lex vs compare | 2.1 | 4.6 | 2.19x | 2.05-2.57x |
| from_i32 vs to_string | 8.9 | 20.0 | 2.25x | 2.25-2.27x |
| url_encode vs loop | 74.2 | 169.4 | 2.28x | 2.22-2.38x |
| push_str vs string() | 37.1 | 84.2 | 2.34x | 2.15-2.36x |
| starts_with (hit) vs starts_with | 0.9 | 2.3 | 2.56x | 2.33-2.67x |
| starts_with (miss) vs starts_with | 0.9 | 2.2 | 2.44x | 2.44-2.56x |
| ends_with (hit) vs ends_with | 1.1 | 2.7 | 2.45x | 2.36-3.64x |
| ends_with (miss) vs ends_with | 1.1 | 2.7 | 2.45x | 2.36-2.55x |
| cmp vs compare | 1.8 | 4.5 | 2.50x | 2.44-2.89x |
| rcut (hit) vs rfind + views | 8.5 | 21.3 | 2.51x | 2.24-2.74x |
| rcut (miss) vs rfind + views | 7.7 | 20.2 | 2.58x | 2.49-3.26x |
| intern vs std::unordered_set | 62.5 | 168.6 | 2.66x | 2.52-3.01x |
| find_nocase (hit) vs std::search | 4.0 | 10.9 | 2.73x | 2.59-3.24x |
| find_nocase (miss) vs std::search | 29.8 | 299.8 | 10.07x | 9.26-10.18x |
| cut (hit) vs find + views | 4.1 | 11.8 | 2.88x | 2.73-3.29x |
| cut (miss) vs find + views | 7.0 | 19.9 | 2.84x | 2.67-3.81x |
| from_base64 vs table loop | 72.2 | 211.7 | 2.91x | 2.89-3.12x |
| fmt vs std::format | 38.6 | 117.9 | 2.98x | 2.86-3.44x |
| to_base64 vs table loop | 56.9 | 178.0 | 3.13x | 3.10-3.18x |
| eq vs == | 1.5 | 4.8 | 3.20x | 2.82-3.40x |
| trim_suffix (hit) vs compare | 1.1 | 3.8 | 3.45x | 3.36-5.09x |
| trim_suffix (miss) vs compare | 1.1 | 3.8 | 3.60x | 3.33-4.09x |
| trim_prefix (hit) vs compare | 1.0 | 3.2 | 3.56x | 3.20-4.00x |
| trim_prefix (miss) vs compare | 0.9 | 3.3 | 3.56x | 3.30-3.78x |
| replace_all (grow) vs find/append | 32.5 | 115.9 | 3.57x | 3.49-3.57x |
| split_strs intern vs unordered_set | 285.5 | 1,024.1 | 3.59x | 3.48-3.64x |
| concat vs to_string | 9.4 | 34.4 | 3.66x | 3.65-3.69x |
| new vs std::string | 22.9 | 88.1 | 3.78x | 3.65-4.05x |
| join vs reserve+append | 6.5 | 25.5 | 3.88x | 2.96-5.28x |
| hash vs std::hash | 34.9 | 140.8 | 3.93x | 3.27-4.40x |
| eq_cstr vs == const char* | 5.9 | 23.5 | 4.00x | 3.72-4.21x |
| from_hex vs table loop | 43.6 | 203.5 | 4.66x | 4.60-4.68x |
| split vs string_view split | 37.5 | 184.5 | 4.92x | 4.83-5.09x |
| utf8_len vs count_if | 10.4 | 52.3 | 5.03x | 4.93-6.39x |
| escape_json (some) vs switch loop | 35.9 | 173.7 | 5.18x | 4.26-5.49x |
| replace_first vs find/replace | 17.0 | 91.4 | 5.40x | 5.19-5.61x |
| lines vs string_view loop | 33.9 | 185.4 | 5.47x | 5.33-5.49x |
| to_i64 vs stoll | 6.7 | 40.4 | 6.03x | 5.94-6.12x |
| to_hex vs table loop | 29.4 | 184.4 | 6.29x | 6.13-6.39x |
| intern_slice vs unordered_set | 11.7 | 76.1 | 6.37x | 6.01-6.59x |
| repeat x4 vs += loop | 17.5 | 127.6 | 6.98x | 6.95-8.03x |
| escape_json (none) vs switch loop | 22.7 | 159.3 | 7.05x | 6.47-7.58x |
| unescape_json vs switch loop | 26.4 | 189.9 | 7.12x | 6.72-8.08x |
| url_decode vs loop | 19.8 | 147.2 | 7.43x | 7.36-7.45x |
| to_double vs from_chars | 11.0 | 82.9 | 7.47x | 7.45-7.69x |
| slice_to_double vs from_chars | 11.1 | 83.1 | 7.49x | 7.22-7.69x |
| to_upper vs std::transform | 13.7 | 105.8 | 7.76x | 7.50-8.24x |
| to_u64 vs stoull | 5.3 | 42.6 | 7.94x | 7.10-8.60x |
| to_lower vs std::transform | 13.7 | 121.7 | 8.82x | 8.45-10.13x |
| pad_left vs string(n, c) + s | 8.9 | 89.6 | 9.74x | 8.24-10.59x |
| glob (hit) vs fnmatch | 15.9 | 159.0 | 9.86x | 9.69-10.11x |
| glob (miss) vs fnmatch | 4.8 | 90.1 | 18.77x | 18.48-20.35x |
| substr vs substr | 7.2 | 72.4 | 10.07x | 9.57-10.66x |
| to_double vs stod | 11.0 | 132.6 | 11.95x | 11.79-12.46x |
| reverse vs string(rbegin, rend) | 8.6 | 106.5 | 12.28x | 11.90-12.87x |
| replace_char vs std::replace | 8.1 | 108.7 | 13.39x | 13.23-13.56x |
| count vs find loop | 29.9 | 521.1 | 17.44x | 17.22-17.49x |
| rfind_not_any (hit) vs find_last_not_of | 7.4 | 1,628.4 | 222.51x | 219.50-229.00x |
| rfind_not_any (miss) vs find_last_not_of | 85.4 | 1,909.5 | 22.35x | 22.26-22.64x |
| find_not_any (hit) vs find_first_not_of | 1.9 | 449.7 | 235.37x | 222.55-236.89x |
| find_not_any (miss) vs find_first_not_of | 83.0 | 1,867.9 | 22.48x | 22.26-22.94x |
| utf8_valid vs byte loop | 2.5 | 64.7 | 25.88x | 23.96-28.20x |
| hash cached vs std::hash | 0.9 | 50.6 | 56.22x | 55.00-64.89x |
| replace_all (shrink) vs find/append | 159.0 | 12,170.0 | 76.66x | 75.82-77.66x |
| trim_chars vs find_first/last_not_of | 9.3 | 836.8 | 89.91x | 86.27-90.20x |
| trim vs string_view trim | 5.9 | 901.8 | 153.07x | 147.92-157.42x |
| slice_trim vs string_view trim | 5.8 | 899.7 | 155.10x | 132.31-161.37x |
| find_any (hit) vs find_first_of | 2.4 | 453.3 | 188.62x | 182.32-189.96x |
| find_any (miss) vs find_first_of | 10.1 | 1,587.9 | 157.55x | 154.34-158.79x |
| rfind_any (hit) vs find_last_of | 10.3 | 1,639.7 | 159.19x | 152.05-165.33x |
| rfind_any (miss) vs find_last_of | 9.7 | 1,631.3 | 169.93x | 166.39-170.47x |
| find_from (hit) vs find(pos) | 2.6 | 598.8 | 231.31x | 227.73-239.76x |
| find_from (miss) vs find(pos) | 16.3 | 2,748.3 | 168.47x | 165.56-175.12x |
| find (hit) vs find | 2.4 | 587.0 | 243.54x | 235.44-247.13x |
| find (miss) vs find | 14.9 | 2,741.8 | 184.01x | 177.84-185.26x |
| trim_left vs string_view trim | 2.6 | 482.4 | 185.54x | 184.31-194.46x |
| contains (hit) vs contains | 2.3 | 590.4 | 256.70x | 255.91-258.22x |
| contains (miss) vs contains | 14.4 | 2,737.4 | 190.38x | 188.61-193.36x |
| trim_right vs string_view trim | 2.6 | 522.8 | 200.77x | 192.70-203.00x |
| edit_distance vs vector row | 55.7 | 11,892.2 | 213.80x | 213.05-214.66x |

## Notes

### What changed since the previous MSVC page

Five of the twelve 8-byte losses became wins; each was measured with
`--only` before and after:

- `cut (miss)` 0.75x to 2.42x, `cut (hit)` 0.96x to 2.13x, `rcut (hit)`
  0.95x to 3.42x: a one-byte separator now takes `find_byte` directly.
  `find_in`'s dispatch for it was an out-of-line call, which at 8 bytes
  was most of the row.
- `to_i64`/`slice_to_i64` 0.70x to 1.13x, `to_u64` 0.84x to 1.21x,
  `slice_to_u64` 0.84x to 1.10x: `parse_digits19` validates and
  accumulates in one pass (at 19 digits nothing can overflow before the
  limit is checked).
- `ends_with_nocase` 0.54x to 0.64x/0.73x and `starts_with_nocase` 0.75x
  to 1.18x: MSVC does not inline a function whose address is taken for
  `mystr_hot_functions`, which is what the table did to these two, so on
  MSVC they are now ordinary functions over an always-inlined body and are
  out of the table. `equal_nocase` also compares up to eight bytes as one
  word on MSVC.
- `replace_first` 0.82x to 0.97x: a short separator or replacement is
  counted without `strlen` (`small_len`).
- `fields` 0.62x to 0.85x: the scan helpers (`fields_into`, `split_into`,
  `lines_into`) are always inlined, and removing the two table entries
  above also helped.

### Reading the slow std rows

- `trim` (about 150x) and `slice_trim` (about 155x) time `find_first_not_of`
  / `find_last_not_of` on a `std::string_view`: on MSVC the same 64-byte
  string through `std::string` takes 61 ns (the `trim_chars` row), so the
  gap is std's view-based scan, not a mystr win to quote.
- The file rows tie (0.98-1.00x) and are bound by Wine's file system and
  the 1 MiB copy.
- `len` reads the first 1,024 strings over and over on both sides, so it
  times one load per call: 0.7 ns, a tie.
- `hash cached` is a feature std lacks: mystr hashes once, at creation.

### Build and harness

- MSVC's C compiler has no `_Static_assert` outside C11, so the library's
  layout checks use `MYMEM_STATIC_ASSERT`; no code path changed.
- Checks cover the timed needles for `ends_with_nocase`, `rfind_any`,
  `cut`/`rcut` and `fields`.
- Raw output: five runs of
  `build/msvc-wine-release/bindings/cpp/mystr_bench_test.exe` under Wine
  (`build/msvc-bench-run3.txt`).
