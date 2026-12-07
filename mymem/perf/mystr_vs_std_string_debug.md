# mystr vs std::string — debug

50,000 calls per operation, best of 5 after 4 warm-ups. Both sides are
unoptimised: a Debug library and a harness built to match
(`-DMYMEM_BENCH_UNOPTIMISED=ON`).

`ns` in parentheses for clang (mystr/std). A `tie` is under 3%. MSVC and
MinGW run under Wine and are not comparable to clang's native arm64.

`write file` is reported `unstable`, not measured: it varied up to 4x between
runs.

## 8-byte pieces (SSO)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 28% (19.8/14.3) | std 31% (19.7/13.5) | std 45% | std 91% | **mystr 65%** | **mystr 64%** |
| builder (reserved) vs `+=` (reserved) | std 31% (19.4/13.3) | std 28% (18.6/13.3) | std 48% | std 46% | **mystr 70%** | **mystr 67%** |
| new vs `std::string` | std 53% (23.4/10.9) | std 53% (22.4/10.5) | **mystr 89%** | **mystr 89%** | **mystr 38%** | **mystr 36%** |
| push_str vs `string()` | tie | tie | **mystr 88%** | **mystr 89%** | **mystr 49%** | **mystr 44%** |
| fmt (vsnprintf) vs `snprintf` | std 22% (106.3/83.3) | std 24% (108.8/82.4) | **mystr 23%** | **mystr 23%** | **mystr 4%** | std 9% |
| fmt (vsnprintf) vs `std::format` | n/a | **mystr 86%** (103.9/742.7) | n/a | **mystr 68%** | n/a | **mystr 74%** |
| concat vs `to_string` | **mystr 30%** (108.0/154.8) | **mystr 35%** (104.3/159.6) | **mystr 40%** | **mystr 44%** | **mystr 76%** | **mystr 73%** |
| eq vs `==` | **mystr 68%** (5.6/17.5) | **mystr 72%** (4.9/17.3) | **mystr 64%** | **mystr 64%** | **mystr 82%** | **mystr 80%** |
| cmp vs `compare` | **mystr 81%** (5.3/28.0) | **mystr 81%** (4.8/25.8) | **mystr 63%** | **mystr 63%** | **mystr 78%** | **mystr 76%** |
| hash (miss) | std 49% (56.6/28.9) | std 44% (50.9/28.7) | **mystr 86%** | **mystr 85%** | **mystr 20%** | **mystr 17%** |
| **hash cached (hit)** | **mystr 89%** (3.1/28.3) | **mystr 89%** (3.1/27.4) | **mystr 84%** | **mystr 84%** | **mystr 70%** | **mystr 68%** |
| sort vs `std::sort` | **mystr 77%** (132.3/564.0) | **mystr 82%** (125.1/681.4) | **mystr 81%** | **mystr 83%** | **mystr 75%** | **mystr 79%** |
| intern vs `std::set` | std 15% (788.0/667.8) | std 17% (791.1/657.8) | std 5% | **mystr 6%** | **mystr 47%** | **mystr 49%** |
| read file vs `std::string` | std 54% (1.031e+05/4.790e+04) | std 56% (1.110e+05/4.872e+04) | std 4% | std 13% | std 12% | std 10% |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.

## 64-byte pieces (non-SSO / heap)

| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 | MinGW C++11 | MinGW C++20 |
|---|---|---|---|---|---|---|
| builder vs `+=` | std 40% (25.0/14.9) | std 43% (26.1/14.8) | std 7% | tie | **mystr 45%** | **mystr 44%** |
| builder (reserved) vs `+=` (reserved) | std 35% (19.7/12.8) | std 36% (20.3/13.0) | std 23% | std 18% | **mystr 59%** | **mystr 52%** |
| new vs `std::string` | **mystr 32%** (33.7/49.7) | **mystr 37%** (31.3/49.8) | **mystr 90%** | **mystr 90%** | **mystr 25%** | **mystr 18%** |
| push_str vs `string()` | **mystr 42%** (35.7/61.9) | **mystr 40%** (36.5/61.3) | **mystr 89%** | **mystr 89%** | **mystr 23%** | **mystr 31%** |
| fmt (vsnprintf) vs `snprintf` | std 22% (104.9/81.4) | std 38% (134.2/83.8) | **mystr 23%** | **mystr 23%** | tie | std 4% |
| fmt (vsnprintf) vs `std::format` | n/a | **mystr 86%** (105.2/741.9) | n/a | **mystr 64%** | n/a | **mystr 72%** |
| concat vs `to_string` | **mystr 31%** (104.3/151.4) | **mystr 31%** (107.1/154.2) | **mystr 36%** | **mystr 42%** | **mystr 75%** | **mystr 71%** |
| eq vs `==` | **mystr 65%** (5.6/15.8) | **mystr 64%** (5.7/15.7) | **mystr 69%** | **mystr 69%** | **mystr 82%** | **mystr 79%** |
| cmp vs `compare` | **mystr 78%** (5.6/25.2) | **mystr 75%** (6.3/25.2) | **mystr 69%** | **mystr 68%** | **mystr 78%** | **mystr 76%** |
| hash (miss) | std 72% (338.2/94.9) | std 72% (339.7/93.5) | **mystr 71%** | **mystr 71%** | std 47% | std 52% |
| **hash cached (hit)** | **mystr 94%** (3.2/51.3) | **mystr 94%** (3.2/50.3) | **mystr 97%** | **mystr 97%** | **mystr 77%** | **mystr 75%** |
| sort vs `std::sort` | **mystr 72%** (143.3/504.3) | **mystr 79%** (131.9/617.8) | **mystr 80%** | **mystr 83%** | **mystr 66%** | **mystr 71%** |
| intern vs `std::set` | std 51% (1410.8/691.3) | std 52% (1435.8/689.3) | std 18% | std 7% | **mystr 15%** | **mystr 13%** |
| read file vs `std::string` | std 52% (1.032e+05/4.932e+04) | std 52% (1.104e+05/5.278e+04) | std 5% | std 21% | std 16% | std 21% |
| write file vs `std::string` | unstable | unstable | unstable | unstable | unstable | unstable |

Winner over the loser; ns in parentheses for clang, mystr/std.
