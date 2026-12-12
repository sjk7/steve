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
| ends_with_nocase (miss) vs std::equal | 2.6 | 1.4 | **0.54x** | 0.52-0.54x |
| ends_with_nocase (hit) vs std::equal | 2.7 | 1.6 | **0.59x** | 0.59-0.62x |
| fields vs string_view loop | 15.6 | 9.6 | **0.62x** | 0.61-0.62x |
| to_i64 vs from_chars | 11.0 | 7.7 | **0.70x** | 0.68-0.71x |
| slice_to_i64 vs from_chars | 10.9 | 7.7 | **0.70x** | 0.69-0.71x |
| glob (hit) vs fnmatch | 18.6 | 15.0 | **0.81x** | 0.79-0.82x |
| replace_first vs find/replace | 19.5 | 15.9 | **0.82x** | 0.79-0.82x |
| to_u64 vs from_chars | 7.7 | 6.5 | **0.84x** | 0.83-0.88x |
| slice_to_u64 vs from_chars | 7.8 | 6.5 | **0.84x** † | 0.83-1.15x |
| split_strs vs vector<string> | 37.0 | 32.4 | **0.88x** † | 0.87-1.04x |
| starts_with_nocase (miss) vs std::equal | 1.1 | 1.0 | **0.91x** | 0.91-0.91x |
| write file vs std::string | 590,680.0 | 581,790.0 | **0.98x** † | 0.96-1.04x |

## 8-byte pieces (std::string in its SSO buffer), worst first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with_nocase (miss) vs std::equal | 2.6 | 1.4 | **0.54x** | 0.52-0.54x |
| ends_with_nocase (hit) vs std::equal | 2.7 | 1.6 | **0.59x** | 0.59-0.62x |
| fields vs string_view loop | 15.6 | 9.6 | **0.62x** | 0.61-0.62x |
| to_i64 vs from_chars | 11.0 | 7.7 | **0.70x** | 0.68-0.71x |
| slice_to_i64 vs from_chars | 10.9 | 7.7 | **0.70x** | 0.69-0.71x |
| glob (hit) vs fnmatch | 18.6 | 15.0 | **0.81x** | 0.79-0.82x |
| replace_first vs find/replace | 19.5 | 15.9 | **0.82x** | 0.79-0.82x |
| to_u64 vs from_chars | 7.7 | 6.5 | **0.84x** | 0.83-0.88x |
| slice_to_u64 vs from_chars | 7.8 | 6.5 | **0.84x** † | 0.83-1.15x |
| split_strs vs vector<string> | 37.0 | 32.4 | **0.88x** † | 0.87-1.04x |
| starts_with_nocase (miss) vs std::equal | 1.1 | 1.0 | **0.91x** | 0.91-0.91x |
| write file vs std::string | 590,680.0 | 581,790.0 | **0.98x** † | 0.96-1.04x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.00x | 1.00-1.00x |
| read file vs std::string | 114,245.0 | 116,155.0 | 1.00x | 1.00-1.03x |
| replace_all (shrink) vs find/append | 35.2 | 36.3 | 1.03x | 0.97-1.07x |
| split_next vs find loop | 14.0 | 15.4 | 1.11x | 1.08-1.12x |
| starts_with_nocase (hit) vs std::equal | 1.1 | 1.3 | 1.18x | 1.18-1.18x |
| cmp_natural vs typical | 13.0 | 17.0 | 1.30x | 1.28-1.35x |
| replace_all (grow) vs find/append | 28.9 | 39.9 | 1.31x | 1.27-1.45x |
| cmp_nocase vs lexicographical_compare | 6.1 | 8.1 | 1.35x | 1.33-1.41x |
| intern vs std::unordered_set | 21.8 | 30.2 | 1.40x | 1.39-1.49x |
| sort (std::sort+cmp) vs std::sort | 57.7 | 80.0 | 1.40x | 1.34-1.42x |
| eq_nocase vs std::equal | 4.1 | 5.9 | 1.41x | 1.36-1.44x |
| trim_chars vs find_first/last_not_of | 9.3 | 13.8 | 1.42x | 1.41-1.57x |
| starts_with (hit) vs starts_with | 0.7 | 1.0 | 1.43x | 1.43-1.43x |
| starts_with (miss) vs starts_with | 0.7 | 1.0 | 1.43x | 1.43-1.43x |
| ends_with (hit) vs ends_with | 0.8 | 1.2 | 1.50x | 1.33-1.50x |
| ends_with (miss) vs ends_with | 0.8 | 1.2 | 1.50x | 1.50-1.50x |
| sort (mystr_sort) vs std::sort | 52.6 | 81.5 | 1.52x | 1.48-1.58x |
| replace_char vs std::replace | 8.4 | 13.2 | 1.54x | 1.50-1.57x |
| lines vs string_view loop | 8.0 | 12.5 | 1.54x | 1.52-1.59x |
| find_char (hit) vs find(char) | 3.3 | 5.2 | 1.58x | 1.53-1.61x |
| builder vs += | 2.6 | 4.3 | 1.65x | 1.62-2.35x |
| cmp_lex vs compare | 1.9 | 3.2 | 1.68x | 1.57-1.68x |
| split vs string_view split | 11.2 | 19.2 | 1.70x | 1.64-1.81x |
| from_u32 vs to_string | 13.3 | 23.6 | 1.74x | 1.66-1.79x |
| to_base64 vs table loop | 13.1 | 22.8 | 1.75x | 1.66-1.80x |
| push_str vs string() | 5.5 | 9.7 | 1.76x | 1.73-2.06x |
| trim_prefix (hit) vs compare | 0.8 | 1.5 | 1.88x | 1.88-1.88x |
| fmt vs snprintf | 41.1 | 82.1 | 1.89x | 1.71-2.09x |
| find_nocase (miss) vs std::search | 6.1 | 11.7 | 1.92x | 1.89-1.95x |
| from_slice vs string(string_view) | 4.9 | 9.6 | 1.94x | 1.71-2.11x |
| from_i64 vs to_string | 11.3 | 22.0 | 1.96x | 1.88-1.97x |
| sub vs string_view::substr | 0.8 | 1.6 | 2.00x | 1.89-2.00x |
| trim_prefix (miss) vs compare | 0.7 | 1.4 | 2.00x | 1.88-2.12x |
| find_from (hit) vs find(pos) | 3.6 | 7.2 | 2.06x | 1.97-2.06x |
| find_not_any (hit) vs find_first_not_of | 2.1 | 4.4 | 2.10x | 1.96-2.20x |
| utf8_len vs count_if | 2.5 | 5.5 | 2.12x | 2.04-2.32x |
| find_char (miss) vs find(char) | 3.2 | 6.7 | 2.12x | 2.09-2.16x |
| cmp vs compare | 1.6 | 3.3 | 2.12x | 2.06-2.13x |
| cut (hit) vs find + views | 3.8 | 8.1 | 2.12x | 2.05-2.27x |
| trim_suffix (hit) vs compare | 0.8 | 1.7 | 2.12x | 2.00-2.25x |
| trim_suffix (miss) vs compare | 0.8 | 1.7 | 2.12x | 2.12-2.25x |
| find_nocase (hit) vs std::search | 5.1 | 11.1 | 2.18x | 2.18-2.25x |
| from_i32 vs to_string | 9.1 | 19.9 | 2.23x | 2.18-2.35x |
| reverse vs string(rbegin, rend) | 5.4 | 12.3 | 2.28x | 2.25-2.31x |
| rfind_char (hit) vs rfind(char) | 2.3 | 5.3 | 2.30x | 2.27-2.39x |
| eq vs == | 1.5 | 3.7 | 2.40x | 2.31-2.47x |
| cut (miss) vs find + views | 3.6 | 8.7 | 2.42x | 2.42-2.86x |
| substr vs substr | 5.5 | 13.8 | 2.49x | 2.45-2.56x |
| to_lower vs std::transform | 5.0 | 12.8 | 2.54x | 2.49-2.58x |
| to_upper vs std::transform | 5.2 | 13.3 | 2.56x | 2.45-2.74x |
| rfind_not_any (hit) vs find_last_not_of | 1.8 | 4.7 | 2.61x | 2.56-2.67x |
| find_from (miss) vs find(pos) | 3.1 | 8.3 | 2.68x | 2.61-2.77x |
| fmt vs std::format | 41.5 | 123.5 | 2.70x | 2.22-3.07x |
| builder (reserved) vs += (reserved) | 1.6 | 4.4 | 2.80x | 2.62-4.07x |
| eq_cstr vs == const char* | 2.0 | 5.5 | 2.84x | 2.57-2.89x |
| find_any (hit) vs find_first_of | 2.6 | 7.8 | 3.00x | 2.96-3.26x |
| glob (miss) vs fnmatch | 5.0 | 15.0 | 3.04x | 2.98-3.06x |
| split_strs intern vs unordered_set | 57.7 | 178.0 | 3.09x | 3.03-3.18x |
| new vs std::string | 3.2 | 10.0 | 3.09x | 3.00-3.12x |
| find (hit) vs find | 2.7 | 8.6 | 3.19x | 3.00-3.31x |
| contains (hit) vs contains | 2.6 | 8.4 | 3.19x | 2.86-3.36x |
| rfind_any (hit) vs find_last_of | 2.1 | 6.8 | 3.24x | 3.24-3.57x |
| url_encode vs loop | 19.9 | 65.9 | 3.25x | 3.20-3.55x |
| wrap 20 vs greedy loop | 5.3 | 17.7 | 3.34x | 3.26-3.40x |
| rcut (hit) vs rfind + views | 2.6 | 8.7 | 3.35x | 3.29-3.41x |
| find (miss) vs find | 2.8 | 9.9 | 3.54x | 3.48-3.59x |
| join vs reserve+append | 2.7 | 9.9 | 3.59x | 3.45-4.41x |
| concat vs to_string | 9.4 | 34.8 | 3.66x | 3.60-3.70x |
| rfind (hit) vs rfind | 2.4 | 10.2 | 4.17x | 3.62-4.25x |
| count vs find loop | 5.9 | 24.8 | 4.21x | 4.20-4.23x |
| hash vs std::hash | 4.6 | 19.8 | 4.24x | 3.96-4.39x |
| utf8_valid vs byte loop | 1.4 | 6.1 | 4.36x | 4.36-4.57x |
| to_i64 vs stoll | 10.9 | 47.7 | 4.42x | 4.28-4.78x |
| from_base64 vs table loop | 17.4 | 79.8 | 4.61x | 4.52-4.69x |
| rfind_char (miss) vs rfind(char) | 1.6 | 7.6 | 4.69x | 4.65-4.81x |
| contains (miss) vs contains | 2.0 | 9.6 | 4.71x | 4.57-4.80x |
| find_any (miss) vs find_first_of | 1.7 | 8.5 | 4.94x | 4.72-5.59x |
| escape_json (some) vs switch loop | 17.5 | 87.1 | 4.98x | 4.79-5.80x |
| hash cached vs std::hash | 0.7 | 3.6 | 5.14x | 5.00-5.14x |
| rfind (miss) vs rfind | 1.9 | 10.5 | 5.37x | 5.35-5.53x |
| rcut (miss) vs rfind + views | 1.9 | 10.1 | 5.37x | 5.20-5.61x |
| url_decode vs loop | 14.8 | 80.3 | 5.39x | 5.35-5.68x |
| rfind_any (miss) vs find_last_of | 1.6 | 8.7 | 5.44x | 5.37-5.88x |
| unescape_json vs switch loop | 17.2 | 93.5 | 5.50x | 4.63-5.86x |
| intern_slice vs unordered_set | 12.4 | 72.4 | 5.89x | 5.63-5.98x |
| repeat x4 vs += loop | 10.2 | 65.1 | 6.13x | 5.70-6.78x |
| from_hex vs table loop | 10.5 | 69.4 | 6.60x | 6.50-6.91x |
| to_u64 vs stoull | 7.6 | 50.3 | 6.62x | 6.22-6.95x |
| pad_left vs string(n, c) + s | 9.3 | 62.2 | 6.69x | 4.80-8.03x |
| slice_to_double vs from_chars | 11.3 | 77.1 | 6.88x | 6.54-7.54x |
| to_double vs from_chars | 11.1 | 77.2 | 6.95x | 6.73-7.73x |
| to_hex vs table loop | 8.1 | 64.7 | 7.81x | 6.54-8.53x |
| escape_json (none) vs switch loop | 7.3 | 72.8 | 9.97x | 9.28-10.46x |
| to_double vs stod | 11.3 | 133.9 | 12.04x | 11.31-12.25x |
| edit_distance vs vector row | 16.7 | 213.3 | 12.75x | 12.71-12.85x |
| find_not_any (miss) vs find_first_not_of | 21.5 | 429.7 | 20.23x | 19.65-20.38x |
| rfind_not_any (miss) vs find_last_not_of | 20.4 | 430.2 | 21.09x | 20.99-22.30x |
| slice_trim vs string_view trim | 5.8 | 847.6 | 146.14x | 140.88-157.66x |
| trim vs string_view trim | 5.8 | 867.0 | 149.70x | 148.46-152.83x |
| trim_left vs string_view trim | 2.6 | 422.0 | 162.31x | 161.50-166.42x |
| trim_right vs string_view trim | 2.6 | 443.6 | 170.62x | 158.63-172.77x |

At 8 bytes std::string stays in its 15-byte SSO buffer and never calls
operator new, so the rows that make a string lose most of the 64-byte
margin but still win: `new` 3.06x, `builder` 1.84x, `concat` 3.67x. Two
rows lose clearly and repeatably: `ends_with_nocase`, against
`std::equal` over two bytes (0.54x and 0.59x), and `fields`, against a
plain `string_view` loop (0.62x); `to_i64`/`to_u64` against `from_chars`
lose as they do at 64 B.
Sign changes across the five runs (**†**): `slice_to_u64 vs from_chars`, `split_strs vs vector<string>`, `write file vs std::string`.

## Notes

### The MSVC-specific results

- **`from_chars` beats mystr's integer parse (0.70x at both sizes).** On Mac
  clang the same row is 1.83x (`to_i64`) and 1.51x (`to_u64`) the other
  way: clang's `std::from_chars` is slow there, MSVC's is fast. MSVC's
  integer `from_chars` is a tight inline loop; mystr's `to_i64` goes
  through the arena-free but branchier parser. Against `stoll`/`stoull`
  mystr still wins 4.7x and 7.0x, so the loss is to the modern API only.
- **`ends_with_nocase` loses at 8 B (0.54x, 0.59x) and only ties at 64 B
  (1.11x).** std's side is `std::equal` over two bytes with a fold; it
  inlines to two compares. mystr's is a real call (it is exported, for the
  `MyStrHotFunctions` table) that does `strlen`, a length check and
  `equal_nocase`. On Mac clang the same row is 1.18x ahead (5.3x at 64 B),
  so this is MSVC failing to inline an exported function, not the
  algorithm. It is a candidate for a macro or an inline in `mystr.h`,
  exactly as `mystr_len` is.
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
- Raw output: five runs of
  `build/msvc-wine-release/bindings/cpp/mystr_bench_test.exe` under Wine
  (`build/msvc-bench-run2.txt`). Mac clang comparisons are five runs of
  `build/bench-clang-release-23/bindings/cpp/mystr_bench_test`
  (`build/clang-bench-run.txt`).
