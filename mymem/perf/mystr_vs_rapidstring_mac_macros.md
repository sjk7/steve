# mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Release build (`build/release`: `-O3 -DNDEBUG`, LTO on; both
sides optimised). 50,000 calls per row, median of 5 within a run, **median
of three runs**, with the range across them. Library at commit ef2868c.
Losses (under 1x) are in bold.

## 64-byte pieces (rapidstring on the heap), worst first

No row is under 1x at 64 B. The closest is `builder (reserved)` (1.05x):
both sides append 3.2 MB of pieces into one string, and the copy is all the
work.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| builder (reserved) vs rs_cat_n (reserved) | 3.4 | 3.6 | 1.05x | 1.03-1.05x |
| cmp_lex vs memcmp | 2.2 | 3.0 | 1.25x | 1.20-1.35x |
| builder vs rs_cat_n | 3.6 | 4.8 | 1.34x | 1.24-1.36x |
| len vs rs_len (in cache) | 0.5 | 0.7 | 1.35x | 1.31-1.38x |
| starts_with vs memcmp(rs_data) | 0.9 | 1.5 | 1.72x | 1.51-1.88x |
| eq vs len + memcmp | 1.4 | 2.8 | 1.88x | 1.81-2.32x |
| find_char vs memchr(rs_data) | 1.2 | 2.5 | 2.05x | 1.76-2.16x |
| to_i64 vs strtoll(rs_data) | 7.2 | 15.3 | 2.12x | 2.02-2.15x |
| to_upper vs copy + loop | 9.8 | 27.1 | 2.74x | 2.69-3.57x |
| join vs rs_init_w_cap + rs_cat | 3.5 | 10.0 | 2.91x | 2.90-2.91x |
| new (C string) vs rs_init_w | 8.9 | 26.2 | 2.95x | 2.93-2.96x |
| concat 3 vs rs_init_w_n + rs_cat_n | 9.6 | 34.9 | 3.64x | 3.51-3.73x |
| new vs rs_init_w_n | 5.7 | 23.8 | 4.16x | 4.11-4.35x |
| substr vs rs_init_w_n | 6.3 | 28.2 | 4.48x | 4.39-4.48x |
| copy vs rs_init_w_rs | 5.3 | 24.4 | 4.57x | 4.38-4.66x |
| split (views) vs memchr + rs_init_w_n | 22.6 | 151.8 | 6.86x | 6.58-7.18x |
| concat 3 (mystr_concat) vs the same | 5.0 | 34.7 | 6.95x | 6.71-6.99x |
| find vs strstr(rs_data) | 18.5 | 147.1 | 7.95x | 7.94-7.96x |
| trim (view) vs trim + rs_init_w_n | 3.4 | 29.0 | 8.41x | 8.16-8.51x |
| count vs memchr loop | 31.3 | 473.2 | 15.11x | 15.05-15.14x |


## 8-byte pieces (rapidstring in place), worst first

- `concat 3` through a builder (0.74x) loses: the builder makes the bytes
  in place on the stack, then copies them into the arena, and reading back
  bytes just written in small pieces waits for the writes to finish.
  rapidstring's short string never moves out of its struct. Writing each
  add to the arena as well, so the end had nothing to copy, was tried and
  measured: 7.1 to 11.5 ns, slower. `mystr_concat`, which makes the same
  three pieces in one allocation, wins (1.28x).
- `starts_with` (1.00x) is a tie.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| **concat 3 vs rs_init_w_n + rs_cat_n** | 4.5 | 3.3 | **0.74x** | 0.74-0.74x |
| starts_with vs memcmp(rs_data) | 0.6 | 0.6 | 1.00x | 1.00-1.00x |
| to_upper vs copy + loop | 4.1 | 4.4 | 1.05x | 1.03-1.10x |
| new (C string) vs rs_init_w | 3.6 | 4.0 | 1.12x | 1.11-1.13x |
| concat 3 (mystr_concat) vs the same | 2.6 | 3.4 | 1.28x | 1.27-1.30x |
| len vs rs_len (in cache) | 0.5 | 0.7 | 1.35x | 1.26-1.35x |
| find_char vs memchr(rs_data) | 1.4 | 1.9 | 1.43x | 1.38-1.44x |
| new vs rs_init_w_n | 1.8 | 2.7 | 1.49x | 1.48-1.49x |
| copy vs rs_init_w_rs | 1.9 | 3.0 | 1.61x | 1.60-1.63x |
| count vs memchr loop | 5.2 | 9.2 | 1.79x | 1.66-1.80x |
| builder (reserved) vs rs_cat_n (reserved) | 1.4 | 3.8 | 2.01x | 1.99-4.17x |
| to_i64 vs strtoll(rs_data) | 7.4 | 15.3 | 2.06x | 2.05-2.09x |
| cmp_lex vs memcmp | 1.3 | 3.0 | 2.10x | 1.96-2.21x |
| builder vs rs_cat_n | 1.4 | 3.0 | 2.11x | 2.11-2.13x |
| trim (view) vs trim + rs_init_w_n | 3.4 | 7.5 | 2.12x | 2.10-2.24x |
| substr vs rs_init_w_n | 2.1 | 4.8 | 2.21x | 2.16-2.26x |
| eq vs len + memcmp | 1.3 | 3.2 | 2.43x | 2.36-2.45x |
| split (views) vs memchr + rs_init_w_n | 7.0 | 17.7 | 2.55x | 2.46-2.59x |
| join vs rs_init_w_cap + rs_cat | 1.5 | 7.0 | 4.66x | 4.65-4.69x |
| find vs strstr(rs_data) | 1.6 | 14.8 | 9.44x | 9.14-9.74x |


## Notes

- `len` reads the first 1,024 strings over and over (string `i & 1023`),
  on both sides, so the strings stay in cache and the row times the length
  read. Over all 50,000 strings it timed the layouts instead: rapidstring's
  length is in its 24-byte struct, all side by side in one array; mystr's
  is in each string's header next to its bytes, a new cache line per string
  at 64 bytes (0.82x).
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang only; the clang-cl and MSVC columns were not rerun.
- Raw output: three runs of `build/release/perf/rapidstring/rapidstring_bench`.
