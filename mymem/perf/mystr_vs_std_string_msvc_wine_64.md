# mystr vs std::string — Windows MSVC, C++23, 64-byte pieces, median of 5 runs

Generated 2026-12-13 on an Apple M1, **on mains power, Low Power Mode off**,
with the real MSVC compiler (cl 19.52, Visual Studio 2022 17.14) running
under Wine 11.23 on Windows-on-ARM emulation: timings are Windows x64 code
emulated on the M1's ARM cores, not Apple-silicon-optimised code. Library
and harness both built by cl itself, `cl /O2 /Ob2 /DNDEBUG` with link-time
code generation (`/GL /LTCG`) and the static runtime (`/MT`), Release.
**No clang-cl**: MSVC's own front end and back end. Build tree
`build/msvc-wine-release`, C++23 only (`MYMEM_BENCH_CXX_STANDARD=23`).

50,000 calls per row, median of 5 within a run, **median of five whole
runs**, with the range across them; 113 rows per piece size. `--checks`
passes: both sides make the same bytes. Library at `4e2407c`, harness at
`0f244bb`.

The comparison is against **std::string in MSVC's STL**: a 15-byte
small-string buffer, so 8 bytes stay in the object and 64 bytes go to the
heap. Losses (under 1x) are in bold. A **†** after a loss means some of
the five runs won, so that loss is within noise. Each page opens with its
losses, largest loss first, then the full table; the other piece size is
its own page, `mystr_vs_std_string_msvc_wine_8.md`.

## Losses, largest first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 430,420.0 | 436,035.0 | **0.98x** † | 0.94-1.03x |

## 64-byte pieces (std::string on the heap), worst first

At 64 bytes std::string allocates on the heap for every piece, and that
allocation dominates the rows that make a string: `new` (3.8x), `concat`
(3.7x), `push_str` (2.2x) and `builder` (1.6x) are all mostly "mystr takes
it from the arena, std calls operator new". The one loss is `read file`
(0.98x †), within noise; `write file` and `len` tie.

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 430,420.0 | 436,035.0 | **0.98x** † | 0.94-1.03x |
| write file vs std::string | 1,091,045.0 | 1,095,420.0 | 1.00x | 0.99-1.01x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.02x | 1.00-1.04x |
| slice_to_u64 vs from_chars | 5.8 | 6.4 | 1.11x | 1.02-1.12x |
| slice_to_i64 vs from_chars | 6.7 | 7.6 | 1.13x | 1.13-1.15x |
| to_i64 vs from_chars | 6.7 | 7.6 | 1.14x | 1.14-1.14x |
| to_u64 vs from_chars | 5.4 | 6.4 | 1.20x | 1.19-1.23x |
| wrap 20 vs greedy loop | 106.8 | 145.1 | 1.35x | 1.34-1.42x |
| cmp_natural vs typical | 13.4 | 19.0 | 1.42x | 1.39-1.55x |
| split_next vs find loop | 110.9 | 167.9 | 1.52x | 1.49-1.54x |
| builder vs += | 11.1 | 19.0 | 1.57x | 1.55-1.75x |
| sort (mystr_sort) vs std::sort | 97.2 | 163.3 | 1.63x | 1.56-1.85x |
| from_u32 vs to_string | 13.3 | 23.1 | 1.74x | 1.70-1.76x |
| sort (std::sort+cmp) vs std::sort | 93.1 | 179.0 | 1.74x | 1.70-2.17x |
| sub vs string_view::substr | 1.0 | 1.7 | 1.75x | 1.58-1.79x |
| fmt vs snprintf | 43.4 | 79.2 | 1.77x | 1.70-1.95x |
| find_char (hit) vs find(char) | 3.5 | 6.6 | 1.87x | 1.84-1.99x |
| find_char (miss) vs find(char) | 6.7 | 17.5 | 2.62x | 2.46-2.97x |
| builder (reserved) vs += (reserved) | 10.2 | 20.0 | 1.88x | 1.68-2.41x |
| fields vs string_view loop | 51.4 | 96.5 | 1.88x | 1.85-2.03x |
| from_slice vs string(string_view) | 4.8 | 9.2 | 1.92x | 1.79-2.07x |
| rfind_char (hit) vs rfind(char) | 8.0 | 15.2 | 1.93x | 1.82-2.14x |
| rfind_char (miss) vs rfind(char) | 7.4 | 14.1 | 1.93x | 1.79-1.98x |
| from_i64 vs to_string | 11.2 | 22.0 | 1.96x | 1.95-1.96x |
| cmp_nocase vs lexicographical_compare | 6.0 | 12.1 | 2.01x | 2.00-2.05x |
| eq_nocase vs std::equal | 4.2 | 8.5 | 2.03x | 2.01-2.10x |
| rfind (hit) vs rfind | 9.9 | 20.3 | 2.06x | 2.00-2.34x |
| rfind (miss) vs rfind | 9.0 | 19.2 | 2.16x | 2.05-2.54x |
| url_encode vs loop | 73.5 | 156.8 | 2.13x | 2.11-2.15x |
| cmp_lex vs compare | 2.1 | 4.6 | 2.14x | 2.08-2.28x |
| from_i32 vs to_string | 8.9 | 19.8 | 2.24x | 2.22-2.27x |
| push_str vs string() | 39.1 | 88.2 | 2.24x | 2.05-2.46x |
| ends_with_nocase (hit) vs std::equal | 1.3 | 3.1 | 2.28x | 2.27-2.33x |
| ends_with_nocase (miss) vs std::equal | 1.4 | 3.1 | 2.25x | 2.23-2.28x |
| intern vs std::unordered_set | 85.8 | 186.0 | 2.31x | 2.02-3.06x |
| rcut (hit) vs rfind + views | 8.4 | 19.6 | 2.36x | 2.27-4.06x |
| rcut (miss) vs rfind + views | 7.7 | 19.8 | 2.57x | 2.32-3.12x |
| starts_with_nocase (hit) vs std::equal | 0.9 | 2.3 | 2.42x | 2.37-3.01x |
| starts_with_nocase (miss) vs std::equal | 0.9 | 2.4 | 2.63x | 2.45-2.70x |
| starts_with (hit) vs starts_with | 0.9 | 2.6 | 2.85x | 2.76-2.97x |
| starts_with (miss) vs starts_with | 0.9 | 2.3 | 2.46x | 2.39-2.93x |
| ends_with (hit) vs ends_with | 1.1 | 2.7 | 2.49x | 2.37-2.63x |
| ends_with (miss) vs ends_with | 1.0 | 2.8 | 2.63x | 2.52-3.23x |
| cut (hit) vs find + views | 4.1 | 11.9 | 2.92x | 2.83-3.95x |
| cut (miss) vs find + views | 7.0 | 18.4 | 2.64x | 2.58-4.77x |
| cmp vs compare | 1.8 | 4.7 | 2.66x | 2.54-3.17x |
| split_strs vs vector<string> | 90.4 | 248.4 | 2.75x | 2.70-3.34x |
| fmt vs std::format | 43.3 | 121.7 | 2.78x | 2.59-3.04x |
| from_base64 vs table loop | 69.5 | 195.3 | 2.81x | 2.81-2.81x |
| find_nocase (hit) vs std::search | 4.0 | 11.5 | 2.87x | 2.62-2.96x |
| find_nocase (miss) vs std::search | 29.6 | 299.3 | 10.08x | 9.91-10.13x |
| to_base64 vs table loop | 56.9 | 176.4 | 3.09x | 3.04-3.11x |
| eq vs == | 1.6 | 4.9 | 3.20x | 3.14-3.71x |
| trim_prefix (hit) vs compare | 1.0 | 3.3 | 3.39x | 3.33-3.63x |
| trim_prefix (miss) vs compare | 0.9 | 3.2 | 3.48x | 3.41-3.67x |
| trim_suffix (hit) vs compare | 1.1 | 3.8 | 3.51x | 3.43-3.56x |
| trim_suffix (miss) vs compare | 1.0 | 3.8 | 3.61x | 3.35-3.68x |
| replace_all (grow) vs find/append | 32.5 | 118.1 | 3.63x | 3.49-3.71x |
| concat vs to_string | 9.4 | 34.5 | 3.67x | 3.64-3.69x |
| split_strs intern vs unordered_set | 282.8 | 1,037.0 | 3.67x | 3.43-3.78x |
| new vs std::string | 23.3 | 88.3 | 3.78x | 3.59-4.10x |
| join vs reserve+append | 6.5 | 25.9 | 3.83x | 2.98-4.08x |
| hash vs std::hash | 33.9 | 137.4 | 4.03x | 3.29-4.51x |
| eq_cstr vs == const char* | 5.8 | 22.1 | 4.28x | 3.55-5.40x |
| from_hex vs table loop | 43.5 | 201.4 | 4.63x | 4.62-4.77x |
| split vs string_view split | 37.5 | 182.4 | 4.86x | 4.80-4.91x |
| replace_first vs find/replace | 18.6 | 91.0 | 5.14x | 4.61-5.27x |
| lines vs string_view loop | 33.9 | 185.1 | 5.45x | 5.37-5.60x |
| escape_json (some) vs switch loop | 31.2 | 181.0 | 5.50x | 5.38-6.99x |
| utf8_len vs count_if | 10.4 | 57.1 | 5.50x | 4.86-5.77x |
| to_hex vs table loop | 29.5 | 179.7 | 6.10x | 6.05-6.13x |
| repeat x4 vs += loop | 19.1 | 121.2 | 6.52x | 4.79-7.12x |
| intern_slice vs unordered_set | 11.5 | 75.5 | 6.54x | 6.20-6.60x |
| to_double vs from_chars | 11.0 | 73.9 | 6.72x | 6.67-7.04x |
| slice_to_double vs from_chars | 11.1 | 76.8 | 6.73x | 6.55-7.05x |
| to_i64 vs stoll | 6.7 | 46.9 | 7.01x | 6.96-7.79x |
| escape_json (none) vs switch loop | 23.1 | 163.1 | 7.04x | 6.77-7.64x |
| url_decode vs loop | 19.8 | 147.0 | 7.39x | 7.38-7.48x |
| to_upper vs std::transform | 13.6 | 105.6 | 7.70x | 7.65-7.80x |
| unescape_json vs switch loop | 23.7 | 186.8 | 7.88x | 7.12-8.01x |
| to_lower vs std::transform | 13.7 | 118.3 | 8.62x | 8.51-8.76x |
| to_u64 vs stoull | 5.4 | 47.8 | 8.93x | 8.81-9.97x |
| pad_left vs string(n, c) + s | 8.7 | 88.1 | 9.97x | 7.13-10.93x |
| substr vs substr | 7.2 | 75.4 | 10.40x | 9.31-10.76x |
| reverse vs string(rbegin, rend) | 8.7 | 103.3 | 11.91x | 11.62-12.67x |
| replace_char vs std::replace | 8.9 | 103.8 | 12.05x | 11.64-12.89x |
| to_double vs stod | 11.0 | 132.6 | 12.08x | 12.04-12.25x |
| glob (hit) vs fnmatch | 11.3 | 156.0 | 13.82x | 13.57-13.96x |
| glob (miss) vs fnmatch | 3.5 | 87.8 | 24.89x | 24.64-26.02x |
| count vs find loop | 29.8 | 512.8 | 17.31x | 17.12-17.42x |
| rfind_not_any (hit) vs find_last_not_of | 7.3 | 1,600.0 | 220.51x | 214.34-221.67x |
| rfind_not_any (miss) vs find_last_not_of | 85.3 | 1,886.9 | 22.20x | 21.80-22.45x |
| find_not_any (hit) vs find_first_not_of | 2.0 | 419.8 | 207.68x | 133.91-220.77x |
| find_not_any (miss) vs find_first_not_of | 82.0 | 1,849.2 | 22.58x | 22.48-22.60x |
| utf8_valid vs byte loop | 2.5 | 64.4 | 25.28x | 24.21-27.07x |
| hash cached vs std::hash | 0.9 | 50.2 | 57.94x | 53.52-62.84x |
| replace_all (shrink) vs find/append | 149.0 | 12,085.3 | 80.96x | 80.87-93.13x |
| trim_chars vs find_first/last_not_of | 9.3 | 831.8 | 88.97x | 88.01-90.87x |
| trim vs string_view trim | 5.9 | 894.7 | 153.70x | 151.13-154.65x |
| slice_trim vs string_view trim | 5.8 | 887.8 | 154.14x | 146.15-155.81x |
| find_any (hit) vs find_first_of | 2.4 | 419.8 | 173.68x | 167.10-175.51x |
| find_any (miss) vs find_first_of | 10.0 | 1,578.1 | 157.90x | 155.57-162.10x |
| rfind_any (hit) vs find_last_of | 10.2 | 1,616.8 | 159.26x | 156.98-159.91x |
| rfind_any (miss) vs find_last_of | 9.7 | 1,613.5 | 166.85x | 161.74-171.15x |
| find_from (hit) vs find(pos) | 2.5 | 560.1 | 221.04x | 213.96-237.65x |
| find_from (miss) vs find(pos) | 16.0 | 2,712.6 | 168.08x | 161.15-170.78x |
| trim_right vs string_view trim | 2.6 | 460.2 | 178.07x | 176.85-190.00x |
| find (hit) vs find | 3.0 | 570.5 | 186.64x | 179.14-191.64x |
| find (miss) vs find | 15.0 | 2,707.9 | 178.33x | 165.43-185.81x |
| trim_left vs string_view trim | 2.6 | 468.0 | 180.06x | 171.46-186.19x |
| contains (hit) vs contains | 2.3 | 557.4 | 242.77x | 221.02-259.34x |
| contains (miss) vs contains | 14.3 | 2,712.7 | 189.52x | 175.87-192.26x |
| edit_distance vs vector row | 55.2 | 11,783.8 | 213.67x | 212.91-215.09x |

## Notes

### What changed since the previous MSVC page

Every 8-byte loss on the previous page but `fields` is now a win; each
change was measured with `--only` against the build before it, and kept
only if it won on MSVC and on the Mac:

- `ends_with_nocase` 0.64x/0.73x to 1.12x (miss)/1.30x (hit), and
  `starts_with_nocase` 0.91x to 1.27x (miss)/1.74x (hit): on MSVC a short
  case-blind prefix or suffix is a forward loop that folds only the
  letters, the shape `std::equal` compiles to.
- `glob (hit)` 0.83x to 1.11x: the pattern's `*`s are found with plain
  loops, not `memchr`, which MSVC calls out of line.
- `split_strs` 0.89x to 1.56x (2.75x at 64 B): every piece is written in
  one arena push after one scan.
- `replace_first` 0.97x to 1.29x: an equal-length replacement is a copy
  with each match overwritten.
- `fields` 0.85x to 0.97x: start and end masks are paired, one step per
  field, and the counting pass for many fields is out of line (64 B: 1.88x).

### What is left under 1x

- `fields` at 8 B (0.97x, 9.9 against 9.6 ns) loses in every run, by
  0.3 ns. The string_view loop writes its views to a reused buffer; mystr
  pushes its views onto the arena, and the push's alignment and room check
  is the fixed cost. MSVC's link-time code generation also leaves
  `mystr_fields` a call, where the std loop is inlined into the benchmark,
  and mystr loads the string pointer before it can read the length. Three
  fixes were timed against this build, alternating runs, and all lost at
  8 B:
  - plain stores in place of `memset` for the 4-byte alignment pad:
    19.0 against 15.8 ns (timed on battery, where the whole row is slower);
  - a separate path for strings of 16 bytes or less, with the SWAR scan
    moved out of line so the short path saves few registers, scanning
    without branches: 13.7 against 9.9 ns (a store for every byte);
  - the same short path scanning with branches, shaped like the std loop:
    10.3 against 9.9 ns. MSVC still did not inline it (351 bytes).

  The SWAR scan, at 9.9 ns, stays the fastest of these at 8 B.
- The file rows tie (0.94-1.03x across runs) and are bound by Wine's file
  system and the 1 MiB copy.

### Reading the slow std rows

- `trim` (about 150x), `slice_trim` (about 150x) and `trim_chars` at 64 B
  (89x) time MSVC's `find_first_not_of` / `find_last_not_of`, which is
  slow under this emulation (over 800 ns for 64 bytes). That gap is std's
  scan, not a mystr win to quote.
- `len` reads the first 1,024 strings over and over on both sides, so it
  times one load per call: 0.7 ns, a tie.
- `hash cached` is a feature std lacks: mystr hashes once, at creation.

### Build and harness

- Raw output: five runs of
  `build/msvc-wine-release/bindings/cpp/mystr_bench_test.exe` under Wine
  (`build/msvc-bench-run.txt`).
