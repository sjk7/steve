# mystr vs std::string — release

50,000 calls per operation, best of 5 after 4 warm-ups. Every column is a
CMake build of `bindings/cpp/perf/mystr_bench_test.cpp` at release.

`ns` in parentheses for clang (mystr/std). A `tie` is under 3%. `n/a` means
the row does not exist at that standard (`std::format` is C++20). MSVC and
MinGW run under Wine, so their absolute times are not comparable to clang's
native arm64 — compare winner and margin down a column, not raw ns across.

`write file` is reported `unstable`, not measured: the same binary varied up
to 4x between runs. That is the filesystem, not either library.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 15% (6.1/5.2) | std 20% (4.5/3.6) | **mystr 19%** | std 4% | **mystr 29%** | **mystr 20%** |
| builder (reserved) vs `+=` (reserved) | **mystr 4%** (4.5/4.7) | std 20% (4.0/3.2) | tie | std 17% | **mystr 34%** | **mystr 15%** |
| new vs `std::string` | std 86% (7.9/1.1) | std 85% (6.8/1.0) | std 90% | std 90% | std 71% | std 81% |
| push_str vs `string()` | std 44% (9.4/5.3) | std 44% (9.0/5.0) | std 62% | std 62% | std 52% | std 64% |
| fmt (vsnprintf) vs `snprintf` | std 10% (75.4/67.8) | std 10% (75.1/67.5) | std 32% | std 34% | std 49% | std 54% |
| fmt (vsnprintf) vs `std::format` | n/a | std 58% (73.8/31.2) | n/a | std 6% | n/a | std 8% |
| concat vs `to_string` | std 42% (74.7/43.6) | std 82% (74.5/13.7) | std 70% | std 71% | std 66% | std 82% |
| eq vs `==` | **mystr 12%** (2.2/2.5) | **mystr 12%** (2.2/2.5) | std 26% | std 16% | std 8% | std 9% |
| cmp vs `compare` | **mystr 12%** (2.2/2.5) | **mystr 8%** (2.2/2.4) | std 8% | std 5% | **mystr 22%** | tie |
| hash (miss) | std 76% (9.7/2.3) | std 77% (9.9/2.3) | std 78% | std 79% | std 46% | std 68% |
| **hash cached (hit)** | **mystr 80%** (0.4/2.0) | **mystr 80%** (0.4/2.0) | **mystr 54%** | **mystr 46%** | **mystr 43%** | **mystr 45%** |
| sort vs `std::sort` | tie | tie | std 29% | std 18% | std 16% | **mystr 4%** |
| intern vs `std::set` | tie | tie | std 43% | std 35% | std 29% | std 32% |
| read file vs `std::string` | std 60% (1.156e+05/4.659e+04) | std 62% (1.240e+05/4.668e+04) | std 15% | std 16% | std 18% | std 7% |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 60% (16.8/6.8) | std 60% (14.6/5.8) | **mystr 19%** | **mystr 18%** | std 7% | std 10% |
| builder (reserved) vs `+=` (reserved) | std 59% (11.1/4.5) | std 55% (9.6/4.3) | std 12% | std 13% | std 9% | std 16% |
| new vs `std::string` | **mystr 48%** (15.0/29.1) | **mystr 60%** (12.8/32.3) | **mystr 18%** | **mystr 14%** | std 39% | std 39% |
| push_str vs `string()` | **mystr 51%** (17.3/35.2) | **mystr 60%** (16.5/41.0) | **mystr 16%** | **mystr 17%** | std 26% | std 31% |
| fmt (vsnprintf) vs `snprintf` | std 9% (74.3/67.3) | std 10% (73.9/66.2) | std 30% | std 32% | std 49% | std 54% |
| fmt (vsnprintf) vs `std::format` | n/a | std 58% (73.7/31.2) | n/a | tie | n/a | std 6% |
| concat vs `to_string` | std 40% (74.5/44.7) | std 81% (74.0/13.7) | std 71% | std 72% | std 64% | std 82% |
| eq vs `==` | **mystr 17%** (2.0/2.4) | **mystr 13%** (2.0/2.3) | std 31% | std 22% | std 6% | std 8% |
| cmp vs `compare` | **mystr 17%** (2.0/2.4) | **mystr 13%** (2.0/2.3) | std 16% | std 16% | tie | **mystr 5%** |
| hash (miss) | std 47% (58.5/30.8) | std 42% (58.7/34.1) | **mystr 21%** | **mystr 20%** | std 63% | std 64% |
| **hash cached (hit)** | **mystr 79%** (0.8/3.9) | **mystr 79%** (0.8/3.8) | **mystr 96%** | **mystr 96%** | **mystr 78%** | **mystr 79%** |
| sort vs `std::sort` | **mystr 26%** (62.5/83.9) | **mystr 32%** (62.4/92.2) | std 15% | std 6% | std 25% | std 17% |
| intern vs `std::set` | std 48% (257.6/134.3) | std 49% (256.6/130.5) | std 60% | std 59% | std 61% | std 59% |
| read file vs `std::string` | std 59% (1.172e+05/4.859e+04) | std 55% (1.025e+05/4.624e+04) | std 14% | std 14% | std 11% | std 14% |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
