# C API vs std::string, MSVC Debug

Date 2026-12-14 05:13. Windows, Debug build (unoptimised, with symbols), one core each.
Runs made 2026-12-14 04:58:14 to 2026-12-14 05:13:44. Library and harness commit 3c51833 (E:\code\steve). Median of 5 whole runs.
A loss is a row under 1x in all 5 runs: those are in bold and listed first.
A row under 1x whose range reaches 1x is within noise, is not a loss, and carries a dagger (†).

## Losses, 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 212,520.0 | 160,485.0 | **0.76x** | 0.76-0.83x |
| find_any (miss) vs find_first_of | 201.6 | 165.0 | **0.82x** | 0.78-0.83x |
| find_not_any (miss) vs find_first_not_of | 192.2 | 166.6 | **0.87x** | 0.80-0.91x |
| rfind_char (miss) vs rfind(char) | 158.3 | 139.1 | **0.88x** | 0.87-0.91x |

## Losses, 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 81.3 | 48.2 | **0.59x** | 0.52-0.60x |
| ends_with (miss) vs ends_with [Str] | 81.3 | 48.8 | **0.60x** | 0.55-0.67x |
| ends_with (hit) vs ends_with | 71.3 | 47.9 | **0.67x** | 0.67-0.75x |
| ends_with (miss) vs ends_with | 71.9 | 48.9 | **0.68x** | 0.67-0.77x |
| find_not_any (miss) vs find_first_not_of | 134.4 | 105.1 | **0.78x** | 0.75-0.94x |
| read file vs std::string | 182,230.0 | 151,070.0 | **0.83x** | 0.82-0.96x |

## 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| read file vs std::string | 212,520.0 | 160,485.0 | **0.76x** | 0.76-0.83x |
| find_any (hit) vs find_first_of | 81.8 | 167.3 | 2.05x | 2.04-2.26x |
| find_any (miss) vs find_first_of | 201.6 | 165.0 | **0.82x** | 0.78-0.83x |
| find_not_any (hit) vs find_first_not_of | 60.3 | 164.6 | 2.73x | 2.73-2.79x |
| find_not_any (miss) vs find_first_not_of | 192.2 | 166.6 | **0.87x** | 0.80-0.91x |
| rfind_char (hit) vs rfind(char) | 154.3 | 143.8 | 0.93x † | 0.90-1.01x |
| rfind_char (miss) vs rfind(char) | 158.3 | 139.1 | **0.88x** | 0.87-0.91x |
| rfind (hit) vs rfind | 165.8 | 148.9 | 0.90x † | 0.89-1.27x |
| rfind (miss) vs rfind | 158.8 | 150.3 | 0.95x † | 0.92-1.03x |
| write file vs std::string | 2,616,145.0 | 2,349,780.0 | 0.90x † | 0.87-1.03x |
| find (hit) vs find [Str] | 47.2 | 151.5 | 3.21x | 2.57-3.33x |
| find (miss) vs find [Str] | 167.9 | 171.6 | 1.02x | 0.98-1.20x |
| rfind_not_any (hit) vs find_last_not_of | 118.3 | 172.5 | 1.46x | 1.46-1.94x |
| rfind_not_any (miss) vs find_last_not_of | 167.4 | 176.4 | 1.05x | 1.02-1.33x |
| find_from (hit) vs find(pos) | 47.1 | 141.6 | 3.01x | 2.97-3.56x |
| find_from (miss) vs find(pos) | 164.7 | 179.2 | 1.09x | 1.05-1.20x |
| builder (reserved) vs += (reserved) | 92.9 | 105.2 | 1.13x | 1.11-1.24x |
| find (hit) vs find | 38.4 | 125.7 | 3.27x | 3.27-4.69x |
| find (miss) vs find | 156.7 | 177.1 | 1.13x | 0.97-1.18x |
| builder vs += | 92.1 | 110.5 | 1.20x | 0.87-1.23x |
| contains (hit) vs contains | 38.7 | 127.8 | 3.30x | 3.15-3.36x |
| contains (miss) vs contains | 156.9 | 190.7 | 1.22x | 1.18-1.26x |
| eq_cstr vs == const char* | 87.8 | 110.5 | 1.26x | 1.26-1.69x |
| rfind_any (hit) vs find_last_of [Str] | 128.7 | 171.1 | 1.33x | 1.28-1.56x |
| rfind_any (miss) vs find_last_of [Str] | 130.0 | 166.6 | 1.28x | 1.08-1.56x |
| ends_with (hit) vs ends_with [Str] | 80.0 | 104.7 | 1.31x | 1.29-1.48x |
| ends_with (miss) vs ends_with [Str] | 81.5 | 108.0 | 1.33x | 1.27-1.35x |
| len vs size() (in cache) [Str] | 4.9 | 6.5 | 1.33x | 1.30-1.36x |
| sub vs string_view::substr [Str] | 77.1 | 108.0 | 1.40x | 1.29-1.48x |
| len vs size() (in cache) | 4.5 | 6.5 | 1.44x | 1.44-1.71x |
| rfind_any (hit) vs find_last_of | 118.4 | 174.1 | 1.47x | 1.23-1.64x |
| rfind_any (miss) vs find_last_of | 117.1 | 173.8 | 1.48x | 1.33-1.57x |
| ends_with (hit) vs ends_with | 71.4 | 108.9 | 1.53x | 1.36-1.86x |
| ends_with (miss) vs ends_with | 70.3 | 103.8 | 1.48x | 1.31-1.50x |
| sub vs string_view::substr | 58.4 | 107.8 | 1.85x | 1.83-2.40x |
| to_i64 vs from_chars [Str] | 55.8 | 129.0 | 2.31x | 2.28-2.42x |
| slice_to_i64 vs from_chars | 55.7 | 130.0 | 2.33x | 2.33-2.75x |
| to_i64 vs from_chars | 53.7 | 128.7 | 2.40x | 2.40-2.65x |
| slice_to_u64 vs from_chars | 51.1 | 132.3 | 2.59x | 2.59-2.76x |
| to_u64 vs from_chars [Str] | 49.5 | 131.3 | 2.65x | 2.64-2.80x |
| to_u64 vs from_chars | 46.6 | 128.5 | 2.76x | 2.68-2.78x |
| find_char (hit) vs find(char) | 30.3 | 122.5 | 4.04x | 3.97-4.05x |
| find_char (miss) vs find(char) | 46.8 | 129.5 | 2.77x | 2.68-3.42x |
| find_nocase (hit) vs std::search | 41.7 | 860.0 | 20.62x | 19.61-21.85x |
| find_nocase (miss) vs std::search | 791.6 | 2,304.1 | 2.91x | 2.88-3.05x |
| to_i64 vs stoll [Str] | 57.8 | 228.2 | 3.95x | 3.45-4.11x |
| to_u64 vs stoull [Str] | 53.0 | 213.8 | 4.03x | 3.87-4.09x |
| to_i64 vs stoll | 53.7 | 220.8 | 4.11x | 4.00-4.15x |
| cmp (operator<) vs compare [Str] | 24.7 | 103.1 | 4.17x | 3.92-4.94x |
| hash vs std::hash [Str] | 337.4 | 1,432.8 | 4.25x | 4.01-4.91x |
| to_u64 vs stoull | 47.6 | 212.8 | 4.47x | 3.67-4.53x |
| cmp vs compare [Str] | 22.7 | 104.1 | 4.59x | 3.78-4.59x |
| hash vs std::hash | 325.9 | 1,503.6 | 4.61x | 4.16-5.38x |
| eq vs == [Str] | 21.9 | 104.7 | 4.78x | 4.72-5.06x |
| cmp_natural vs digit-run compare | 64.2 | 347.5 | 5.41x | 4.92-5.74x |
| cmp vs compare | 17.4 | 103.8 | 5.97x | 5.74-6.10x |
| sort (std::sort+cmp) vs std::sort | 477.8 | 2,899.8 | 6.07x | 5.81-6.95x |
| sort (qsort) vs std::sort | 449.4 | 2,865.5 | 6.38x | 6.38-7.51x |
| eq vs == | 15.9 | 102.6 | 6.45x | 6.17-7.50x |
| sort_desc vs std::sort greater | 444.0 | 2,983.5 | 6.72x | 6.54-9.07x |
| sort (mystr_sort) vs std::sort | 373.4 | 2,944.8 | 7.89x | 7.39-8.59x |
| starts_with (hit) vs starts_with | 11.5 | 101.2 | 8.80x | 7.71-9.84x |
| starts_with (miss) vs starts_with | 11.8 | 97.0 | 8.22x | 7.70-8.95x |
| sort_by (custom cmp) vs std::sort(cmp) | 1,662.1 | 14,672.4 | 8.83x | 8.26-9.45x |
| new vs std::string [Str] | 127.2 | 1,184.3 | 9.31x | 8.68-10.08x |
| new vs std::string | 113.9 | 1,175.2 | 10.32x | 9.88-11.74x |
| to_double vs stod | 54.3 | 585.9 | 10.79x | 10.79-11.20x |
| fmt vs snprintf | 170.9 | 1,864.2 | 10.91x | 10.58-12.20x |
| from_i64 vs to_string | 144.6 | 1,608.8 | 11.13x | 10.76-12.93x |
| push_str vs string() | 112.0 | 1,262.3 | 11.27x | 10.50-11.53x |
| slice_to_double vs from_chars | 66.0 | 811.2 | 12.29x | 10.13-12.90x |
| to_lower vs std::transform | 232.2 | 3,047.8 | 13.13x | 13.04-19.80x |
| to_double vs from_chars | 53.4 | 708.5 | 13.27x | 12.62-14.07x |
| to_upper vs std::transform | 228.3 | 3,054.1 | 13.38x | 12.54-18.56x |
| cmp_nocase vs lexicographical_compare | 49.1 | 660.2 | 13.45x | 13.23-15.42x |
| from_u32 vs to_string | 106.8 | 1,565.0 | 14.65x | 14.65-18.68x |
| replace_char vs std::replace | 188.8 | 2,791.9 | 14.79x | 13.13-17.54x |
| eq_nocase vs std::equal | 37.5 | 564.4 | 15.05x | 14.90-19.21x |
| from_i32 vs to_string | 99.2 | 1,578.2 | 15.91x | 15.49-18.12x |
| reverse vs string(rbegin, rend) | 178.4 | 3,069.8 | 17.21x | 15.93-22.72x |
| starts_with_nocase (hit) vs std::equal | 18.0 | 316.9 | 17.61x | 16.73-18.54x |
| starts_with_nocase (miss) vs std::equal | 16.0 | 306.7 | 19.17x | 18.70-19.65x |
| from_slice vs string(string_view) | 40.7 | 809.3 | 19.88x | 18.03-31.55x |
| ends_with_nocase (hit) vs std::equal | 22.0 | 465.9 | 21.18x | 20.33-22.39x |
| ends_with_nocase (miss) vs std::equal | 21.4 | 451.0 | 21.07x | 18.97-21.50x |
| fmt vs std::format | 172.9 | 4,883.1 | 28.24x | 27.62-31.64x |
| substr vs substr | 48.1 | 2,160.8 | 44.92x | 37.45-46.59x |
**†** a loss within noise: the median is under 1x but some run reached it.

## 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 81.3 | 48.2 | **0.59x** | 0.52-0.60x |
| ends_with (miss) vs ends_with [Str] | 81.3 | 48.8 | **0.60x** | 0.55-0.67x |
| ends_with (hit) vs ends_with | 71.3 | 47.9 | **0.67x** | 0.67-0.75x |
| ends_with (miss) vs ends_with | 71.9 | 48.9 | **0.68x** | 0.67-0.77x |
| find_not_any (hit) vs find_first_not_of | 60.1 | 80.2 | 1.33x | 1.09-1.35x |
| find_not_any (miss) vs find_first_not_of | 134.4 | 105.1 | **0.78x** | 0.75-0.94x |
| read file vs std::string | 182,230.0 | 151,070.0 | **0.83x** | 0.82-0.96x |
| rfind_not_any (hit) vs find_last_not_of | 66.2 | 87.4 | 1.32x | 1.31-1.35x |
| rfind_not_any (miss) vs find_last_not_of | 118.5 | 103.8 | 0.88x † | 0.84-1.19x |
| write file vs std::string | 2,244,625.0 | 2,276,430.0 | 1.01x | 0.87-1.02x |
| find_any (hit) vs find_first_of | 81.2 | 95.4 | 1.17x | 1.12-1.19x |
| find_any (miss) vs find_first_of | 87.8 | 102.4 | 1.17x | 1.16-1.20x |
| rfind_any (hit) vs find_last_of [Str] | 78.4 | 92.2 | 1.18x | 1.14-1.32x |
| rfind_any (miss) vs find_last_of [Str] | 79.7 | 107.9 | 1.35x | 1.21-1.40x |
| find_from (hit) vs find(pos) | 50.2 | 60.7 | 1.21x | 1.17-1.37x |
| find_from (miss) vs find(pos) | 51.2 | 64.0 | 1.25x | 1.24-2.05x |
| rfind_any (hit) vs find_last_of | 69.5 | 89.3 | 1.28x | 1.18-1.44x |
| rfind_any (miss) vs find_last_of | 68.7 | 106.8 | 1.56x | 1.51-2.04x |
| find (hit) vs find [Str] | 47.5 | 61.3 | 1.29x | 1.22-1.32x |
| find (miss) vs find [Str] | 50.2 | 66.4 | 1.32x | 1.17-1.70x |
| len vs size() (in cache) [Str] | 4.9 | 6.5 | 1.33x | 1.20-1.40x |
| rfind_char (hit) vs rfind(char) | 30.3 | 49.3 | 1.63x | 1.57-1.64x |
| rfind_char (miss) vs rfind(char) | 41.2 | 54.8 | 1.33x | 1.23-1.33x |
| rfind (hit) vs rfind | 43.6 | 60.7 | 1.39x | 1.33-1.40x |
| rfind (miss) vs rfind | 44.6 | 61.1 | 1.37x | 1.29-1.39x |
| sub vs string_view::substr [Str] | 75.5 | 105.0 | 1.39x | 1.36-1.60x |
| len vs size() (in cache) | 4.5 | 6.5 | 1.44x | 1.25-1.44x |
| builder vs += | 27.7 | 40.4 | 1.46x | 1.37-1.48x |
| builder (reserved) vs += (reserved) | 27.9 | 42.2 | 1.51x | 1.48-1.72x |
| find_char (hit) vs find(char) | 29.7 | 45.4 | 1.53x | 1.50-1.55x |
| find_char (miss) vs find(char) | 33.4 | 50.6 | 1.51x | 1.50-1.53x |
| eq_cstr vs == const char* | 31.8 | 51.6 | 1.62x | 1.60-2.15x |
| find (hit) vs find | 38.1 | 62.3 | 1.64x | 1.58-1.64x |
| find (miss) vs find | 39.2 | 65.8 | 1.68x | 1.61-1.70x |
| contains (hit) vs contains | 39.3 | 64.9 | 1.65x | 1.60-1.81x |
| contains (miss) vs contains | 39.3 | 68.7 | 1.75x | 1.74-1.95x |
| sub vs string_view::substr | 56.5 | 105.1 | 1.86x | 1.83-2.59x |
| cmp (operator<) vs compare [Str] | 23.4 | 46.4 | 1.98x | 1.96-2.02x |
| cmp vs compare [Str] | 21.5 | 46.3 | 2.15x | 2.10-2.19x |
| eq vs == [Str] | 20.7 | 45.6 | 2.20x | 2.15-2.23x |
| to_i64 vs from_chars [Str] | 56.2 | 128.9 | 2.29x | 2.29-2.41x |
| slice_to_i64 vs from_chars | 55.5 | 128.9 | 2.32x | 1.87-2.36x |
| to_i64 vs from_chars | 53.7 | 128.9 | 2.40x | 2.39-2.54x |
| to_u64 vs from_chars [Str] | 50.1 | 131.4 | 2.62x | 2.58-2.73x |
| slice_to_u64 vs from_chars | 49.7 | 132.7 | 2.67x | 1.99-2.67x |
| to_u64 vs from_chars | 47.8 | 131.5 | 2.75x | 2.74-2.88x |
| cmp vs compare | 16.0 | 46.4 | 2.90x | 2.85-2.91x |
| eq vs == | 14.8 | 45.8 | 3.09x | 3.00-3.11x |
| shakespeare split to views (space) vs string_view find loop | 62,083,800.0 | 194,533,400.0 | 3.13x | 3.06-4.84x |
| to_i64 vs stoll [Str] | 58.7 | 219.3 | 3.74x | 3.74-3.98x |
| cmp_natural vs digit-run compare | 67.1 | 254.2 | 3.79x | 3.71-3.86x |
| to_i64 vs stoll | 53.7 | 223.3 | 4.16x | 3.88-5.96x |
| to_u64 vs stoull [Str] | 52.0 | 216.1 | 4.16x | 3.12-4.31x |
| starts_with (hit) vs starts_with | 10.8 | 47.3 | 4.38x | 4.23-4.85x |
| starts_with (miss) vs starts_with | 11.1 | 46.8 | 4.22x | 4.01-4.22x |
| to_u64 vs stoull | 49.9 | 217.1 | 4.35x | 4.26-4.56x |
| sort (std::sort+cmp) vs std::sort | 417.2 | 2,895.5 | 6.94x | 6.60-8.71x |
| hash vs std::hash [Str] | 99.9 | 758.0 | 7.59x | 7.06-8.53x |
| sort (qsort) vs std::sort | 378.8 | 2,965.6 | 7.83x | 7.10-8.90x |
| sort_desc vs std::sort greater | 374.5 | 2,951.8 | 7.88x | 7.57-10.17x |
| hash vs std::hash | 90.2 | 775.5 | 8.60x | 7.95-8.84x |
| sort (mystr_sort) vs std::sort | 316.5 | 2,946.9 | 9.31x | 8.71-9.31x |
| slice_to_double vs from_chars | 65.5 | 667.6 | 10.19x | 10.19-10.58x |
| to_double vs stod | 54.6 | 593.4 | 10.87x | 10.60-10.96x |
| from_i64 vs to_string | 146.8 | 1,606.9 | 10.95x | 10.57-11.01x |
| fmt vs snprintf | 172.4 | 1,905.8 | 11.05x | 10.35-11.27x |
| shakespeare load+split (space) vs std::string [Str] | 92,949,900.0 | 1,197,700,100.0 | 12.89x | 12.08-14.99x |
| to_double vs from_chars | 51.8 | 672.2 | 12.98x | 12.17-14.74x |
| shakespeare load+split (space) vs std::string | 92,303,400.0 | 1,203,664,000.0 | 13.04x | 12.23-13.92x |
| cmp_nocase vs lexicographical_compare | 46.5 | 607.0 | 13.05x | 12.59-13.69x |
| shakespeare split only (space) vs find loop | 92,912,500.0 | 1,233,275,100.0 | 13.27x | 12.14-13.81x |
| new vs std::string [Str] | 56.5 | 759.6 | 13.44x | 12.42-16.80x |
| find_nocase (hit) vs std::search | 39.9 | 777.4 | 19.48x | 17.80-22.35x |
| find_nocase (miss) vs std::search | 51.8 | 704.9 | 13.61x | 12.33-13.63x |
| shakespeare split only interned vs unordered_set | 185,495,800.0 | 2,573,751,700.0 | 13.87x | 13.83-15.48x |
| shakespeare load+split interned vs unordered_set | 185,993,000.0 | 2,594,910,300.0 | 13.95x | 13.70-15.15x |
| eq_nocase vs std::equal | 34.9 | 487.3 | 13.96x | 13.59-14.90x |
| starts_with_nocase (hit) vs std::equal | 16.7 | 247.0 | 14.79x | 11.15-14.79x |
| starts_with_nocase (miss) vs std::equal | 15.3 | 248.2 | 16.22x | 14.78-17.55x |
| from_u32 vs to_string | 106.7 | 1,637.3 | 15.34x | 14.39-16.25x |
| new vs std::string | 45.4 | 766.2 | 16.88x | 15.16-19.42x |
| from_i32 vs to_string | 99.5 | 1,691.9 | 17.00x | 15.63-17.12x |
| push_str vs string() | 45.0 | 805.5 | 17.90x | 17.68-22.26x |
| ends_with_nocase (hit) vs std::equal | 21.5 | 392.5 | 18.26x | 17.56-19.10x |
| ends_with_nocase (miss) vs std::equal | 20.5 | 371.4 | 18.12x | 16.85-18.89x |
| from_slice vs string(string_view) | 40.7 | 781.7 | 19.21x | 18.22-21.34x |
| sort_by (custom cmp) vs std::sort(cmp) | 565.2 | 12,706.2 | 22.48x | 20.98-26.43x |
| fmt vs std::format | 181.6 | 5,580.1 | 30.73x | 27.00-31.30x |
| replace_char vs std::replace | 57.1 | 1,868.0 | 32.71x | 29.93-50.10x |
| substr vs substr | 41.4 | 1,415.1 | 34.18x | 33.20-48.48x |
| to_upper vs std::transform | 60.6 | 2,129.2 | 35.14x | 33.95-48.96x |
| to_lower vs std::transform | 62.0 | 2,202.9 | 35.53x | 34.63-50.91x |
| reverse vs string(rbegin, rend) | 52.8 | 2,059.0 | 39.00x | 37.27-40.59x |
**†** a loss within noise: the median is under 1x but some run reached it.

## Operations std::string has no single call for

The std side is the loop a caller would write (a find loop, a string_view trim, a split loop).

### Losses

None.

### 64-byte pieces

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| rcut (hit) vs rfind + views | 204.2 | 252.4 | 1.24x | 1.16-1.62x |
| rcut (miss) vs rfind + views | 201.4 | 203.5 | 1.01x | 0.87-1.01x |
| count (same find loop on mystr) vs find loop | 2,904.3 | 3,404.3 | 1.17x | 1.16-1.22x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 263.3 | 443.9 | 1.69x | 1.69-2.40x |
| intern vs std::unordered_set | 696.3 | 1,364.7 | 1.96x | 1.88-2.10x |
| cut (hit) vs find + views | 84.7 | 215.0 | 2.54x | 2.35-2.85x |
| cut (miss) vs find + views | 97.4 | 193.5 | 1.99x | 1.97-2.53x |
| trim_chars vs find_first/last_not_of | 189.3 | 402.7 | 2.13x | 2.12-2.20x |
| split_next vs find loop | 343.3 | 848.7 | 2.47x | 2.14-2.54x |
| trim_left vs string_view trim [Str] | 98.4 | 280.2 | 2.85x | 2.85-3.22x |
| lines vs string_view loop | 718.2 | 2,180.2 | 3.04x | 2.87-3.37x |
| trim_left vs string_view trim | 84.8 | 277.8 | 3.28x | 3.27-3.74x |
| trim_right vs string_view trim [Str] | 101.0 | 353.6 | 3.50x | 2.96-3.73x |
| trim vs string_view trim [Str] | 109.3 | 416.2 | 3.81x | 3.69-6.24x |
| trim_right vs string_view trim | 85.7 | 335.0 | 3.91x | 3.46-4.05x |
| slice_trim vs string_view trim | 96.0 | 411.0 | 4.28x | 4.11-5.01x |
| trim_prefix (hit) vs compare | 51.5 | 285.1 | 5.54x | 5.25-5.71x |
| trim_prefix (miss) vs compare | 51.5 | 281.8 | 5.47x | 5.40-5.80x |
| trim_suffix (hit) vs compare | 50.5 | 298.7 | 5.91x | 4.87-5.91x |
| trim_suffix (miss) vs compare | 51.4 | 306.2 | 5.96x | 5.63-6.50x |
| trim vs string_view trim | 95.1 | 612.5 | 6.44x | 4.29-7.56x |
| fields vs string_view loop | 329.8 | 2,198.3 | 6.67x | 6.35-6.67x |
| split vs string_view split | 324.5 | 2,177.9 | 6.71x | 6.63-9.46x |
| replace_all (grow) vs find/append | 380.9 | 2,700.9 | 7.09x | 7.09-8.03x |
| replace_all (shrink) vs find/append | 917.8 | 7,289.5 | 7.94x | 7.91-10.49x |
| join vs reserve+append | 27.3 | 404.7 | 14.82x | 14.39-16.76x |
| intern_slice vs unordered_set | 117.1 | 1,809.3 | 15.45x | 14.48-20.91x |
| split_strs vs vector<string> | 905.7 | 16,182.5 | 17.87x | 16.81-19.10x |
| split_strs intern vs unordered_set | 1,528.7 | 33,624.8 | 22.00x | 21.04-22.53x |
| count vs find loop | 138.6 | 3,084.8 | 22.26x | 21.29-25.46x |
| replace_first vs find/replace | 58.1 | 2,552.0 | 43.92x | 41.08-47.97x |

### 8-byte pieces (SSO)

| operation | mystr ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| count (same find loop on mystr) vs find loop | 189.5 | 152.9 | 0.81x † | 0.78-1.10x |
| split_next vs find loop | 81.7 | 92.1 | 1.13x | 1.10-1.84x |
| rcut (hit) vs rfind + views | 84.4 | 132.8 | 1.57x | 1.44-1.57x |
| rcut (miss) vs rfind + views | 91.0 | 110.5 | 1.21x | 1.20-1.23x |
| cut (hit) vs find + views | 80.5 | 129.5 | 1.61x | 1.61-1.68x |
| cut (miss) vs find + views | 83.7 | 104.7 | 1.25x | 1.20-1.28x |
| trim (same find_first_not_of loop on mystr) vs string_view trim | 229.0 | 308.1 | 1.35x | 1.32-1.85x |
| trim_chars vs find_first/last_not_of | 181.6 | 270.9 | 1.49x | 1.38-1.59x |
| lines vs string_view loop | 119.0 | 246.7 | 2.07x | 2.03-2.31x |
| trim_left vs string_view trim [Str] | 98.1 | 216.5 | 2.21x | 2.09-2.37x |
| trim_right vs string_view trim [Str] | 101.3 | 227.3 | 2.24x | 2.11-2.88x |
| trim_right vs string_view trim | 84.7 | 214.1 | 2.53x | 2.51-2.69x |
| intern vs std::unordered_set | 268.0 | 700.1 | 2.61x | 2.61-2.67x |
| trim_left vs string_view trim | 84.6 | 223.0 | 2.64x | 2.46-2.68x |
| trim vs string_view trim [Str] | 107.9 | 327.7 | 3.04x | 2.91-4.98x |
| slice_trim vs string_view trim | 95.4 | 322.9 | 3.38x | 3.28-3.58x |
| trim vs string_view trim | 92.3 | 318.5 | 3.45x | 3.34-3.52x |
| split vs string_view split | 91.6 | 326.7 | 3.57x | 3.41-4.43x |
| fields vs string_view loop | 73.5 | 286.1 | 3.89x | 3.52-4.00x |
| trim_prefix (hit) vs compare | 49.6 | 226.1 | 4.56x | 4.40-5.07x |
| trim_prefix (miss) vs compare | 50.1 | 220.8 | 4.41x | 3.44-4.45x |
| trim_suffix (hit) vs compare | 51.0 | 239.6 | 4.70x | 4.61-5.43x |
| trim_suffix (miss) vs compare | 51.0 | 229.5 | 4.50x | 4.47-4.71x |
| count vs find loop | 22.9 | 155.7 | 6.80x | 6.08-7.35x |
| split_strs vs vector<string> | 234.4 | 2,501.7 | 10.67x | 10.06-11.82x |
| replace_all (grow) vs find/append | 120.5 | 1,778.8 | 14.76x | 14.52-18.59x |
| replace_all (shrink) vs find/append | 118.7 | 1,753.3 | 14.77x | 13.58-19.91x |
| intern_slice vs unordered_set | 112.0 | 1,716.9 | 15.33x | 14.45-18.42x |
| split_strs intern vs unordered_set | 351.9 | 5,421.1 | 15.41x | 14.65-18.15x |
| join vs reserve+append | 20.1 | 354.2 | 17.62x | 16.89-32.91x |
| replace_first vs find/replace | 44.8 | 1,787.3 | 39.90x | 39.00-47.11x |
**†** a loss within noise: the median is under 1x but some run reached it.
