# mystr::Str vs std::string, Debug

Date 2026-12-14 05:14. Windows, Debug build (unoptimised, with symbols), one core.
Library and harness commit 3c51833 + uncommitted edits. Median of 5 whole runs per toolchain.
A loss is a row under 1x in all runs (bold, listed first). A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## Losses, 64-byte pieces

None.

## 64-byte pieces

| operation | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| find (miss) vs find [Str] | 174.7 | 175.8 | 1.01x | 0.95-1.11x | 93.3 | 169.2 | 1.81x | 1.81-2.34x |
| len vs size() (in cache) [Str] | 5.3 | 5.9 | 1.11x | 1.09-1.20x | 4.6 | 5.6 | 1.22x | 1.22-1.28x |
| rfind_any (hit) vs find_last_of [Str] | 128.6 | 175.7 | 1.37x | 1.26-1.39x | 61.3 | 136.9 | 2.23x | 2.17-2.27x |
| rfind_any (miss) vs find_last_of [Str] | 126.8 | 175.3 | 1.38x | 1.31-1.50x | 62.9 | 136.8 | 2.17x | 2.17-2.61x |
| sub vs string_view::substr [Str] | 76.7 | 110.0 | 1.43x | 1.40-1.44x | 22.2 | 80.7 | 3.64x | 3.54-3.75x |
| ends_with (hit) vs ends_with [Str] | 69.7 | 110.7 | 1.59x | 1.31-1.77x | 12.8 | 92.4 | 7.22x | 7.11-7.27x |
| ends_with (miss) vs ends_with [Str] | 69.4 | 113.1 | 1.63x | 1.50-1.73x | 12.9 | 102.1 | 7.91x | 7.05-8.07x |
| to_i64 vs from_chars [Str] | 54.7 | 130.2 | 2.38x | 2.37-2.39x | 17.0 | 97.2 | 5.72x | 5.68-6.19x |
| to_u64 vs from_chars [Str] | 50.6 | 129.8 | 2.57x | 2.55-2.65x | 16.7 | 97.1 | 5.81x | 5.81-6.22x |
| find (hit) vs find [Str] | 47.4 | 136.5 | 2.88x | 1.99-3.05x | 31.8 | 118.4 | 3.72x | 3.35-3.78x |
| trim_left vs string_view trim [Str] | 97.5 | 281.5 | 2.89x | 2.84-3.43x | 22.2 | 204.2 | 9.20x | 6.67-9.35x |
| trim_right vs string_view trim [Str] | 99.9 | 305.7 | 3.06x | 2.89-3.14x | 23.1 | 219.7 | 9.51x | 8.76-9.77x |
| to_i64 vs stoll [Str] | 58.8 | 225.4 | 3.83x | 3.59-3.98x | 18.8 | 208.8 | 11.11x | 10.99-11.48x |
| trim vs string_view trim [Str] | 108.2 | 416.4 | 3.85x | 3.71-3.94x | 26.1 | 306.7 | 11.75x | 9.96-11.75x |
| to_u64 vs stoull [Str] | 52.3 | 216.6 | 4.14x | 4.03-4.17x | 17.4 | 204.8 | 11.77x | 11.45-12.99x |
| hash vs std::hash [Str] | 358.6 | 1498.1 | 4.18x | 4.18-4.49x | 129.4 | 1137.6 | 8.79x | 8.74-9.50x |
| cmp (operator<) vs compare [Str] | 25.1 | 105.4 | 4.20x | 4.02-4.92x | 19.3 | 98.6 | 5.11x | 4.98-5.22x |
| cmp vs compare [Str] | 23.0 | 104.9 | 4.56x | 4.43-4.80x | 16.0 | 102.1 | 6.38x | 5.44-6.60x |
| eq vs == [Str] | 22.3 | 105.2 | 4.72x | 4.56-4.84x | 12.0 | 101.1 | 8.42x | 8.19-8.92x |
| new vs std::string [Str] | 129.7 | 1197.2 | 9.23x | 8.99-10.09x | 103.3 | 909.4 | 8.80x | 8.27-9.34x |

## Losses, 8-byte pieces (SSO)

| operation | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 68.2 | 49.5 | **0.73x** | 0.71-0.73x | 12.2 | 37.0 | 3.03x | 3.01-3.09x |
| ends_with (miss) vs ends_with [Str] | 68.1 | 50.4 | **0.74x** | 0.69-0.75x | 12.1 | 38.8 | 3.21x | 3.17-3.28x |

## 8-byte pieces (SSO)

| operation | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 68.2 | 49.5 | **0.73x** | 0.71-0.73x | 12.2 | 37.0 | 3.03x | 3.01-3.09x |
| ends_with (miss) vs ends_with [Str] | 68.1 | 50.4 | **0.74x** | 0.69-0.75x | 12.1 | 38.8 | 3.21x | 3.17-3.28x |
| len vs size() (in cache) [Str] | 5.3 | 5.9 | 1.11x | 1.09-1.16x | 6.6 | 8.2 | 1.24x | 1.15-1.24x |
| rfind_any (hit) vs find_last_of [Str] | 80.3 | 90.1 | 1.12x | 1.08-1.26x | 23.5 | 481.0 | 20.47x | 20.13-20.58x |
| find (hit) vs find [Str] | 46.8 | 62.5 | 1.34x | 1.33-1.41x | 30.4 | 55.5 | 1.83x | 1.79-1.86x |
| find (miss) vs find [Str] | 48.5 | 67.4 | 1.39x | 1.31-1.40x | 28.5 | 58.3 | 2.05x | 2.03-2.07x |
| rfind_any (miss) vs find_last_of [Str] | 76.4 | 106.3 | 1.39x | 1.29-1.44x | 22.6 | 497.3 | 22.00x | 21.44-24.36x |
| sub vs string_view::substr [Str] | 82.9 | 124.7 | 1.50x | 1.39-1.61x | 20.4 | 77.5 | 3.80x | 3.75-3.91x |
| cmp (operator<) vs compare [Str] | 23.7 | 47.1 | 1.99x | 1.96-2.22x | 17.8 | 47.3 | 2.66x | 2.49-2.85x |
| cmp vs compare [Str] | 22.0 | 46.7 | 2.12x | 2.12-2.23x | 13.8 | 44.3 | 3.21x | 3.10-3.73x |
| trim_right vs string_view trim [Str] | 99.5 | 214.7 | 2.16x | 2.12-2.30x | 21.0 | 125.9 | 6.00x | 6.00-6.39x |
| eq vs == [Str] | 20.9 | 46.1 | 2.21x | 2.20-2.28x | 13.4 | 58.2 | 4.34x | 3.56-4.34x |
| trim_left vs string_view trim [Str] | 98.0 | 221.3 | 2.26x | 2.22-2.32x | 20.0 | 145.0 | 7.25x | 7.22-7.52x |
| to_i64 vs from_chars [Str] | 55.2 | 131.1 | 2.37x | 2.13-2.47x | 17.1 | 95.6 | 5.59x | 5.51-5.90x |
| to_u64 vs from_chars [Str] | 50.1 | 129.9 | 2.59x | 2.59-2.69x | 16.4 | 95.1 | 5.80x | 5.77-5.86x |
| trim vs string_view trim [Str] | 108.7 | 335.0 | 3.08x | 3.07-3.18x | 25.3 | 225.1 | 8.90x | 8.87-10.36x |
| to_i64 vs stoll [Str] | 58.8 | 231.6 | 3.94x | 3.78-4.07x | 18.8 | 204.8 | 10.89x | 10.89-14.59x |
| to_u64 vs stoull [Str] | 52.8 | 214.7 | 4.07x | 3.95-5.00x | 16.9 | 196.8 | 11.64x | 11.52-12.27x |
| hash vs std::hash [Str] | 101.2 | 763.8 | 7.55x | 7.19-7.95x | 40.1 | 519.1 | 12.95x | 12.95-14.00x |
| new vs std::string [Str] | 56.7 | 704.0 | 12.42x | 11.98-13.17x | 38.8 | 491.9 | 12.68x | 12.58-14.46x |

## Splitting shakespeare.txt (5.5 MB) by space

Per whole file, not per piece. Every row on both sides produces the same pieces (checked: same count and same content sums). Views make no strings; the string rows make one per piece; interned makes one per distinct word, against std::unordered_set.

| operation | MSVC mystr time | MSVC std time | MSVC speedup | MSVC range | clang-cl mystr time | clang-cl std time | clang-cl speedup | clang-cl range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| shakespeare split to views (space) vs string_view find loop | 65.0 ms | 219.7 ms | 3.38x | 2.99-3.68x | 26.0 ms | 228.4 ms | 8.79x | 7.88-10.16x |
| shakespeare load+split (space) vs std::string [Str] | 92.4 ms | 1144.2 ms | 12.39x | 11.94-14.23x | 48.9 ms | 918.7 ms | 18.77x | 16.95-19.49x |
| shakespeare load+split (space) vs std::string | 92.7 ms | 1181.1 ms | 12.74x | 12.13-13.89x | 46.3 ms | 800.3 ms | 17.27x | 15.90-20.61x |
| shakespeare split only (space) vs find loop | 95.6 ms | 1237.4 ms | 12.95x | 12.23-13.03x | 45.8 ms | 795.2 ms | 17.36x | 16.95-20.26x |
| shakespeare load+split interned vs unordered_set | 178.0 ms | 2585.6 ms | 14.53x | 14.53-14.82x | 85.0 ms | 1562.8 ms | 18.38x | 17.97-22.08x |
| shakespeare split only interned vs unordered_set | 189.1 ms | 2819.9 ms | 14.91x | 12.91-15.89x | 80.7 ms | 1604.6 ms | 19.89x | 18.95-20.79x |
