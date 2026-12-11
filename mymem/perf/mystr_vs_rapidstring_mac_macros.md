# mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026-12-11, Apple M1, Apple clang 21. Release build
(`CMAKE_BUILD_TYPE=Release`, `-O3 -DNDEBUG`, LTO on; both sides optimised).
200,000 calls per row, median of 5 within a run, **median of three runs**;
the last column is the speedup range across them. `--checks` passes.

## 8-byte pieces (rapidstring in place)

Losses first, then every other row, all worst first:

| operation | mystr | rapidstring | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| concat 3 vs rs_init_w_n + rs_cat_n | 4.6 | 3.5 | 0.76x | 0.74-0.78x |
| to_upper vs copy + loop | 4.9 | 4.4 | 0.90x | 0.90-0.92x |
| starts_with vs memcmp(rs_data) | 0.7 | 0.7 | 1.00x | 0.86-1.14x |
| new (C string) vs rs_init_w | 3.7 | 4.2 | 1.14x | 1.08-1.17x |
| concat 3 (mystr_concat) vs the same | 2.7 | 3.5 | 1.30x | 1.25-1.30x |
| find_char vs memchr(rs_data) | 1.5 | 2.0 | 1.33x | 1.27-1.33x |
| copy vs rs_init_w_rs | 2.0 | 3.1 | 1.55x | 1.55-1.60x |
| new vs rs_init_w_n | 1.9 | 3.1 | 1.63x | 1.63-1.68x |
| split (views) vs memchr + rs_init_w_n | 11.2 | 19.0 | 1.70x | 1.63-1.72x |
| trim (view) vs trim + rs_init_w_n | 4.2 | 7.6 | 1.81x | 1.77-1.81x |
| to_i64 vs strtoll(rs_data) | 8.5 | 15.6 | 1.84x | 1.84-1.85x |
| count vs memchr loop | 4.9 | 9.3 | 1.90x | 1.90-1.90x |
| builder (reserved) vs rs_cat_n (reserved) | 1.5 | 2.9 | 1.93x | 1.93-2.00x |
| builder vs rs_cat_n | 1.5 | 3.0 | 2.00x | 2.00-2.14x |
| len vs rs_len | 0.3 | 0.6 | 2.00x | 2.00-2.67x |
| cmp_lex vs memcmp | 1.4 | 2.9 | 2.07x | 2.07-2.14x |
| substr vs rs_init_w_n | 2.2 | 4.7 | 2.14x | 2.13-2.14x |
| eq vs len + memcmp | 1.4 | 3.2 | 2.29x | 2.29-2.36x |
| find vs strstr(rs_data) | 4.2 | 15.0 | 3.57x | 3.55-3.57x |
| join vs rs_init_w_cap + rs_cat | 1.6 | 7.1 | 4.44x | 4.44-4.50x |

## 64-byte pieces (rapidstring on the heap)

| operation | mystr | rapidstring | speedup | range (3 runs) |
|---|---:|---:|---:|---:|
| len vs rs_len | 1.7 | 0.7 | 0.41x | 0.32-0.41x |
| builder (reserved) vs rs_cat_n (reserved) | 4.9 | 4.2 | 0.86x | 0.86-0.92x |
| builder vs rs_cat_n | 4.6 | 8.0 | 1.74x | 1.68-6.11x |
| to_i64 vs strtoll(rs_data) | 8.5 | 15.7 | 1.85x | 1.85-1.87x |
| split (views) vs memchr + rs_init_w_n | 76.3 | 154.0 | 2.02x | 2.00-2.02x |
| join vs rs_init_w_cap + rs_cat | 4.0 | 10.8 | 2.70x | 2.70-2.86x |
| to_upper vs copy + loop | 9.3 | 28.1 | 3.02x | 2.99-3.17x |
| new (C string) vs rs_init_w | 8.8 | 26.8 | 3.05x | 3.03-3.05x |
| concat 3 vs rs_init_w_n + rs_cat_n | 9.9 | 36.2 | 3.66x | 3.50-3.85x |
| find_char vs memchr(rs_data) | 2.6 | 10.6 | 4.08x | 3.73-4.89x |
| starts_with vs memcmp(rs_data) | 1.4 | 5.8 | 4.14x | 4.07-4.14x |
| copy vs rs_init_w_rs | 6.0 | 26.2 | 4.37x | 3.91-5.00x |
| new vs rs_init_w_n | 5.6 | 24.5 | 4.38x | 4.34-4.47x |
| cmp_lex vs memcmp | 2.4 | 11.5 | 4.79x | 4.03-4.79x |
| substr vs rs_init_w_n | 6.5 | 39.3 | 6.05x | 5.91-6.05x |
| eq vs len + memcmp | 1.6 | 11.1 | 6.94x | 6.81-7.56x |
| concat 3 (mystr_concat) vs the same | 5.2 | 36.2 | 6.96x | 6.75-7.04x |
| trim (view) vs trim + rs_init_w_n | 4.2 | 29.4 | 7.00x | 6.84-7.00x |
| find vs strstr(rs_data) | 17.9 | 150.6 | 8.41x | 8.40-8.51x |
| count vs memchr loop | 31.6 | 483.4 | 15.30x | 15.05-15.38x |

## Notes

- `concat 3` (generic) loses every run; `mystr_concat` makes the same pieces
  in one allocation and wins.
- `to_upper` loses on 8 bytes and wins at 64.
- A row whose range crosses 1x is a tie until it settles.
- Truth values are `uint32_t` (1 or 0); a NULL `MyStr*` reads as the empty
  string to every predicate and search.
- Mac clang only; the clang-cl and MSVC columns were not rerun.
