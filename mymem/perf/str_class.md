# mystr::Str vs std::string - clang-cl and MSVC, C++23

Date 2026-12-14 04:20. Release, C++23, native Windows, x64. 50,000 calls per row. Both pinned to core 2, run one after the other, while the full benches ran on cores 3 and 4. Desktop on mains power, High performance plan.
Library and harness commit a048ee0 + uncommitted edits. Median of 11 whole runs per toolchain.
A loss is a row under 1x in all runs (bold, listed first). A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## Losses, 64-byte pieces

None.

## 64-byte pieces

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.400 | 0.300 | 0.75x† | 0.75-1.00x | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| sub vs string_view::substr [Str] | 3.7 | 4.0 | 1.08x | 0.69-1.53x | 3.2 | 3.2 | 1.00x | 0.97-1.29x |
| to_i64 vs from_chars [Str] | 9.0 | 9.9 | 1.10x | 1.09-1.13x | 9.9 | 13.0 | 1.31x | 1.29-1.37x |
| to_u64 vs from_chars [Str] | 8.6 | 11.6 | 1.35x | 1.29-1.37x | 8.7 | 13.3 | 1.53x | 1.39-1.55x |
| find (miss) vs find [Str] | 40.3 | 81.4 | 2.02x | 1.94-2.49x | 22.7 | 72.7 | 3.20x | 3.18-3.33x |
| ends_with (hit) vs ends_with [Str] | 3.9 | 10.2 | 2.62x | 2.28-3.28x | 3.6 | 8.6 | 2.39x | 2.25-2.51x |
| ends_with (miss) vs ends_with [Str] | 4.0 | 10.0 | 2.50x | 2.37-3.41x | 3.3 | 8.0 | 2.42x | 2.16-3.26x |
| cmp (operator<) vs compare [Str] | 6.3 | 21.0 | 3.33x | 3.03-5.18x | 5.9 | 17.1 | 2.90x | 2.81-4.00x |
| cmp vs compare [Str] | 6.5 | 19.8 | 3.05x | 2.59-4.39x | 5.1 | 17.4 | 3.41x | 3.17-3.75x |
| rfind_any (miss) vs find_last_of [Str] | 15.0 | 62.2 | 4.15x | 3.84-4.76x | 17.5 | 57.1 | 3.26x | 3.19-3.67x |
| rfind_any (hit) vs find_last_of [Str] | 15.0 | 60.7 | 4.05x | 3.77-4.50x | 17.1 | 56.8 | 3.32x | 3.27-3.51x |
| hash vs std::hash [Str] | 68.8 | 261.3 | 3.80x | 3.12-4.11x | 67.4 | 249.7 | 3.70x | 3.31-3.92x |
| new vs std::string [Str] | 45.0 | 199.3 | 4.43x | 3.55-4.97x | 44.2 | 181.1 | 4.10x | 3.81-4.28x |
| to_i64 vs stoll [Str] | 9.0 | 47.6 | 5.29x | 4.99-5.42x | 9.8 | 44.7 | 4.56x | 4.50-4.60x |
| eq vs == [Str] | 5.2 | 23.8 | 4.58x | 4.30-5.89x | 3.8 | 18.1 | 4.76x | 4.11-5.32x |
| to_u64 vs stoull [Str] | 8.6 | 44.8 | 5.21x | 5.15-5.36x | 8.7 | 42.8 | 4.92x | 4.85-5.20x |
| find (hit) vs find [Str] | 6.1 | 39.7 | 6.51x | 6.05-8.19x | 5.3 | 34.3 | 6.47x | 5.53-7.33x |
| trim_left vs string_view trim [Str] | 6.4 | 70.2 | 10.97x | 9.45-12.92x | 4.1 | 60.3 | 14.71x | 12.16-15.07x |
| trim_right vs string_view trim [Str] | 6.9 | 80.2 | 11.62x | 10.59-14.10x | 5.0 | 73.1 | 14.62x | 12.48-14.92x |
| trim vs string_view trim [Str] | 7.3 | 99.6 | 13.64x | 12.94-14.84x | 5.8 | 91.1 | 15.71x | 14.33-16.48x |

## Losses, 8-byte pieces (SSO)

None.

## 8-byte pieces (SSO)

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x | 0.500 | 0.500 | 1.00x | 1.00-1.12x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 1.08-1.22x | 1.200 | 1.400 | 1.17x | 1.15-1.25x |
| to_i64 vs from_chars [Str] | 9.2 | 10.2 | 1.11x | 1.08-1.17x | 10.0 | 13.0 | 1.30x | 1.24-1.31x |
| ends_with (hit) vs ends_with [Str] | 1.200 | 1.400 | 1.17x | 1.08-1.21x | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| to_u64 vs from_chars [Str] | 8.8 | 11.8 | 1.34x | 1.30-1.78x | 8.7 | 13.0 | 1.49x | 1.06-1.54x |
| new vs std::string [Str] | 4.1 | 7.5 | 1.83x | 1.56-1.93x | 5.8 | 8.2 | 1.41x | 0.99-1.44x |
| hash vs std::hash [Str] | 6.5 | 11.4 | 1.75x | 1.68-2.62x | 8.3 | 13.2 | 1.59x | 1.49-1.63x |
| cmp (operator<) vs compare [Str] | 3.1 | 6.8 | 2.19x | 1.39-2.28x | 4.4 | 7.1 | 1.61x | 1.03-2.11x |
| sub vs string_view::substr [Str] | 1.2 | 3.6 | 3.00x | 2.24-3.09x | 1.4 | 2.7 | 1.93x | 1.71-2.00x |
| rfind_any (hit) vs find_last_of [Str] | 2.9 | 6.0 | 2.07x | 1.97-2.53x | 3.0 | 10.7 | 3.57x | 3.30-3.86x |
| cmp vs compare [Str] | 3.1 | 6.8 | 2.19x | 1.41-2.28x | 2.7 | 7.1 | 2.63x | 1.42-2.63x |
| eq vs == [Str] | 2.1 | 6.8 | 3.24x | 1.95-4.47x | 1.9 | 8.1 | 4.26x | 2.91-4.44x |
| find (hit) vs find [Str] | 3.7 | 12.6 | 3.41x | 3.23-3.43x | 4.0 | 13.2 | 3.30x | 3.14-3.35x |
| rfind_any (miss) vs find_last_of [Str] | 2.1 | 7.2 | 3.43x | 3.08-4.04x | 2.4 | 13.6 | 5.67x | 5.24-6.00x |
| find (miss) vs find [Str] | 3.4 | 14.0 | 4.12x | 4.03-4.29x | 3.4 | 14.6 | 4.29x | 4.19-4.42x |
| to_i64 vs stoll [Str] | 8.9 | 47.6 | 5.35x | 5.20-5.67x | 9.8 | 44.7 | 4.56x | 4.46-4.64x |
| to_u64 vs stoull [Str] | 8.6 | 45.2 | 5.26x | 5.14-5.89x | 8.6 | 42.8 | 4.98x | 4.75-4.98x |
| trim_left vs string_view trim [Str] | 3.4 | 27.7 | 8.15x | 5.95-8.97x | 2.1 | 24.7 | 11.76x | 8.50-12.19x |
| trim_right vs string_view trim [Str] | 3.0 | 26.0 | 8.67x | 7.22-9.39x | 2.3 | 26.1 | 11.35x | 9.82-11.57x |
| trim vs string_view trim [Str] | 5.7 | 55.7 | 9.77x | 9.61-11.42x | 3.9 | 56.2 | 14.41x | 13.49-15.05x |

## Splitting shakespeare.txt (5.5 MB) by space

Per whole file, not per piece. Every row on both sides produces the same pieces (checked: same count and same content sums). Views make no strings; the string rows make one per piece; interned makes one per distinct word, against std::unordered_set.

| operation | clang-cl mystr time | clang-cl std time | clang-cl speedup | clang-cl range | MSVC mystr time | MSVC std time | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| shakespeare split only (space) vs find loop | 26.9 ms | 29.1 ms | 1.08x | 1.02-1.21x | 26.3 ms | 27.2 ms | 1.04x | 1.03-1.11x |
| shakespeare load+split (space) vs std::string | 27.3 ms | 32.1 ms | 1.18x | 1.14-1.24x | 26.4 ms | 29.5 ms | 1.12x | 1.09-1.21x |
| shakespeare load+split (space) vs std::string [Str] | 27.0 ms | 31.7 ms | 1.17x | 1.14-1.20x | 26.1 ms | 29.3 ms | 1.12x | 1.10-1.19x |
| shakespeare split to views (space) vs string_view find loop | 18.1 ms | 28.6 ms | 1.58x | 1.45-1.85x | 15.6 ms | 28.1 ms | 1.80x | 1.72-1.83x |
| shakespeare split only interned vs unordered_set | 49.9 ms | 155.5 ms | 3.12x | 2.64-3.17x | 47.9 ms | 135.7 ms | 2.84x | 2.48-2.94x |
| shakespeare load+split interned vs unordered_set | 51.8 ms | 157.9 ms | 3.05x | 2.63-3.39x | 48.2 ms | 137.9 ms | 2.86x | 2.71-2.91x |
