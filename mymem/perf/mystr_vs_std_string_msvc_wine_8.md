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
| ends_with_nocase (miss) vs std::equal | 2.2 | 1.4 | **0.64x** | 0.64-0.64x |
| ends_with_nocase (hit) vs std::equal | 2.2 | 1.6 | **0.73x** | 0.57-0.73x |
| glob (hit) vs fnmatch | 17.6 | 14.7 | **0.83x** | 0.82-0.84x |
| fields vs string_view loop | 11.3 | 9.6 | **0.85x** | 0.84-0.86x |
| split_strs vs vector<string> | 36.9 | 32.6 | **0.89x** | 0.88-0.94x |
| starts_with_nocase (miss) vs std::equal | 1.1 | 1.0 | **0.91x** | 0.91-0.91x |
| replace_first vs find/replace | 16.4 | 15.8 | **0.97x** † | 0.96-1.00x |
| read file vs std::string | 118,340.0 | 117,945.0 | **0.99x** | 0.98-1.00x |

## 8-byte pieces (std::string in its SSO buffer), worst first

At 8 bytes std::string stays in its 15-byte SSO buffer and never calls
operator new, so the rows that make a string win less than at 64 B but
still win: `new` 3.1x, `concat` 3.7x, `builder` 1.9x.

Seven rows are still under 1x, plus `read file` (0.99x, a tie).
`ends_with_nocase` (0.64x/0.73x) is the largest: std's `std::equal` over two bytes inlines to two compares, and
mystr's second byte still costs about 0.6 ns after the word compare that
fixed the first (0.29x before). `fields` (0.85x) pays an out-of-line call
and an arena push the string_view loop does not have; `glob` (0.83x) is
MSVC's `fnmatch`, which is a fast hand-written matcher, against mystr's
pattern split and segment searches; `split_strs` (0.89x) makes one arena
string a piece against `std::vector<std::string>`'s SSO; `replace_first`
(0.97x) is a tie.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with_nocase (hit) vs std::equal | 2.2 | 1.6 | **0.73x** | 0.57-0.73x |
| ends_with_nocase (miss) vs std::equal | 2.2 | 1.4 | **0.64x** | 0.64-0.64x |
| glob (hit) vs fnmatch | 17.6 | 14.7 | **0.83x** | 0.82-0.84x |
| glob (miss) vs fnmatch | 4.8 | 14.7 | 3.06x | 2.98-3.08x |
| fields vs string_view loop | 11.3 | 9.6 | **0.85x** | 0.84-0.86x |
| split_strs vs vector<string> | 36.9 | 32.6 | **0.89x** | 0.88-0.94x |
| starts_with_nocase (hit) vs std::equal | 1.1 | 1.3 | 1.18x | 1.08-1.18x |
| starts_with_nocase (miss) vs std::equal | 1.1 | 1.0 | **0.91x** | 0.91-0.91x |
| replace_first vs find/replace | 16.4 | 15.8 | **0.97x** † | 0.96-1.00x |
| read file vs std::string | 118,340.0 | 117,945.0 | **0.99x** | 0.98-1.00x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.00x | 1.00-1.00x |
| write file vs std::string | 713,280.0 | 787,100.0 | 1.04x | 0.79-1.10x |
| split_next vs find loop | 14.2 | 15.6 | 1.10x | 1.09-1.42x |
| slice_to_u64 vs from_chars | 5.8 | 6.4 | 1.10x | 1.07-1.12x |
| replace_all (shrink) vs find/append | 31.0 | 34.7 | 1.12x | 1.11-1.12x |
| to_i64 vs from_chars | 6.7 | 7.7 | 1.13x | 1.12-1.16x |
| slice_to_i64 vs from_chars | 6.7 | 7.6 | 1.13x | 1.12-1.13x |
| to_u64 vs from_chars | 5.3 | 6.4 | 1.21x | 1.20-1.25x |
| cmp_nocase vs lexicographical_compare | 6.0 | 8.1 | 1.33x | 1.33-1.36x |
| sort (std::sort+cmp) vs std::sort | 57.7 | 81.0 | 1.40x | 1.37-1.41x |
| intern vs std::unordered_set | 21.6 | 30.7 | 1.41x | 1.31-1.45x |
| eq_nocase vs std::equal | 4.1 | 5.8 | 1.41x | 1.41-1.44x |
| split vs string_view split | 12.5 | 17.9 | 1.42x | 1.40-1.46x |
| starts_with (hit) vs starts_with | 0.7 | 1.0 | 1.43x | 1.43-1.43x |
| starts_with (miss) vs starts_with | 0.7 | 1.0 | 1.43x | 1.43-1.43x |
| cmp_natural vs typical | 12.8 | 18.6 | 1.46x | 1.45-1.47x |
| trim_chars vs find_first/last_not_of | 9.3 | 13.7 | 1.48x | 1.40-1.59x |
| replace_all (grow) vs find/append | 25.4 | 38.7 | 1.49x | 1.44-1.53x |
| ends_with (hit) vs ends_with | 0.8 | 1.2 | 1.50x | 1.50-1.50x |
| ends_with (miss) vs ends_with | 0.8 | 1.2 | 1.50x | 1.50-1.50x |
| replace_char vs std::replace | 8.4 | 13.3 | 1.54x | 1.54-1.60x |
| find_char (hit) vs find(char) | 3.3 | 5.1 | 1.55x | 1.55-1.58x |
| find_char (miss) vs find(char) | 3.1 | 6.6 | 2.13x | 2.03-2.13x |
| sort (mystr_sort) vs std::sort | 51.6 | 80.4 | 1.55x | 1.54-1.58x |
| lines vs string_view loop | 7.9 | 12.4 | 1.57x | 1.49-1.61x |
| find_nocase (hit) vs std::search | 5.1 | 9.8 | 1.92x | 1.92-1.94x |
| find_nocase (miss) vs std::search | 7.2 | 11.6 | 1.61x | 1.59-1.61x |
| cmp_lex vs compare | 1.9 | 3.2 | 1.68x | 1.52-1.79x |
| to_base64 vs table loop | 13.0 | 22.5 | 1.73x | 1.68-1.80x |
| from_u32 vs to_string | 13.6 | 23.5 | 1.74x | 1.69-1.76x |
| push_str vs string() | 5.4 | 9.9 | 1.78x | 1.77-2.04x |
| trim_prefix (hit) vs compare | 0.8 | 1.5 | 1.88x | 1.88-2.00x |
| trim_prefix (miss) vs compare | 0.7 | 1.4 | 2.00x | 1.40-2.00x |
| builder vs += | 2.4 | 4.6 | 1.92x | 1.75-2.65x |
| from_slice vs string(string_view) | 4.9 | 9.4 | 1.92x | 1.83-2.30x |
| from_i64 vs to_string | 11.4 | 22.8 | 1.96x | 1.93-2.03x |
| fmt vs snprintf | 39.0 | 77.4 | 1.98x | 1.93-2.13x |
| sub vs string_view::substr | 0.8 | 1.6 | 2.00x | 2.00-2.12x |
| find_from (hit) vs find(pos) | 3.5 | 7.0 | 2.03x | 1.94-2.06x |
| find_from (miss) vs find(pos) | 3.0 | 8.2 | 2.73x | 2.68-2.84x |
| utf8_len vs count_if | 2.5 | 5.3 | 2.12x | 1.96-2.16x |
| cmp vs compare | 1.6 | 3.2 | 2.12x | 2.00-2.13x |
| trim_suffix (hit) vs compare | 0.8 | 1.7 | 2.12x | 1.89-2.12x |
| trim_suffix (miss) vs compare | 0.8 | 1.7 | 2.12x | 2.12-2.25x |
| cut (hit) vs find + views | 3.8 | 8.1 | 2.13x | 2.11-2.16x |
| cut (miss) vs find + views | 3.6 | 8.7 | 2.42x | 2.41-2.44x |
| from_i32 vs to_string | 9.1 | 20.0 | 2.24x | 2.16-2.25x |
| find_not_any (hit) vs find_first_not_of | 2.0 | 4.5 | 2.25x | 2.14-2.35x |
| find_not_any (miss) vs find_first_not_of | 21.2 | 429.4 | 20.32x | 20.15-20.42x |
| reverse vs string(rbegin, rend) | 5.3 | 12.1 | 2.26x | 2.24-2.34x |
| rfind_char (hit) vs rfind(char) | 2.2 | 5.1 | 2.32x | 2.26-2.32x |
| rfind_char (miss) vs rfind(char) | 1.6 | 7.5 | 4.69x | 4.69-4.88x |
| eq vs == | 1.5 | 3.5 | 2.33x | 0.82-2.40x |
| to_upper vs std::transform | 5.0 | 12.8 | 2.54x | 2.29-2.56x |
| to_lower vs std::transform | 5.0 | 12.7 | 2.54x | 2.50-2.58x |
| rfind_not_any (hit) vs find_last_not_of | 1.8 | 4.7 | 2.61x | 2.56-2.95x |
| rfind_not_any (miss) vs find_last_not_of | 20.3 | 430.8 | 21.16x | 20.73-21.23x |
| substr vs substr | 5.5 | 14.4 | 2.62x | 2.41-2.78x |
| eq_cstr vs == const char* | 1.9 | 5.5 | 2.84x | 2.70-2.89x |
| fmt vs std::format | 38.7 | 119.2 | 2.99x | 2.76-3.30x |
| new vs std::string | 3.2 | 9.8 | 3.06x | 2.97-3.12x |
| builder (reserved) vs += (reserved) | 1.5 | 4.6 | 3.07x | 2.80-4.07x |
| find_any (hit) vs find_first_of | 2.6 | 8.0 | 3.08x | 3.08-3.35x |
| find_any (miss) vs find_first_of | 1.7 | 8.7 | 5.12x | 5.06-5.24x |
| split_strs intern vs unordered_set | 55.5 | 175.1 | 3.16x | 2.83-3.22x |
| find (hit) vs find | 2.7 | 8.5 | 3.22x | 3.11-3.27x |
| find (miss) vs find | 2.7 | 9.7 | 3.56x | 3.54-3.62x |
| url_encode vs loop | 19.2 | 62.7 | 3.27x | 3.21-3.33x |
| contains (hit) vs contains | 2.5 | 8.3 | 3.32x | 3.28-3.32x |
| contains (miss) vs contains | 2.0 | 9.5 | 4.75x | 4.70-4.80x |
| rcut (hit) vs rfind + views | 2.6 | 9.0 | 3.42x | 3.30-3.50x |
| rcut (miss) vs rfind + views | 1.9 | 10.4 | 5.47x | 5.47-5.74x |
| wrap 20 vs greedy loop | 4.9 | 16.8 | 3.43x | 3.23-3.51x |
| rfind_any (hit) vs find_last_of | 2.1 | 7.4 | 3.52x | 3.43-3.68x |
| rfind_any (miss) vs find_last_of | 1.6 | 9.0 | 5.62x | 5.62-6.00x |
| join vs reserve+append | 2.7 | 9.9 | 3.67x | 3.52-4.26x |
| concat vs to_string | 9.5 | 35.0 | 3.67x | 3.62-3.74x |
| rfind (hit) vs rfind | 2.5 | 10.5 | 4.20x | 4.04-4.46x |
| rfind (miss) vs rfind | 1.9 | 10.8 | 5.68x | 5.63-5.79x |
| count vs find loop | 5.8 | 24.4 | 4.21x | 4.21-4.27x |
| hash vs std::hash | 4.6 | 19.6 | 4.24x | 4.15-4.33x |
| utf8_valid vs byte loop | 1.4 | 6.1 | 4.36x | 4.36-4.36x |
| from_base64 vs table loop | 17.4 | 77.3 | 4.45x | 4.42-4.60x |
| escape_json (some) vs switch loop | 17.8 | 80.1 | 4.58x | 3.14-5.33x |
| hash cached vs std::hash | 0.7 | 3.6 | 5.14x | 5.00-5.14x |
| url_decode vs loop | 14.6 | 79.2 | 5.40x | 5.28-5.48x |
| unescape_json vs switch loop | 16.7 | 91.3 | 5.43x | 5.25-5.68x |
| repeat x4 vs += loop | 11.4 | 62.2 | 5.48x | 5.21-5.74x |
| to_i64 vs stoll | 6.7 | 40.4 | 6.03x | 6.00-6.31x |
| intern_slice vs unordered_set | 11.6 | 75.6 | 6.45x | 6.14-6.59x |
| from_hex vs table loop | 10.4 | 68.5 | 6.59x | 6.50-6.82x |
| pad_left vs string(n, c) + s | 8.6 | 60.8 | 6.99x | 5.45-7.60x |
| slice_to_double vs from_chars | 11.1 | 82.5 | 7.34x | 7.05-7.52x |
| to_double vs from_chars | 11.0 | 82.2 | 7.50x | 7.39-7.73x |
| to_hex vs table loop | 7.9 | 62.4 | 7.90x | 7.81-7.91x |
| to_u64 vs stoull | 5.3 | 42.3 | 7.94x | 7.69-8.58x |
| escape_json (none) vs switch loop | 7.4 | 66.4 | 8.97x | 8.39-10.44x |
| to_double vs stod | 10.9 | 133.3 | 12.23x | 11.97-12.26x |
| edit_distance vs vector row | 16.1 | 211.3 | 13.12x | 12.91-15.65x |
| slice_trim vs string_view trim | 5.9 | 853.0 | 144.73x | 129.30-148.63x |
| trim vs string_view trim | 5.7 | 855.5 | 150.09x | 137.50-155.46x |
| trim_left vs string_view trim | 2.6 | 425.5 | 163.65x | 162.19-166.62x |
| trim_right vs string_view trim | 2.6 | 448.9 | 172.65x | 172.54-181.77x |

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
