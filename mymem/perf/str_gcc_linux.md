# mystr::Str vs std::string - Linux GCC, CI, C++23

Date 2026-12-15 03:27. GitHub Actions ubuntu-latest runner (X64, AMD EPYC 9V74 80-Core Processor), GNU 15.2.0 (a shared VM: noisier than a local machine, and the CPU differs from run to run). Release, LTO on, C++23. Program str_vs_std_bench.
Runs made 2026-12-15 03:27:35 to 2026-12-15 03:27:48. Library and harness commit c8efd5e. Median of 5 whole runs.
A row labelled [Str], shakespeare calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

None.

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 1.1 | 1.1 | 1.00x | 1.00-1.00x |
| ends_with (miss) vs ends_with [Str] | 1.1 | 1.1 | 1.00x | 1.00-1.00x |
| len vs size() (in cache) [Str] | 0.5 | 0.5 | 1.00x | 0.86-1.00x |
| cmp vs compare [Str] | 2.5 | 2.7 | 1.08x | 0.78-1.13x |
| cmp (operator<) vs compare [Str] | 2.2 | 2.7 | 1.23x | 0.86-1.23x |
| to_u64 vs from_chars [Str] | 4.6 | 5.7 | 1.24x | 1.24-1.26x |
| sub vs string_view::substr [Str] | 0.9 | 1.2 | 1.33x | 1.30-1.33x |
| to_i64 vs from_chars [Str] | 4.3 | 6.4 | 1.49x | 1.45-1.49x |
| find (hit) vs find [Str] | 1.7 | 2.8 | 1.65x | 1.65-2.12x |
| rfind_any (hit) vs find_last_of [Str] | 9.7 | 18.9 | 1.95x | 1.89-1.95x |
| eq vs == [Str] | 1.2 | 2.7 | 2.25x | 1.67-2.50x |
| trim_left vs string_view trim [Str] | 3.1 | 10.2 | 3.29x | 3.13-3.42x |
| trim_right vs string_view trim [Str] | 3.0 | 10.7 | 3.57x | 3.40-3.69x |
| to_i64 vs stoll [Str] | 4.3 | 15.7 | 3.65x | 3.57-3.67x |
| to_u64 vs stoull [Str] | 4.4 | 16.4 | 3.73x | 3.73-3.77x |
| new vs std::string [Str] | 6.6 | 24.8 | 3.76x | 3.57-3.88x |
| hash vs std::hash [Str] | 10.1 | 39.8 | 3.94x | 3.84-3.98x |
| trim vs string_view trim [Str] | 4.6 | 19.0 | 4.13x | 3.89-4.20x |
| rfind_any (miss) vs find_last_of [Str] | 9.6 | 50.8 | 5.29x | 5.29-5.35x |
| find (miss) vs find [Str] | 13.2 | 247.8 | 18.77x | 18.74-18.80x |

## 8-byte pieces (SSO)

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 0.9 | 0.7 | **0.78x** | 0.78-0.78x |
| ends_with (miss) vs ends_with [Str] | 0.9 | 0.7 | **0.78x** | 0.78-0.78x |

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| ends_with (hit) vs ends_with [Str] | 0.9 | 0.7 | **0.78x** | 0.78-0.78x |
| ends_with (miss) vs ends_with [Str] | 0.9 | 0.7 | **0.78x** | 0.78-0.78x |
| len vs size() (in cache) [Str] | 0.5 | 0.5 | 1.00x | 1.00-1.00x |
| rfind_any (hit) vs find_last_of [Str] | 1.7 | 1.7 | 1.00x | 1.00-1.00x |
| cmp vs compare [Str] | 2.4 | 2.7 | 1.13x | 1.00-1.13x |
| shakespeare split only (space) vs find loop | 12,929,105.0 | 15,693,305.0 | 1.21x | 1.19-1.23x |
| find (hit) vs find [Str] | 2.2 | 2.7 | 1.23x | 1.23-1.36x |
| to_u64 vs from_chars [Str] | 4.6 | 5.7 | 1.24x | 1.24-1.24x |
| shakespeare load+split (space) vs std::string | 12,744,157.0 | 16,110,476.0 | 1.26x | 1.24-1.28x |
| shakespeare load+split (space) vs std::string [Str] | 12,761,294.0 | 16,200,500.0 | 1.27x | 1.25-1.28x |
| cmp (operator<) vs compare [Str] | 1.9 | 2.7 | 1.42x | 1.42-1.42x |
| to_i64 vs from_chars [Str] | 4.3 | 6.4 | 1.49x | 1.45-1.49x |
| new vs std::string [Str] | 2.5 | 3.8 | 1.52x | 1.52-1.64x |
| find (miss) vs find [Str] | 2.0 | 3.6 | 1.80x | 1.80-1.80x |
| sub vs string_view::substr [Str] | 0.6 | 1.2 | 2.00x | 2.00-2.00x |
| shakespeare split only interned vs unordered_set | 24,337,402.0 | 51,578,144.0 | 2.12x | 2.12-2.21x |
| shakespeare load+split interned vs unordered_set | 24,292,344.0 | 52,534,530.0 | 2.16x | 2.14-2.29x |
| eq vs == [Str] | 1.2 | 2.7 | 2.25x | 2.25-2.25x |
| shakespeare split to views (space) vs string_view find loop | 7,852,502.0 | 17,840,576.0 | 2.27x | 2.24-2.29x |
| hash vs std::hash [Str] | 3.7 | 12.3 | 3.32x | 3.32-3.32x |
| trim_left vs string_view trim [Str] | 2.9 | 10.2 | 3.52x | 3.37-3.68x |
| to_i64 vs stoll [Str] | 4.4 | 15.9 | 3.61x | 3.59-3.70x |
| trim_right vs string_view trim [Str] | 2.9 | 10.6 | 3.66x | 3.54-3.89x |
| to_u64 vs stoull [Str] | 4.4 | 16.4 | 3.73x | 3.73-3.80x |
| rfind_any (miss) vs find_last_of [Str] | 1.4 | 5.6 | 4.00x | 4.00-4.00x |
| trim vs string_view trim [Str] | 4.7 | 18.9 | 4.02x | 3.67-4.22x |
