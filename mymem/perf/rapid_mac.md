# mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on mains power, Low Power
Mode off**. Release build (`build/release`: `-O3 -DNDEBUG`, LTO on; both
sides optimised). 50,000 calls per row, median of 5 within a run, **median
of three runs**, with the range across them. Library at commit 73683ee.
Losses (under 1x) are in bold.

Searches are timed twice, with the needles the std::string page uses:
`(hit)`, where the needle is found, and `(miss)`, where it is not. Each
hit row sits directly above its miss row, the pair placed by the worse of
the two, so the table is still worst first.

## 64-byte pieces (rapidstring on the heap), worst first

No row is under 1x at 64 B. The closest is `builder (reserved)` (1.15x):
both sides append 3.2 MB of pieces into one string, and the copy is all the
work.

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| builder (reserved) vs rs_cat_n (reserved) | 3.2 | 3.8 | 1.19x | 1.14-1.19x |
| len vs rs_len (in cache) | 0.5 | 0.7 | 1.35x | 1.31-1.38x |
| cmp_lex vs memcmp | 2.2 | 3.2 | 1.45x | 1.34-1.80x |
| builder vs rs_cat_n | 3.1 | 5.3 | 1.68x | 1.59-1.79x |
| find_char (hit) vs memchr(rs_data) | 1.3 | 2.7 | 2.13x | 2.06-2.21x |
| find_char (miss) vs memchr(rs_data) | 2.2 | 4.2 | 1.84x | 1.82-1.93x |
| starts_with (hit) vs memcmp(rs_data) | 0.9 | 1.7 | 1.93x | 1.86-4.18x |
| starts_with (miss) vs memcmp(rs_data) | 0.9 | 1.6 | 1.91x | 1.74-2.67x |
| to_i64 vs strtoll(rs_data) | 7.9 | 16.6 | 2.10x | 2.03-2.11x |
| eq vs len + memcmp | 1.4 | 3.2 | 2.35x | 2.01-2.37x |
| to_upper vs copy + loop | 9.7 | 27.1 | 2.79x | 2.76-2.80x |
| join vs rs_init_w_cap + rs_cat | 3.4 | 10.0 | 2.88x | 2.82-2.91x |
| new (C string) vs rs_init_w | 8.8 | 26.8 | 3.04x | 1.25-3.06x |
| concat 3 vs rs_init_w_n + rs_cat_n | 9.2 | 34.7 | 3.88x | 3.70-3.91x |
| find (hit) vs strstr(rs_data) | 1.5 | 6.2 | 4.01x | 3.96-4.59x |
| find (miss) vs strstr(rs_data) | 18.9 | 147.6 | 7.80x | 7.80-7.81x |
| new vs rs_init_w_n | 5.7 | 24.6 | 4.19x | 0.45-4.41x |
| copy vs rs_init_w_rs | 5.4 | 24.2 | 4.47x | 4.38-4.48x |
| substr vs rs_init_w_n | 6.4 | 28.8 | 4.52x | 4.12-4.91x |
| split (views) vs memchr + rs_init_w_n | 22.5 | 156.4 | 6.94x | 6.92-7.09x |
| concat 3 (mystr_concat) vs the same | 4.9 | 34.9 | 7.07x | 7.07-7.13x |
| trim (view) vs trim + rs_init_w_n | 3.8 | 30.6 | 8.33x | 7.96-8.57x |
| count vs memchr loop | 30.8 | 472.7 | 15.31x | 15.13-16.19x |

## 8-byte pieces (rapidstring in place), worst first

- `concat 3` through a builder (0.74x) loses: the builder makes the bytes
  in place on the stack, then copies them into the arena, and reading back
  bytes just written in small pieces waits for the writes to finish.
  rapidstring's short string never moves out of its struct. Writing each
  add to the arena as well, so the end had nothing to copy, was tried and
  measured: 7.1 to 11.5 ns, slower. `mystr_concat`, which makes the same
  three pieces in one allocation, wins (1.27x).

| operation | mystr ns | rapidstring ns | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| **concat 3 vs rs_init_w_n + rs_cat_n** | 4.4 | 3.3 | **0.74x** | 0.73-0.74x |
| to_upper vs copy + loop | 4.1 | 4.2 | 1.05x | 1.03-1.08x |
| new (C string) vs rs_init_w | 3.8 | 4.1 | 1.09x | 1.08-1.11x |
| concat 3 (mystr_concat) vs the same | 2.6 | 3.4 | 1.27x | 1.26-1.33x |
| starts_with (hit) vs memcmp(rs_data) | 0.5 | 0.7 | 1.31x | 1.29-1.36x |
| starts_with (miss) vs memcmp(rs_data) | 0.5 | 0.6 | 1.28x | 1.27-1.33x |
| len vs rs_len (in cache) | 0.5 | 0.7 | 1.35x | 1.33-1.35x |
| find_char (hit) vs memchr(rs_data) | 1.4 | 1.9 | 1.42x | 1.36-1.47x |
| find_char (miss) vs memchr(rs_data) | 1.1 | 1.9 | 1.80x | 1.77-1.81x |
| new vs rs_init_w_n | 1.9 | 2.8 | 1.49x | 1.48-1.50x |
| copy vs rs_init_w_rs | 1.9 | 3.0 | 1.61x | 1.53-1.63x |
| count vs memchr loop | 4.8 | 9.2 | 1.91x | 1.91-1.92x |
| builder (reserved) vs rs_cat_n (reserved) | 1.4 | 2.9 | 2.04x | 1.99-2.06x |
| cmp_lex vs memcmp | 1.4 | 2.9 | 2.07x | 2.00-2.07x |
| trim (view) vs trim + rs_init_w_n | 3.5 | 7.3 | 2.10x | 2.02-2.14x |
| builder vs rs_cat_n | 1.5 | 3.0 | 2.11x | 2.01-2.13x |
| to_i64 vs strtoll(rs_data) | 7.4 | 15.5 | 2.11x | 2.09-2.12x |
| substr vs rs_init_w_n | 2.2 | 4.8 | 2.16x | 2.13-2.18x |
| eq vs len + memcmp | 1.3 | 3.2 | 2.40x | 2.19-2.42x |
| split (views) vs memchr + rs_init_w_n | 7.1 | 18.3 | 2.59x | 2.52-2.66x |
| find (hit) vs strstr(rs_data) | 1.6 | 5.4 | 3.23x | 3.23-3.27x |
| find (miss) vs strstr(rs_data) | 1.5 | 14.5 | 9.36x | 9.27-9.44x |
| join vs rs_init_w_cap + rs_cat | 1.5 | 6.9 | 4.59x | 4.56-4.68x |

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
