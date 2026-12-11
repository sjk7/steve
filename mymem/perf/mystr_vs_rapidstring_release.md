# mystr vs rapidstring

Release build (`-O3 -flto`), Apple clang 21, Apple M1, macOS 27, one run of
50,000 calls per row, median of 5 timed runs. Ratios above 1 mean mystr is
faster. Produced by [`perf/rapidstring/rapidstring_bench.c`](rapidstring/rapidstring_bench.c):

    cmake -S . -B build/release -DMYMEM_BENCH_RAPIDSTRING=ON
    cmake --build build/release --target rapidstring_bench
    ./build/release/perf/rapidstring/rapidstring_bench

[rapidstring](https://github.com/cenit/rapidstring) (MIT, pinned at commit
`2a5fa4a`) is fetched into the build tree only when this program is asked
for. mymem and mystr do not use it.

## What is compared

rapidstring is a 32-byte owning string: up to 31 bytes in place, longer ones
on the heap. Its API covers making, copying, appending, reserving, resizing
and erasing. For everything else (searching, comparing, case, numbers,
splitting, trimming) the rapidstring side is what a rapidstring program would
write: the C library on `rs_data_c` (`memcmp`, `strstr`, `memchr`,
`strtoll`), and `rs_init_w_n` for each piece. Each row's label names the
rapidstring side.

Both sides keep every result until the next call: mystr's in an arena that is
cleared, rapidstring's in an array whose strings are freed (`rs_free`, timed).
`--checks` confirms both sides make the same bytes; it runs as the ctest
`rapidstring_bench_checks`.

The trim and split rows compare the two libraries' ways of doing the job, not
the same work: mystr returns views into the string, and rapidstring has no
view type, so it copies each piece.

## 8-byte pieces (in place for rapidstring)

| operation | mystr ns | rapidstring ns | mystr speedup |
|---|---:|---:|---:|
| new vs rs_init_w_n | 2.4 | 3.5 | **1.45x** |
| new (C string) vs rs_init_w | 4.7 | 5.2 | **1.11x** |
| copy vs rs_init_w_rs | 2.5 | 3.9 | **1.58x** |
| builder vs rs_cat_n | 1.8 | 3.9 | **2.13x** |
| builder (reserved) vs rs_cat_n (reserved) | 1.7 | 3.5 | **2.05x** |
| concat 3 vs rs_init_w_n + rs_cat_n | 11.0 | 3.7 | 0.34x |
| substr vs rs_init_w_n | 2.4 | 5.2 | **2.13x** |
| join vs rs_init_w_cap + rs_cat | 1.8 | 7.5 | **4.22x** |
| to_upper vs copy + loop | 5.0 | 4.5 | 0.90x |
| eq vs len + memcmp | 1.3 | 3.3 | **2.57x** |
| cmp_lex vs memcmp | 1.4 | 3.1 | **2.15x** |
| find vs strstr(rs_data) | 4.0 | 14.7 | **3.65x** |
| find_char vs memchr(rs_data) | 1.5 | 1.9 | **1.32x** |
| starts_with vs memcmp(rs_data) | 0.6 | 0.6 | **1.00x** |
| count vs memchr loop | 4.8 | 9.0 | **1.87x** |
| to_i64 vs strtoll(rs_data) | 8.2 | 15.3 | **1.87x** |
| trim (view) vs trim + rs_init_w_n | 4.1 | 7.3 | **1.80x** |
| split (views) vs memchr + rs_init_w_n | 11.0 | 17.8 | **1.62x** |

## 64-byte pieces (on the heap for rapidstring)

| operation | mystr ns | rapidstring ns | mystr speedup |
|---|---:|---:|---:|
| new vs rs_init_w_n | 5.6 | 24.1 | **4.27x** |
| new (C string) vs rs_init_w | 8.8 | 26.4 | **3.02x** |
| copy vs rs_init_w_rs | 5.4 | 24.4 | **4.53x** |
| builder vs rs_cat_n | 3.4 | 4.8 | **1.38x** |
| builder (reserved) vs rs_cat_n (reserved) | 3.4 | 3.7 | **1.06x** |
| concat 3 vs rs_init_w_n + rs_cat_n | 10.1 | 35.0 | **3.46x** |
| substr vs rs_init_w_n | 6.5 | 27.8 | **4.31x** |
| join vs rs_init_w_cap + rs_cat | 3.6 | 9.9 | **2.78x** |
| to_upper vs copy + loop | 9.3 | 27.0 | **2.90x** |
| eq vs len + memcmp | 1.6 | 2.9 | **1.82x** |
| cmp_lex vs memcmp | 2.2 | 3.1 | **1.38x** |
| find vs strstr(rs_data) | 17.6 | 146.2 | **8.32x** |
| find_char vs memchr(rs_data) | 2.3 | 2.5 | **1.11x** |
| starts_with vs memcmp(rs_data) | 0.9 | 1.7 | **2.02x** |
| count vs memchr loop | 30.9 | 471.2 | **15.27x** |
| to_i64 vs strtoll(rs_data) | 8.2 | 15.5 | **1.89x** |
| trim (view) vs trim + rs_init_w_n | 4.2 | 29.9 | **7.18x** |
| split (views) vs memchr + rs_init_w_n | 74.3 | 152.1 | **2.05x** |

## Where rapidstring wins, and why

- **concat 3, 8 bytes (about 0.35x).** Three short pieces through a
  stack-storage builder cost about 10 ns; rapidstring builds the same
  14 bytes in its in-place buffer in under 4 ns. Each builder's string lands
  where the previous one ended, so consecutive builders form a chain through
  the arena's top (the end of one string decides where the next begins).
  rapidstring's in-place strings touch no shared state. At 64 bytes, where
  rapidstring has to allocate, the same row is 3.5x the other way. For short
  strings from known pieces, `mystr_join` (under 2 ns here) avoids the builder.
- **to_upper, 8 bytes (about 0.9x).** Copying 8 bytes into an in-place
  buffer is cheaper than pushing a new arena string. At 64 bytes mystr is
  2.9x faster.
