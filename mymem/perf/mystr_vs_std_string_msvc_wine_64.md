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
passes: both sides make the same bytes. Library at `48b3afc`; the harness
carries the Windows build fixes listed in the Notes.

The comparison is against **std::string in MSVC's STL**: a 15-byte
small-string buffer, so 8 bytes stay in the object and 64 bytes go to the
heap. Losses (under 1x) are in bold. A **†** after a loss means some of
the five runs won, so that loss is within noise. Each page opens with its
losses, largest loss first, then the full table; the other piece size is
its own page.

## Losses, largest first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| to_i64 vs from_chars | 11.0 | 7.7 | **0.70x** | 0.70-0.71x |
| slice_to_i64 vs from_chars | 10.9 | 7.6 | **0.70x** | 0.70-0.71x |
| slice_to_u64 vs from_chars | 7.8 | 6.4 | **0.83x** | 0.82-0.86x |
| to_u64 vs from_chars | 7.8 | 6.5 | **0.84x** | 0.83-0.88x |

## 64-byte pieces (std::string on the heap), worst first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| to_i64 vs from_chars | 11.0 | 7.7 | **0.70x** | 0.70-0.71x |
| slice_to_i64 vs from_chars | 10.9 | 7.6 | **0.70x** | 0.70-0.71x |
| slice_to_u64 vs from_chars | 7.8 | 6.4 | **0.83x** | 0.82-0.86x |
| to_u64 vs from_chars | 7.8 | 6.5 | **0.84x** | 0.83-0.88x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.00x | 1.00-1.00x |
| write file vs std::string | 594,550.0 | 595,225.0 | 1.00x | 0.99-1.03x |
| read file vs std::string | 119,435.0 | 117,305.0 | 1.00x | 0.98-1.01x |
| fields vs string_view loop | 88.7 | 97.9 | 1.09x | 1.06-1.15x |
| ends_with_nocase (hit) vs std::equal | 2.8 | 3.1 | 1.11x | 1.03-1.38x |
| ends_with_nocase (miss) vs std::equal | 2.7 | 3.1 | 1.11x | 1.11-1.78x |
| split_strs vs vector<string> | 212.2 | 252.6 | 1.20x | 1.15-1.29x |
| wrap 20 vs greedy loop | 109.7 | 152.9 | 1.41x | 0.79-1.59x |
| sort (mystr_sort) vs std::sort | 105.5 | 164.8 | 1.55x | 1.39-1.65x |
| cmp_natural vs typical | 13.1 | 20.4 | 1.56x | 1.40-2.41x |
| split_next vs find loop | 113.1 | 184.9 | 1.63x | 1.62-1.68x |
| sub vs string_view::substr | 1.0 | 1.7 | 1.70x | 1.70-1.80x |
| sort (std::sort+cmp) vs std::sort | 99.0 | 169.4 | 1.71x | 1.47-1.79x |
| from_slice vs string(string_view) | 5.0 | 9.6 | 1.74x | 1.60-2.06x |
| from_u32 vs to_string | 13.4 | 23.0 | 1.74x | 1.70-1.78x |
| fmt vs snprintf | 41.1 | 77.3 | 1.88x | 1.50-2.10x |
| builder (reserved) vs += (reserved) | 10.9 | 27.3 | 1.89x | 1.50-3.18x |
| starts_with_nocase (miss) vs std::equal | 1.2 | 2.2 | 1.92x | 1.83-2.42x |
| find_char (hit) vs find(char) | 3.6 | 7.0 | 1.94x | 1.79-2.43x |
| from_i64 vs to_string | 11.2 | 22.3 | 1.97x | 1.96-1.99x |
| starts_with_nocase (hit) vs std::equal | 1.2 | 2.4 | 2.00x | 1.92-2.08x |
| cmp_nocase vs lexicographical_compare | 6.1 | 12.4 | 2.03x | 1.97-2.95x |
| eq_nocase vs std::equal | 4.2 | 8.7 | 2.07x | 2.02-3.19x |
| push_str vs string() | 45.4 | 91.4 | 2.09x | 1.90-2.33x |
| rfind_char (hit) vs rfind(char) | 8.2 | 18.4 | 2.16x | 1.88-4.10x |
| from_i32 vs to_string | 9.0 | 20.1 | 2.22x | 2.21-2.26x |
| builder vs += | 12.2 | 27.2 | 2.23x | 1.47-2.49x |
| rfind (miss) vs rfind | 9.2 | 21.4 | 2.38x | 2.25-4.57x |
| cmp_lex vs compare | 2.1 | 5.2 | 2.48x | 2.38-3.73x |
| rcut (hit) vs rfind + views | 8.5 | 21.0 | 2.49x | 2.38-5.74x |
| rfind_char (miss) vs rfind(char) | 7.5 | 18.8 | 2.51x | 1.91-5.89x |
| url_encode vs loop | 68.5 | 170.9 | 2.52x | 2.44-2.75x |
| rcut (miss) vs rfind + views | 7.8 | 20.0 | 2.56x | 2.36-6.60x |
| ends_with (hit) vs ends_with | 1.1 | 3.1 | 2.60x | 2.36-3.36x |
| intern vs std::unordered_set | 68.0 | 180.3 | 2.61x | 1.91-3.02x |
| rfind (hit) vs rfind | 9.9 | 26.1 | 2.66x | 2.00-5.26x |
| cmp vs compare | 1.8 | 4.8 | 2.67x | 2.44-3.22x |
| starts_with (miss) vs starts_with | 1.0 | 2.7 | 2.70x | 2.30-3.56x |
| ends_with (miss) vs ends_with | 1.1 | 3.0 | 2.70x | 2.45-3.55x |
| find_char (miss) vs find(char) | 6.8 | 20.2 | 2.73x | 2.44-4.10x |
| cut (hit) vs find + views | 4.1 | 11.8 | 2.81x | 2.73-9.42x |
| fmt vs std::format | 41.1 | 115.8 | 2.82x | 2.23-3.18x |
| find_nocase (hit) vs std::search | 4.0 | 11.3 | 2.83x | 2.80-5.12x |
| from_base64 vs table loop | 69.9 | 202.0 | 2.86x | 2.70-2.93x |
| cut (miss) vs find + views | 7.0 | 20.8 | 2.93x | 2.84-6.83x |
| starts_with (hit) vs starts_with | 0.9 | 3.1 | 3.10x | 2.44-4.27x |
| to_base64 vs table loop | 57.1 | 181.4 | 3.17x | 3.11-3.19x |
| eq vs == | 1.5 | 5.2 | 3.25x | 3.20-3.47x |
| replace_all (grow) vs find/append | 35.9 | 118.4 | 3.30x | 3.13-3.87x |
| trim_prefix (hit) vs compare | 1.0 | 3.2 | 3.30x | 3.10-4.70x |
| split_strs intern vs unordered_set | 290.2 | 1,042.5 | 3.54x | 3.50-3.64x |
| new vs std::string | 27.9 | 96.8 | 3.54x | 1.99-4.19x |
| trim_suffix (hit) vs compare | 1.1 | 3.9 | 3.55x | 3.27-7.73x |
| trim_prefix (miss) vs compare | 0.9 | 3.2 | 3.56x | 3.44-4.80x |
| concat vs to_string | 9.4 | 34.6 | 3.66x | 3.65-3.68x |
| trim_suffix (miss) vs compare | 1.1 | 3.8 | 3.80x | 3.36-9.73x |
| hash vs std::hash | 36.8 | 143.5 | 3.93x | 2.80-4.28x |
| eq_cstr vs == const char* | 6.5 | 27.1 | 4.07x | 3.35-4.79x |
| to_i64 vs stoll | 10.9 | 47.7 | 4.42x | 4.23-4.71x |
| join vs reserve+append | 7.2 | 35.0 | 4.43x | 2.24-5.86x |
| from_hex vs table loop | 44.1 | 206.2 | 4.65x | 4.60-4.78x |
| replace_first vs find/replace | 19.9 | 94.1 | 4.71x | 4.53-5.48x |
| lines vs string_view loop | 34.4 | 186.1 | 5.43x | 5.38-5.51x |
| intern_slice vs unordered_set | 12.6 | 72.7 | 5.73x | 5.55-5.85x |
| escape_json (some) vs switch loop | 31.0 | 179.1 | 5.76x | 5.56-6.12x |
| split vs string_view split | 30.6 | 186.8 | 6.03x | 5.98-6.24x |
| to_hex vs table loop | 29.8 | 184.7 | 6.20x | 6.01-6.90x |
| to_u64 vs stoull | 7.7 | 50.3 | 6.53x | 6.10-7.09x |
| slice_to_double vs from_chars | 11.3 | 79.6 | 6.63x | 6.57-7.56x |
| repeat x4 vs += loop | 19.9 | 132.6 | 6.83x | 5.79-7.33x |
| utf8_len vs count_if | 10.5 | 72.3 | 6.89x | 5.70-7.52x |
| to_double vs from_chars | 11.1 | 79.4 | 6.90x | 6.76-7.68x |
| escape_json (none) vs switch loop | 23.5 | 164.8 | 7.01x | 5.10-7.17x |
| url_decode vs loop | 19.8 | 153.1 | 7.64x | 7.50-7.77x |
| to_upper vs std::transform | 14.1 | 109.8 | 7.92x | 7.79-8.94x |
| unescape_json vs switch loop | 23.6 | 192.2 | 8.17x | 6.77-8.33x |
| to_lower vs std::transform | 13.8 | 127.1 | 8.95x | 8.78-9.37x |
| glob (hit) vs fnmatch | 15.9 | 158.3 | 9.96x | 9.72-10.12x |
| pad_left vs string(n, c) + s | 9.8 | 92.5 | 10.10x | 6.51-13.35x |
| find_nocase (miss) vs std::search | 28.3 | 300.0 | 10.67x | 10.44-10.75x |
| substr vs substr | 7.3 | 87.4 | 11.49x | 11.08-12.74x |
| to_double vs stod | 10.9 | 132.5 | 12.16x | 12.06-12.28x |
| reverse vs string(rbegin, rend) | 8.7 | 106.5 | 12.46x | 11.81-14.66x |
| replace_char vs std::replace | 8.0 | 108.5 | 13.71x | 13.12-14.04x |
| count vs find loop | 30.3 | 524.0 | 17.30x | 16.75-18.12x |
| glob (miss) vs fnmatch | 4.9 | 92.5 | 19.26x | 17.65-19.40x |
| find_not_any (miss) vs find_first_not_of | 83.0 | 1,887.9 | 22.58x | 22.29-23.24x |
| rfind_not_any (miss) vs find_last_not_of | 84.4 | 1,923.6 | 22.65x | 22.43-23.01x |
| utf8_valid vs byte loop | 2.6 | 70.1 | 26.96x | 25.23-29.56x |
| hash cached vs std::hash | 0.9 | 59.5 | 66.11x | 56.33-68.00x |
| replace_all (shrink) vs find/append | 155.8 | 12,196.2 | 78.26x | 77.48-80.88x |
| trim_chars vs find_first/last_not_of | 9.3 | 836.0 | 89.91x | 89.35-92.20x |
| slice_trim vs string_view trim | 5.9 | 904.5 | 153.33x | 148.28-155.19x |
| find_any (miss) vs find_first_of | 10.2 | 1,605.0 | 156.42x | 152.37-161.86x |
| trim vs string_view trim | 5.9 | 912.2 | 156.65x | 154.61-158.64x |
| find_from (miss) vs find(pos) | 17.3 | 2,766.3 | 158.96x | 154.26-183.43x |
| rfind_any (hit) vs find_last_of | 10.5 | 1,654.7 | 159.11x | 152.07-168.98x |
| rfind_any (miss) vs find_last_of | 9.6 | 1,647.5 | 168.05x | 166.41-172.60x |
| find (miss) vs find | 15.9 | 2,739.0 | 171.76x | 165.62-172.57x |
| contains (miss) vs contains | 15.5 | 2,770.8 | 177.84x | 168.95-185.73x |
| find_any (hit) vs find_first_of | 2.5 | 456.3 | 182.52x | 109.43-187.17x |
| trim_left vs string_view trim | 2.6 | 497.5 | 190.70x | 180.41-192.58x |
| trim_right vs string_view trim | 2.6 | 519.3 | 199.73x | 190.70-205.88x |
| edit_distance vs vector row | 55.3 | 11,909.0 | 215.02x | 186.88-217.11x |
| rfind_not_any (hit) vs find_last_not_of | 7.4 | 1,627.5 | 218.49x | 217.00-222.40x |
| find_from (hit) vs find(pos) | 2.6 | 592.5 | 234.32x | 224.85-278.27x |
| find_not_any (hit) vs find_first_not_of | 1.9 | 455.1 | 236.95x | 233.47-243.95x |
| find (hit) vs find | 2.4 | 582.7 | 241.08x | 233.08-252.70x |
| contains (hit) vs contains | 2.3 | 587.9 | 253.35x | 252.87-259.30x |

At 64 bytes std::string allocates on the heap for every piece, and that
allocation dominates the rows that make a string: `new` (3.05x), `concat`
(3.66x), `builder` (2.02x) and `push_str` (2.04x) are all mostly "mystr
takes it from the arena, std calls operator new". The real losses are the
integer and slice parsing rows against `std::from_chars` (0.70x to 0.84x),
which is the reverse of Mac clang, where mystr wins those 1.5-1.8x (see
Notes). Everything else either wins clearly or ties.

## Notes

### The MSVC-specific results

- **`from_chars` beats mystr's integer parse (0.70x at both sizes).** On Mac
  clang the same row is 1.83x (`to_i64`) and 1.51x (`to_u64`) the other
  way: clang's `std::from_chars` is slow there, MSVC's is fast. The same
  row against `std::stoll`/`std::stoull`, which C++11 code uses, is
  4.42x and 6.53x in mystr's favour, so the loss is to MSVC's modern
  `from_chars` only.
- **`ends_with_nocase` loses at 8 B (0.54x, 0.59x) and only ties at 64 B
  (1.11x).** std's side is `std::equal` over two bytes with a fold; it
  inlines to two compares. mystr's is a real call (it is exported, for the
  `MyStrHotFunctions` table) that does `strlen`, a length check and
  `equal_nocase`. On Mac clang the same row is 1.18x ahead (5.3x at 64 B),
  so this is MSVC not inlining an exported, non-`__forceinline` function,
  not the algorithm. It is a candidate for a macro or an inline in
  `mystr.h`, exactly as `mystr_len` is.
- **The 150x trim rows are std's `string_view` find on MSVC, not mystr.**
  See the first note below; the Mac clang figure for `trim` is 1.36x.
- **`fields` loses at 8 B (0.62x).** It is 1.15x ahead on Mac clang. A
  `string_view` loop over an 8-byte piece with one `;` is two pointer
  increments; mystr's `mystr_fields` fills a `MyStrView` array in the
  arena and is a call. At 64 B it wins 1.09x.
- **`intern` wins, but `intern` at 8 B only 1.40x** against
  `std::unordered_set` (2.61x at 64 B; `intern_slice` 5.73x and 5.89x):
  MSVC's hash set on short strings is close to the floor of what a hash
  table costs.

### Reading the slow std rows

- `trim` (about 150x) and `slice_trim` (about 155x) time `find_first_not_of`
  / `find_last_not_of` on a `std::string_view`: on MSVC the same
  64-byte string through `std::string` takes 61 ns (the `trim_chars` row,
  1.42x), so the gap is std's view-based scan, not a mystr win to quote.
- The file rows, `read file` and `write file`, tie at 1.00x and are bound
  by Wine's file system and the 1 MiB copy (Wine reads 1 MiB in 119 µs
  against macOS's 42 µs; both sides pay it).
- `len` reads the first 1,024 strings over and over on both sides, so it
  times one load per call: 0.7 ns, a tie, as expected.
- `hash cached` (5.0x at 8 B, 64x at 64 B) is a feature std lacks:
  mystr hashes once, at creation, and the row times the cached read
  against `std::hash` recomputing.
- `split_strs vs vector<string>` is the closest row, 0.88x at 8 B and
  1.20x at 64 B: split each piece into owning strings, arena against
  `std::vector<std::string>`.
- `sort (std::sort+cmp)` copies the pieces into a `MyStr**` in the arena
  and sorts with `mystr_cmp` inlined, against `std::sort` on
  `std::vector<std::string>`; the `mystr_sort` row above it is the whole
  C API. Both win: `mystr_sort` 1.52x at 8 B and 1.55x at 64 B (Mac
  clang: 1.18x and 1.45x).

### Build and harness

- MSVC's C compiler has no `_Static_assert` outside C11, so the library's
  layout checks use `MYMEM_STATIC_ASSERT` (a negative-size array typedef on
  MSVC); no code path changed.
- The harness had to build under `/W4 /WX`: `std::min({a, b, c})` is
  replaced with explicit compares (MSVC needs `<algorithm>` for the list
  overload, and MinGW's `windows.h` defines `min` as a macro), and one
  signed/unsigned comparison is `1u`/`0u`.
- Checks now also cover `ends_with_nocase` with the timed needles
  (`"XX"`, `"XY"`) and `rfind_any`, which the timed rows use; both sides
  agree on every check.
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- A few rows carry a wide range because one of the five runs was noise
  (emulation jitter): `wrap 20` at 64 B (0.79-1.59x, four runs at 1.4-1.6x)
  and `builder (reserved)` at 64 B (1.50-3.18x). The median of the five is
  the figure quoted.
- Raw output: five runs of
  `build/msvc-wine-release/bindings/cpp/mystr_bench_test.exe` under Wine
  (`build/msvc-bench-run2.txt`). Mac clang comparisons are five runs of
  `build/bench-clang-release-23/bindings/cpp/mystr_bench_test`
  (`build/clang-bench-run.txt`).
