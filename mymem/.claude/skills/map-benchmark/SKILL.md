---
name: map-benchmark
description: Benchmark the arena string map against std::unordered_map on the native toolchain, with the five whole runs and the table page the bench skill uses.
---

# Map benchmark

Use this when changing `mystr_map`, adding a map row, or reporting map speed.
The rules in `benchmark-toolchains` still apply: draw power, no parallel build,
`--checks` before timing, five whole runs, no numbers from a Debug library.

## Rows

The harness has synthetic rows (50,000 distinct keys, 8 and 64 bytes) and
Shakespeare rows (the distinct words of `mystr/testdata/shakespeare.txt`).
The timed operations are insert, find hit, find miss, remove and iterate,
each against `std::unordered_map<std::string, uint64_t>`. Keys and the maps are
built before the timed operation on both sides, so a row is not charged for
constructing either input set.

Run only the map rows while iterating:

    build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test --checks
    build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test --only "map " --quick
    build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test --only "map " --only "shakespeare map" --quick

The native baseline is Apple clang on the Mac; Release with LTO and C++23 is
the only page that counts for this comparison. Do not substitute the Debug
tree or a 17-standard tree for it.

## Page

Five whole runs into a fresh directory, then make the page in the same format
as the string benchmarks:

    rm -rf /tmp/map_runs && mkdir /tmp/map_runs
    for i in 1 2 3 4 5; do
      build/bench-clang-release-23/mystr/bindings/cpp/mystr_bench_test \
        --only "map " > /tmp/map_runs/run$i.txt
    done

Use the median runner for the TSV; the page is `perf/map_mac.md`, with the
native clang / Apple M1 / Release / median-of-5 header and the loudest losses
first. Always open the page with `code -r perf/map_mac.md` (the bench skill's
rule for generated pages).

## Judging a map change

An iteration row below 1x is a real loss on the synthetic rows: the C map
walks a 131,072-slot array of 16-byte slots, while `std::unordered_map` walks
its bucket chain. A find or insert row below 1x is a regression in the probe
or growth path. Do not call a row a win from one pass: five runs, and a row
whose range does not clear 1x carries the dagger, not a win.
