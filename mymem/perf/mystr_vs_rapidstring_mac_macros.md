# mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026-12-12, Apple M1, Apple clang 21, **on battery with Low Power
Mode on**: absolute times are slower than a mains-powered run on both sides
alike, so compare rows within this page, not against other pages. Release
build (`CMAKE_BUILD_TYPE=Release`, `-O3 -DNDEBUG`, LTO on; both sides
optimised). 50,000 calls per row, median of 5 within a run, **median of
three runs**; the last column is the speedup range across them. `--checks`
passes.

## 8-byte pieces (rapidstring in place)

Losses first, then every other row, all worst first:

| operation | mystr | rapidstring | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| concat 3 vs rs_init_w_n + rs_cat_n | 7.5 | 5.4 | 0.73x | 0.72-0.75x |
| to_upper vs copy + loop | 8.2 | 6.9 | 0.84x | 0.64-0.84x |
| starts_with vs memcmp(rs_data) | 1.0 | 1.0 | 1.00x | 0.98-1.02x |
| new (C string) vs rs_init_w | 5.7 | 6.4 | 1.10x | 0.98-1.11x |
| concat 3 (mystr_concat) vs the same | 4.2 | 5.3 | 1.28x | 1.27-1.28x |
| find_char vs memchr(rs_data) | 2.4 | 3.1 | 1.28x | 1.28-1.29x |
| split (views) vs memchr + rs_init_w_n | 20.7 | 29.0 | 1.40x | 1.21-1.40x |
| new vs rs_init_w_n | 2.9 | 4.3 | 1.48x | 1.47-1.52x |
| copy vs rs_init_w_rs | 3.0 | 4.8 | 1.64x | 1.60-1.66x |
| len vs rs_len | 0.6 | 1.0 | 1.87x | 1.82-1.89x |
| count vs memchr loop | 7.9 | 14.9 | 1.90x | 1.88-1.90x |
| builder (reserved) vs rs_cat_n (reserved) | 2.3 | 4.6 | 2.04x | 2.03-2.05x |
| builder vs rs_cat_n | 2.3 | 4.8 | 2.10x | 2.09-2.12x |
| cmp_lex vs memcmp | 2.2 | 4.7 | 2.13x | 2.12-2.14x |
| to_i64 vs strtoll(rs_data) | 11.8 | 27.0 | 2.15x | 2.12-2.30x |
| trim (view) vs trim + rs_init_w_n | 5.6 | 12.8 | 2.17x | 2.12-2.27x |
| substr vs rs_init_w_n | 3.6 | 8.3 | 2.23x | 2.20-2.32x |
| find vs strstr(rs_data) | 10.1 | 23.4 | 2.32x | 2.30-2.35x |
| eq vs len + memcmp | 2.2 | 5.2 | 2.40x | 2.39-2.41x |
| join vs rs_init_w_cap + rs_cat | 2.6 | 11.6 | 4.45x | 4.45-4.62x |

## 64-byte pieces (rapidstring on the heap)

| operation | mystr | rapidstring | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| len vs rs_len | 1.2 | 1.0 | 0.82x | 0.82-0.84x |
| find_char vs memchr(rs_data) | 4.1 | 4.1 | 0.99x | 0.90-1.00x |
| builder (reserved) vs rs_cat_n (reserved) | 5.6 | 6.9 | 1.03x | 1.03-1.23x |
| builder vs rs_cat_n | 5.6 | 7.4 | 1.31x | 1.31-2.14x |
| cmp_lex vs memcmp | 3.6 | 5.1 | 1.41x | 1.25-2.76x |
| starts_with vs memcmp(rs_data) | 1.4 | 2.4 | 1.70x | 1.48-3.00x |
| split (views) vs memchr + rs_init_w_n | 120.9 | 240.8 | 2.00x | 1.99-2.04x |
| to_i64 vs strtoll(rs_data) | 11.8 | 25.0 | 2.12x | 2.07-2.30x |
| eq vs len + memcmp | 2.2 | 4.7 | 2.15x | 1.88-2.54x |
| join vs rs_init_w_cap + rs_cat | 5.8 | 16.2 | 2.79x | 2.75-3.43x |
| to_upper vs copy + loop | 15.0 | 43.3 | 2.88x | 2.28-2.89x |
| new (C string) vs rs_init_w | 14.2 | 42.2 | 2.97x | 2.97-3.14x |
| concat 3 vs rs_init_w_n + rs_cat_n | 15.3 | 56.1 | 3.67x | 3.64-3.76x |
| substr vs rs_init_w_n | 10.3 | 41.8 | 4.05x | 4.04-4.06x |
| new vs rs_init_w_n | 9.0 | 38.6 | 4.31x | 4.27-4.87x |
| copy vs rs_init_w_rs | 8.7 | 39.2 | 4.54x | 4.48-5.27x |
| concat 3 (mystr_concat) vs the same | 7.9 | 56.5 | 7.16x | 5.30-7.21x |
| find vs strstr(rs_data) | 32.8 | 240.3 | 7.33x | 7.31-7.38x |
| trim (view) vs trim + rs_init_w_n | 5.6 | 46.0 | 8.18x | 8.12-8.20x |
| count vs memchr loop | 50.4 | 771.3 | 15.31x | 13.97-15.34x |

## Notes

- `concat 3` (generic) loses at 8 bytes every run; `mystr_concat` makes the
  same pieces in one allocation and wins (1.28x at 8 B, 7.16x at 64 B).
- `to_upper` loses on 8 bytes and wins at 64.
- `len` at 64 B is the pointer chase into arena memory against a field in
  rapidstring's own struct.
- A row whose range crosses 1x is a tie until it settles (`starts_with` at
  8 B, `find_char` at 64 B).
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang only; the clang-cl and MSVC columns were not rerun.
