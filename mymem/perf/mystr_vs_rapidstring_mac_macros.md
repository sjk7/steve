# mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Release build (`build/release`: `-O3 -DNDEBUG`, LTO on; both
sides optimised). 50,000 calls per row, median of 5 within a run, **median
of three runs**, with the range across them. Library at commit 73683ee.
Losses (under 1x) are in bold.

## 64-byte pieces (rapidstring on the heap), worst first

No row is under 1x at 64 B. The closest is `builder (reserved)` (1.15x):
both sides append 3.2 MB of pieces into one string, and the copy is all the
work.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| builder (reserved) vs rs_cat_n (reserved) | 3.2 | 3.7 | 1.15x | 1.14-1.16x |
| len vs rs_len (in cache) | 0.5 | 0.7 | 1.35x | 1.30-1.35x |
| cmp_lex vs memcmp | 2.3 | 3.1 | 1.39x | 1.32-1.40x |
| builder vs rs_cat_n | 3.2 | 4.8 | 1.49x | 1.47-1.52x |
| starts_with vs memcmp(rs_data) | 0.9 | 1.6 | 1.80x | 1.77-2.80x |
| find_char vs memchr(rs_data) | 1.3 | 2.6 | 2.08x | 1.86-3.41x |
| to_i64 vs strtoll(rs_data) | 7.3 | 15.6 | 2.12x | 2.08-2.12x |
| eq vs len + memcmp | 1.4 | 3.0 | 2.18x | 2.10-2.19x |
| to_upper vs copy + loop | 9.9 | 27.3 | 2.78x | 2.71-3.06x |
| join vs rs_init_w_cap + rs_cat | 3.5 | 10.1 | 2.86x | 2.85-2.90x |
| new (C string) vs rs_init_w | 8.8 | 26.4 | 3.00x | 3.00-3.00x |
| concat 3 vs rs_init_w_n + rs_cat_n | 9.2 | 35.7 | 3.88x | 3.81-3.88x |
| substr vs rs_init_w_n | 6.5 | 25.7 | 4.01x | 3.95-4.09x |
| new vs rs_init_w_n | 5.6 | 24.2 | 4.33x | 4.28-4.34x |
| copy vs rs_init_w_rs | 5.4 | 24.5 | 4.57x | 4.54-4.58x |
| split (views) vs memchr + rs_init_w_n | 22.3 | 153.6 | 6.88x | 6.86-7.12x |
| concat 3 (mystr_concat) vs the same | 5.1 | 35.6 | 6.99x | 6.86-7.32x |
| find vs strstr(rs_data) | 18.6 | 149.3 | 8.02x | 8.00-8.79x |
| trim (view) vs trim + rs_init_w_n | 3.5 | 28.7 | 8.19x | 8.11-8.20x |
| count vs memchr loop | 31.4 | 477.5 | 15.20x | 14.48-15.21x |

## 8-byte pieces (rapidstring in place), worst first

- `concat 3` through a builder (0.74x) loses: the builder makes the bytes
  in place on the stack, then copies them into the arena, and reading back
  bytes just written in small pieces waits for the writes to finish.
  rapidstring's short string never moves out of its struct. Writing each
  add to the arena as well, so the end had nothing to copy, was tried and
  measured: 7.1 to 11.5 ns, slower. `mystr_concat`, which makes the same
  three pieces in one allocation, wins (1.27x).
- `starts_with` (1.00x) is a tie.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| **concat 3 vs rs_init_w_n + rs_cat_n** | 4.5 | 3.3 | **0.74x** | 0.74-0.77x |
| starts_with vs memcmp(rs_data) | 0.6 | 0.6 | 1.00x | 1.00-1.00x |
| to_upper vs copy + loop | 4.1 | 4.3 | 1.04x | 1.04-1.05x |
| new (C string) vs rs_init_w | 3.6 | 4.0 | 1.11x | 1.10-1.11x |
| concat 3 (mystr_concat) vs the same | 2.6 | 3.3 | 1.27x | 1.27-1.28x |
| len vs rs_len (in cache) | 0.5 | 0.7 | 1.35x | 1.29-1.35x |
| find_char vs memchr(rs_data) | 1.4 | 1.9 | 1.43x | 1.41-1.43x |
| new vs rs_init_w_n | 1.9 | 2.7 | 1.43x | 1.40-1.49x |
| copy vs rs_init_w_rs | 1.8 | 3.0 | 1.65x | 1.63-1.68x |
| count vs memchr loop | 4.8 | 9.2 | 1.90x | 1.90-1.91x |
| builder (reserved) vs rs_cat_n (reserved) | 1.4 | 2.9 | 2.03x | 2.01-2.08x |
| to_i64 vs strtoll(rs_data) | 7.4 | 15.6 | 2.12x | 2.11-2.12x |
| trim (view) vs trim + rs_init_w_n | 3.6 | 7.5 | 2.13x | 2.06-2.13x |
| builder vs rs_cat_n | 1.4 | 3.0 | 2.15x | 2.13-2.16x |
| cmp_lex vs memcmp | 1.4 | 2.9 | 2.18x | 2.10-2.19x |
| substr vs rs_init_w_n | 2.1 | 4.7 | 2.18x | 2.11-2.24x |
| eq vs len + memcmp | 1.4 | 3.2 | 2.39x | 2.34-2.42x |
| split (views) vs memchr + rs_init_w_n | 7.1 | 18.0 | 2.55x | 2.54-2.57x |
| join vs rs_init_w_cap + rs_cat | 1.5 | 7.2 | 4.63x | 4.62-4.72x |
| find vs strstr(rs_data) | 1.6 | 14.5 | 9.29x | 9.12-9.29x |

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
