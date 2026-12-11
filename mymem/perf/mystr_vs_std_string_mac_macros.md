#mystr vs std::string — Mac clang, C++ 23, median of 5 runs

Generated 2026 - 12 - 11, Apple M1,
    Apple clang 21, `build / bench - clang - release -
                        23` (Release, `- O3 - DNDEBUG`,
                             LTO on, `MYMEM_BENCH_CXX_STANDARD = 23`;
                             harness and library optimised)
                            .50,
    000 calls per row, best of 5 within a run;
every cell is the **median of five whole runs **,
    with the range across them.

        Run -
        to - run note : at 200,
    000 calls per row the harness itself moves — whole
        runs land in different cache states,
    and rows swing 0.2x -
        26x between runs(`find` read 5.1 ns and
                         19.8 ns in back - to -
                             back runs of the same 200k command)
            .50,
    000 calls per row is the stable configuration,
    so that is what this report uses,
    medians over five runs.

        Build : macro `mystr_len`/`mystr_cstr`,
    inline `mystr_slice_len`, nullable predicates, `uint32_t` truth values,
    no `<stdbool.h>`.

        ##Length

        | size | mystr | std | speedup | | -- -|
        -- - : | -- - : | -- - : | | 8 B | 0.3 | 0.6 | 2.00x | | 64 B | 0.8 |
                                 0.6 | 0.75x |

                                 Both sides are one load through the pointer;
the 64 B gap is the pointer chase into arena memory against a member in
        std's object. Against the old out -
    of -
    line `mystr_len` the macro measured * * 2.40 vs 0.65 ns(3.7x) * *in a one
    - session A / B,
    with and without LTO.

        ##Where mystr loses(median of 5)

            ## #8 -
        byte pieces

            **Losses first,
    worst first;
then every other row,
    worst first.**

        | operation | mystr | std | speedup | range(5 runs) | | -- -|
        -- - : | -- - : | -- - : |
                                 -- -
    : |
      | find_from vs find(pos) | 5.9 | 3.3 | 0.56x | 0.53 - 0.57x |
      | sub vs string_view::substr | 4.0 | 2.5 | 0.62x | 0.61 - 0.67x |
      | rfind vs rfind | 3.9 | 2.5 | 0.64x | 0.62 - 0.68x |
      | trim_right vs string_view trim | 4.1 | 2.8 | 0.68x | 0.67 - 0.70x |
      | find vs find | 4.4 | 3.1 | 0.70x | 0.70 - 0.90x | | contains vs contains
      | 4.1 | 2.9 | 0.71x | 0.69 - 0.73x | | trim_left vs string_view trim |
      4.1 | 2.9 | 0.71x | 0.71 - 0.73x | | split vs string_view split | 11.5 |
      8.6 | 0.75x | 0.69 - 0.76x | | to_upper vs std::transform | 6.1 | 4.7 |
      0.77x | 0.77 - 0.79x | | to_lower vs std::transform | 6.2 | 4.9 | 0.79x |
      0.76 - 0.91x | | trim vs string_view trim | 5.2 | 4.5 | 0.87x |
      0.83 - 0.87x | | slice_trim vs string_view trim | 4.7 | 4.5 | 0.96x |
      0.92 - 0.98x | | new vs std::string | 1.9 | 1.9 | 1.00x | 0.95 - 1.00x |
      | read file vs std::string | 41347.9 | 41435.4 | 1.00x | 0.99 - 1.01x |
      | hash vs std::hash | 2.7 | 2.8 | 1.04x | 1.04 - 1.04x |
      | rfind_char vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.00 - 1.12x | |
      sort(mystr_sort) vs std::sort | 44.0 | 51.0 | 1.16x | 1.14 - 1.17x |
      | starts_with vs starts_with | 0.6 | 0.7 | 1.17x | 1.00 - 1.17x |
      | ends_with vs ends_with | 0.6 | 0.7 | 1.17x | 1.00 - 1.17x |
      | cmp_nocase vs lexicographical_compare | 3.8 | 4.6 | 1.21x |
      1.15 - 1.32x | | split_next vs find loop | 5.5 | 6.7 | 1.22x |
      1.19 - 1.22x | | eq_nocase vs std::equal | 2.9 | 3.6 | 1.24x |
      1.24 - 1.24x | | find_any vs find_first_of | 2.2 | 2.8 | 1.27x |
      1.22 - 1.27x | | from_u32 vs to_string | 7.1 | 9.1 | 1.28x |
      1.25 - 1.32x | | to_u64 vs from_chars | 7.9 | 11.0 | 1.39x |
      1.38 - 1.41x | | push_str vs string() | 4.0 | 5.6 | 1.40x | 1.40 - 1.45x |
      | intern vs std::unordered_set | 15.5 | 21.9 | 1.41x | 1.39 - 1.81x |
      | slice_to_u64 vs from_chars | 7.8 | 11.1 | 1.42x | 1.39 - 1.45x |
      | fmt vs std::format | 22.1 | 32.1 | 1.45x | 1.37 - 1.50x |
      | find_char vs find(char) | 1.5 | 2.2 | 1.47x | 1.38 - 1.53x | |
      sort(std::sort + cmp) vs std::sort | 34.7 | 51.0 | 1.47x | 1.44 - 1.49x |
      | from_i32 vs to_string | 6.3 | 9.8 | 1.56x | 1.53 - 1.57x |
      | to_i64 vs from_chars | 8.6 | 13.5 | 1.57x | 1.57 - 1.60x |
      | slice_to_i64 vs from_chars | 8.3 | 13.5 | 1.63x | 1.54 - 1.66x |
      | from_i64 vs to_string | 7.0 | 11.5 | 1.64x | 1.57 - 1.71x |
      | eq_cstr vs == const char * | 2.7 | 4.6 | 1.70x | 1.68 - 1.74x |
      | cmp_lex vs compare | 1.3 | 2.4 | 1.85x | 1.79 - 1.92x |
      | to_double vs from_chars | 11.6 | 22.3 | 1.92x | 1.88 - 1.95x |
      | eq vs == | 1.3 | 2.5 | 1.92x | 1.67 - 1.92x | | cmp vs compare | 1.3 |
      2.5 | 1.92x | 1.79 - 2.00x | | slice_to_double vs from_chars | 11.7 |
      22.5 | 1.92x | 1.44 - 1.97x | | len vs size() | 0.3 | 0.6 | 2.00x |
      2.00 - 2.33x | | from_slice vs string(string_view) | 2.8 | 5.6 | 2.00x |
      1.93 - 2.07x | | builder vs += | 1.3 | 2.9 | 2.23x | 2.23 - 2.31x | |
                                     builder(reserved) vs +=
    (reserved) | 1.3 | 2.9 | 2.23x | 2.23 - 2.31x | | substr vs substr | 2.2 |
    5.1 | 2.32x | 2.22 - 2.36x | | concat vs to_string | 6.3 | 14.8 |
    2.35x | 2.31 - 2.43x | | to_double vs stod | 11.6 | 34.6 |
    2.98x | 2.96 - 3.02x | | fmt vs snprintf | 22.0 | 66.8 | 3.04x |
    2.96 - 3.09x | | to_i64 vs stoll | 8.5 | 26.0 | 3.06x | 2.94 - 3.24x |
    | to_u64 vs stoull | 7.9 | 25.8 | 3.27x | 3.11 - 3.39x |
    | hash cached vs std::hash | 0.6 | 2.1 | 3.50x | 3.00 - 3.50x |
    | count vs find loop | 4.8 | 19.8 | 4.12x | 3.98 - 4.17x |
    | join vs reserve + append | 1.6 | 7.1 | 4.44x | 4.12 - 4.56x |
    | intern_slice vs unordered_set | 9.8 | 52.6 | 5.37x | 5.28 - 5.46x |

    **Every loss first,
    worst first;
then everything else,
    worst first.**

        | operation | mystr | std | speedup | range(5 runs) | | -- -|
        -- - : | -- - : | -- - : |
                                 -- -
    : |
      | find_from vs find(pos) | 6.1 | 3.3 | 0.54x | 0.51 - 0.56x |
      | sub vs string_view::substr | 4.0 | 2.5 | 0.62x | 0.60 - 0.75x |
      | rfind vs rfind | 4.0 | 2.6 | 0.65x | 0.53 - 0.68x |
      | trim_right vs string_view trim | 4.0 | 2.7 | 0.68x | 0.66 - 0.70x |
      | find vs find | 4.4 | 3.0 | 0.68x | 0.68 - 0.70x | | contains vs contains
      | 4.2 | 2.9 | 0.69x | 0.66 - 0.71x | | trim_left vs string_view trim |
      4.2 | 2.9 | 0.69x | 0.67 - 0.73x | | split vs string_view split | 11.5 |
      8.7 | 0.76x | 0.72 - 0.81x | | to_upper vs std::transform | 6.1 | 4.7 |
      0.77x | 0.75 - 0.79x | | to_lower vs std::transform | 6.1 | 4.7 | 0.77x |
      0.77 - 0.80x | | trim vs string_view trim | 5.3 | 4.6 | 0.87x |
      0.85 - 0.88x | | slice_trim vs string_view trim | 4.7 | 4.5 | 0.96x |
      0.92 - 1.00x | | starts_with vs starts_with | 0.7 | 0.7 | 1.00x |
      1.00 - 1.17x | | ends_with vs ends_with | 0.7 | 0.7 | 1.00x |
      1.00 - 1.17x | | read file vs std::string | 41081.2 | 41212.5 | 1.00x |
      0.99 - 1.00x | | hash vs std::hash | 2.7 | 2.8 | 1.04x | 0.93 - 1.04x | |
      new vs std::string | 1.9 | 2.0 | 1.05x | 1.00 - 1.05x |
      | rfind_char vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.00 - 1.06x | |
      sort(mystr_sort) vs std::sort | 43.5 | 50.6 | 1.16x | 1.15 - 1.17x |
      | cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.18x |
      1.16 - 1.21x | | split_next vs find loop | 5.5 | 6.7 | 1.22x |
      1.17 - 1.26x | | from_u32 vs to_string | 7.3 | 9.0 | 1.23x |
      0.61 - 1.29x | | eq_nocase vs std::equal | 2.9 | 3.6 | 1.24x |
      1.24 - 1.29x | | find_any vs find_first_of | 2.2 | 3.0 | 1.36x |
      1.27 - 1.36x | | to_u64 vs from_chars | 8.0 | 11.0 | 1.38x |
      1.26 - 1.39x | | push_str vs string() | 4.0 | 5.6 | 1.40x | 1.37 - 1.40x |
      | slice_to_u64 vs from_chars | 7.8 | 11.0 | 1.41x | 1.40 - 1.43x |
      | intern vs std::unordered_set | 15.5 | 21.9 | 1.41x | 1.36 - 1.47x | |
      sort(std::sort + cmp) vs std::sort | 34.8 | 50.5 | 1.45x | 1.44 - 1.51x |
      | fmt vs std::format | 21.9 | 32.1 | 1.47x | 1.39 - 1.49x |
      | find_char vs find(char) | 1.5 | 2.3 | 1.53x | 1.40 - 1.53x |
      | to_i64 vs from_chars | 8.8 | 13.5 | 1.53x | 1.48 - 1.59x |
      | from_i64 vs to_string | 7.3 | 11.4 | 1.56x | 1.53 - 5.34x |
      | from_i32 vs to_string | 6.3 | 9.9 | 1.57x | 1.52 - 1.67x |
      | slice_to_i64 vs from_chars | 8.2 | 13.5 | 1.65x | 1.58 - 1.70x |
      | eq_cstr vs == const char * | 2.7 | 4.7 | 1.74x | 0.87 - 2.11x |
      | cmp_lex vs compare | 1.3 | 2.4 | 1.85x | 1.71 - 1.92x |
      | to_double vs from_chars | 11.7 | 22.4 | 1.91x | 1.88 - 1.97x |
      | eq vs == | 1.3 | 2.5 | 1.92x | 1.79 - 1.92x | | cmp vs compare | 1.3 |
      2.5 | 1.92x | 1.85 - 2.00x | | from_slice vs string(string_view) | 2.9 |
      5.6 | 1.93x | 1.90 - 2.07x | | slice_to_double vs from_chars | 11.7 |
      22.6 | 1.93x | 1.86 - 1.97x | | len vs size() | 0.3 | 0.6 | 2.00x |
      2.00 - 2.33x | | builder vs += | 1.3 | 2.9 | 2.23x | 2.00 - 2.31x | |
                                     builder(reserved) vs
    += (reserved) | 1.3 | 2.9 | 2.23x | 2.23 - 2.31x | | substr vs substr
       | 2.2 | 5.2 | 2.36x | 2.32 - 2.52x | | concat vs to_string | 6.3 | 14.9 |
       2.37x | 2.26 - 2.44x | | to_double vs stod | 11.7 |
       34.3 | 2.93x | 2.83 - 3.10x | | to_i64 vs stoll | 8.5 | 25.9 | 3.05x |
       2.99 - 3.63x | | fmt vs snprintf | 22.0 | 67.7 | 3.08x | 3.01 - 3.39x |
       | to_u64 vs stoull | 7.9 | 25.6 | 3.24x | 2.67 - 3.30x |
       | hash cached vs std::hash | 0.6 | 2.1 | 3.50x | 2.86 - 3.50x |
       | count vs find loop | 5.0 | 19.7 | 3.94x | 3.86 - 4.04x |
       | join vs reserve + append | 1.6 | 7.2 | 4.50x | 3.14 - 4.69x |
       | intern_slice vs unordered_set | 9.9 | 52.5 | 5.30x | 4.90 - 5.41x |
`find`/`find_from`/`rfind`/`contains` are std's short-haystack search. `sub`,
`trim *` and `split` are an arena push per view against a `string_view` the
                                                                      compiler
                                                                      returns in
                                                                      registers
                                                                          . `to_upper`/`to_lower` copy
                                                                      plus a
                                                                      byte loop
                                                                      against an
                                                                      in
                                                                  - place loop
                                                                    on SSO
                                                                    memory.

       | operation | mystr | std | speedup | range(5 runs) | | -- -|
       -- - : | -- - : | -- - : |
                                -- -
    : |
      | find_from vs find(pos) | 6.1 |
      3.4 | 0.56x |
      0.54 - 0.57x | | sub vs string_view::substr | 4.0 | 2.5 | 0.62x |
      0.62 - 0.62x | | trim_right vs string_view trim | 4.0 | 2.7 | 0.68x |
      0.66 - 0.71x | | rfind vs rfind | 3.9 | 2.7 | 0.69x | 0.66 - 0.69x |
      | find vs find | 4.4 | 3.1 | 0.70x | 0.63 - 0.76x |
      | trim_left vs string_view trim | 4.1 | 2.9 | 0.71x | 0.71 - 0.71x |
      | contains vs contains | 4.2 | 3.0 | 0.71x | 0.70 - 0.74x |
      | split vs string_view split | 11.3 | 8.8 | 0.78x | 0.74 - 0.81x |
      | to_upper vs std::transform | 6.1 | 4.8 | 0.79x | 0.76 - 0.80x |
      | to_lower vs std::transform | 6.1 | 4.8 | 0.79x | 0.77 - 0.80x |
      | trim vs string_view trim | 5.3 | 4.5 | 0.85x | 0.78 - 0.92x |
      | slice_trim vs string_view trim | 4.7 | 4.5 | 0.96x | 0.94 - 0.98x | |
      new vs std::string | 1.9 | 1.9 | 1.00x | 0.95 - 1.05x |
      | read file vs std::string | 40868.8 | 41075.0 | 1.01x | 1.00 - 1.01x |
      | hash vs std::hash | 2.7 | 2.8 | 1.04x | 1.00 - 1.07x |
      | rfind_char vs rfind(char) | 1.6 | 1.7 | 1.06x | 1.06 - 1.06x | |
      sort(mystr_sort) vs std::sort | 44.1 | 50.4 | 1.14x | 1.14 - 1.17x |
      | starts_with vs starts_with | 0.6 | 0.7 | 1.17x | 1.00 - 1.17x |
      | ends_with vs ends_with | 0.6 | 0.7 | 1.17x | 1.00 - 1.17x |
      | cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.18x |
      1.12 - 1.21x | | split_next vs find loop | 5.5 | 6.7 | 1.22x |
      1.11 - 1.24x | | eq_nocase vs std::equal | 2.9 | 3.7 | 1.28x |
      1.24 - 1.38x | | from_u32 vs to_string | 7.1 | 9.1 | 1.28x |
      1.27 - 1.34x | | find_any vs find_first_of | 2.2 | 2.9 | 1.32x |
      1.26 - 1.36x | | to_u64 vs from_chars | 8.0 | 11.1 | 1.39x |
      1.34 - 1.41x | | push_str vs string() | 4.0 | 5.6 | 1.40x | 0.97 - 1.43x |
      | intern vs std::unordered_set | 15.4 | 21.6 | 1.40x | 1.37 - 1.42x |
      | slice_to_u64 vs from_chars | 7.8 | 11.1 | 1.42x | 1.40 - 1.47x | |
      sort(std::sort + cmp) vs std::sort | 34.6 | 50.5 | 1.46x | 1.37 - 1.48x |
      | fmt vs std::format | 22.0 | 32.2 | 1.46x | 1.45 - 1.48x |
      | find_char vs find(char) | 1.5 | 2.2 | 1.47x | 1.44 - 1.47x |
      | from_i32 vs to_string | 6.4 | 9.9 | 1.55x | 1.53 - 1.57x |
      | to_i64 vs from_chars | 8.6 | 13.4 | 1.56x | 1.56 - 1.58x |
      | slice_to_i64 vs from_chars | 8.4 | 13.5 | 1.61x | 1.58 - 1.64x |
      | from_i64 vs to_string | 6.9 | 11.6 | 1.68x | 1.63 - 1.71x |
      | eq_cstr vs == const char * | 2.7 | 4.7 | 1.74x | 1.68 - 1.89x |
      | eq vs == | 1.4 | 2.6 | 1.86x | 1.79 - 2.46x | | to_double vs from_chars
      | 11.7 | 22.3 | 1.91x | 1.91 - 2.02x | | cmp vs compare | 1.3 | 2.5 |
      1.92x | 1.85 - 2.00x | | cmp_lex vs compare | 1.3 | 2.5 | 1.92x |
      1.79 - 2.46x | | slice_to_double vs from_chars | 11.6 | 22.4 | 1.93x |
      1.82 - 1.93x | | len vs size() | 0.3 | 0.6 | 2.00x | 2.00 - 2.00x |
      | from_slice vs string(string_view) | 2.8 | 5.6 | 2.00x | 1.39 - 2.11x |
      | builder vs += | 1.3 | 2.9 | 2.23x | 2.21 - 2.38x | |
                      builder(reserved) vs +=
    (reserved) | 1.3 | 2.9 | 2.23x | 2.07 - 2.31x | | concat vs to_string |
    6.5 | 14.9 | 2.29x | 2.20 - 2.42x | | substr vs substr | 2.2 | 5.2 |
    2.36x | 2.32 - 2.45x | | to_double vs stod | 11.6 | 34.4 | 2.97x |
    2.90 - 2.98x | | to_i64 vs stoll | 8.5 | 26.1 | 3.07x | 2.91 - 3.07x |
    | fmt vs snprintf | 22.1 |
    68.1 | 3.08x | 3.03 - 3.24x | | to_u64 vs stoull | 8.0 | 25.8 | 3.23x |
    3.11 - 3.28x | | hash cached vs std::hash | 0.6 | 2.1 | 3.50x |
    3.00 - 3.50x | | count vs find loop | 4.9 | 19.5 | 3.98x | 3.88 - 4.06x |
    | join vs reserve + append | 1.6 | 7.3 | 4.56x | 4.29 - 4.62x |
    | intern_slice vs unordered_set | 9.7 | 52.5 | 5.41x | 5.37 - 5.63x |

    ## #64 - byte pieces

                 **Losses first,
    worst first;
then every other row,
    worst first.**

        | operation | mystr | std | speedup | range(5 runs) | | -- -|
        -- - : | -- - : | -- - : |
                                 -- -
    : |
      | trim_left vs string_view trim | 5.9 | 2.9 | 0.49x | 0.31 - 0.94x |
      | sub vs string_view::substr | 4.0 | 2.5 | 0.62x | 0.60 - 0.62x |
      | trim_right vs string_view trim | 4.7 | 3.0 | 0.64x | 0.53 - 0.96x |
      | len vs size() | 0.8 | 0.6 | 0.75x | 0.75 - 0.87x |
      | trim vs string_view trim | 5.9 | 4.7 | 0.80x | 0.67 - 0.91x |
      | slice_trim vs string_view trim | 5.6 | 4.7 | 0.84x | 0.80 - 0.91x |
      | to_u64 vs from_chars | 13.3 | 11.5 | 0.86x | 0.79 - 1.03x |
      | find_char vs find(char) | 2.6 | 2.3 | 0.88x | 0.85 - 0.89x |
      | cmp_lex vs compare | 2.6 | 2.3 | 0.88x | 0.88 - 0.92x |
      | slice_to_u64 vs from_chars | 12.0 | 11.2 | 0.93x | 0.66 - 0.96x |
      | slice_to_i64 vs from_chars | 14.1 | 13.5 | 0.96x | 0.69 - 1.16x |
      | to_i64 vs from_chars | 14.4 | 14.4 | 1.00x | 0.74 - 1.03x |
      | read file vs std::string | 41064.6 | 41135.4 | 1.00x | 1.00 - 1.01x |
      | eq_cstr vs == const char * | 5.6 | 5.8 | 1.04x | 0.98 - 1.07x |
      | cmp vs compare | 2.2 | 2.4 | 1.09x | 1.00 - 1.14x | | to_u64 vs stoull |
      25.4 | 27.8 | 1.09x | 0.74 - 2.09x | |
      builder(reserved) vs += (reserved) | 3.6 | 4.0 | 1.11x | 1.08 - 1.19x |
                              | starts_with vs starts_with | 0.9 | 1.0 | 1.11x |
                              1.11 - 1.11x | | ends_with vs ends_with | 0.9 |
                              1.0 | 1.11x | 1.11 - 1.22x |
                              | intern vs std::unordered_set | 29.0 | 32.4 |
                              1.12x | 1.07 - 1.15x | | builder vs +=
    | 3.5 | 4.1 | 1.17x | 1.11 - 1.17x | | from_slice vs string(string_view) |
    4.6 | 5.6 | 1.22x | 0.77 - 1.30x | | cmp_nocase vs lexicographical_compare |
    3.9 | 4.9 | 1.26x | 1.14 - 1.28x | | find_any vs find_first_of | 2.3 | 2.9 |
    1.26x | 1.22 - 1.26x | | from_u32 vs to_string | 7.1 | 9.0 | 1.27x |
    1.24 - 1.31x | | sort(mystr_sort) vs std::sort | 61.5 | 82.7 | 1.34x |
    1.32 - 1.42x | | eq_nocase vs std::equal | 3.0 | 4.1 | 1.37x |
    1.37 - 1.47x | | fmt vs std::format | 21.9 | 32.1 | 1.47x | 1.43 - 1.64x |
    | from_i32 vs to_string | 6.4 | 9.9 | 1.55x | 1.52 - 1.57x |
    | split_next vs find loop | 74.6 | 116.7 | 1.56x | 1.56 - 1.58x |
    | from_i64 vs to_string | 7.0 | 11.4 | 1.63x | 1.63 - 1.69x |
    | to_double vs from_chars | 13.6 | 22.2 | 1.63x | 1.44 - 1.70x |
    | slice_to_double vs from_chars | 13.7 | 22.4 | 1.64x | 1.51 - 1.70x |
    | eq vs == | 1.4 | 2.3 | 1.64x | 1.64 - 1.71x | | split vs string_view split
    | 75.9 | 125.5 | 1.65x | 1.64 - 1.70x | | sort(std::sort + cmp) vs std::sort
    | 49.8 | 84.6 | 1.70x | 1.65 - 1.76x | | rfind vs rfind | 7.4 | 13.8 |
    1.86x | 1.86 - 2.51x | | to_double vs stod | 16.7 | 36.6 | 2.19x |
    1.94 - 2.34x | | concat vs to_string | 6.5 | 15.0 | 2.31x | 2.24 - 2.49x |
    | to_i64 vs stoll | 11.7 | 28.1 | 2.40x | 1.03 - 2.51x |
    | rfind_char vs rfind(char) | 5.2 | 13.0 | 2.50x | 2.36 - 2.57x |
    | join vs reserve + append | 3.7 | 9.6 | 2.59x | 1.83 - 2.86x |
    | to_upper vs std::transform | 10.8 | 29.3 | 2.71x | 2.63 - 2.77x |
    | to_lower vs std::transform | 10.7 | 29.9 | 2.79x | 2.76 - 2.94x |
    | fmt vs snprintf | 22.0 | 66.7 | 3.03x | 2.95 - 3.04x | | hash vs std::hash
    | 9.7 | 31.3 | 3.23x | 3.12 - 3.37x | | push_str vs string() | 8.9 | 29.5 |
    3.31x | 3.11 - 3.35x | | substr vs substr | 6.5 | 24.5 | 3.77x |
    3.60 - 3.83x | | intern_slice vs unordered_set | 12.3 | 52.7 | 4.28x |
    3.83 - 4.55x | | new vs std::string | 5.7 | 25.3 | 4.44x | 4.31 - 4.61x |
    | hash cached vs std::hash | 0.8 | 3.9 | 4.88x | 4.75 - 5.00x |
    | count vs find loop | 31.4 | 541.1 | 17.23x | 16.76 - 17.35x |
    | find_from vs find(pos) | 18.9 | 464.4 | 24.57x | 24.18 - 25.00x |
    | find vs find | 18.4 | 464.5 | 25.24x | 19.83 - 26.81x |
    | contains vs contains | 18.3 | 464.8 | 25.40x | 24.99 - 26.48x |

    **Every loss first,
    worst first;
then everything else,
    worst first.**

        | operation | mystr | std | speedup | range(5 runs) | | -- -|
        -- - : | -- - : | -- - : |
                                 -- -
    : |
      | sub vs string_view::substr | 4.1 | 2.5 | 0.61x | 0.60 - 0.62x |
      | trim_left vs string_view trim | 5.8 | 3.9 | 0.67x | 0.42 - 0.92x |
      | len vs size() | 0.8 | 0.6 | 0.75x | 0.75 - 0.87x |
      | to_i64 vs from_chars | 18.6 | 14.3 | 0.77x | 0.09 - 1.15x |
      | slice_trim vs string_view trim | 6.1 | 4.8 | 0.79x | 0.63 - 0.86x |
      | to_u64 vs from_chars | 14.1 | 11.6 | 0.82x | 0.67 - 1.01x |
      | find_char vs find(char) | 2.6 | 2.2 | 0.85x | 0.85 - 0.88x |
      | slice_to_u64 vs from_chars | 13.1 | 11.1 | 0.85x | 0.74 - 1.04x |
      | trim vs string_view trim | 5.8 | 5.0 | 0.86x | 0.78 - 0.89x |
      | trim_right vs string_view trim | 4.6 | 4.0 | 0.87x | 0.65 - 1.00x |
      | cmp_lex vs compare | 2.6 | 2.3 | 0.88x | 0.88 - 1.00x |
      | read file vs std::string | 41237.5 | 41116.7 | 1.00x | 0.98 - 1.01x |
      | cmp vs compare | 2.3 | 2.3 | 1.00x | 1.00 - 1.09x |
      | slice_to_i64 vs from_chars | 14.1 | 14.2 | 1.01x | 0.90 - 1.16x |
      | eq_cstr vs == const char * | 5.6 | 5.8 | 1.04x | 1.02 - 1.05x |
      | to_u64 vs stoull | 26.1 | 27.4 | 1.05x | 0.74 - 1.55x |
      | starts_with vs starts_with | 0.9 | 1.0 | 1.11x | 1.10 - 1.22x |
      | ends_with vs ends_with | 0.9 | 1.0 | 1.11x | 1.10 - 1.11x |
      | intern vs std::unordered_set | 28.8 | 32.3 | 1.12x | 1.08 - 1.14x | |
      builder(reserved) vs += (reserved) | 3.7 | 4.2 | 1.14x | 0.85 - 1.20x |
                              | builder vs +=
    | 3.5 | 4.0 | 1.14x | 1.11 - 1.29x | | to_double vs stod | 30.3 | 36.8 |
    1.21x | 0.96 - 2.72x | | find_any vs find_first_of | 2.3 | 2.8 | 1.22x |
    1.22 - 1.27x | | from_slice vs string(string_view) | 4.5 | 5.6 | 1.24x |
    1.00 - 1.24x | | from_u32 vs to_string | 7.1 | 9.1 | 1.28x | 1.21 - 1.32x |
    | cmp_nocase vs lexicographical_compare | 3.9 | 5.0 | 1.28x | 1.23 - 1.31x |
    | sort(mystr_sort) vs std::sort | 61.3 | 83.1 | 1.36x | 0.63 - 1.38x |
    | eq_nocase vs std::equal | 2.9 | 4.1 | 1.41x | 1.37 - 1.45x |
    | fmt vs std::format | 22.0 | 32.3 | 1.47x | 1.44 - 1.55x |
    | from_i32 vs to_string | 6.4 | 10.0 | 1.56x | 1.55 - 1.72x |
    | split_next vs find loop | 73.3 | 116.7 | 1.59x | 1.58 - 1.63x | |
    sort(std::sort + cmp) vs std::sort | 50.2 | 82.4 | 1.64x | 1.61 - 1.68x |
    | from_i64 vs to_string | 7.0 | 11.5 | 1.64x | 1.63 - 1.73x |
    | split vs string_view split | 75.8 | 125.7 | 1.66x | 1.59 - 1.67x |
    | slice_to_double vs from_chars | 13.4 | 22.4 | 1.67x | 1.18 - 1.76x |
    | eq vs == | 1.4 | 2.4 | 1.71x | 1.67 - 1.71x | | to_double vs from_chars |
    13.0 | 22.5 | 1.73x | 1.38 - 1.76x | | rfind vs rfind | 7.4 | 13.9 | 1.88x |
    1.72 - 1.92x | | concat vs to_string | 6.7 | 14.8 | 2.21x | 2.10 - 2.63x |
    | to_i64 vs stoll | 11.4 | 26.3 | 2.31x | 0.81 - 2.37x |
    | rfind_char vs rfind(char) | 5.2 | 13.0 | 2.50x | 2.43 - 2.56x |
    | join vs reserve + append | 3.8 | 9.9 | 2.61x | 2.41 - 2.74x |
    | to_upper vs std::transform | 10.9 | 29.4 | 2.70x | 2.70 - 2.75x |
    | to_lower vs std::transform | 10.9 | 29.5 | 2.71x | 2.70 - 2.81x |
    | fmt vs snprintf | 21.9 | 68.0 | 3.11x | 3.00 - 3.59x | | hash vs std::hash
    | 10.0 | 31.3 | 3.13x | 3.06 - 3.68x | | push_str vs string() | 8.9 | 29.5 |
    3.31x | 3.19 - 3.45x | | substr vs substr | 6.5 | 24.6 | 3.78x |
    3.71 - 3.86x | | intern_slice vs unordered_set | 12.4 | 52.8 | 4.26x |
    1.90 - 4.51x | | new vs std::string | 5.7 | 25.1 | 4.40x | 4.39 - 8.83x |
    | hash cached vs std::hash | 0.8 | 3.9 | 4.88x | 1.95 - 4.88x |
    | count vs find loop | 31.3 | 538.2 | 17.19x | 15.83 - 17.58x |
    | find_from vs find(pos) | 18.9 | 458.6 | 24.26x | 24.07 - 28.50x |
    | find vs find | 18.1 | 460.8 | 25.46x | 25.21 - 26.76x |
    | contains vs contains | 18.0 | 459.6 | 25.53x |
    25.39 - 26.18x | The view rows again,
    LLVM `memcmp`'s inlined compare (`cmp_lex`), and the length row above
        .Everything else wins,
    up to 26x on `find`/`contains`.

        | operation | mystr | std | speedup | range(5 runs) | | -- -|
        -- - : | -- - : | -- - : |
                                 -- -
    : |
      | sub vs string_view::substr | 4.2 | 2.5 | 0.60x |
      0.60 - 0.70x | | trim_left vs string_view trim | 5.2 | 3.1 | 0.60x |
      0.53 - 0.74x | | trim_right vs string_view trim | 4.8 | 3.2 | 0.67x |
      0.52 - 0.89x | | len vs size() | 0.8 | 0.6 | 0.75x | 0.75 - 0.87x |
      | slice_trim vs string_view trim | 5.8 | 4.7 | 0.81x | 0.66 - 0.87x |
      | trim vs string_view trim | 5.9 | 4.8 | 0.81x | 0.70 - 0.86x |
      | find_char vs find(char) | 2.6 | 2.3 | 0.88x | 0.85 - 0.92x |
      | cmp_lex vs compare | 2.7 | 2.4 | 0.89x | 0.88 - 0.96x |
      | slice_to_u64 vs from_chars | 11.3 | 11.1 | 0.98x | 0.91 - 1.03x |
      | read file vs std::string | 41587.5 | 41381.2 | 1.00x | 0.99 - 1.00x |
      | cmp vs compare | 2.3 | 2.3 | 1.00x | 0.96 - 1.09x |
      | to_u64 vs from_chars | 10.8 | 11.2 | 1.04x | 0.74 - 1.10x |
      | eq_cstr vs == const char * | 5.7 | 6.1 | 1.07x | 0.97 - 1.12x |
      | slice_to_i64 vs from_chars | 12.5 | 13.5 | 1.08x | 0.51 - 1.20x | |
      builder(reserved) vs += (reserved) | 3.7 | 4.0 | 1.08x | 1.05 - 1.14x |
                              | to_i64 vs from_chars | 12.5 | 13.8 | 1.10x |
                              0.86 - 1.62x | | builder vs +=
    | 3.6 | 4.0 | 1.11x | 1.05 - 1.22x | | starts_with vs starts_with | 0.9 |
    1.0 | 1.11x | 1.11 - 1.22x | | ends_with vs ends_with | 0.9 | 1.0 | 1.11x |
    1.00 - 1.11x | | intern vs std::unordered_set | 28.5 | 32.5 | 1.14x |
    1.10 - 1.16x | | from_slice vs string(string_view) | 4.9 | 5.7 | 1.16x |
    0.98 - 1.28x | | find_any vs find_first_of | 2.3 | 2.8 | 1.22x |
    1.22 - 1.26x | | from_u32 vs to_string | 7.1 | 9.1 | 1.28x | 1.23 - 1.33x |
    | cmp_nocase vs lexicographical_compare | 4.0 | 5.2 | 1.30x | 1.26 - 1.30x |
    | sort(mystr_sort) vs std::sort | 62.0 | 85.0 | 1.37x | 1.31 - 1.42x |
    | to_u64 vs stoull | 18.9 | 27.4 | 1.45x | 1.08 - 2.00x |
    | fmt vs std::format | 22.4 | 32.5 | 1.45x | 1.43 - 1.48x |
    | eq_nocase vs std::equal | 2.9 | 4.3 | 1.48x | 1.38 - 1.55x |
    | slice_to_double vs from_chars | 14.7 | 22.4 | 1.52x | 1.31 - 1.76x |
    | from_i64 vs to_string | 7.5 | 11.5 | 1.53x | 1.49 - 1.64x |
    | from_i32 vs to_string | 6.4 | 9.9 | 1.55x | 1.50 - 1.57x |
    | split_next vs find loop | 75.1 | 117.6 | 1.57x | 1.53 - 1.62x |
    | to_i64 vs stoll | 17.1 | 27.6 | 1.61x | 0.88 - 1.84x |
    | split vs string_view split | 78.6 | 127.5 | 1.62x | 1.51 - 1.68x |
    | to_double vs from_chars | 14.2 | 23.1 | 1.63x | 1.32 - 1.70x | |
    sort(std::sort + cmp) vs std::sort | 50.2 | 84.5 | 1.68x | 1.63 - 1.85x |
    | eq vs == | 1.4 | 2.4 | 1.71x | 1.60 - 1.71x | | rfind vs rfind | 7.4 |
    13.8 | 1.86x | 1.84 - 1.90x | | to_double vs stod | 16.1 | 35.1 | 2.18x |
    0.89 - 2.69x | | concat vs to_string | 6.5 | 15.2 | 2.34x | 2.30 - 2.46x |
    | rfind_char vs rfind(char) | 5.6 | 13.6 | 2.43x | 0.81 - 2.50x |
    | to_upper vs std::transform | 11.2 | 31.3 | 2.79x | 2.52 - 3.07x |
    | join vs reserve + append | 3.8 | 10.7 | 2.82x | 2.55 - 3.08x |
    | to_lower vs std::transform | 11.2 | 31.8 | 2.84x | 2.59 - 2.85x |
    | fmt vs snprintf | 22.6 | 67.6 | 2.99x | 2.95 - 3.11x | | hash vs std::hash
    | 9.9 | 31.5 | 3.18x | 2.97 - 3.41x | | push_str vs string() | 9.0 | 29.6 |
    3.29x | 3.18 - 3.47x | | substr vs substr | 6.6 | 25.0 | 3.79x |
    3.68 - 4.00x | | intern_slice vs unordered_set | 13.6 | 54.2 | 3.99x |
    3.47 - 4.37x | | new vs std::string | 5.7 | 25.4 | 4.46x | 3.39 - 4.64x |
    | hash cached vs std::hash | 0.8 | 3.9 | 4.88x | 4.75 - 4.88x |
    | count vs find loop | 31.5 | 557.4 | 17.70x | 17.14 - 18.08x |
    | find_from vs find(pos) | 19.0 | 472.5 | 24.87x | 23.76 - 25.72x |
    | find vs find | 18.2 | 471.8 | 25.92x | 25.40 - 26.24x |
    | contains vs contains | 17.7 | 465.3 | 26.29x | 22.70 - 26.56x |

    ##What was tried and rejected(measured)

        - Word - at - a -
        time `trim_range`
    : slower at
      64 B(`trim_left` 0.15 - 0.75x in back - to - back runs, `trim` 0.83x);
the compiler's byte loop already lays out well.Reverted.- Word - at - a -
    time `to_upper`/`to_lower`: 2.1 ns per - byte loop against 5.5 ns word loop,
    0.38x. Reverted.- `to_ *` reading a NUL -
        terminated copy : 12.6 ns(copy then parse) against
        9.3 ns(parse in place);
the arena copy is the whole gap to `from_chars` (8 - 9 vs 11 ns)
        .Not yet changed : the public parse takes a string and keeps its copy.

                           ##Notes

    - `write file` excluded(0.52 - 1.26x across runs, disk - bound).- Mac clang,
    C++ 23 only;
the C++ 17 and Windows columns were not rerun.
