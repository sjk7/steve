# mystr vs rapidstring

Release builds of [`perf/rapidstring/rapidstring_bench.c`](rapidstring/rapidstring_bench.c),
50,000 calls per row, median of 5 timed runs, one machine (Apple M1,
macOS 27):

- **Mac clang**: Apple clang 21, `-O3 -flto`, native arm64.
- **clang-cl**: LLVM clang-cl 23.1.7 with lld-link, `/O2 -flto`, x64
  against the MSVC libraries, run under Wine (Rosetta 2).
- **MSVC**: cl.exe 19.52, `/O2 /GL /LTCG`, x64, run under Wine (Rosetta 2).

Each cell is `mystr ns / rapidstring ns = mystr speedup`; above 1 means
mystr is faster. Compare ratios across columns, not nanoseconds: the
Windows columns run translated x64 code.

    # Mac
    cmake -S . -B build/release -DMYMEM_BENCH_RAPIDSTRING=ON
    cmake --build build/release --target rapidstring_bench
    MYMEM_OPTIMISED=1 ./build/release/perf/rapidstring/rapidstring_bench

    # clang-cl (needs msvc-wine's ~/msvc and Homebrew llvm)
    cmake -S . -B build/bench-clangcl-release-rapidstring -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DMYMEM_BENCH_RAPIDSTRING=ON \
        -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/clang-cl-x64.cmake

    # MSVC
    cmake --preset msvc-wine-release -B build/bench-msvc-release-rapidstring \
        -DMYMEM_BENCH_RAPIDSTRING=ON

    # then, for either Windows tree
    cmake --build <tree> --target rapidstring_bench
    WINEPREFIX=~/msvc/wine-prefix MYMEM_OPTIMISED=1 \
        wine <tree>/perf/rapidstring/rapidstring_bench.exe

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

| operation | Mac clang | clang-cl | MSVC |
|---|---:|---:|---:|
| new vs rs_init_w_n | 1.9 / 2.7 = **1.45x** | 2.0 / 4.0 = **1.98x** | 3.3 / 4.8 = **1.46x** |
| new (C string) vs rs_init_w | 3.6 / 4.2 = **1.16x** | 5.4 / 6.2 = **1.15x** | 5.7 / 11.2 = **1.97x** |
| copy vs rs_init_w_rs | 2.1 / 3.2 = **1.48x** | 2.1 / 5.1 = **2.40x** | 3.3 / 4.6 = **1.38x** |
| builder vs rs_cat_n | 1.4 / 3.1 = **2.17x** | 1.6 / 4.8 = **2.89x** | 1.7 / 5.1 = **2.98x** |
| builder (reserved) vs rs_cat_n (reserved) | 1.4 / 2.9 = **2.06x** | 1.6 / 4.9 = **3.03x** | 1.7 / 5.9 = **3.46x** |
| concat 3 vs rs_init_w_n + rs_cat_n | 5.0 / 3.3 = 0.66x | 9.1 / 6.4 = 0.70x | 10.0 / 6.1 = 0.61x |
| substr vs rs_init_w_n | 2.3 / 4.9 = **2.15x** | 2.6 / 6.6 = **2.53x** | 4.8 / 4.7 = 0.99x |
| join vs rs_init_w_cap + rs_cat | 2.3 / 7.4 = **3.24x** | 2.1 / 9.4 = **4.57x** | 3.1 / 9.9 = **3.17x** |
| to_upper vs copy + loop | 4.8 / 4.3 = 0.90x | 6.2 / 9.1 = **1.47x** | 8.7 / 11.1 = **1.27x** |
| eq vs len + memcmp | 1.2 / 3.2 = **2.58x** | 1.6 / 3.1 = **1.97x** | 1.5 / 3.7 = **2.44x** |
| cmp_lex vs memcmp | 1.3 / 2.9 = **2.16x** | 1.8 / 3.3 = **1.81x** | 2.8 / 4.0 = **1.44x** |
| find vs strstr(rs_data) | 4.1 / 14.8 = **3.62x** | 10.3 / 562.8 = **54.63x** | 5.4 / 578.1 = **106.30x** |
| find_char vs memchr(rs_data) | 1.5 / 1.9 = **1.31x** | 1.8 / 4.0 = **2.19x** | 3.3 / 4.4 = **1.32x** |
| starts_with vs memcmp(rs_data) | 0.6 / 0.6 = **1.00x** | 0.7 / 1.3 = **1.82x** | 0.8 / 1.3 = **1.69x** |
| count vs memchr loop | 4.9 / 9.6 = **1.98x** | 6.8 / 12.6 = **1.87x** | 2.8 / 13.1 = **4.72x** |
| to_i64 vs strtoll(rs_data) | 8.5 / 15.5 = **1.83x** | 14.5 / 74.2 = **5.11x** | 12.2 / 80.8 = **6.63x** |
| trim (view) vs trim + rs_init_w_n | 4.3 / 7.8 = **1.84x** | 4.9 / 9.7 = **2.00x** | 8.1 / 13.5 = **1.66x** |
| split (views) vs memchr + rs_init_w_n | 11.1 / 20.5 = **1.86x** | 15.8 / 23.2 = **1.47x** | 21.6 / 26.1 = **1.21x** |

## 64-byte pieces (on the heap for rapidstring)

| operation | Mac clang | clang-cl | MSVC |
|---|---:|---:|---:|
| new vs rs_init_w_n | 5.6 / 24.5 = **4.40x** | 9.3 / 63.3 = **6.78x** | 10.5 / 98.0 = **9.30x** |
| new (C string) vs rs_init_w | 8.8 / 26.7 = **3.03x** | 14.5 / 61.9 = **4.27x** | 14.0 / 65.9 = **4.69x** |
| copy vs rs_init_w_rs | 5.6 / 25.0 = **4.50x** | 9.7 / 49.2 = **5.06x** | 8.7 / 114.1 = **13.07x** |
| builder vs rs_cat_n | 3.4 / 5.1 = **1.48x** | 4.1 / 63.5 = **15.36x** | 4.8 / 80.8 = **16.72x** |
| builder (reserved) vs rs_cat_n (reserved) | 3.6 / 3.7 = **1.02x** | 3.6 / 18.7 = **5.23x** | 2.9 / 20.7 = **7.07x** |
| concat 3 vs rs_init_w_n + rs_cat_n | 10.0 / 35.4 = **3.56x** | 13.5 / 51.4 = **3.80x** | 12.5 / 57.8 = **4.61x** |
| substr vs rs_init_w_n | 7.1 / 26.8 = **3.79x** | 5.9 / 41.8 = **7.13x** | 7.1 / 46.3 = **6.53x** |
| join vs rs_init_w_cap + rs_cat | 4.0 / 10.4 = **2.58x** | 6.9 / 13.4 = **1.94x** | 7.7 / 16.1 = **2.10x** |
| to_upper vs copy + loop | 10.1 / 27.7 = **2.75x** | 14.5 / 53.5 = **3.70x** | 15.0 / 97.7 = **6.50x** |
| eq vs len + memcmp | 1.6 / 2.9 = **1.77x** | 1.5 / 3.4 = **2.22x** | 1.5 / 5.1 = **3.33x** |
| cmp_lex vs memcmp | 2.3 / 4.7 = **2.08x** | 2.1 / 3.2 = **1.51x** | 2.9 / 3.9 = **1.35x** |
| find vs strstr(rs_data) | 17.6 / 157.2 = **8.94x** | 18.4 / 7351.0 = **399.34x** | 14.4 / 7414.9 = **513.50x** |
| find_char vs memchr(rs_data) | 2.3 / 2.8 = **1.22x** | 4.1 / 3.3 = 0.79x | 5.7 / 5.0 = 0.89x |
| starts_with vs memcmp(rs_data) | 0.9 / 1.5 = **1.71x** | 0.9 / 2.2 = **2.33x** | 1.0 / 1.9 = **2.01x** |
| count vs memchr loop | 31.6 / 495.0 = **15.66x** | 33.5 / 137.3 = **4.10x** | 25.1 / 163.9 = **6.52x** |
| to_i64 vs strtoll(rs_data) | 8.7 / 16.2 = **1.86x** | 14.4 / 72.0 = **4.99x** | 11.8 / 72.1 = **6.10x** |
| trim (view) vs trim + rs_init_w_n | 4.2 / 30.2 = **7.23x** | 4.8 / 52.4 = **10.94x** | 7.8 / 59.8 = **7.68x** |
| split (views) vs memchr + rs_init_w_n | 75.7 / 166.2 = **2.20x** | 97.5 / 118.9 = **1.22x** | 107.9 / 145.9 = **1.35x** |

## Where rapidstring wins, and why

- **concat 3, 8 bytes (0.6-0.7x on every compiler).** Three short pieces
  through a stack-storage builder: the builder writes them into its storage,
  and `end` copies the 14 bytes into the arena. Reading bytes back right
  after writing them stalls the CPU (store-to-load forwarding), and that copy
  is most of the gap. rapidstring writes into its in-place buffer and stops.
  At 64 bytes, where rapidstring has to allocate, the same row is 3.5-4.6x
  the other way. For short strings from known pieces, `mystr_join` avoids
  the builder.
- **to_upper, 8 bytes (0.9x, Mac only).** Copying 8 bytes into an in-place
  buffer is cheaper than pushing a new arena string. At 64 bytes mystr is
  2.8-6.5x faster.
- **find_char, 64 bytes (0.8-0.9x, Windows only).** mystr hands searches of
  64 bytes or more to `memchr`, so this row is the same `memchr` plus
  mystr's call; Wine's `memchr` is the one being timed on both sides.
- **substr, 8 bytes (0.99x, MSVC only).** Even.

## Caveat: Wine's C library

On the Windows columns the rapidstring side of `find`, `to_i64` and `count`
calls Wine's `strstr`, `strtoll` and `memchr`, not Microsoft's, so those
rows measure Wine as much as rapidstring. The 100-500x `find` rows come from
Wine's `strstr`; on real Windows expect something nearer the Mac column.
