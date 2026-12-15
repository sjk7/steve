# mystr vs std::string - Mac clang, C++23

Date 2026-12-15 01:34. Apple M1, Apple clang 21, on mains power, Low Power Mode off. Build tree build/bench-clang-release-23: Release, -O3 -DNDEBUG, LTO on, C++23.
Runs made 2026-12-15 01:34:00 to 2026-12-15 01:34:35. Library and harness commit c4b7e09 + uncommitted edits. Median of 5 whole runs.
A loss is a row under 1x in all runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).


Changes since the c4b7e09 pages, all uncommitted when these runs were made:

- Library, Apple only: `mystr_new`, `mystr_new_n` and `mystr_new_exact` inline again
  (the never-NULL test moved to the slow path; 8 B new 2.7 to 1.8 ns), and the sorts
  gather equal keys in one pass, as libc++ does (8 B sort_desc 0.94x to 1.06x).
- Harness, every toolchain: the pieces are made in a loop of their own, so they sit
  together on the heap, and the pair timer alternates which side runs first. Rows that
  build from the pieces at 64 B are 3-5x faster on both sides than on the earlier pages
  (mystr new 20.6 to 6.0 ns, hash 28.7 to 9.4, builder 15.9 to 3.2): the earlier pages
  timed cache misses on scattered pieces. Rows that read their own strings did not move.
- Rows under 1.1x: `len` (1.00x, the same load on both sides), `new` and `hash` at 8 B
  (1.06x and 1.08x: libc++ builds an 8-byte SSO string in 1.9 ns), `sort_desc` at 8 B (1.06x).

## Losses, 64-byte pieces

None.

## Losses, 8-byte pieces (SSO)

None.

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| read file vs std::string | 42,941.7 | 42,850.0 | 1.00x | 1.00-1.02x |
| write file vs std::string | 599,472.9 | 628,416.7 | 1.05x | 0.97-1.06x |
| ends_with_nocase (hit) vs std::equal | 1.100 | 1.200 | 1.09x | 1.09-1.09x |
| ends_with_nocase (miss) vs std::equal | 1.100 | 1.200 | 1.09x | 1.09-1.18x |
| ends_with (hit) vs ends_with | 0.900 | 1.000 | 1.11x | 1.11-1.11x |
| ends_with (miss) vs ends_with | 0.900 | 1.000 | 1.11x | 1.11-1.11x |
| ends_with (hit) vs ends_with [Str] | 0.900 | 1.000 | 1.11x | 1.11-1.22x |
| ends_with (miss) vs ends_with [Str] | 0.900 | 1.000 | 1.11x | 1.11-1.11x |
| starts_with (hit) vs starts_with | 0.900 | 1.000 | 1.11x | 1.11-1.11x |
| starts_with (miss) vs starts_with | 0.900 | 1.000 | 1.11x | 1.11-1.11x |
| starts_with_nocase (hit) vs std::equal | 0.900 | 1.000 | 1.11x | 1.11-1.22x |
| starts_with_nocase (miss) vs std::equal | 0.900 | 1.000 | 1.11x | 1.11-1.22x |
| builder (reserved) vs += (reserved) | 3.2 | 3.6 | 1.12x | 1.12-1.16x |
| builder vs += | 3.2 | 3.6 | 1.12x | 1.12-1.16x |
| cmp (operator<) vs compare [Str] | 1.900 | 2.3 | 1.21x | 1.21-1.25x |
| cmp vs compare | 1.900 | 2.3 | 1.21x | 1.15-1.25x |
| cmp vs compare [Str] | 1.900 | 2.3 | 1.21x | 1.15-1.21x |
| cmp_natural vs digit-run compare | 9.6 | 11.8 | 1.23x | 1.22-1.24x |
| cmp_nocase vs lexicographical_compare | 3.9 | 4.8 | 1.23x | 1.23-1.31x |
| find_not_any (hit) vs find_first_not_of | 1.300 | 1.600 | 1.23x | 1.23-1.23x |
| find_not_any (miss) vs find_first_not_of | 50.0 | 135.7 | 2.71x | 2.69-2.72x |
| sort_desc vs std::sort greater | 65.5 | 81.1 | 1.24x | 1.23-1.25x |
| sort_by (custom cmp) vs std::sort(cmp) | 183.7 | 232.9 | 1.27x | 1.27-1.27x |
| from_u32 vs to_string | 7.1 | 9.1 | 1.28x | 1.28-1.30x |
| sort (mystr_sort) vs std::sort | 62.4 | 81.4 | 1.30x | 1.30-1.34x |
| eq vs == | 1.600 | 2.3 | 1.44x | 1.41-1.44x |
| fmt vs std::format | 22.4 | 32.4 | 1.45x | 1.44-1.45x |
| eq vs == [Str] | 1.600 | 2.4 | 1.50x | 1.44-1.50x |
| sort (std::sort+cmp) vs std::sort | 54.1 | 82.9 | 1.53x | 1.51-1.56x |
| eq_nocase vs std::equal | 2.6 | 4.0 | 1.54x | 1.54-1.58x |
| sort (qsort) vs std::sort | 52.6 | 81.2 | 1.54x | 1.54-1.55x |
| from_i32 vs to_string | 6.1 | 9.8 | 1.61x | 1.61-1.61x |
| find_any (hit) vs find_first_of | 1.700 | 2.8 | 1.65x | 1.65-1.76x |
| find_any (miss) vs find_first_of | 7.2 | 31.4 | 4.36x | 4.35-4.42x |
| contains (hit) vs contains | 1.500 | 2.6 | 1.73x | 1.71-1.87x |
| contains (miss) vs contains | 18.5 | 459.9 | 24.86x | 24.76-25.29x |
| find_char (hit) vs find(char) | 1.200 | 2.3 | 1.92x | 1.77-1.92x |
| find_char (miss) vs find(char) | 2.2 | 3.8 | 1.73x | 1.73-1.73x |
| sub vs string_view::substr | 0.800 | 1.400 | 1.75x | 1.75-1.75x |
| sub vs string_view::substr [Str] | 0.800 | 1.400 | 1.75x | 1.75-1.75x |
| find_from (hit) vs find(pos) | 1.600 | 2.9 | 1.81x | 1.75-1.82x |
| find_from (miss) vs find(pos) | 21.4 | 460.0 | 21.50x | 21.46-21.60x |
| from_i64 vs to_string | 7.4 | 13.4 | 1.81x | 1.79-1.82x |
| find (hit) vs find | 1.500 | 2.9 | 1.93x | 1.87-1.93x |
| find (miss) vs find | 18.5 | 459.3 | 24.83x | 24.69-24.95x |
| find (hit) vs find [Str] | 1.500 | 2.9 | 1.93x | 1.93-2.07x |
| find (miss) vs find [Str] | 18.5 | 459.1 | 24.82x | 24.82-25.12x |
| slice_to_double vs from_chars | 11.2 | 22.1 | 1.97x | 1.97-1.99x |
| to_double vs from_chars | 11.2 | 22.1 | 1.97x | 1.97-2.00x |
| slice_to_u64 vs from_chars | 4.9 | 11.0 | 2.24x | 2.24-2.29x |
| to_u64 vs from_chars | 4.8 | 11.0 | 2.29x | 2.29-2.29x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.33-2.34x |
| find_nocase (hit) vs std::search | 2.6 | 6.3 | 2.42x | 2.42-2.42x |
| find_nocase (miss) vs std::search | 17.9 | 119.4 | 6.67x | 6.66-6.71x |
| rfind_char (hit) vs rfind(char) | 5.2 | 12.8 | 2.46x | 2.46-2.48x |
| rfind_char (miss) vs rfind(char) | 4.9 | 13.6 | 2.78x | 2.74-2.78x |
| rfind (hit) vs rfind | 5.5 | 13.7 | 2.49x | 2.49-2.49x |
| rfind (miss) vs rfind | 5.2 | 13.9 | 2.67x | 2.67-2.71x |
| slice_to_i64 vs from_chars | 5.4 | 13.5 | 2.50x | 2.49-2.52x |
| to_i64 vs from_chars | 5.4 | 13.5 | 2.50x | 2.46-2.50x |
| to_i64 vs from_chars [Str] | 5.3 | 13.5 | 2.55x | 2.55-2.57x |
| eq_cstr vs == const char* | 2.2 | 5.7 | 2.59x | 2.48-2.71x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.67x | 2.67-2.71x |
| to_upper vs std::transform | 10.2 | 28.9 | 2.83x | 2.82-2.86x |
| to_lower vs std::transform | 10.2 | 29.0 | 2.84x | 2.84-2.94x |
| rfind_not_any (hit) vs find_last_not_of | 4.5 | 12.9 | 2.87x | 2.84-2.93x |
| rfind_not_any (miss) vs find_last_not_of | 41.8 | 139.6 | 3.34x | 3.32-3.35x |
| fmt vs snprintf | 22.4 | 66.0 | 2.95x | 2.95-3.13x |
| to_double vs stod | 11.2 | 34.2 | 3.05x | 3.04-3.09x |
| substr vs substr | 7.8 | 24.2 | 3.10x | 3.06-3.10x |
| hash vs std::hash | 9.8 | 31.0 | 3.16x | 3.15-3.19x |
| hash vs std::hash [Str] | 9.5 | 31.0 | 3.26x | 3.25-3.34x |
| rfind_any (hit) vs find_last_of | 7.2 | 23.6 | 3.28x | 3.22-3.32x |
| rfind_any (miss) vs find_last_of | 7.0 | 31.1 | 4.45x | 4.44-4.65x |
| rfind_any (hit) vs find_last_of [Str] | 7.2 | 23.6 | 3.28x | 3.16-3.28x |
| rfind_any (miss) vs find_last_of [Str] | 6.8 | 31.4 | 4.62x | 4.53-4.62x |
| push_str vs string() | 8.8 | 29.0 | 3.30x | 3.27-3.34x |
| reverse vs string(rbegin, rend) | 6.9 | 24.6 | 3.57x | 3.57-3.62x |
| new vs std::string | 6.1 | 24.7 | 4.05x | 4.05-4.12x |
| new vs std::string [Str] | 6.0 | 24.8 | 4.13x | 4.07-4.13x |
| to_i64 vs stoll | 5.4 | 25.8 | 4.78x | 4.68-4.81x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 4.85-4.94x |
| to_u64 vs stoull | 4.8 | 25.5 | 5.31x | 5.22-5.31x |
| to_u64 vs stoull [Str] | 4.7 | 25.5 | 5.43x | 5.40-5.48x |
| replace_char vs std::replace | 5.3 | 49.5 | 9.34x | 9.34-9.59x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| hash vs std::hash [Str] | 2.8 | 2.8 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.600 | 0.600 | 1.00x | 1.00-1.00x |
| new vs std::string [Str] | 1.900 | 1.900 | 1.00x | 0.95-1.00x |
| read file vs std::string | 42,858.3 | 42,806.2 | 1.00x | 1.00-1.00x |
| write file vs std::string | 423,006.2 | 433,745.8 | 1.03x | 0.97-1.05x |
| new vs std::string | 1.800 | 1.900 | 1.06x | 1.06-1.11x |
| rfind_char (hit) vs rfind(char) | 1.600 | 1.700 | 1.06x | 1.06-1.06x |
| rfind_char (miss) vs rfind(char) | 1.600 | 2.4 | 1.50x | 1.47-1.50x |
| sort_desc vs std::sort greater | 47.0 | 50.0 | 1.06x | 1.06-1.07x |
| hash vs std::hash | 2.6 | 2.8 | 1.08x | 1.08-1.08x |
| sort (mystr_sort) vs std::sort | 45.6 | 50.1 | 1.10x | 1.10-1.10x |
| to_lower vs std::transform | 4.2 | 4.6 | 1.10x | 1.10-1.10x |
| to_upper vs std::transform | 4.2 | 4.6 | 1.10x | 1.07-1.12x |
| sort_by (custom cmp) vs std::sort(cmp) | 77.3 | 85.5 | 1.11x | 1.10-1.11x |
| find_not_any (hit) vs find_first_not_of | 1.400 | 1.600 | 1.14x | 1.14-1.14x |
| find_not_any (miss) vs find_first_not_of | 5.6 | 20.2 | 3.61x | 3.56-3.61x |
| cmp_nocase vs lexicographical_compare | 3.8 | 4.5 | 1.18x | 1.15-1.21x |
| ends_with_nocase (hit) vs std::equal | 1.000 | 1.200 | 1.20x | 1.20-1.20x |
| ends_with_nocase (miss) vs std::equal | 1.000 | 1.200 | 1.20x | 1.20-1.20x |
| sort (qsort) vs std::sort | 41.9 | 50.1 | 1.20x | 1.19-1.20x |
| starts_with (hit) vs starts_with | 0.500 | 0.600 | 1.20x | 1.20-1.20x |
| starts_with (miss) vs starts_with | 0.500 | 0.600 | 1.20x | 1.20-1.20x |
| cmp_natural vs digit-run compare | 9.5 | 11.8 | 1.24x | 1.23-1.24x |
| reverse vs string(rbegin, rend) | 4.2 | 5.2 | 1.24x | 1.24-1.24x |
| shakespeare split only (space) vs find loop | 21,555,458.0 | 27,806,166.0 | 1.29x | 1.28-1.29x |
| from_u32 vs to_string | 7.1 | 9.2 | 1.30x | 1.28-1.30x |
| shakespeare load+split (space) vs std::string | 21,540,250.0 | 28,677,917.0 | 1.33x | 1.33-1.34x |
| shakespeare load+split (space) vs std::string [Str] | 21,521,250.0 | 28,612,542.0 | 1.33x | 1.32-1.33x |
| starts_with_nocase (hit) vs std::equal | 0.600 | 0.800 | 1.33x | 1.33-1.33x |
| starts_with_nocase (miss) vs std::equal | 0.600 | 0.800 | 1.33x | 1.33-1.33x |
| sort (std::sort+cmp) vs std::sort | 36.6 | 50.2 | 1.37x | 1.35-1.37x |
| eq_nocase vs std::equal | 2.6 | 3.6 | 1.38x | 1.38-1.42x |
| ends_with (hit) vs ends_with | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (miss) vs ends_with | 0.500 | 0.700 | 1.40x | 1.40-1.40x |
| ends_with (hit) vs ends_with [Str] | 0.500 | 0.700 | 1.40x | 1.33-1.40x |
| ends_with (miss) vs ends_with [Str] | 0.500 | 0.700 | 1.40x | 1.33-1.40x |
| find_from (hit) vs find(pos) | 2.2 | 3.2 | 1.45x | 1.44-1.45x |
| find_from (miss) vs find(pos) | 2.0 | 3.2 | 1.60x | 1.60-1.62x |
| fmt vs std::format | 22.4 | 32.4 | 1.45x | 1.45-1.45x |
| replace_char vs std::replace | 4.2 | 6.3 | 1.50x | 1.45-1.51x |
| push_str vs string() | 3.7 | 5.6 | 1.51x | 1.51-1.54x |
| shakespeare split to views (space) vs string_view find loop | 10,950,958.0 | 16,495,708.0 | 1.51x | 1.50-1.51x |
| rfind_not_any (hit) vs find_last_not_of | 1.100 | 1.700 | 1.55x | 1.42-1.55x |
| rfind_not_any (miss) vs find_last_not_of | 5.6 | 20.6 | 3.68x | 3.60-3.68x |
| find_any (hit) vs find_first_of | 1.800 | 2.8 | 1.56x | 1.56-1.61x |
| find_any (miss) vs find_first_of | 1.300 | 4.3 | 3.31x | 3.07-3.31x |
| from_i32 vs to_string | 6.1 | 9.8 | 1.61x | 1.61-1.61x |
| contains (hit) vs contains | 1.600 | 2.6 | 1.62x | 1.56-1.62x |
| contains (miss) vs contains | 1.400 | 2.9 | 2.07x | 2.07-2.07x |
| find_char (hit) vs find(char) | 1.300 | 2.2 | 1.69x | 1.64-1.69x |
| find_char (miss) vs find(char) | 1.000 | 2.1 | 2.10x | 2.10-2.20x |
| rfind_any (hit) vs find_last_of | 1.500 | 2.6 | 1.73x | 1.73-1.73x |
| rfind_any (miss) vs find_last_of | 1.200 | 4.3 | 3.58x | 3.58-3.58x |
| rfind_any (hit) vs find_last_of [Str] | 1.500 | 2.6 | 1.73x | 1.73-1.73x |
| rfind_any (miss) vs find_last_of [Str] | 1.100 | 4.3 | 3.91x | 3.91-3.91x |
| rfind (hit) vs rfind | 1.400 | 2.5 | 1.79x | 1.79-1.80x |
| rfind (miss) vs rfind | 1.200 | 2.7 | 2.25x | 2.23-2.25x |
| find (hit) vs find | 1.600 | 2.9 | 1.81x | 1.75-1.81x |
| find (miss) vs find | 1.500 | 2.9 | 1.93x | 1.93-1.94x |
| find (hit) vs find [Str] | 1.600 | 2.9 | 1.81x | 1.78-1.81x |
| find (miss) vs find [Str] | 1.300 | 2.9 | 2.23x | 2.07-2.23x |
| from_i64 vs to_string | 7.4 | 13.4 | 1.81x | 1.79-1.82x |
| cmp (operator<) vs compare [Str] | 1.300 | 2.4 | 1.85x | 1.85-1.85x |
| cmp vs compare | 1.300 | 2.4 | 1.85x | 1.85-1.85x |
| cmp vs compare [Str] | 1.300 | 2.4 | 1.85x | 1.85-1.85x |
| substr vs substr | 2.7 | 5.1 | 1.89x | 1.82-1.89x |
| find_nocase (hit) vs std::search | 3.2 | 6.3 | 1.97x | 1.97-1.97x |
| find_nocase (miss) vs std::search | 4.9 | 11.7 | 2.39x | 2.37-2.39x |
| slice_to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.97-1.99x |
| to_double vs from_chars | 11.2 | 22.2 | 1.98x | 1.97-1.99x |
| eq vs == | 1.200 | 2.5 | 2.08x | 1.85-2.08x |
| eq vs == [Str] | 1.200 | 2.5 | 2.08x | 2.08-2.08x |
| builder vs += | 1.300 | 2.9 | 2.23x | 2.23-2.23x |
| slice_to_u64 vs from_chars | 4.9 | 11.0 | 2.24x | 2.24-2.27x |
| to_u64 vs from_chars | 4.8 | 11.1 | 2.31x | 2.29-2.31x |
| to_u64 vs from_chars [Str] | 4.7 | 11.0 | 2.34x | 2.34-2.36x |
| builder (reserved) vs += (reserved) | 1.300 | 3.2 | 2.46x | 2.46-2.46x |
| to_i64 vs from_chars | 5.4 | 13.5 | 2.50x | 2.50-2.50x |
| slice_to_i64 vs from_chars | 5.4 | 13.6 | 2.52x | 2.50-2.52x |
| to_i64 vs from_chars [Str] | 5.3 | 13.5 | 2.55x | 2.55-2.55x |
| shakespeare split only interned vs unordered_set | 29,612,709.0 | 76,782,834.0 | 2.59x | 2.59-2.60x |
| shakespeare load+split interned vs unordered_set | 29,559,125.0 | 77,560,167.0 | 2.62x | 2.61-2.64x |
| from_slice vs string(string_view) | 2.1 | 5.6 | 2.67x | 2.67-2.67x |
| fmt vs snprintf | 22.4 | 66.0 | 2.95x | 2.95-2.98x |
| to_double vs stod | 11.2 | 34.2 | 3.05x | 3.04-3.06x |
| eq_cstr vs == const char* | 1.300 | 4.6 | 3.54x | 3.54-3.54x |
| sub vs string_view::substr | 0.300 | 1.300 | 4.33x | 4.33-4.33x |
| sub vs string_view::substr [Str] | 0.300 | 1.300 | 4.33x | 4.33-4.33x |
| to_i64 vs stoll | 5.4 | 25.8 | 4.78x | 4.76-4.78x |
| to_i64 vs stoll [Str] | 5.3 | 25.8 | 4.87x | 4.78-4.87x |
| to_u64 vs stoull | 4.8 | 25.4 | 5.29x | 5.29-5.31x |
| to_u64 vs stoull [Str] | 4.7 | 25.4 | 5.40x | 5.40-5.43x |

## Operations std::string has no single call for


### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| intern vs std::unordered_set | 22.9 | 36.0 | 1.57x | 1.52-1.59x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 3.8 | 6.0 | 1.58x | 1.42-1.82x |
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.56-1.59x |
| cut (miss) vs find + views | 2.5 | 4.1 | 1.64x | 1.59-1.64x |
| trim_chars vs find_first/last_not_of | 3.5 | 5.6 | 1.60x | 1.40-1.71x |
| count (same find loop on mystr) vs find loop | 329.8 | 537.5 | 1.63x | 1.63-1.63x |
| slice_trim vs string_view trim | 3.5 | 5.8 | 1.66x | 1.46-1.71x |
| split_next vs find loop | 71.2 | 121.7 | 1.71x | 1.69-1.73x |
| trim vs string_view trim | 3.5 | 6.0 | 1.71x | 1.54-1.77x |
| trim vs string_view trim [Str] | 3.5 | 6.1 | 1.74x | 1.54-1.80x |
| trim_prefix (hit) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.00x |
| trim_prefix (miss) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.00x |
| trim_suffix (hit) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.00x |
| trim_suffix (miss) vs compare | 0.900 | 1.800 | 2.00x | 2.00-2.00x |
| fields vs string_view loop | 35.6 | 71.7 | 2.01x | 2.00-2.28x |
| trim_right vs string_view trim | 2.2 | 4.6 | 2.09x | 2.00-2.14x |
| trim_right vs string_view trim [Str] | 2.2 | 4.6 | 2.09x | 2.04-2.18x |
| trim_left vs string_view trim | 1.900 | 4.2 | 2.21x | 2.11-2.37x |
| rcut (hit) vs rfind + views | 5.7 | 13.1 | 2.30x | 2.30-2.39x |
| rcut (miss) vs rfind + views | 5.1 | 13.6 | 2.67x | 2.65-2.75x |
| trim_left vs string_view trim [Str] | 1.900 | 4.4 | 2.32x | 2.05-2.37x |
| join vs reserve+append | 3.6 | 9.6 | 2.67x | 2.64-2.77x |
| replace_all (shrink) vs find/append | 143.2 | 384.0 | 2.68x | 2.68-2.73x |
| split_strs vs vector<string> | 61.4 | 173.0 | 2.82x | 2.80-2.85x |
| replace_all (grow) vs find/append | 18.1 | 60.9 | 3.36x | 3.36-3.39x |
| split_strs intern vs unordered_set | 193.6 | 770.4 | 3.98x | 3.98-3.98x |
| replace_first vs find/replace | 9.0 | 38.3 | 4.26x | 4.26-4.33x |
| intern_slice vs unordered_set | 9.9 | 53.6 | 5.41x | 5.39-5.45x |
| split vs string_view split | 22.8 | 126.7 | 5.56x | 5.55-5.70x |
| lines vs string_view loop | 24.3 | 173.8 | 7.15x | 7.12-7.20x |
| count vs find loop | 31.6 | 537.8 | 17.02x | 16.77-17.03x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| split vs string_view split | 7.1 | 7.2 | 1.01x | 1.00-1.01x |
| rcut (hit) vs rfind + views | 1.800 | 2.0 | 1.11x | 1.11-1.11x |
| rcut (miss) vs rfind + views | 1.600 | 2.4 | 1.50x | 1.50-1.50x |
| split_next vs find loop | 6.0 | 6.7 | 1.12x | 1.10-1.12x |
| lines vs string_view loop | 6.1 | 7.3 | 1.20x | 1.18-1.20x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 3.8 | 4.7 | 1.24x | 1.24-1.24x |
| slice_trim vs string_view trim | 3.5 | 4.5 | 1.29x | 1.29-1.29x |
| trim_chars vs find_first/last_not_of | 3.5 | 4.5 | 1.29x | 1.29-1.29x |
| fields vs string_view loop | 6.7 | 8.9 | 1.33x | 1.33-1.33x |
| trim vs string_view trim | 3.5 | 4.7 | 1.34x | 1.34-1.34x |
| trim vs string_view trim [Str] | 3.5 | 4.7 | 1.34x | 1.34-1.34x |
| trim_right vs string_view trim | 2.2 | 3.1 | 1.41x | 1.41-1.41x |
| trim_right vs string_view trim [Str] | 2.2 | 3.1 | 1.41x | 1.41-1.41x |
| cut (hit) vs find + views | 1.700 | 2.7 | 1.59x | 1.59-1.59x |
| cut (miss) vs find + views | 1.600 | 2.4 | 1.50x | 1.50-1.50x |
| trim_left vs string_view trim | 1.900 | 2.9 | 1.53x | 1.53-1.53x |
| trim_left vs string_view trim [Str] | 1.900 | 2.9 | 1.53x | 1.53-1.53x |
| intern vs std::unordered_set | 15.6 | 24.9 | 1.60x | 1.60-1.62x |
| replace_all (shrink) vs find/append | 19.5 | 31.8 | 1.63x | 1.63-1.63x |
| count (same find loop on mystr) vs find loop | 11.2 | 19.2 | 1.71x | 1.71-1.73x |
| split_strs vs vector<string> | 15.0 | 25.9 | 1.73x | 1.72-1.73x |
| replace_all (grow) vs find/append | 15.6 | 31.9 | 2.04x | 2.01-2.04x |
| replace_first vs find/replace | 5.2 | 11.1 | 2.13x | 2.09-3.33x |
| trim_prefix (hit) vs compare | 0.500 | 1.300 | 2.60x | 2.60-2.60x |
| trim_prefix (miss) vs compare | 0.500 | 1.300 | 2.60x | 2.60-2.60x |
| trim_suffix (hit) vs compare | 0.500 | 1.400 | 2.80x | 2.80-2.80x |
| trim_suffix (miss) vs compare | 0.500 | 1.400 | 2.80x | 2.80-2.80x |
| split_strs intern vs unordered_set | 39.9 | 136.4 | 3.42x | 3.40-3.43x |
| count vs find loop | 5.2 | 19.2 | 3.69x | 3.69-3.71x |
| intern_slice vs unordered_set | 9.7 | 42.7 | 4.40x | 4.36-4.40x |
| join vs reserve+append | 1.600 | 7.7 | 4.81x | 4.69-4.88x |
