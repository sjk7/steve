#mystr vs rapidstring — Mac clang, median of 3 runs

Generated 2026 - 12 - 11 on an Apple M1(macOS), Apple clang 21,
    release(`CMAKE_BUILD_TYPE = Release`, `- O3 - DNDEBUG`, LTO on;
            both sides optimised)
        .200,
    000 calls per row, median of 5 within a run, **median of three runs **;
the last column is the speedup range across them. `--checks` passes.

        ##8 -
        byte pieces(rapidstring in place)

            Losses first.Above 1x means mystr is faster.

    | operation | mystr | rapidstring | speedup | range(3 runs) | | -- -|
    -- - : | -- - : | -- - : |
                             -- -
    : |
      | concat 3 vs rs_init_w_n + rs_cat_n | 4.5 | 3.5 | 0.78x | 0.78 - 0.80x |
      | to_upper vs copy + loop | 4.9 | 4.5 | 0.92x | 0.90 - 0.92x | |
      new (C string) vs rs_init_w | 3.7 | 4.1 | 1.11x | 0.91 - 1.11x | |
      new vs rs_init_w_n | 1.9 | 3.1 | 1.63x | 1.60 - 1.63x |
      | copy vs rs_init_w_rs | 2.0 | 3.2 | 1.60x |
      1.55 - 1.65x | | builder vs rs_cat_n | 1.5 | 3.0 | 2.00x | 2.00 - 2.07x |
      | builder(reserved) vs rs_cat_n(reserved) | 1.5 | 2.9 | 1.93x |
      1.93 - 2.00x | | concat 3(mystr_concat)vs the same | 2.7 | 3.5 | 1.30x |
      1.26 - 1.30x | | substr vs rs_init_w_n | 2.2 | 4.8 | 2.18x |
      2.04 - 2.23x | | join vs rs_init_w_cap + rs_cat | 1.7 | 7.1 | 4.18x |
      4.18 - 4.44x | | eq vs len + memcmp | 1.4 | 3.2 | 2.29x | 2.13 - 2.29x |
      | cmp_lex vs memcmp | 1.4 | 2.9 | 2.07x | 2.07 - 2.07x |
      | find vs strstr(rs_data) | 4.2 | 15.0 | 3.57x | 3.52 - 3.64x |
      | find_char vs memchr(rs_data) | 1.5 | 1.9 | 1.27x | 1.25 - 1.27x |
      | starts_with vs memcmp(rs_data) | 0.7 | 0.7 | 1.00x | 0.86 - 1.00x |
      | count vs memchr loop | 4.9 | 9.5 | 1.94x | 1.90 - 1.96x |
      | to_i64 vs strtoll(rs_data) | 8.5 | 15.8 | 1.86x | 1.82 - 1.90x | |
      trim(view) vs trim + rs_init_w_n | 4.3 | 7.6 | 1.77x | 1.77 - 1.81x | |
      split(views) vs memchr + rs_init_w_n | 11.6 | 19.2 | 1.66x |
      1.63 - 1.72x |

      ##64 - byte pieces(rapidstring on the heap)

                 Losses first in this table;
rows whose range crosses 1x are ties.

    | operation | mystr | rapidstring | speedup | range(3 runs) | | -- -|
    -- - : | -- - : | -- - : |
                             -- -
    : |
      | builder(reserved) vs rs_cat_n(reserved) | 5.0 | 3.8 | 0.76x |
      0.72 - 1.24x | | new vs rs_init_w_n | 5.7 | 24.2 | 4.25x | 3.61 - 4.49x |
      | new (C string) vs rs_init_w | 9.1 | 26.5 | 2.91x | 2.88 - 3.00x |
      | copy vs rs_init_w_rs | 5.8 | 25.6 | 4.41x | 3.79 - 4.51x |
      | builder vs rs_cat_n | 3.9 | 8.2 | 2.10x | 2.08 - 3.15x |
      | concat 3 vs rs_init_w_n + rs_cat_n | 9.5 | 35.6 | 3.75x | 3.71 - 3.80x |
      | concat 3(mystr_concat)vs the same | 5.1 | 35.4 | 6.94x | 6.68 - 7.02x |
      | substr vs rs_init_w_n | 6.5 | 39.0 | 6.00x | 5.97 - 6.38x |
      | join vs rs_init_w_cap + rs_cat | 3.8 | 11.5 | 3.03x | 2.74 - 3.68x |
      | to_upper vs copy + loop | 9.6 | 28.1 | 2.93x | 2.93 - 2.97x |
      | eq vs len + memcmp | 1.5 | 12.1 | 8.07x | 7.60 - 8.07x |
      | cmp_lex vs memcmp | 2.3 | 11.0 | 4.78x | 4.74 - 8.12x |
      | find vs strstr(rs_data) | 17.8 | 148.8 | 8.36x | 8.00 - 8.41x |
      | find_char vs memchr(rs_data) | 2.6 | 9.8 | 3.77x | 3.40 - 3.77x |
      | starts_with vs memcmp(rs_data) | 1.4 | 5.6 | 4.00x | 4.00 - 4.43x |
      | count vs memchr loop | 31.6 | 476.8 | 15.09x | 15.09 - 15.11x |
      | to_i64 vs strtoll(rs_data) | 8.4 | 15.7 | 1.87x | 1.86 - 1.89x | |
      trim(view) vs trim + rs_init_w_n | 4.3 | 29.8 | 6.93x | 6.72 - 6.93x | |
      split(views) vs memchr + rs_init_w_n | 77.1 | 153.1 | 1.99x |
      1.98 - 2.04x |

      ##Notes

          - `concat 3` (generic)loses every run(0.78x);
`mystr_concat` makes the same pieces in one allocation and
        wins.- `to_upper` on 8 bytes loses(0.90 - 0.92x);
it wins at 64 bytes.- `builder(reserved)` at 64 bytes read
        0.76x median here against 1.04x in one run
    and 1.23x in another this session;
its range(0.72 - 1.24x) crosses 1x, so treat it as a tie until it settles.-
                                        Truth values are `uint32_t` (1 or 0)
                                            on every predicate and builder call;
a NULL `MyStr*` reads as the empty string to every predicate and search.-
    Mac clang column only.The clang -
    cl and MSVC columns in the release report were not rerun.
