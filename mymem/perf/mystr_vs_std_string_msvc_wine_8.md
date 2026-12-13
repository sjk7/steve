# mystr vs std::string — Windows MSVC, C++23, 8-byte pieces, median of 5 runs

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
its own page, `mystr_vs_std_string_msvc_wine_64.md`.

## Losses, largest first

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 9.9 | 9.6 | **0.97x** | 0.96-0.98x |

## 8-byte pieces (std::string in its SSO buffer), worst first

At 8 bytes std::string stays in its 15-byte SSO buffer and never calls
operator new, so the rows that make a string win less than at 64 B but
still win: `new` 3.1x, `concat` 3.7x, `builder` 1.8x.

One row is under 1x: `fields` (0.97x, see the notes). `len`, `read file`
and `write file` tie; the closest wins are `slice_to_u64` (1.10x) and
`glob (hit)` and `replace_all (shrink)` (1.11x).

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| fields vs string_view loop | 9.9 | 9.6 | **0.97x** | 0.96-0.98x |
| len vs size() (in cache) | 0.7 | 0.7 | 1.00x | 1.00-1.02x |
| read file vs std::string | 408,060.0 | 391,980.0 | 1.01x | 0.96-1.03x |
| write file vs std::string | 1,119,550.0 | 1,135,640.0 | 1.01x | 1.00-1.03x |
| slice_to_u64 vs from_chars | 5.8 | 6.4 | 1.10x | 1.09-1.11x |
| glob (hit) vs fnmatch | 13.1 | 14.5 | 1.11x | 1.10-1.14x |
| glob (miss) vs fnmatch | 3.5 | 14.7 | 4.17x | 4.09-4.25x |
| replace_all (shrink) vs find/append | 30.9 | 34.4 | 1.11x | 1.11-1.12x |
| split_next vs find loop | 13.9 | 15.4 | 1.11x | 1.09-1.11x |
| ends_with_nocase (hit) vs std::equal | 1.2 | 1.6 | 1.30x | 1.29-1.30x |
| ends_with_nocase (miss) vs std::equal | 1.3 | 1.4 | 1.12x | 1.12-1.13x |
| slice_to_i64 vs from_chars | 6.7 | 7.6 | 1.13x | 1.10-1.14x |
| to_i64 vs from_chars | 6.7 | 7.6 | 1.14x | 1.13-1.15x |
| to_u64 vs from_chars | 5.4 | 6.4 | 1.19x | 1.18-1.24x |
| starts_with_nocase (hit) vs std::equal | 0.7 | 1.3 | 1.74x | 1.74-1.75x |
| starts_with_nocase (miss) vs std::equal | 0.8 | 1.0 | 1.27x | 1.25-1.27x |
| cmp_natural vs typical | 13.1 | 17.0 | 1.29x | 1.29-1.30x |
| replace_first vs find/replace | 12.3 | 15.8 | 1.29x | 1.26-1.29x |
| cmp_nocase vs lexicographical_compare | 6.0 | 8.0 | 1.32x | 1.29-1.34x |
| ends_with (hit) vs ends_with | 0.8 | 1.2 | 1.39x | 1.38-1.42x |
| ends_with (miss) vs ends_with | 0.8 | 1.2 | 1.46x | 1.41-1.49x |
| sort (std::sort+cmp) vs std::sort | 56.7 | 79.7 | 1.40x | 1.40-1.41x |
| starts_with (hit) vs starts_with | 0.7 | 1.0 | 1.41x | 1.38-1.43x |
| starts_with (miss) vs starts_with | 0.7 | 1.0 | 1.42x | 1.41-1.49x |
| trim_chars vs find_first/last_not_of | 9.3 | 13.1 | 1.41x | 1.41-1.52x |
| eq_nocase vs std::equal | 4.1 | 5.9 | 1.42x | 1.40-1.43x |
| split vs string_view split | 12.5 | 17.8 | 1.42x | 1.42-1.42x |
| intern vs std::unordered_set | 20.8 | 30.7 | 1.46x | 1.37-1.57x |
| replace_char vs std::replace | 8.8 | 12.9 | 1.48x | 1.46-1.49x |
| sort (mystr_sort) vs std::sort | 51.5 | 79.6 | 1.54x | 1.53-1.55x |
| find_char (hit) vs find(char) | 3.4 | 5.4 | 1.56x | 1.56-1.56x |
| find_char (miss) vs find(char) | 3.3 | 6.7 | 2.08x | 2.05-2.11x |
| split_strs vs vector<string> | 24.0 | 37.5 | 1.56x | 1.38-1.75x |
| replace_all (grow) vs find/append | 25.3 | 39.8 | 1.57x | 1.43-1.64x |
| find_nocase (hit) vs std::search | 5.1 | 9.8 | 1.93x | 1.90-1.95x |
| find_nocase (miss) vs std::search | 7.2 | 11.6 | 1.60x | 1.59-1.64x |
| cmp_lex vs compare | 1.9 | 3.2 | 1.65x | 1.59-1.65x |
| lines vs string_view loop | 7.8 | 12.8 | 1.65x | 1.64-1.66x |
| to_base64 vs table loop | 13.0 | 22.5 | 1.73x | 1.72-1.74x |
| from_u32 vs to_string | 13.2 | 23.0 | 1.74x | 1.73-1.75x |
| push_str vs string() | 5.5 | 10.0 | 1.77x | 1.48-1.87x |
| fmt vs snprintf | 43.3 | 80.6 | 1.78x | 1.60-2.05x |
| builder vs += | 2.5 | 4.3 | 1.81x | 1.74-1.97x |
| trim_prefix (hit) vs compare | 0.8 | 1.5 | 1.91x | 1.87-1.92x |
| trim_prefix (miss) vs compare | 0.7 | 1.4 | 2.00x | 1.97-2.02x |
| sub vs string_view::substr | 0.8 | 1.6 | 1.93x | 1.92-1.94x |
| from_i64 vs to_string | 11.2 | 21.9 | 1.96x | 1.94-2.10x |
| from_slice vs string(string_view) | 4.7 | 9.2 | 1.97x | 1.90-2.14x |
| find_from (hit) vs find(pos) | 4.2 | 8.5 | 2.03x | 1.90-2.04x |
| find_from (miss) vs find(pos) | 3.7 | 9.2 | 2.68x | 2.50-2.70x |
| trim_suffix (hit) vs compare | 0.8 | 1.7 | 2.05x | 2.04-2.08x |
| trim_suffix (miss) vs compare | 0.8 | 1.7 | 2.25x | 2.21-2.26x |
| utf8_len vs count_if | 2.5 | 5.3 | 2.08x | 2.02-2.10x |
| cmp vs compare | 1.5 | 3.2 | 2.10x | 2.05-2.11x |
| cut (hit) vs find + views | 3.8 | 8.1 | 2.14x | 2.14-2.15x |
| cut (miss) vs find + views | 3.6 | 8.7 | 2.42x | 2.38-2.43x |
| find_not_any (hit) vs find_first_not_of | 2.0 | 4.5 | 2.21x | 2.18-2.23x |
| find_not_any (miss) vs find_first_not_of | 21.1 | 424.5 | 20.13x | 20.02-20.31x |
| from_i32 vs to_string | 8.9 | 19.8 | 2.24x | 2.22-2.31x |
| reverse vs string(rbegin, rend) | 5.3 | 12.0 | 2.26x | 2.20-2.29x |
| rfind_char (hit) vs rfind(char) | 2.2 | 5.1 | 2.28x | 2.24-2.31x |
| rfind_char (miss) vs rfind(char) | 1.6 | 7.5 | 4.75x | 4.70-4.80x |
| eq vs == | 1.5 | 3.5 | 2.31x | 2.30-2.33x |
| to_upper vs std::transform | 5.1 | 12.5 | 2.48x | 2.40-2.57x |
| substr vs substr | 5.4 | 13.7 | 2.52x | 2.49-2.66x |
| to_lower vs std::transform | 5.0 | 12.8 | 2.57x | 2.53-2.58x |
| rfind_not_any (hit) vs find_last_not_of | 1.8 | 4.7 | 2.64x | 2.60-2.67x |
| rfind_not_any (miss) vs find_last_not_of | 20.3 | 424.4 | 20.80x | 20.50-21.08x |
| builder (reserved) vs += (reserved) | 1.6 | 4.3 | 2.77x | 2.59-2.97x |
| eq_cstr vs == const char* | 1.9 | 5.4 | 2.79x | 2.70-2.88x |
| fmt vs std::format | 44.3 | 119.8 | 2.80x | 2.42-2.96x |
| find_any (hit) vs find_first_of | 2.6 | 7.8 | 3.02x | 3.00-3.24x |
| find_any (miss) vs find_first_of | 1.7 | 8.3 | 4.87x | 4.79-5.24x |
| new vs std::string | 3.2 | 9.9 | 3.08x | 3.05-3.09x |
| split_strs intern vs unordered_set | 57.0 | 177.2 | 3.11x | 2.78-3.18x |
| find (hit) vs find | 3.4 | 10.9 | 3.21x | 2.97-3.23x |
| find (miss) vs find | 3.5 | 12.4 | 3.56x | 3.27-3.57x |
| contains (hit) vs contains | 2.5 | 8.2 | 3.28x | 3.26-3.29x |
| contains (miss) vs contains | 2.0 | 9.5 | 4.74x | 4.65-4.76x |
| url_encode vs loop | 19.2 | 63.4 | 3.31x | 3.29-3.34x |
| wrap 20 vs greedy loop | 4.9 | 16.4 | 3.35x | 3.33-3.36x |
| rfind_any (hit) vs find_last_of | 2.1 | 7.2 | 3.38x | 3.34-3.70x |
| rfind_any (miss) vs find_last_of | 1.6 | 8.8 | 5.66x | 5.48-5.96x |
| rcut (hit) vs rfind + views | 2.6 | 9.1 | 3.46x | 3.45-3.47x |
| rcut (miss) vs rfind + views | 1.9 | 10.5 | 5.65x | 5.41-5.79x |
| join vs reserve+append | 2.7 | 9.7 | 3.55x | 3.49-3.67x |
| concat vs to_string | 9.4 | 34.4 | 3.65x | 3.55-3.67x |
| rfind (hit) vs rfind | 2.8 | 11.8 | 3.93x | 3.90-4.20x |
| rfind (miss) vs rfind | 2.0 | 11.2 | 5.59x | 5.27-5.63x |
| count vs find loop | 5.8 | 24.4 | 4.22x | 4.10-4.23x |
| hash vs std::hash | 4.6 | 19.5 | 4.26x | 4.21-4.51x |
| from_base64 vs table loop | 16.9 | 78.1 | 4.62x | 4.60-4.69x |
| utf8_valid vs byte loop | 1.4 | 6.4 | 4.67x | 4.58-4.74x |
| escape_json (some) vs switch loop | 17.2 | 85.8 | 4.84x | 4.36-6.68x |
| hash cached vs std::hash | 0.7 | 3.5 | 5.37x | 5.28-5.40x |
| unescape_json vs switch loop | 16.9 | 91.5 | 5.41x | 4.88-5.50x |
| url_decode vs loop | 14.6 | 78.8 | 5.42x | 5.37-5.72x |
| repeat x4 vs += loop | 10.0 | 62.4 | 6.17x | 6.08-6.26x |
| intern_slice vs unordered_set | 11.6 | 75.1 | 6.41x | 6.18-6.64x |
| from_hex vs table loop | 10.4 | 68.3 | 6.60x | 6.50-6.62x |
| slice_to_double vs from_chars | 11.0 | 73.8 | 6.72x | 6.68-6.99x |
| to_double vs from_chars | 10.9 | 73.7 | 6.74x | 6.69-7.04x |
| to_i64 vs stoll | 6.7 | 47.2 | 7.03x | 6.97-7.75x |
| pad_left vs string(n, c) + s | 8.1 | 61.6 | 7.41x | 5.26-8.22x |
| to_hex vs table loop | 7.9 | 62.9 | 7.96x | 7.88-8.06x |
| to_u64 vs stoull | 5.4 | 47.9 | 8.96x | 8.93-9.87x |
| escape_json (none) vs switch loop | 7.3 | 69.3 | 9.49x | 8.92-12.25x |
| to_double vs stod | 10.9 | 133.7 | 12.15x | 12.06-12.63x |
| edit_distance vs vector row | 16.4 | 208.8 | 12.73x | 12.37-12.77x |
| slice_trim vs string_view trim | 5.9 | 845.1 | 145.07x | 138.73-152.57x |
| trim vs string_view trim | 5.7 | 844.4 | 146.08x | 143.47-147.43x |
| trim_left vs string_view trim | 2.6 | 421.6 | 163.41x | 156.63-173.31x |
| trim_right vs string_view trim | 2.6 | 444.9 | 168.11x | 152.81-173.27x |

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
