# mystr::Str vs std::string - MSVC, native Windows, C++23

Date 2026-12-13 06:55. MSVC (cl.exe) Release, C++23, native Windows, x64. 50,000 calls per row.
Runs made 2026-12-13 06:46:23 to 2026-12-13 06:49:01. Library and harness commit de1e965 + uncommitted edits. Median of 5 whole runs.
A row labelled [Str] calls the same C function the C column calls, through the class, in the same loop: its speedup is the class against std::string.
A loss is a row under 1x in all 5 runs: bold, and listed first. A row under 1x whose range reaches 1x is within noise and carries a dagger (†).

## 64-byte pieces

### Losses

None.

### 64-byte pieces

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| len vs size() (in cache) [Str] | 0.5 | 0.5 | 1.00x | 0.98-1.00x |
| to_i64 vs from_chars [Str] | 12.1 | 12.9 | 1.07x | 1.07-1.13x |
| sub vs string_view::substr [Str] | 2.3 | 3.0 | 1.33x | 1.06-1.34x |
| find (miss) vs find [Str] | 23.8 | 72.1 | 3.08x | 2.88-3.16x |
| cmp vs compare [Str] | 4.9 | 16.2 | 3.33x | 3.24-3.70x |
| find (hit) vs find [Str] | 4.5 | 17.8 | 3.97x | 3.44-4.52x |
| new vs std::string [Str] | 38.1 | 181.4 | 4.67x | 4.45-4.87x |
| eq vs == [Str] | 3.7 | 17.8 | 4.83x | 4.58-5.59x |
| hash vs std::hash [Str] | 2.6 | 256.1 | 94.37x | 70.37-162.51x |

## 8-byte pieces (SSO)

### Losses

None.

### 8-byte pieces (SSO)

| operation | mystr::Str ns | std ns | speedup | range (5 runs) |
|---|---:|---:|---:|---:|
| to_i64 vs from_chars [Str] | 12.5 | 13.0 | 1.04x | 1.01-1.15x |
| new vs std::string [Str] | 6.2 | 8.1 | 1.27x | 1.18-1.72x |
| len vs size() (in cache) [Str] | 0.5 | 0.7 | 1.29x | 1.00-1.40x |
| sub vs string_view::substr [Str] | 1.3 | 2.6 | 2.02x | 1.97-2.05x |
| cmp vs compare [Str] | 2.8 | 7.1 | 2.51x | 1.52-2.54x |
| find (hit) vs find [Str] | 4.2 | 13.1 | 3.11x | 2.98-3.16x |
| eq vs == [Str] | 2.2 | 8.1 | 3.51x | 2.13-3.78x |
| find (miss) vs find [Str] | 3.6 | 15.1 | 4.13x | 4.00-4.48x |
| hash vs std::hash [Str] | 1.0 | 13.0 | 13.25x | 12.98-14.21x |
