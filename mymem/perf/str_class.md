# mystr::Str vs std::string - clang-cl and MSVC, C++23

Date 2026-12-14 03:39. Release, C++23, native Windows, x64. 50,000 calls per row. Both pinned to core 2, run one after the other. Desktop on mains power, High performance plan.
Library and harness commit e66bb86 + uncommitted edits. Median of 61 whole runs per toolchain.
A loss is a row under 1x in all runs (bold, listed first). A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## Losses, 64-byte pieces

None.

## 64-byte pieces

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 9.7 | 9.6 | 0.99x† | 0.94-1.03x | 10.5 | 10.2 | 0.97x† | 0.94-1.02x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x | 0.500 | 0.500 | 1.00x | 1.00-1.00x |
| sub vs string_view::substr [Str] | 2.7 | 3.5 | 1.30x | 0.90-1.62x | 2.8 | 3.2 | 1.14x | 0.74-1.29x |
| to_u64 vs from_chars [Str] | 9.1 | 11.1 | 1.22x | 1.17-1.33x | 9.6 | 13.2 | 1.38x | 1.18-1.43x |
| find (miss) vs find [Str] | 38.2 | 74.3 | 1.95x | 1.87-2.03x | 22.6 | 74.0 | 3.27x | 3.14-3.43x |
| ends_with (hit) vs ends_with [Str] | 3.4 | 8.1 | 2.38x | 1.91-3.00x | 3.6 | 8.6 | 2.39x | 1.75-2.73x |
| ends_with (miss) vs ends_with [Str] | 3.1 | 7.4 | 2.39x | 2.06-3.68x | 3.2 | 7.9 | 2.47x | 2.12-2.88x |
| cmp (operator<) vs compare [Str] | 5.3 | 16.7 | 3.15x | 2.98-3.53x | 5.9 | 17.0 | 2.88x | 2.75-3.17x |
| cmp vs compare [Str] | 5.3 | 16.7 | 3.15x | 2.98-3.45x | 4.9 | 17.2 | 3.51x | 3.15-3.82x |
| rfind_any (hit) vs find_last_of [Str] | 14.2 | 53.9 | 3.80x | 3.49-4.22x | 17.0 | 56.4 | 3.32x | 3.15-3.54x |
| rfind_any (miss) vs find_last_of [Str] | 14.1 | 53.7 | 3.81x | 3.65-4.42x | 16.7 | 56.0 | 3.35x | 3.21-3.61x |
| hash vs std::hash [Str] | 65.0 | 249.0 | 3.83x | 2.49-4.17x | 67.6 | 248.4 | 3.67x | 3.13-3.96x |
| new vs std::string [Str] | 41.1 | 178.7 | 4.35x | 4.12-4.73x | 43.6 | 179.8 | 4.12x | 3.78-4.48x |
| to_i64 vs stoll [Str] | 9.7 | 45.0 | 4.64x | 4.50-4.83x | 10.4 | 44.7 | 4.30x | 4.21-4.44x |
| to_u64 vs stoull [Str] | 8.9 | 43.3 | 4.87x | 4.71-5.00x | 9.6 | 43.3 | 4.51x | 4.35-4.69x |
| eq vs == [Str] | 3.9 | 18.2 | 4.67x | 3.87-5.16x | 3.8 | 18.7 | 4.92x | 3.85-5.56x |
| find (hit) vs find [Str] | 4.9 | 34.1 | 6.96x | 6.56-9.59x | 5.3 | 34.8 | 6.57x | 5.89-7.67x |
| trim_left vs string_view trim [Str] | 4.6 | 57.9 | 12.59x | 9.77-14.35x | 4.1 | 57.9 | 14.12x | 9.18-15.49x |
| trim_right vs string_view trim [Str] | 5.3 | 66.9 | 12.62x | 11.73-13.90x | 4.9 | 71.5 | 14.59x | 12.20-16.33x |
| trim vs string_view trim [Str] | 6.5 | 89.4 | 13.75x | 12.36-14.62x | 5.9 | 93.8 | 15.90x | 14.37-16.73x |

## Losses, 8-byte pieces (SSO)

None.

## 8-byte pieces (SSO)

| operation | clang-cl mystr ns | clang-cl std ns | clang-cl speedup | clang-cl range | MSVC mystr ns | MSVC std ns | MSVC speedup | MSVC range |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 9.7 | 9.6 | 0.99x† | 0.95-1.04x | 10.5 | 10.2 | 0.97x† | 0.94-1.01x |
| len vs size() (in cache) [Str] | 0.300 | 0.300 | 1.00x | 0.75-1.00x | 0.500 | 0.500 | 1.00x | 0.90-1.14x |
| ends_with (hit) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 0.79-1.36x | 1.200 | 1.500 | 1.25x | 1.04-1.33x |
| ends_with (miss) vs ends_with [Str] | 1.200 | 1.300 | 1.08x | 1.00-1.18x | 1.200 | 1.500 | 1.25x | 1.00-1.50x |
| to_u64 vs from_chars [Str] | 9.3 | 11.4 | 1.23x | 0.79-1.30x | 9.6 | 13.2 | 1.38x | 1.09-1.45x |
| new vs std::string [Str] | 3.8 | 6.6 | 1.74x | 1.66-2.08x | 5.8 | 8.1 | 1.40x | 1.25-1.57x |
| cmp (operator<) vs compare [Str] | 2.9 | 6.3 | 2.17x | 1.91-2.69x | 4.4 | 7.1 | 1.61x | 1.53-1.84x |
| hash vs std::hash [Str] | 6.2 | 10.4 | 1.68x | 1.65-1.79x | 8.3 | 13.4 | 1.61x | 1.34-1.68x |
| sub vs string_view::substr [Str] | 1.2 | 3.4 | 2.83x | 2.32-3.09x | 1.4 | 2.7 | 1.93x | 1.75-2.43x |
| rfind_any (hit) vs find_last_of [Str] | 2.9 | 6.0 | 2.07x | 2.00-2.24x | 3.1 | 11.4 | 3.68x | 3.39-4.03x |
| cmp vs compare [Str] | 2.9 | 6.3 | 2.17x | 2.10-3.43x | 2.7 | 6.9 | 2.56x | 2.39-2.81x |
| find (hit) vs find [Str] | 3.5 | 11.9 | 3.40x | 2.74-4.20x | 4.0 | 12.9 | 3.23x | 2.59-3.42x |
| eq vs == [Str] | 1.8 | 6.5 | 3.61x | 3.24-4.25x | 1.9 | 7.9 | 4.16x | 3.90-4.61x |
| find (miss) vs find [Str] | 3.2 | 13.1 | 4.09x | 3.17-4.42x | 3.4 | 14.7 | 4.32x | 2.92-4.92x |
| to_i64 vs stoll [Str] | 9.7 | 45.1 | 4.65x | 4.56-5.66x | 10.4 | 44.7 | 4.30x | 4.17-5.61x |
| rfind_any (miss) vs find_last_of [Str] | 2.0 | 8.7 | 4.35x | 3.58-4.65x | 2.4 | 14.6 | 6.08x | 5.59-7.64x |
| to_u64 vs stoull [Str] | 8.9 | 43.3 | 4.87x | 4.82-5.76x | 9.6 | 43.3 | 4.51x | 4.45-4.68x |
| trim_left vs string_view trim [Str] | 3.1 | 26.2 | 8.45x | 8.12-9.12x | 2.2 | 24.4 | 11.09x | 6.75-12.05x |
| trim_right vs string_view trim [Str] | 2.6 | 25.2 | 9.69x | 8.69-10.46x | 2.3 | 26.0 | 11.30x | 9.46-11.91x |
| trim vs string_view trim [Str] | 5.4 | 53.8 | 9.96x | 9.56-13.96x | 3.9 | 56.3 | 14.44x | 13.83-16.89x |
