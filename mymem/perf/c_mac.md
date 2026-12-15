# mystr vs std::string - Mac clang, C++23

Date 2026-12-15 01:39. Apple M1, Apple clang 21, on mains power, Low Power Mode off. Build tree build/bench-clang-release-23: Release, -O3 -DNDEBUG, LTO on, C++23.
Runs made 2026-12-15 01:39:15 to 2026-12-15 01:39:50. Library and harness commit d0b3c2e. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).


Changes since the c4b7e09 pages (commits 213c905 and e3c6d3e):

- Library, Apple only: `mystr_new`, `mystr_new_n` and `mystr_new_exact` inline again
  (the never-NULL test moved to the slow path; 8 B new 2.7 to 1.8 ns), and the sorts
  gather equal keys in one pass, as libc++ does (8 B sort_desc 0.94x to 1.06x).
- Harness, every toolchain: the pieces are made in a loop of their own, so they sit
  together on the heap, and the pair timer alternates which side runs first. Rows that
  build from the pieces at 64 B are 3-5x faster on both sides than on the earlier pages
  (mystr new 20.6 to 6.0 ns, hash 28.7 to 9.4, builder 15.9 to 3.2): the earlier pages
  timed cache misses on scattered pieces. Rows that read their own strings did not move.
- Rows under 1.1x: `write file` at 64 B (0.84x †, 0.80-1.14x across runs: the disk), `read file`
  (1.00x, the same disk read), `len` (1.00x, the same load on both sides), and at 8 B `new`
  (1.06x) and `hash` (1.08x), where libc++ builds an 8-byte SSO string in 1.9 ns,
  `rfind_char` (hit, 1.06x), `sort_desc` (1.06x) and `sort` (1.09x).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| write file vs std::string | 698,231.2 | 585,231.2 | 0.84x † | 0.80-1.14x |
| len vs size() (in cache) | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| read file vs std::string | 43,120.8 | 43,116.7 | 1.00x | 1.00-1.02x |
| ends_with_nocase (hit) vs std::equal | 1.100 | 1.200 | 1.09x | 1.09-1.36x |
| ends_with_nocase (miss) vs std::equal | 1.100 | 1.300 | 1.18x | 1.09-1.18x |
| ends_with (hit) vs ends_with | 0.900 | 1.000 | 1.11x | 1.10-1.22x |
| ends_with (miss) vs ends_with | 0.900 | 1.100 | 1.22x | 1.10-1.22x |
| ends_with (hit) vs ends_with [Str] | 0.900 | 1.000 | 1.11x | 1.11-1.22x |
| ends_with (miss) vs ends_with [Str] | 0.900 | 1.100 | 1.22x | 1.11-1.22x |
| starts_with (hit) vs starts_with | 0.900 | 1.000 | 1.11x | 1.11-1.25x |
| starts_with (miss) vs starts_with | 0.900 | 1.000 | 1.11x | 1.11-1.25x |
| starts_with_nocase (hit) vs std::equal | 0.900 | 1.000 | 1.11x | 1.11-1.22x |
| starts_with_nocase (miss) vs std::equal | 0.900 | 1.000 | 1.11x | 1.11-1.22x |
| builder (reserved) vs += (reserved) | 3.2 | 3.6 | 1.12x | 1.09-1.16x |
| builder vs += | 3.2 | 3.6 | 1.12x | 1.09-1.13x |
| cmp (operator<) vs compare [Str] | 1.900 | 2.3 | 1.21x | 1.15-1.21x |
| cmp vs compare | 1.900 | 2.3 | 1.21x | 1.15-1.21x |
| cmp vs compare [Str] | 1.900 | 2.3 | 1.21x | 1.15-1.21x |
| cmp_natural vs digit-run compare | 9.6 | 11.8 | 1.23x | 1.20-1.23x |
| find_not_any (hit) vs find_first_not_of | 1.300 | 1.600 | 1.23x | 1.21-1.31x |
| find_not_any (miss) vs find_first_not_of | 49.9 | 135.2 | 2.71x | 2.69-2.74x |
| sort_desc vs std::sort greater | 65.7 | 81.6 | 1.24x | 1.23-1.26x |
| cmp_nocase vs lexicographical_compare | 3.9 | 4.9 | 1.26x | 1.23-1.26x |
| sort_by (custom cmp) vs std::sort(cmp) | 184.4 | 234.3 | 1.27x | 1.26-1.30x |
| from_u32 vs to_string | 7.1 | 9.2 | 1.30x | 1.28-1.31x |
| sort (mystr_sort) vs std::sort | 62.3 | 81.4 | 1.31x | 1.29-1.31x |
| fmt vs std::format | 23.0 | 32.5 | 1.41x | 1.41-1.45x |
| eq vs == | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| eq vs == [Str] | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| sort (std::sort+cmp) vs std::sort | 54.2 | 81.3 | 1.50x | 1.50-1.52x |
| sort (qsort) vs std::sort | 52.4 | 81.3 | 1.55x | 1.54-1.57x |
| eq_nocase vs std::equal | 2.6 | 4.1 | 1.58x | 1.54-1.60x |
| from_i32 vs to_string | 6.2 | 9.8 | 1.58x | 1.58-1.61x |
| find_char (hit) vs find(char) | 1.200 | 2.3 | 1.92x | 1.77-1.92x |
| find_char (miss) vs find(char) | 2.2 | 3.8 | 1.73x | 1.61-1.77x |
| sub vs string_view::substr | 0.800 | 1.400 | 1.75x | 1.75-1.75x |
| sub vs string_view::substr [Str] | 0.800 | 1.400 | 1.75x | 1.75-1.75x |
| find_any (hit) vs find_first_of | 1.600 | 2.9 | 1.81x | 1.71-1.81x |
| find_any (miss) vs find_first_of | 7.1 | 31.4 | 4.42x | 4.39-4.42x |
| find_from (hit) vs find(pos) | 1.600 | 2.9 | 1.81x | 1.71-1.81x |
| find_from (miss) vs find(pos) | 21.0 | 452.9 | 21.57x | 21.51-21.84x |
| from_i64 vs to_string | 7.4 | 13.4 | 1.81x | 1.81-1.84x |
| contains (hit) vs contains | 1.400 | 2.6 | 1.86x | 1.73-1.86x |
| contains (miss) vs contains | 18.1 | 452.6 | 25.01x | 24.81-25.01x |
| find (hit) vs find | 1.500 | 2.8 | 1.87x | 1.87-1.93x |
| find (miss) vs find | 18.4 | 454.0 | 24.67x | 24.54-25.55x |
| slice_to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.97-2.00x |
| to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.97-1.98x |
| find (hit) vs find [Str] | 1.400 | 2.9 | 2.07x | 1.93-2.07x |
| find (miss) vs find [Str] | 18.2 | 452.0 | 24.84x | 24.81-25.08x |
| slice_to_u64 vs from_chars | 4.9 | 11.0 | 2.24x | 2.24-2.29x |
| to_u64 vs from_chars | 4.8 | 11.0 | 2.29x | 2.29-2.30x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.29-2.36x |
| find_nocase (hit) vs std::search | 2.6 | 6.3 | 2.42x | 2.38-2.42x |
| find_nocase (miss) vs std::search | 17.8 | 119.6 | 6.72x | 6.70-6.72x |
| rfind_char (hit) vs rfind(char) | 5.2 | 12.8 | 2.46x | 2.45-2.50x |
| rfind_char (miss) vs rfind(char) | 4.9 | 13.6 | 2.78x | 2.77-2.80x |
| rfind (hit) vs rfind | 5.5 | 13.7 | 2.49x | 2.45-2.51x |
| rfind (miss) vs rfind | 5.2 | 13.9 | 2.67x | 2.64-2.71x |
| slice_to_i64 vs from_chars | 5.4 | 13.5 | 2.50x | 2.47-2.51x |
| to_i64 vs from_chars | 5.4 | 13.5 | 2.50x | 2.49-2.55x |
| to_i64 vs from_chars [Str] | 5.3 | 13.5 | 2.55x | 2.52-2.56x |
| eq_cstr vs == const char* | 2.2 | 5.7 | 2.59x | 2.59-2.80x |
| from_slice vs string(string_view) | 2.1 | 5.5 | 2.62x | 2.62-2.71x |
| to_lower vs std::transform | 10.2 | 28.9 | 2.83x | 2.83-2.86x |
| to_upper vs std::transform | 10.2 | 29.0 | 2.84x | 2.83-2.87x |
| fmt vs snprintf | 23.0 | 66.1 | 2.87x | 2.87-2.96x |
| rfind_not_any (hit) vs find_last_not_of | 4.4 | 12.8 | 2.91x | 2.87-2.93x |
| rfind_not_any (miss) vs find_last_not_of | 41.8 | 137.6 | 3.29x | 3.29-3.35x |
| to_double vs stod | 11.2 | 34.1 | 3.04x | 3.04-3.12x |
| substr vs substr | 7.9 | 24.2 | 3.06x | 3.05-3.10x |
| hash vs std::hash | 9.7 | 31.1 | 3.21x | 3.18-3.24x |
| push_str vs string() | 8.8 | 28.9 | 3.28x | 3.28-3.40x |
| rfind_any (hit) vs find_last_of | 7.2 | 23.6 | 3.28x | 3.22-3.31x |
| rfind_any (miss) vs find_last_of | 7.0 | 31.1 | 4.44x | 4.43-4.53x |
| rfind_any (hit) vs find_last_of [Str] | 7.2 | 23.6 | 3.28x | 3.23-3.29x |
| rfind_any (miss) vs find_last_of [Str] | 6.8 | 31.1 | 4.57x | 4.49-4.58x |
| hash vs std::hash [Str] | 9.4 | 30.9 | 3.29x | 3.27-3.32x |
| reverse vs string(rbegin, rend) | 6.9 | 24.7 | 3.58x | 3.55-3.65x |
| new vs std::string [Str] | 6.1 | 24.9 | 4.08x | 4.07-4.14x |
| new vs std::string | 6.1 | 25.2 | 4.13x | 4.07-4.17x |
| to_i64 vs stoll | 5.4 | 25.8 | 4.78x | 4.76-4.83x |
| to_i64 vs stoll [Str] | 5.3 | 25.7 | 4.85x | 4.75-4.89x |
| to_u64 vs stoull | 4.8 | 25.4 | 5.29x | 5.29-5.44x |
| to_u64 vs stoull [Str] | 4.7 | 25.5 | 5.43x | 5.35-5.46x |
| replace_char vs std::replace | 5.3 | 49.6 | 9.36x | 9.34-9.52x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| hash vs std::hash [Str] | 2.8 | 2.8 | 1.00x | 0.97-1.00x |
| len vs size() (in cache) | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| new vs std::string [Str] | 1.900 | 1.900 | 1.00x | 0.95-1.05x |
| read file vs std::string | 43,327.1 | 43,179.2 | 1.00x | 0.98-1.00x |
| write file vs std::string | 432,547.9 | 442,148.0 | 1.02x | 1.02-1.10x |
| new vs std::string | 1.800 | 1.900 | 1.06x | 1.05-1.11x |
| rfind_char (hit) vs rfind(char) | 1.600 | 1.700 | 1.06x | 1.06-1.06x |
| rfind_char (miss) vs rfind(char) | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| sort_desc vs std::sort greater | 47.1 | 49.9 | 1.06x | 1.05-1.06x |
| hash vs std::hash | 2.6 | 2.8 | 1.08x | 1.08-1.08x |
| sort (mystr_sort) vs std::sort | 45.9 | 50.0 | 1.09x | 1.08-1.10x |
| sort_by (custom cmp) vs std::sort(cmp) | 77.4 | 85.1 | 1.10x | 1.10-1.12x |
| to_lower vs std::transform | 4.2 | 4.6 | 1.10x | 1.10-1.10x |
| to_upper vs std::transform | 4.1 | 4.5 | 1.10x | 1.10-1.10x |
| find_not_any (hit) vs find_first_not_of | 1.400 | 1.600 | 1.14x | 1.14-1.14x |
| find_not_any (miss) vs find_first_not_of | 5.7 | 20.2 | 3.54x | 3.54-3.56x |
| cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.18x | 1.18-1.18x |
| sort (qsort) vs std::sort | 41.9 | 50.0 | 1.19x | 1.18-1.20x |
| ends_with_nocase (hit) vs std::equal | 1.000 | 1.200 | 1.20x | 1.20-1.30x |
| ends_with_nocase (miss) vs std::equal | 1.000 | 1.200 | 1.20x | 1.20-1.30x |
| starts_with (hit) vs starts_with | 0.500 | 0.600 | 1.20x | 1.20-1.20x |
| starts_with (miss) vs starts_with | 0.500 | 0.600 | 1.20x | 1.20-1.40x |
| cmp_natural vs digit-run compare | 9.5 | 11.8 | 1.24x | 1.22-1.25x |
| reverse vs string(rbegin, rend) | 4.2 | 5.2 | 1.24x | 1.21-1.24x |
| from_u32 vs to_string | 7.1 | 9.1 | 1.28x | 1.26-1.30x |
| shakespeare split only (space) vs find loop | 21,483,916.0 | 27,714,750.0 | 1.29x | 1.28-1.30x |
| shakespeare load+split (space) vs std::string | 21,538,125.0 | 28,542,333.0 | 1.33x | 1.32-1.33x |
| shakespeare load+split (space) vs std::string [Str] | 21,470,583.0 | 28,658,208.0 | 1.33x | 1.32-1.34x |
| starts_with_nocase (hit) vs std::equal | 0.600 | 0.800 | 1.33x | 1.33-1.33x |
| starts_with_nocase (miss) vs std::equal | 0.600 | 0.800 | 1.33x | 1.33-1.33x |
| sort (std::sort+cmp) vs std::sort | 36.7 | 50.1 | 1.37x | 1.36-1.37x |
| eq_nocase vs std::equal | 2.6 | 3.6 | 1.38x | 1.38-1.44x |
| ends_with (hit) vs ends_with | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (hit) vs ends_with [Str] | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with [Str] | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| find_from (hit) vs find(pos) | 2.2 | 3.2 | 1.45x | 1.39-1.45x |
| find_from (miss) vs find(pos) | 2.0 | 3.2 | 1.60x | 1.57-1.60x |
| fmt vs std::format | 22.4 | 32.4 | 1.45x | 1.41-1.47x |
| replace_char vs std::replace | 4.2 | 6.3 | 1.50x | 1.48-1.54x |
| push_str vs string() | 3.7 | 5.6 | 1.51x | 1.51-1.53x |
| shakespeare split to views (space) vs string_view find loop | 10,764,917.0 | 16,266,500.0 | 1.51x | 1.49-1.55x |
| rfind_not_any (hit) vs find_last_not_of | 1.100 | 1.700 | 1.55x | 1.42-1.55x |
| rfind_not_any (miss) vs find_last_not_of | 5.6 | 20.6 | 3.68x | 3.66-3.70x |
| contains (hit) vs contains | 1.600 | 2.5 | 1.56x | 1.56-1.62x |
| contains (miss) vs contains | 1.400 | 2.9 | 2.07x | 2.07-2.07x |
| find_any (hit) vs find_first_of | 1.800 | 2.8 | 1.56x | 1.56-1.58x |
| find_any (miss) vs find_first_of | 1.400 | 4.3 | 3.07x | 3.07-3.31x |
| from_i32 vs to_string | 6.1 | 9.8 | 1.61x | 1.60-1.61x |
| find_char (hit) vs find(char) | 1.300 | 2.2 | 1.69x | 1.69-1.69x |
| find_char (miss) vs find(char) | 1.000 | 2.1 | 2.10x | 2.00-2.10x |
| rfind_any (hit) vs find_last_of | 1.500 | 2.6 | 1.73x | 1.67-1.73x |
| rfind_any (miss) vs find_last_of | 1.200 | 4.3 | 3.58x | 3.38-3.58x |
| rfind_any (hit) vs find_last_of [Str] | 1.500 | 2.6 | 1.73x | 1.67-1.73x |
| rfind_any (miss) vs find_last_of [Str] | 1.100 | 4.3 | 3.91x | 3.82-3.91x |
| find (hit) vs find | 1.600 | 2.8 | 1.75x | 1.71-1.81x |
| find (miss) vs find | 1.500 | 2.9 | 1.93x | 1.93-1.94x |
| rfind (hit) vs rfind | 1.400 | 2.5 | 1.79x | 1.79-1.86x |
| rfind (miss) vs rfind | 1.200 | 2.7 | 2.25x | 2.25-2.33x |
| find (hit) vs find [Str] | 1.600 | 2.9 | 1.81x | 1.75-1.88x |
| find (miss) vs find [Str] | 1.300 | 2.9 | 2.23x | 2.14-2.23x |
| from_i64 vs to_string | 7.4 | 13.4 | 1.81x | 1.79-1.82x |
| cmp (operator<) vs compare [Str] | 1.300 | 2.4 | 1.85x | 1.85-1.85x |
| cmp vs compare | 1.300 | 2.4 | 1.85x | 1.85-1.92x |
| cmp vs compare [Str] | 1.300 | 2.4 | 1.85x | 1.85-1.92x |
| substr vs substr | 2.7 | 5.1 | 1.89x | 1.85-1.89x |
| find_nocase (hit) vs std::search | 3.2 | 6.3 | 1.97x | 1.97-2.00x |
| find_nocase (miss) vs std::search | 4.9 | 11.7 | 2.39x | 2.35-2.41x |
| to_double vs from_chars | 11.2 | 22.1 | 1.97x | 1.97-1.99x |
| slice_to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.97-1.98x |
| eq vs == | 1.200 | 2.5 | 2.08x | 1.92-2.08x |
| eq vs == [Str] | 1.200 | 2.5 | 2.08x | 2.00-2.08x |
| builder vs += | 1.300 | 2.9 | 2.23x | 2.23-2.31x |
| slice_to_u64 vs from_chars | 4.9 | 11.0 | 2.24x | 2.24-2.41x |
| to_u64 vs from_chars | 4.8 | 11.0 | 2.29x | 2.11-2.31x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.27-2.36x |
| slice_to_i64 vs from_chars | 5.5 | 13.5 | 2.45x | 2.45-2.50x |
| builder (reserved) vs += (reserved) | 1.300 | 3.2 | 2.46x | 2.46-2.62x |
| to_i64 vs from_chars | 5.4 | 13.6 | 2.52x | 2.49-2.53x |
| to_i64 vs from_chars [Str] | 5.3 | 13.5 | 2.55x | 2.55-2.57x |
| shakespeare split only interned vs unordered_set | 29,600,584.0 | 76,839,916.0 | 2.60x | 2.59-2.89x |
| shakespeare load+split interned vs unordered_set | 29,542,583.0 | 77,861,375.0 | 2.64x | 2.63-2.65x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.67x | 2.62-2.67x |
| fmt vs snprintf | 22.4 | 66.1 | 2.95x | 2.88-2.96x |
| to_double vs stod | 11.2 | 34.2 | 3.05x | 3.04-3.06x |
| eq_cstr vs == const char* | 1.300 | 4.6 | 3.54x | 3.46-3.54x |
| sub vs string_view::substr | 0.300 | 1.300 | 4.33x | 4.33-4.33x |
| sub vs string_view::substr [Str] | 0.300 | 1.300 | 4.33x | 4.33-4.33x |
| to_i64 vs stoll | 5.4 | 25.8 | 4.78x | 4.77-4.78x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 4.85-4.87x |
| to_u64 vs stoull | 4.8 | 25.5 | 5.31x | 5.24-5.31x |
| to_u64 vs stoull [Str] | 4.7 | 25.5 | 5.43x | 5.32-5.47x |

## Operations std::string has no single call for


### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 23.0 | 35.2 | 1.53x | 1.49-1.55x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 3.8 | 6.0 | 1.58x | 1.39-2.92x |
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.59-1.65x |
| cut (miss) vs find + views | 2.5 | 4.2 | 1.68x | 1.62-1.68x |
| trim_chars vs find_first/last_not_of | 3.5 | 5.6 | 1.60x | 1.37-3.21x |
| count (same find loop on mystr) vs find loop | 326.5 | 532.1 | 1.63x | 1.62-1.65x |
| slice_trim vs string_view trim | 3.5 | 5.8 | 1.66x | 1.43-3.18x |
| split_next vs find loop | 70.0 | 120.5 | 1.72x | 1.70-1.75x |
| trim vs string_view trim | 3.5 | 6.1 | 1.74x | 1.60-3.23x |
| trim vs string_view trim [Str] | 3.5 | 6.1 | 1.74x | 1.54-3.11x |
| trim_prefix (hit) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.25x |
| trim_prefix (miss) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.25x |
| trim_suffix (hit) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.11x |
| trim_suffix (miss) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.00x |
| trim_right vs string_view trim | 2.2 | 4.5 | 2.05x | 2.00-3.57x |
| trim_right vs string_view trim [Str] | 2.2 | 4.5 | 2.05x | 2.00-3.77x |
| fields vs string_view loop | 35.3 | 74.6 | 2.11x | 2.10-2.23x |
| trim_left vs string_view trim [Str] | 1.900 | 4.1 | 2.16x | 2.11-4.26x |
| trim_left vs string_view trim | 1.900 | 4.2 | 2.21x | 2.11-4.11x |
| rcut (hit) vs rfind + views | 5.6 | 13.1 | 2.34x | 2.28-2.35x |
| rcut (miss) vs rfind + views | 5.1 | 13.6 | 2.67x | 2.67-2.68x |
| replace_all (shrink) vs find/append | 143.3 | 383.8 | 2.68x | 2.66-2.72x |
| join vs reserve+append | 3.5 | 9.6 | 2.74x | 2.69-2.78x |
| split_strs vs vector<string> | 61.5 | 176.2 | 2.87x | 2.79-2.92x |
| replace_all (grow) vs find/append | 18.1 | 61.0 | 3.37x | 3.36-3.37x |
| split_strs intern vs unordered_set | 193.8 | 768.6 | 3.97x | 3.95-4.00x |
| replace_first vs find/replace | 9.0 | 38.4 | 4.27x | 4.24-4.28x |
| intern_slice vs unordered_set | 10.0 | 52.9 | 5.29x | 5.22-5.39x |
| split vs string_view split | 22.9 | 128.7 | 5.62x | 5.60-5.88x |
| lines vs string_view loop | 24.2 | 171.9 | 7.10x | 7.07-7.20x |
| count vs find loop | 31.0 | 529.4 | 17.08x | 16.97-17.22x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| split vs string_view split | 7.2 | 7.2 | 1.00x | 1.00-1.01x |
| split_next vs find loop | 6.0 | 6.6 | 1.10x | 1.10-1.12x |
| rcut (hit) vs rfind + views | 1.800 | 2.0 | 1.11x | 1.06-1.11x |
| rcut (miss) vs rfind + views | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| lines vs string_view loop | 6.1 | 7.2 | 1.18x | 1.18-1.20x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 3.8 | 4.7 | 1.24x | 1.24-1.24x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.29x | 1.29-1.29x |
| trim_chars vs find_first/last_not_of | 3.5 | 4.5 | 1.29x | 1.29-1.29x |
| fields vs string_view loop | 6.7 | 8.9 | 1.33x | 1.32-1.33x |
| trim vs string_view trim | 3.5 | 4.7 | 1.34x | 1.31-1.34x |
| trim vs string_view trim [Str] | 3.5 | 4.7 | 1.34x | 1.34-1.34x |
| trim_right vs string_view trim | 2.2 | 3.1 | 1.41x | 1.39-1.41x |
| trim_right vs string_view trim [Str] | 2.2 | 3.1 | 1.41x | 1.35-1.41x |
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.53-1.59x |
| cut (miss) vs find + views | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| trim_left vs string_view trim | 1.900 | 2.9 | 1.53x | 1.53-1.53x |
| trim_left vs string_view trim [Str] | 1.900 | 2.9 | 1.53x | 1.53-1.53x |
| intern vs std::unordered_set | 15.7 | 24.9 | 1.59x | 1.57-1.61x |
| replace_all (shrink) vs find/append | 19.5 | 31.8 | 1.63x | 1.62-1.65x |
| count (same find loop on mystr) vs find loop | 11.1 | 19.0 | 1.71x | 1.69-1.75x |
| split_strs vs vector<string> | 15.0 | 25.8 | 1.72x | 1.70-1.73x |
| replace_all (grow) vs find/append | 15.7 | 31.9 | 2.03x | 2.03-2.04x |
| replace_first vs find/replace | 5.2 | 11.2 | 2.15x | 2.10-3.33x |
| trim_prefix (hit) vs compare | 0.500 | 1.300 | 2.60x | 2.60-2.60x |
| trim_prefix (miss) vs compare | 0.500 | 1.300 | 2.60x | 2.60-2.60x |
| trim_suffix (hit) vs compare | 0.500 | 1.400 | 2.80x | 2.80-2.80x |
| trim_suffix (miss) vs compare | 0.500 | 1.400 | 2.80x | 2.80-2.80x |
| split_strs intern vs unordered_set | 40.0 | 135.3 | 3.38x | 3.36-3.42x |
| count vs find loop | 5.2 | 19.2 | 3.69x | 3.69-3.73x |
| intern_slice vs unordered_set | 9.8 | 42.7 | 4.36x | 4.15-4.40x |
| join vs reserve+append | 1.500 | 7.5 | 5.00x | 4.69-5.07x |
