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

Fairness, kept by the harness (do not undo it):
- insert: both sides reserve first (`mystr_map_reserve`, `reserve`). std also
  frees its previous map's nodes inside the call; the arena needs no free.
  Say so on the page.
- find hit has two rows. "stored key": mystr looks up the MyStr* it stored
  (hash cached in the string, matched by offset, no byte compare), its
  intended use. "bytes": `mystr_map_get_view` on std's own strings, hashed
  and compared every call as std does: the like-for-like row.
- find miss: the missing keys are made once (outside the timing); both
  sides hash them per call, mystr by view.
- `--checks` runs every map row pair and fails unless both sides return
  the same checksum: a new row must be added to `map_rows_agree` too.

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

Measure a design change on CI as well (`perf-ab.yml`, `ci_ab.py 'label'`,
rows `map `) on macos-latest, ubuntu-latest and windows-latest: the M1 alone
missed what an x86 cache does. Measured and kept: linear probing with the
hash in each 16-byte slot, a 60% ceiling. Measured and dropped (Dec 2026):
an 80% ceiling (hits 30-55% slower), Robin Hood order (misses +2-8%, hits
5-12% slower). A ceiling only changes the table where it crosses a power of
two: 50% and 60% gave the same 131,072 slots for 50,000 keys.

Iteration goes through the table's occupancy bitmap (one bit per slot): the
inline `mystr_map_walk_next` drains a 64-slot word with a bit scan, so it
costs the entries, not the table's size, and should be several times ahead of
`std::unordered_map`'s bucket chain. A row at or below 1x means the bitmap
was not kept in step (a put, remove, backshift or grow missed a bit) or the
walk stopped inlining; check that before believing the number. A find or
insert row below 1x is a regression in the probe or growth path. Do not call
a row a win from one pass: five runs, and a row whose range does not clear 1x
carries the dagger, not a win.
