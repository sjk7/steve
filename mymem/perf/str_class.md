# mystr::Str vs std::string - clang-cl and MSVC, C++23

Date 2026-12-14 04:14. Release, C++23, native Windows, x64. 50,000 calls per row. Both pinned to core 2, run one after the other. Desktop on mains power, High performance plan.
Library and harness commit 8d643a4 + uncommitted edits. Median of 11 whole runs per toolchain.
A loss is a row under 1x in all runs (bold, listed first). A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## Losses, 64-byte pieces

None.

## 64-byte pieces

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| to_u64 vs from_chars [Str] | 8.3 | 9.0 | 1.08x | 1.07-1.11x | 8.9 | 13.7 | 1.54x | 1.53-1.59x |
| sub vs string_view::substr [Str] | 2.4 | 3.5 | 1.46x | 1.06-1.52x | 2.9 | 3.2 | 1.10x | 0.85-1.19x |
| to_i64 vs from_chars [Str] | 8.5 | 9.7 | 1.14x | 1.11-1.15x | 9.5 | 13.6 | 1.43x | 1.40-1.45x |
| find (miss) vs find [Str] | 38.1 | 73.6 | 1.93x | 1.90-1.98x | 22.8 | 74.2 | 3.25x | 3.19-3.39x |
| ends_with (hit) vs ends_with [Str] | 3.3 | 8.2 | 2.48x | 2.10-2.64x | 3.6 | 8.9 | 2.47x | 2.09-2.73x |
| ends_with (miss) vs ends_with [Str] | 3.2 | 7.9 | 2.47x | 2.09-2.65x | 3.2 | 8.4 | 2.62x | 2.12-2.76x |
| cmp (operator<) vs compare [Str] | 5.5 | 16.8 | 3.05x | 3.02-3.14x | 5.9 | 16.8 | 2.85x | 2.76-3.11x |
| cmp vs compare [Str] | 5.3 | 16.4 | 3.09x | 2.96-3.15x | 5.0 | 16.9 | 3.38x | 3.32-3.45x |
| rfind_any (miss) vs find_last_of [Str] | 14.2 | 53.9 | 3.80x | 3.66-4.67x | 17.4 | 56.6 | 3.25x | 3.20-3.49x |
| rfind_any (hit) vs find_last_of [Str] | 14.4 | 54.1 | 3.76x | 3.66-3.97x | 17.0 | 56.6 | 3.33x | 3.24-3.67x |
| hash vs std::hash [Str] | 64.5 | 246.1 | 3.82x | 3.67-4.10x | 67.4 | 249.9 | 3.71x | 3.50-3.81x |
| new vs std::string [Str] | 41.0 | 177.8 | 4.34x | 4.16-4.55x | 43.5 | 178.9 | 4.11x | 3.89-4.28x |
| eq vs == [Str] | 4.0 | 19.7 | 4.92x | 4.39-5.10x | 3.9 | 18.5 | 4.74x | 4.44-5.27x |
| to_i64 vs stoll [Str] | 8.6 | 46.2 | 5.37x | 5.36-5.47x | 9.5 | 45.3 | 4.77x | 4.53-4.96x |
| to_u64 vs stoull [Str] | 8.2 | 42.8 | 5.22x | 5.18-5.28x | 8.9 | 43.1 | 4.84x | 4.68-4.96x |
| find (hit) vs find [Str] | 4.9 | 33.7 | 6.88x | 6.34-7.35x | 5.3 | 34.0 | 6.42x | 6.25-9.51x |
| trim_left vs string_view trim [Str] | 4.5 | 53.1 | 11.80x | 11.11-12.20x | 4.2 | 57.5 | 13.69x | 9.88-14.61x |
| trim_right vs string_view trim [Str] | 5.1 | 64.2 | 12.59x | 12.04-13.00x | 4.8 | 71.9 | 14.98x | 13.40-14.98x |
| trim vs string_view trim [Str] | 6.4 | 87.2 | 13.62x | 12.47-13.93x | 5.8 | 90.5 | 15.60x | 14.66-16.18x |

## Losses, 8-byte pieces (SSO)

None.

## 8-byte pieces (SSO)

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| to_u64 vs from_chars [Str] | 8.3 | 9.0 | 1.08x | 1.06-1.08x | 8.8 | 13.6 | 1.55x | 1.47-1.58x |
| to_i64 vs from_chars [Str] | 8.5 | 9.7 | 1.14x | 1.09-1.14x | 9.5 | 13.6 | 1.43x | 1.39-1.46x |
| ends_with (hit) vs ends_with [Str] | 1.100 | 1.300 | 1.18x | 1.08-1.36x | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| ends_with (miss) vs ends_with [Str] | 1.100 | 1.300 | 1.18x | 1.08-1.18x | 1.200 | 1.500 | 1.25x | 1.15-1.25x |
| new vs std::string [Str] | 3.7 | 6.4 | 1.73x | 1.66-1.86x | 5.7 | 7.9 | 1.39x | 1.34-1.47x |
| cmp (operator<) vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.21-2.36x | 4.3 | 6.9 | 1.60x | 1.60-1.61x |
| hash vs std::hash [Str] | 6.1 | 10.3 | 1.69x | 1.69-1.74x | 8.0 | 13.1 | 1.64x | 1.63-1.69x |
| sub vs string_view::substr [Str] | 1.2 | 3.4 | 2.83x | 2.83-3.09x | 1.4 | 2.7 | 1.93x | 1.93-2.00x |
| rfind_any (hit) vs find_last_of [Str] | 2.8 | 5.7 | 2.04x | 1.97-2.09x | 3.1 | 11.3 | 3.65x | 3.65-3.73x |
| cmp vs compare [Str] | 2.8 | 6.4 | 2.29x | 2.28-2.36x | 2.7 | 7.1 | 2.63x | 2.54-2.63x |
| find (hit) vs find [Str] | 3.5 | 11.9 | 3.40x | 3.40-3.51x | 4.0 | 12.4 | 3.10x | 3.10-3.15x |
| rfind_any (miss) vs find_last_of [Str] | 2.1 | 7.0 | 3.33x | 3.32-3.43x | 2.4 | 14.6 | 6.08x | 5.84-6.21x |
| eq vs == [Str] | 1.9 | 6.4 | 3.37x | 3.37-3.56x | 1.8 | 7.7 | 4.28x | 4.05-4.28x |
| find (miss) vs find [Str] | 3.1 | 13.3 | 4.29x | 4.12-4.55x | 3.3 | 13.8 | 4.18x | 2.46-4.18x |
| to_i64 vs stoll [Str] | 8.5 | 46.2 | 5.44x | 5.40-5.59x | 9.5 | 44.9 | 4.73x | 4.66-4.79x |
| to_u64 vs stoull [Str] | 8.2 | 42.9 | 5.23x | 5.21-5.50x | 8.9 | 42.9 | 4.82x | 4.71-4.90x |
| trim_left vs string_view trim [Str] | 3.1 | 26.2 | 8.45x | 8.38-8.52x | 2.4 | 24.4 | 10.17x | 6.78-11.57x |
| trim vs string_view trim [Str] | 5.6 | 53.5 | 9.55x | 9.35-10.52x | 3.8 | 56.3 | 14.82x | 14.41-15.08x |
| trim_right vs string_view trim [Str] | 2.6 | 25.2 | 9.69x | 9.29-9.81x | 2.3 | 26.0 | 11.30x | 10.27-11.30x |

## Splitting shakespeare.txt (5.5 MB) by space

Per whole file, not per piece. Every row on both sides produces the same pieces (checked: same count and same content sums). Views make no strings; the string rows make one per piece; interned makes one per distinct word, against std::unordered_set.

| operation | clang-cl mystr time | clang-cl std time | clang-cl speedup | clang-cl range | MSVC mystr time | MSVC std time | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| shakespeare split only (space) vs find loop | 24.6 ms | 26.6 ms | 1.08x | 1.07-1.13x | 25.8 ms | 27.2 ms | 1.05x | 1.04-1.09x |
| shakespeare load+split (space) vs std::string | 24.7 ms | 28.6 ms | 1.16x | 1.12-1.23x | 25.7 ms | 29.1 ms | 1.13x | 1.12-1.17x |
| shakespeare load+split (space) vs std::string [Str] | 24.7 ms | 28.4 ms | 1.15x | 1.14-1.20x | 25.6 ms | 29.0 ms | 1.13x | 1.12-1.16x |
| shakespeare split to views (space) vs string_view find loop | 16.7 ms | 25.9 ms | 1.55x | 1.53-1.60x | 15.4 ms | 27.1 ms | 1.75x | 1.75-1.78x |
| shakespeare split only interned vs unordered_set | 43.4 ms | 123.5 ms | 2.84x | 2.79-2.94x | 45.2 ms | 128.3 ms | 2.84x | 2.77-2.86x |
| shakespeare load+split interned vs unordered_set | 43.5 ms | 124.2 ms | 2.86x | 2.77-2.91x | 45.3 ms | 129.1 ms | 2.85x | 2.77-2.95x |
