# mystr::Str vs std::string - clang-cl, native Windows, C++23

Date 2026-12-13 07:13. clang-cl (LLVM 23) Release, C++23, native Windows, x64. 50,000 calls per row.
Runs made 2026-12-13 07:10:50 to 2026-12-13 07:13:26. Library and harness commit 442efe7 + uncommitted edits. Median of 5 whole runs.
A row labelled [Str] calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.7 | 0.3 | **0.51x** | 0.50-0.51x |
| to_i64 vs from_chars [Str] | 10.4 | 9.9 | **0.94x** | 0.92-0.97x |

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.7 | 0.3 | **0.51x** | 0.50-0.51x |
| to_i64 vs from_chars [Str] | 10.4 | 9.9 | **0.94x** | 0.92-0.97x |
| to_u64 vs from_chars [Str] | 9.9 | 9.5 | 0.97x † | 0.88-1.07x |
| cmp (operator<) vs compare [Str] | 12.3 | 15.4 | 1.26x | 1.16-1.27x |
| find (miss) vs find [Str] | 39.3 | 69.0 | 1.74x | 1.70-1.84x |
| sub vs string_view::substr [Str] | 1.8 | 3.4 | 1.83x | 1.79-2.42x |
| cmp vs compare [Str] | 5.2 | 14.4 | 2.87x | 2.71-3.27x |
| rfind_any (hit) vs find_last_of [Str] | 14.1 | 50.3 | 3.51x | 3.39-3.84x |
| rfind_any (miss) vs find_last_of [Str] | 14.2 | 49.7 | 3.54x | 3.41-4.31x |
| hash vs std::hash [Str] | 63.1 | 237.6 | 3.77x | 3.20-4.24x |
| eq vs == [Str] | 3.8 | 17.1 | 4.32x | 4.30-4.66x |
| find (hit) vs find [Str] | 4.0 | 16.8 | 4.44x | 3.73-5.52x |
| to_i64 vs stoll [Str] | 9.9 | 46.6 | 4.67x | 4.36-4.97x |
| to_u64 vs stoull [Str] | 9.5 | 44.6 | 4.70x | 4.43-5.03x |
| new vs std::string [Str] | 36.8 | 173.2 | 4.73x | 4.60-4.81x |
| trim_left vs string_view trim [Str] | 3.4 | 30.0 | 8.69x | 7.69-18.38x |
| trim_right vs string_view trim [Str] | 4.0 | 51.5 | 12.44x | 11.41-13.34x |
| trim vs string_view trim [Str] | 6.3 | 81.8 | 14.09x | 5.19-14.75x |

**†**: under 1x but some run reached it (noise).

## 8-byte pieces (SSO)

### Losses

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---:|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.6 | 0.3 | **0.51x** | 0.41-0.51x |
| cmp (operator<) vs compare [Str] | 8.3 | 6.3 | **0.74x** | 0.74-0.79x |
| to_u64 vs from_chars [Str] | 9.8 | 9.2 | **0.95x** | 0.91-0.97x |

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.6 | 0.3 | **0.51x** | 0.41-0.51x |
| cmp (operator<) vs compare [Str] | 8.3 | 6.3 | **0.74x** | 0.74-0.79x |
| to_u64 vs from_chars [Str] | 9.8 | 9.2 | **0.95x** | 0.91-0.97x |
| to_i64 vs from_chars [Str] | 10.2 | 9.8 | 0.97x † | 0.88-1.00x |
| new vs std::string [Str] | 3.4 | 6.7 | 1.94x | 1.89-2.11x |
| hash vs std::hash [Str] | 5.4 | 11.0 | 2.03x | 1.97-2.21x |
| rfind_any (hit) vs find_last_of [Str] | 3.0 | 5.9 | 2.03x | 1.98-2.16x |
| cmp vs compare [Str] | 2.9 | 6.1 | 2.10x | 1.99-2.10x |
| eq vs == [Str] | 2.2 | 6.6 | 3.04x | 2.60-4.82x |
| sub vs string_view::substr [Str] | 1.1 | 3.6 | 3.13x | 3.03-3.42x |
| rfind_any (miss) vs find_last_of [Str] | 2.1 | 7.3 | 3.27x | 3.12-3.45x |
| find (hit) vs find [Str] | 3.7 | 13.6 | 3.72x | 3.36-3.74x |
| to_i64 vs stoll [Str] | 10.4 | 46.7 | 4.53x | 4.32-4.88x |
| find (miss) vs find [Str] | 3.3 | 15.2 | 4.66x | 4.48-4.78x |
| to_u64 vs stoull [Str] | 9.5 | 44.4 | 4.67x | 4.20-4.99x |
| trim_left vs string_view trim [Str] | 3.5 | 27.6 | 7.88x | 6.45-8.17x |
| trim_right vs string_view trim [Str] | 2.9 | 26.9 | 9.54x | 8.66-11.74x |
| trim vs string_view trim [Str] | 5.7 | 57.4 | 9.82x | 9.45-10.55x |

**†**: under 1x but some run reached it (noise).
