# C API vs std::string, clang-cl Debug

Date 2026-12-14 05:13. Windows, Debug build (unoptimised, with symbols), one core each.
Runs made 2026-12-14 04:56:42 to 2026-12-14 05:08:00. Library and harness commit 3c51833 (E:\code\steve). Median of 5 whole runs.
A loss is a row under 1x in all 5 runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 178,170.0 | 150,535.0 | **0.84x** | 0.81-0.92x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 182,215.0 | 152,765.0 | **0.84x** | 0.80-0.92x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 178,170.0 | 150,535.0 | **0.84x** | 0.81-0.92x |
| write file vs std::string | 2,239,950.0 | 2,295,300.0 | 1.02x | 0.94-1.10x |
| builder vs += | 76.7 | 95.3 | 1.24x | 1.15-1.43x |
| len vs size() (in cache) [Str] | 4.5 | 5.6 | 1.24x | 1.22-1.29x |
| builder (reserved) vs += (reserved) | 73.5 | 95.1 | 1.29x | 1.27-1.33x |
| len vs size() (in cache) | 4.3 | 5.6 | 1.30x | 1.30-1.35x |
| eq_cstr vs == const char* | 80.9 | 109.7 | 1.36x | 1.31-1.44x |
| find_any (hit) vs find_first_of | 19.0 | 145.0 | 7.63x | 6.83-7.71x |
| find_any (miss) vs find_first_of | 96.3 | 135.6 | 1.41x | 1.39-1.59x |
| find (hit) vs find [Str] | 29.3 | 122.7 | 4.19x | 4.07-4.88x |
| find (miss) vs find [Str] | 89.1 | 186.3 | 2.09x | 2.03-2.20x |
| rfind_any (hit) vs find_last_of [Str] | 60.3 | 139.8 | 2.32x | 2.19-2.51x |
| rfind_any (miss) vs find_last_of [Str] | 59.9 | 142.9 | 2.39x | 2.32-2.54x |
| find (hit) vs find | 20.1 | 129.5 | 6.44x | 5.07-6.46x |
| find (miss) vs find | 77.4 | 181.9 | 2.35x | 2.20-2.51x |
| find_from (hit) vs find(pos) | 24.7 | 148.6 | 6.02x | 5.04-6.88x |
| find_from (miss) vs find(pos) | 76.5 | 187.3 | 2.45x | 2.27-2.77x |
| contains (hit) vs contains | 18.7 | 126.2 | 6.75x | 6.41-7.40x |
| contains (miss) vs contains | 74.3 | 203.7 | 2.74x | 2.41-2.91x |
| rfind_any (hit) vs find_last_of | 51.2 | 141.4 | 2.76x | 2.63-2.86x |
| rfind_any (miss) vs find_last_of | 50.0 | 140.4 | 2.81x | 2.74-3.31x |
| find_not_any (hit) vs find_first_not_of | 13.6 | 137.4 | 10.10x | 9.74-11.67x |
| find_not_any (miss) vs find_first_not_of | 46.4 | 136.1 | 2.93x | 2.62-3.20x |
| rfind (hit) vs rfind | 51.8 | 178.3 | 3.44x | 2.85-3.96x |
| rfind (miss) vs rfind | 44.4 | 142.0 | 3.20x | 2.96-5.04x |
| rfind_not_any (hit) vs find_last_not_of | 39.8 | 141.6 | 3.56x | 3.47-3.85x |
| rfind_not_any (miss) vs find_last_not_of | 41.7 | 138.3 | 3.32x | 3.25-3.39x |
| sub vs string_view::substr [Str] | 22.2 | 79.9 | 3.60x | 3.57-3.74x |
| rfind_char (hit) vs rfind(char) | 38.5 | 142.1 | 3.69x | 3.60-4.75x |
| rfind_char (miss) vs rfind(char) | 36.5 | 140.9 | 3.86x | 3.63-3.90x |
| cmp (operator<) vs compare [Str] | 19.9 | 101.7 | 5.11x | 4.97-5.61x |
| slice_to_i64 vs from_chars | 17.5 | 97.6 | 5.58x | 5.09-5.73x |
| to_i64 vs from_chars [Str] | 17.0 | 97.9 | 5.76x | 5.75-6.05x |
| to_u64 vs from_chars [Str] | 16.7 | 97.3 | 5.83x | 5.44-5.95x |
| slice_to_u64 vs from_chars | 16.6 | 97.0 | 5.84x | 5.61-5.94x |
| sort (std::sort+cmp) vs std::sort | 368.7 | 2,317.3 | 6.29x | 6.08-6.57x |
| cmp vs compare [Str] | 15.9 | 102.4 | 6.44x | 6.19-6.58x |
| to_u64 vs from_chars | 14.6 | 96.4 | 6.60x | 5.72-6.70x |
| to_i64 vs from_chars | 15.5 | 107.0 | 6.90x | 6.34-7.60x |
| ends_with (hit) vs ends_with [Str] | 12.4 | 95.1 | 7.67x | 6.26-7.88x |
| ends_with (miss) vs ends_with [Str] | 12.5 | 100.2 | 8.02x | 6.69-8.34x |
| sort (qsort) vs std::sort | 310.1 | 2,458.1 | 7.93x | 7.25-8.41x |
| sub vs string_view::substr | 9.8 | 79.6 | 8.12x | 8.02-11.46x |
| eq vs == [Str] | 12.2 | 103.4 | 8.48x | 7.47-8.48x |
| new vs std::string [Str] | 105.6 | 897.7 | 8.50x | 8.01-9.02x |
| cmp_natural vs digit-run compare | 36.6 | 313.4 | 8.56x | 8.22-8.99x |
| hash vs std::hash [Str] | 135.0 | 1,169.9 | 8.67x | 8.36-9.97x |
| sort_desc vs std::sort greater | 277.7 | 2,466.2 | 8.88x | 8.22-9.84x |
| find_char (hit) vs find(char) | 11.6 | 127.2 | 10.97x | 9.58-11.70x |
| find_char (miss) vs find(char) | 15.8 | 141.5 | 8.96x | 7.99-10.61x |
| sort (mystr_sort) vs std::sort | 246.7 | 2,309.3 | 9.36x | 9.24-10.96x |
| push_str vs string() | 97.5 | 914.6 | 9.38x | 9.17-11.06x |
| starts_with (hit) vs starts_with | 9.7 | 93.4 | 9.63x | 8.04-10.03x |
| starts_with (miss) vs starts_with | 10.0 | 97.6 | 9.76x | 8.82-10.29x |
| new vs std::string | 92.2 | 902.2 | 9.79x | 9.47-10.68x |
| hash vs std::hash | 120.1 | 1,208.1 | 10.06x | 9.10-10.10x |
| cmp vs compare | 9.4 | 111.5 | 11.86x | 10.96-13.66x |
| to_u64 vs stoull [Str] | 17.1 | 203.8 | 11.92x | 11.81-12.06x |
| to_i64 vs stoll [Str] | 18.6 | 223.3 | 12.01x | 10.75-12.24x |
| ends_with (hit) vs ends_with | 7.3 | 95.3 | 13.05x | 12.81-14.89x |
| ends_with (miss) vs ends_with | 7.3 | 104.3 | 14.29x | 13.42-14.51x |
| to_i64 vs stoll | 15.4 | 211.0 | 13.70x | 13.64-18.99x |
| to_u64 vs stoull | 14.6 | 201.9 | 13.83x | 13.21-14.23x |
| eq vs == | 6.9 | 101.0 | 14.64x | 13.15-14.76x |
| to_double vs from_chars | 25.1 | 380.1 | 15.14x | 12.79-15.39x |
| slice_to_double vs from_chars | 24.2 | 394.8 | 16.31x | 11.14-16.75x |
| eq_nocase vs std::equal | 30.9 | 509.7 | 16.50x | 15.92-18.57x |
| sort_by (custom cmp) vs std::sort(cmp) | 976.5 | 16,725.0 | 17.13x | 15.43-19.08x |
| cmp_nocase vs lexicographical_compare | 35.5 | 665.8 | 18.75x | 17.81-21.25x |
| find_nocase (hit) vs std::search | 32.1 | 690.2 | 21.50x | 21.09-23.70x |
| find_nocase (miss) vs std::search | 165.3 | 3,540.9 | 21.42x | 21.00-22.12x |
| fmt vs snprintf | 52.4 | 1,242.9 | 23.72x | 23.26-25.71x |
| to_double vs stod | 25.4 | 622.4 | 24.50x | 19.96-25.08x |
| replace_char vs std::replace | 69.6 | 1,736.4 | 24.95x | 24.36-31.54x |
| from_i64 vs to_string | 37.9 | 1,028.2 | 27.13x | 26.61-29.47x |
| starts_with_nocase (hit) vs std::equal | 9.9 | 272.9 | 27.57x | 27.06-28.85x |
| starts_with_nocase (miss) vs std::equal | 9.6 | 277.8 | 28.94x | 27.78-30.72x |
| from_u32 vs to_string | 34.4 | 989.1 | 28.75x | 28.57-31.31x |
| ends_with_nocase (hit) vs std::equal | 10.7 | 403.5 | 37.71x | 35.71-40.69x |
| ends_with_nocase (miss) vs std::equal | 12.4 | 397.2 | 32.03x | 29.69-34.85x |
| from_i32 vs to_string | 30.0 | 1,030.6 | 34.35x | 32.90-38.75x |
| from_slice vs string(string_view) | 15.3 | 543.7 | 35.54x | 32.96-39.48x |
| reverse vs string(rbegin, rend) | 45.4 | 2,175.4 | 47.92x | 47.20-52.74x |
| fmt vs std::format | 52.4 | 2,571.7 | 49.08x | 47.55-70.37x |
| to_lower vs std::transform | 46.2 | 2,367.5 | 51.24x | 38.37-62.99x |
| to_upper vs std::transform | 47.7 | 2,499.2 | 52.39x | 47.58-62.12x |
| substr vs substr | 24.4 | 1,468.5 | 60.18x | 50.46-73.38x |

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 182,215.0 | 152,765.0 | **0.84x** | 0.80-0.92x |
| write file vs std::string | 2,257,010.0 | 2,291,345.0 | 1.02x | 1.01-1.12x |
| len vs size() (in cache) [Str] | 4.5 | 5.6 | 1.24x | 1.08-1.29x |
| len vs size() (in cache) | 4.4 | 5.6 | 1.27x | 1.20-1.33x |
| builder (reserved) vs += (reserved) | 22.5 | 36.2 | 1.61x | 1.58-1.65x |
| builder vs += | 22.5 | 37.5 | 1.67x | 1.59-1.69x |
| eq_cstr vs == const char* | 25.7 | 48.6 | 1.89x | 1.89-2.13x |
| find (hit) vs find [Str] | 31.3 | 61.1 | 1.95x | 1.61-1.95x |
| find (miss) vs find [Str] | 27.3 | 63.7 | 2.33x | 1.84-2.52x |
| find_from (hit) vs find(pos) | 26.9 | 57.6 | 2.14x | 2.00-2.45x |
| find_from (miss) vs find(pos) | 21.3 | 60.4 | 2.84x | 2.51-2.84x |
| cmp (operator<) vs compare [Str] | 17.5 | 44.3 | 2.53x | 2.47-2.81x |
| find_not_any (hit) vs find_first_not_of | 12.0 | 480.1 | 40.01x | 30.56-40.79x |
| find_not_any (miss) vs find_first_not_of | 26.0 | 71.9 | 2.77x | 2.50-2.96x |
| find (hit) vs find | 19.4 | 57.4 | 2.96x | 1.84-2.97x |
| find (miss) vs find | 15.9 | 60.7 | 3.82x | 2.87-3.82x |
| ends_with (hit) vs ends_with [Str] | 13.3 | 41.2 | 3.10x | 2.56-3.43x |
| ends_with (miss) vs ends_with [Str] | 11.9 | 40.1 | 3.37x | 3.12-3.37x |
| cmp vs compare [Str] | 13.9 | 44.1 | 3.17x | 3.17-3.28x |
| rfind_not_any (hit) vs find_last_not_of | 11.8 | 486.2 | 41.20x | 36.25-42.65x |
| rfind_not_any (miss) vs find_last_not_of | 27.0 | 85.7 | 3.17x | 2.68-3.58x |
| rfind (hit) vs rfind | 19.0 | 62.0 | 3.26x | 2.99-3.29x |
| rfind (miss) vs rfind | 16.5 | 67.4 | 4.08x | 3.95-5.89x |
| contains (hit) vs contains | 18.5 | 64.7 | 3.50x | 3.24-3.68x |
| contains (miss) vs contains | 15.1 | 66.5 | 4.40x | 3.58-4.40x |
| eq vs == [Str] | 12.2 | 43.5 | 3.57x | 3.57-3.58x |
| find_char (hit) vs find(char) | 12.2 | 45.2 | 3.70x | 3.69-3.84x |
| find_char (miss) vs find(char) | 10.8 | 50.4 | 4.67x | 4.06-4.73x |
| sub vs string_view::substr [Str] | 21.4 | 86.4 | 4.04x | 3.76-4.44x |
| rfind_char (hit) vs rfind(char) | 11.4 | 47.5 | 4.17x | 4.14-4.55x |
| rfind_char (miss) vs rfind(char) | 10.1 | 53.1 | 5.26x | 5.09-5.32x |
| starts_with (hit) vs starts_with | 8.7 | 36.4 | 4.18x | 3.88-4.18x |
| starts_with (miss) vs starts_with | 9.3 | 40.0 | 4.30x | 3.96-4.39x |
| slice_to_i64 vs from_chars | 17.6 | 98.2 | 5.58x | 5.46-6.20x |
| slice_to_u64 vs from_chars | 19.1 | 106.7 | 5.59x | 3.94-7.30x |
| to_u64 vs from_chars [Str] | 17.1 | 98.5 | 5.76x | 5.73-6.68x |
| to_i64 vs from_chars [Str] | 17.4 | 102.1 | 5.87x | 4.96-5.87x |
| to_i64 vs from_chars | 15.4 | 97.3 | 6.32x | 5.30-6.85x |
| ends_with (hit) vs ends_with | 5.8 | 38.1 | 6.57x | 4.22-7.60x |
| ends_with (miss) vs ends_with | 6.3 | 40.0 | 6.35x | 6.25-10.05x |
| cmp vs compare | 6.8 | 44.4 | 6.53x | 6.47-7.23x |
| cmp_natural vs digit-run compare | 37.2 | 247.4 | 6.65x | 5.88-7.36x |
| to_u64 vs from_chars | 15.2 | 101.4 | 6.67x | 6.39-8.09x |
| sort (std::sort+cmp) vs std::sort | 249.2 | 1,889.7 | 7.58x | 7.43-7.86x |
| eq vs == | 5.3 | 43.5 | 8.21x | 7.95-8.29x |
| shakespeare split to views (space) vs string_view find loop | 24,695,700.0 | 224,784,400.0 | 9.10x | 7.86-9.22x |
| sort (qsort) vs std::sort | 205.5 | 1,935.8 | 9.42x | 8.99-9.76x |
| sub vs string_view::substr | 8.9 | 88.9 | 9.99x | 8.98-10.88x |
| to_i64 vs stoll [Str] | 18.7 | 228.6 | 12.22x | 11.20-12.86x |
| to_u64 vs stoull [Str] | 17.1 | 216.7 | 12.67x | 11.60-13.99x |
| hash vs std::hash [Str] | 41.1 | 540.3 | 13.15x | 12.39-14.04x |
| sort_desc vs std::sort greater | 153.0 | 2,012.4 | 13.15x | 12.86-14.25x |
| new vs std::string [Str] | 39.5 | 545.5 | 13.81x | 12.51-13.91x |
| to_i64 vs stoll | 15.5 | 221.9 | 14.32x | 13.86-15.05x |
| to_u64 vs stoull | 14.5 | 212.6 | 14.66x | 13.86-16.48x |
| to_double vs from_chars | 25.2 | 390.1 | 15.48x | 12.10-15.48x |
| eq_nocase vs std::equal | 28.1 | 444.7 | 15.83x | 15.17-18.38x |
| push_str vs string() | 33.2 | 532.1 | 16.03x | 15.27-17.45x |
| sort (mystr_sort) vs std::sort | 118.5 | 1,904.5 | 16.07x | 15.32-17.70x |
| slice_to_double vs from_chars | 24.3 | 395.6 | 16.28x | 14.45-16.87x |
| hash vs std::hash | 31.5 | 538.2 | 17.09x | 16.21-17.11x |
| new vs std::string | 30.3 | 525.8 | 17.35x | 16.35-19.79x |
| cmp_nocase vs lexicographical_compare | 33.1 | 590.4 | 17.84x | 17.79-22.49x |
| find_nocase (hit) vs std::search | 22.1 | 678.9 | 30.72x | 27.04-31.82x |
| find_nocase (miss) vs std::search | 30.5 | 602.9 | 19.77x | 18.61-20.72x |
| shakespeare load+split (space) vs std::string [Str] | 45,565,300.0 | 952,119,000.0 | 20.90x | 19.63-21.05x |
| shakespeare load+split (space) vs std::string | 46,810,300.0 | 984,255,200.0 | 21.03x | 19.60-21.67x |
| shakespeare split only (space) vs find loop | 44,614,600.0 | 947,602,800.0 | 21.24x | 19.53-21.70x |
| shakespeare split only interned vs unordered_set | 81,177,100.0 | 1,760,077,900.0 | 21.68x | 19.31-24.29x |
| rfind_any (hit) vs find_last_of [Str] | 22.9 | 498.0 | 21.75x | 21.26-22.11x |
| rfind_any (miss) vs find_last_of [Str] | 22.8 | 519.7 | 22.79x | 21.69-23.73x |
| fmt vs snprintf | 52.8 | 1,195.5 | 22.64x | 22.59-24.75x |
| shakespeare load+split interned vs unordered_set | 83,135,700.0 | 1,896,807,400.0 | 22.82x | 18.79-23.70x |
| starts_with_nocase (hit) vs std::equal | 10.0 | 238.0 | 23.80x | 21.06-23.97x |
| starts_with_nocase (miss) vs std::equal | 8.8 | 213.7 | 24.28x | 21.94-26.01x |
| to_double vs stod | 25.4 | 609.0 | 23.98x | 18.18-29.56x |
| find_any (hit) vs find_first_of | 18.2 | 489.4 | 26.89x | 26.03-29.02x |
| find_any (miss) vs find_first_of | 18.2 | 526.0 | 28.90x | 27.88-30.66x |
| from_i64 vs to_string | 37.9 | 1,024.6 | 27.03x | 26.25-29.78x |
| from_u32 vs to_string | 34.5 | 998.9 | 28.95x | 27.98-32.74x |
| ends_with_nocase (hit) vs std::equal | 10.2 | 373.9 | 36.66x | 27.75-37.77x |
| ends_with_nocase (miss) vs std::equal | 11.0 | 320.8 | 29.16x | 27.66-34.61x |
| from_i32 vs to_string | 30.4 | 995.1 | 32.73x | 31.71-37.28x |
| sort_by (custom cmp) vs std::sort(cmp) | 326.8 | 11,057.1 | 33.83x | 31.50-35.33x |
| from_slice vs string(string_view) | 15.3 | 547.6 | 35.79x | 34.43-47.87x |
| rfind_any (hit) vs find_last_of | 13.8 | 501.2 | 36.45x | 27.06-37.29x |
| rfind_any (miss) vs find_last_of | 12.8 | 516.4 | 40.18x | 28.17-42.35x |
| fmt vs std::format | 52.5 | 2,534.1 | 48.27x | 48.03-53.76x |
| replace_char vs std::replace | 23.8 | 1,252.0 | 52.61x | 50.78-70.41x |
| substr vs substr | 17.3 | 1,073.7 | 62.06x | 53.17-67.90x |
| to_lower vs std::transform | 21.9 | 1,459.7 | 66.65x | 63.04-87.74x |
| reverse vs string(rbegin, rend) | 21.8 | 1,453.1 | 66.66x | 64.53-72.89x |
| to_upper vs std::transform | 22.2 | 1,500.3 | 67.58x | 65.38-95.46x |

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| count (same find loop on mystr) vs find loop | 1,464.4 | 2,988.2 | 2.04x | 1.97-2.06x |
| split_next vs find loop | 276.1 | 827.6 | 3.00x | 2.88-3.18x |
| rcut (hit) vs rfind + views | 47.4 | 187.6 | 3.96x | 3.94-4.44x |
| rcut (miss) vs rfind + views | 45.7 | 158.1 | 3.46x | 3.26-3.70x |
| intern vs std::unordered_set | 243.1 | 1,263.1 | 5.20x | 4.96-5.41x |
| cut (hit) vs find + views | 24.0 | 171.6 | 7.15x | 7.02-7.42x |
| cut (miss) vs find + views | 25.2 | 138.9 | 5.51x | 5.44-6.23x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 45.6 | 307.0 | 6.73x | 5.74-8.59x |
| lines vs string_view loop | 187.1 | 1,691.0 | 9.04x | 8.77-13.18x |
| trim_left vs string_view trim [Str] | 22.2 | 205.9 | 9.27x | 8.86-9.44x |
| trim_right vs string_view trim [Str] | 24.0 | 223.8 | 9.33x | 8.27-9.49x |
| trim vs string_view trim [Str] | 29.5 | 320.1 | 10.85x | 10.29-11.20x |
| replace_all (shrink) vs find/append | 489.1 | 5,504.4 | 11.25x | 10.82-12.41x |
| fields vs string_view loop | 147.4 | 1,855.8 | 12.59x | 12.46-13.99x |
| trim_right vs string_view trim | 17.0 | 227.8 | 13.40x | 11.98-13.56x |
| trim_left vs string_view trim | 16.0 | 216.2 | 13.51x | 12.34-13.51x |
| trim_prefix (hit) vs compare | 12.1 | 175.2 | 14.48x | 14.34-15.34x |
| trim_prefix (miss) vs compare | 13.1 | 177.0 | 13.51x | 11.72-15.73x |
| trim_suffix (hit) vs compare | 11.8 | 178.8 | 15.15x | 14.20-17.97x |
| trim_suffix (miss) vs compare | 12.8 | 173.6 | 13.56x | 12.62-14.17x |
| trim vs string_view trim | 22.0 | 300.7 | 13.67x | 11.33-14.55x |
| slice_trim vs string_view trim | 21.9 | 302.1 | 13.79x | 13.09-14.66x |
| split vs string_view split | 121.2 | 1,798.7 | 14.84x | 14.78-17.27x |
| trim_chars vs find_first/last_not_of | 19.4 | 316.9 | 16.34x | 14.61-21.06x |
| join vs reserve+append | 20.2 | 347.5 | 17.20x | 15.10-17.82x |
| split_strs intern vs unordered_set | 810.2 | 19,767.5 | 24.40x | 23.78-25.28x |
| replace_all (grow) vs find/append | 75.4 | 1,864.1 | 24.72x | 24.25-30.55x |
| split_strs vs vector<string> | 367.1 | 11,677.6 | 31.81x | 30.59-32.97x |
| intern_slice vs unordered_set | 37.1 | 1,308.6 | 35.27x | 29.01-38.57x |
| replace_first vs find/replace | 40.2 | 1,578.0 | 39.25x | 38.43-55.07x |
| count vs find loop | 67.0 | 3,049.3 | 45.51x | 41.86-53.97x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| count (same find loop on mystr) vs find loop | 94.9 | 137.8 | 1.45x | 1.33-1.50x |
| split_next vs find loop | 56.1 | 87.4 | 1.56x | 1.38-1.56x |
| cut (hit) vs find + views | 23.1 | 80.7 | 3.49x | 3.49-3.84x |
| cut (miss) vs find + views | 22.7 | 60.3 | 2.66x | 2.61-2.91x |
| rcut (hit) vs rfind + views | 24.5 | 86.6 | 3.53x | 3.16-3.68x |
| rcut (miss) vs rfind + views | 23.7 | 64.8 | 2.73x | 2.65-2.85x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 43.8 | 200.9 | 4.59x | 4.23-4.73x |
| split vs string_view split | 48.1 | 260.7 | 5.42x | 5.29-5.97x |
| lines vs string_view loop | 36.1 | 197.3 | 5.47x | 5.35-5.65x |
| trim_right vs string_view trim [Str] | 22.5 | 133.4 | 5.93x | 5.82-5.95x |
| intern vs std::unordered_set | 94.9 | 618.8 | 6.52x | 6.10-8.25x |
| trim_left vs string_view trim [Str] | 22.1 | 147.3 | 6.67x | 6.48-6.78x |
| trim vs string_view trim [Str] | 28.4 | 206.5 | 7.27x | 7.07-8.02x |
| fields vs string_view loop | 32.5 | 261.9 | 8.06x | 7.24-8.06x |
| trim_prefix (hit) vs compare | 12.2 | 125.4 | 10.28x | 8.78-10.43x |
| trim_prefix (miss) vs compare | 12.2 | 110.1 | 9.02x | 8.73-9.55x |
| trim vs string_view trim | 21.9 | 212.6 | 9.71x | 9.29-12.01x |
| trim_left vs string_view trim | 14.6 | 144.5 | 9.90x | 9.54-11.13x |
| trim_right vs string_view trim | 16.2 | 164.8 | 10.17x | 8.47-12.69x |
| slice_trim vs string_view trim | 22.0 | 224.8 | 10.22x | 9.32-13.69x |
| trim_suffix (hit) vs compare | 11.8 | 130.6 | 11.07x | 9.20-11.48x |
| trim_suffix (miss) vs compare | 13.3 | 136.4 | 10.26x | 8.19-10.27x |
| count vs find loop | 12.2 | 152.2 | 12.48x | 8.30-13.02x |
| split_strs intern vs unordered_set | 172.8 | 3,551.7 | 20.55x | 19.32-23.53x |
| split_strs vs vector<string> | 79.1 | 1,838.6 | 23.24x | 21.35-24.77x |
| replace_all (grow) vs find/append | 48.3 | 1,255.5 | 25.99x | 24.75-30.25x |
| replace_all (shrink) vs find/append | 40.5 | 1,188.2 | 29.34x | 27.95-32.57x |
| join vs reserve+append | 8.9 | 271.3 | 30.48x | 27.10-38.88x |
| intern_slice vs unordered_set | 36.6 | 1,155.6 | 31.57x | 28.09-36.64x |
| replace_first vs find/replace | 29.6 | 1,232.7 | 41.65x | 38.67-42.58x |
| trim_chars vs find_first/last_not_of | 18.7 | 1,024.2 | 54.77x | 48.69-59.05x |
