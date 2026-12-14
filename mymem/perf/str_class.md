# mystr::Str vs std::string - clang-cl and MSVC, C++23

Date 2026-12-14 04:05. Release, C++23, native Windows, x64. 50,000 calls per row. Both pinned to core 2, run one after the other, while the full benches ran on cores 3 and 4. Desktop on mains power, High performance plan.
Library and harness commit 1ef9895 + uncommitted edits. Median of 11 whole runs per toolchain.
A loss is a row under 1x in all runs (bold, listed first). A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## Losses, 64-byte pieces

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 10.1 | 10.2 | 1.01x | 0.91-1.08x | 10.6 | 10.2 | **0.96x** | 0.95-0.98x |

## 64-byte pieces

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.400 | 0.300 | 0.75x† | 0.75-1.20x | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| to_u64 vs from_chars [Str] | 10.0 | 9.5 | 0.95x† | 0.90-1.11x | 9.4 | 11.9 | 1.27x | 1.27-1.36x |
| to_i64 vs from_chars [Str] | 10.1 | 10.2 | 1.01x | 0.91-1.08x | 10.6 | 10.2 | **0.96x** | 0.95-0.98x |
| sub vs string_view::substr [Str] | 3.3 | 3.7 | 1.12x | 0.88-1.50x | 2.8 | 3.2 | 1.14x | 0.83-1.24x |
| find (miss) vs find [Str] | 38.8 | 75.3 | 1.94x | 1.77-2.04x | 22.7 | 74.8 | 3.30x | 3.19-3.45x |
| ends_with (hit) vs ends_with [Str] | 3.5 | 8.4 | 2.40x | 2.04-2.66x | 3.7 | 9.3 | 2.51x | 2.27-3.11x |
| ends_with (miss) vs ends_with [Str] | 3.3 | 8.4 | 2.55x | 2.37-4.61x | 3.3 | 8.5 | 2.58x | 2.31-2.72x |
| cmp (operator<) vs compare [Str] | 5.6 | 17.5 | 3.12x | 3.00-3.29x | 6.2 | 18.6 | 3.00x | 2.81-4.18x |
| cmp vs compare [Str] | 5.6 | 17.9 | 3.20x | 2.93-3.75x | 5.1 | 17.4 | 3.41x | 3.22-3.63x |
| rfind_any (hit) vs find_last_of [Str] | 14.4 | 54.4 | 3.78x | 3.38-4.19x | 17.5 | 56.4 | 3.22x | 3.20-3.36x |
| rfind_any (miss) vs find_last_of [Str] | 15.0 | 58.4 | 3.89x | 3.69-4.90x | 17.4 | 56.3 | 3.24x | 3.19-3.71x |
| hash vs std::hash [Str] | 66.1 | 252.6 | 3.82x | 3.48-3.96x | 68.8 | 248.2 | 3.61x | 3.32-3.84x |
| new vs std::string [Str] | 41.4 | 187.1 | 4.52x | 4.10-4.64x | 43.7 | 182.8 | 4.18x | 3.92-4.60x |
| to_i64 vs stoll [Str] | 9.9 | 47.1 | 4.76x | 4.57-5.45x | 10.6 | 44.8 | 4.23x | 4.09-4.32x |
| to_u64 vs stoull [Str] | 9.6 | 43.9 | 4.57x | 4.51-6.15x | 9.4 | 43.2 | 4.60x | 4.60-4.72x |
| eq vs == [Str] | 4.1 | 20.5 | 5.00x | 4.29-6.20x | 3.7 | 18.9 | 5.11x | 4.42-6.43x |
| find (hit) vs find [Str] | 5.1 | 34.1 | 6.69x | 6.41-7.08x | 5.4 | 35.0 | 6.48x | 6.31-6.77x |
| trim_left vs string_view trim [Str] | 5.0 | 59.8 | 11.96x | 8.80-12.57x | 4.1 | 59.4 | 14.49x | 10.64-15.56x |
| trim_right vs string_view trim [Str] | 5.6 | 68.3 | 12.20x | 11.25-12.87x | 5.0 | 72.3 | 14.46x | 9.83-15.30x |
| trim vs string_view trim [Str] | 7.1 | 100.2 | 14.11x | 12.06-15.19x | 5.9 | 91.0 | 15.42x | 14.14-16.04x |

## Losses, 8-byte pieces (SSO)

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 9.8 | 9.9 | 1.01x | 0.97-1.03x | 10.6 | 10.2 | **0.96x** | 0.95-0.98x |

## 8-byte pieces (SSO)

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| to_u64 vs from_chars [Str] | 9.7 | 9.2 | 0.95x† | 0.90-1.12x | 9.4 | 12.2 | 1.30x | 1.23-1.31x |
| to_i64 vs from_chars [Str] | 9.8 | 9.9 | 1.01x | 0.97-1.03x | 10.6 | 10.2 | **0.96x** | 0.95-0.98x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 1.00-1.00x | 0.500 | 0.500 | 1.00x | 0.80-1.00x |
| shakespeare split only (space) vs find loop | 25568300.0 | 27907800.0 | 1.09x | 1.01-1.31x | 25852000.0 | 27301100.0 | 1.06x | 1.04-1.09x |
| ends_with (hit) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 1.05-1.20x | 1.200 | 1.500 | 1.25x | 1.07-1.25x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 1.05-1.38x | 1.200 | 1.500 | 1.25x | 1.12-1.25x |
| shakespeare load+split (space) vs std::string | 25975100.0 | 29686800.0 | 1.14x | 1.09-1.20x | 25857100.0 | 29299100.0 | 1.13x | 1.10-1.17x |
| shakespeare load+split (space) vs std::string [Str] | 26367200.0 | 30588500.0 | 1.16x | 1.11-1.25x | 25916700.0 | 29260700.0 | 1.13x | 1.11-1.19x |
| new vs std::string [Str] | 3.9 | 6.7 | 1.72x | 1.57-1.79x | 6.0 | 8.2 | 1.37x | 1.25-1.43x |
| shakespeare split to views (space) vs string_view find loop | 17024000.0 | 26581200.0 | 1.56x | 1.53-1.62x | 15388100.0 | 27020900.0 | 1.76x | 1.74-1.79x |
| hash vs std::hash [Str] | 6.4 | 11.0 | 1.72x | 1.53-1.82x | 8.5 | 13.4 | 1.58x | 1.58-1.65x |
| cmp (operator<) vs compare [Str] | 2.9 | 6.6 | 2.28x | 1.46-2.71x | 4.3 | 7.1 | 1.65x | 1.60-1.77x |
| sub vs string_view::substr [Str] | 1.2 | 3.4 | 2.83x | 2.19-3.09x | 1.4 | 2.7 | 1.93x | 1.88-2.08x |
| rfind_any (hit) vs find_last_of [Str] | 2.8 | 5.9 | 2.11x | 1.91-2.19x | 3.0 | 11.1 | 3.70x | 3.56-5.58x |
| cmp vs compare [Str] | 3.0 | 6.8 | 2.27x | 2.06-2.34x | 2.8 | 7.3 | 2.61x | 2.05-2.79x |
| shakespeare split only interned vs unordered_set | 45394700.0 | 133444500.0 | 2.94x | 2.74-3.08x | 45832700.0 | 128808300.0 | 2.81x | 2.74-2.86x |
| shakespeare load+split interned vs unordered_set | 48100500.0 | 141365800.0 | 2.94x | 2.79-3.29x | 45907700.0 | 131114000.0 | 2.86x | 2.79-2.95x |
| find (hit) vs find [Str] | 3.7 | 13.5 | 3.65x | 3.33-3.86x | 4.0 | 13.0 | 3.25x | 2.70-3.48x |
| rfind_any (miss) vs find_last_of [Str] | 2.2 | 7.2 | 3.27x | 3.13-3.57x | 2.4 | 14.6 | 6.08x | 5.62-7.07x |
| eq vs == [Str] | 2.0 | 6.7 | 3.35x | 2.14-3.56x | 1.9 | 8.1 | 4.26x | 3.82-4.63x |
| to_i64 vs stoll [Str] | 9.6 | 45.5 | 4.74x | 4.63-6.10x | 10.6 | 44.9 | 4.24x | 4.11-4.36x |
| find (miss) vs find [Str] | 3.3 | 15.0 | 4.55x | 3.43-4.56x | 3.3 | 14.3 | 4.33x | 3.88-4.52x |
| to_u64 vs stoull [Str] | 9.6 | 44.7 | 4.66x | 4.58-6.44x | 9.4 | 43.4 | 4.62x | 4.60-5.50x |
| trim_left vs string_view trim [Str] | 3.3 | 26.9 | 8.15x | 7.94-11.36x | 2.4 | 24.9 | 10.38x | 7.11-11.62x |
| trim_right vs string_view trim [Str] | 2.9 | 25.9 | 8.93x | 8.35-11.10x | 2.4 | 26.7 | 11.12x | 9.52-11.61x |
| trim vs string_view trim [Str] | 5.9 | 55.1 | 9.34x | 9.17-11.92x | 3.8 | 56.4 | 14.84x | 13.84-14.84x |
