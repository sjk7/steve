# mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on battery with Low Power
Mode on**: absolute times are slower than a mains-powered run on both sides
alike, so compare rows within this page, not against other pages. Release
build (`build/release`: `-O3 -DNDEBUG`, LTO on; both sides optimised).
50,000 calls per row, median of 5 within a run, **median of three runs**,
with the range across them. Library at commit 0126f96. Losses (under 1x)
are in bold.

## 64-byte pieces (rapidstring on the heap), worst first

Not yet a clear win at 64 B:

- `len` (0.82x): the length is read from the mystr header next to its
  bytes, against a field in rapidstring's own struct; the time is cache
  footprint (about 4 MB touched against 1.2 MB), not code.
- `builder (reserved)` (1.04x): a tie.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| **len vs rs_len** | 1.2 | 1.0 | **0.82x** | 0.82-0.82x |
| builder (reserved) vs rs_cat_n (reserved) | 5.5 | 5.8 | 1.04x | 1.03-1.05x |
| builder vs rs_cat_n | 5.5 | 7.3 | 1.31x | 1.30-1.31x |
| cmp_lex vs memcmp | 3.6 | 4.9 | 1.37x | 1.36-1.38x |
| starts_with vs memcmp(rs_data) | 1.4 | 2.4 | 1.70x | 1.54-1.72x |
| find_char vs memchr(rs_data) | 2.0 | 4.1 | 1.99x | 1.91-2.05x |
| to_i64 vs strtoll(rs_data) | 11.9 | 25.0 | 2.09x | 2.07-2.13x |
| eq vs len + memcmp | 2.2 | 4.6 | 2.10x | 2.04-2.53x |
| to_upper vs copy + loop | 15.7 | 43.1 | 2.73x | 2.71-2.75x |
| join vs rs_init_w_cap + rs_cat | 5.6 | 16.4 | 2.90x | 2.86-2.92x |
| new (C string) vs rs_init_w | 14.1 | 41.9 | 2.97x | 2.96-2.99x |
| concat 3 vs rs_init_w_n + rs_cat_n | 15.3 | 56.5 | 3.69x | 3.66-3.70x |
| substr vs rs_init_w_n | 10.3 | 42.7 | 4.12x | 3.93-4.13x |
| new vs rs_init_w_n | 8.9 | 38.3 | 4.32x | 4.29-4.34x |
| copy vs rs_init_w_rs | 8.7 | 38.7 | 4.47x | 4.45-4.51x |
| split (views) vs memchr + rs_init_w_n | 35.6 | 240.8 | 6.76x | 6.73-6.81x |
| concat 3 (mystr_concat) vs the same | 8.0 | 56.3 | 6.99x | 6.98-7.04x |
| find vs strstr(rs_data) | 30.3 | 239.3 | 7.91x | 7.89-8.01x |
| trim (view) vs trim + rs_init_w_n | 5.6 | 46.0 | 8.18x | 7.98-8.24x |
| count vs memchr loop | 50.9 | 770.7 | 15.17x | 14.82-15.18x |


## 8-byte pieces (rapidstring in place), worst first

- `concat 3` through a builder (0.74x) loses: the builder makes the bytes
  in place on the stack, then copies them into the arena.
  `mystr_concat`, which makes the same three pieces in one allocation,
  wins (1.29x).
- `starts_with` (1.00x) is a tie.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| **concat 3 vs rs_init_w_n + rs_cat_n** | 7.2 | 5.3 | **0.74x** | 0.74-0.74x |
| starts_with vs memcmp(rs_data) | 1.0 | 1.0 | 1.00x | 1.00-1.00x |
| to_upper vs copy + loop | 6.6 | 6.9 | 1.04x | 1.04-1.04x |
| new (C string) vs rs_init_w | 5.7 | 6.3 | 1.11x | 1.10-1.11x |
| concat 3 (mystr_concat) vs the same | 4.2 | 5.4 | 1.29x | 1.27-1.29x |
| find_char vs memchr(rs_data) | 2.2 | 3.1 | 1.42x | 1.42-1.45x |
| new vs rs_init_w_n | 2.9 | 4.3 | 1.50x | 1.50-1.50x |
| copy vs rs_init_w_rs | 3.0 | 4.9 | 1.64x | 1.61-1.74x |
| count vs memchr loop | 8.3 | 15.0 | 1.80x | 1.79-1.83x |
| len vs rs_len | 0.5 | 1.0 | 1.89x | 1.89-1.96x |
| builder (reserved) vs rs_cat_n (reserved) | 2.2 | 4.6 | 2.06x | 2.04-2.08x |
| builder vs rs_cat_n | 2.3 | 4.8 | 2.11x | 2.09-2.13x |
| to_i64 vs strtoll(rs_data) | 11.9 | 25.1 | 2.11x | 2.08-2.15x |
| cmp_lex vs memcmp | 2.2 | 4.6 | 2.13x | 2.13-2.16x |
| trim (view) vs trim + rs_init_w_n | 5.6 | 12.0 | 2.14x | 2.13-2.15x |
| substr vs rs_init_w_n | 3.4 | 7.4 | 2.18x | 2.16-2.22x |
| eq vs len + memcmp | 2.1 | 5.1 | 2.42x | 2.39-2.42x |
| split (views) vs memchr + rs_init_w_n | 11.4 | 29.0 | 2.55x | 2.54-2.57x |
| join vs rs_init_w_cap + rs_cat | 2.4 | 11.2 | 4.64x | 4.61-4.64x |
| find vs strstr(rs_data) | 2.5 | 23.9 | 9.55x | 9.52-9.58x |


## Notes

- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang only; the clang-cl and MSVC columns were not rerun.
- Raw output: three runs of `build/release/perf/rapidstring/rapidstring_bench`.
