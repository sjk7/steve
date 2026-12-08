#!/usr/bin/env python3
"""Turn the CI benchmark runs into perf/ci_bench.md.

    ci_bench_table.py <runs-dir> <output.md> [<commit-sha>]

<runs-dir> holds one file per run of mystr_bench_test, named
<toolchain>-<std>.<n>.txt (e.g. linux-gcc-17.1.txt, windows-msvc-23.3.txt),
as the GitHub Actions workflow writes them. Each figure is the median of a
configuration's runs.

The output has one table per toolchain: the operation, then one column per
C++ standard. Each cell is the winner and by how much. Rows are sorted by
the size of the difference, averaged over the two columns, largest first,
whichever side wins.
"""

import datetime
import glob
import math
import os
import re
import statistics
import sys

STANDARDS = ["17", "23"]
TOOLCHAINS = [
    ("linux-gcc", "Linux, gcc"),
    ("macos-clang", "macOS, Apple clang"),
    ("windows-msvc", "Windows, MSVC"),
]
ROW = re.compile(r"(.+?)\s{2,}([0-9.]+)\s+([0-9.]+)\s+([0-9.]+)x")


def parse(path):
    """{(size, operation): (mystr ns, std ns)} from one run's output."""
    out, size = {}, None
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            if "pieces of" in line:
                size = "8 B" if "8 bytes" in line else "64 B"
            m = ROW.match(line.strip() + "  ")
            if m and size:
                out[(size, m.group(1).strip())] = (float(m.group(2)),
                                                   float(m.group(3)))
    return out


def medians(files):
    """The median mystr and std ns of each row over several runs."""
    runs = [parse(f) for f in files]
    runs = [r for r in runs if r]
    if not runs:
        return {}
    merged = {}
    for key in runs[0]:
        vals = [r[key] for r in runs if key in r]
        merged[key] = (statistics.median(v[0] for v in vals),
                       statistics.median(v[1] for v in vals))
    return merged


def cell(value):
    if value is None:
        return "n/a"
    m, s = value
    if m <= 0 or s <= 0:
        return "n/a"
    if abs(m - s) / max(m, s) < 0.03:
        return "tie"
    ratio = max(m, s) / min(m, s)
    return f"**mystr** {ratio:.2f}x" if m < s else f"std {ratio:.2f}x"


def gap(cols, key):
    logs = [abs(math.log(c[key][1] / c[key][0])) for c in cols
            if key in c and c[key][0] > 0 and c[key][1] > 0]
    return sum(logs) / len(logs) if logs else 0.0


def main(runs_dir, out_path, sha):
    lines = []
    now = datetime.datetime.now(datetime.timezone.utc)
    lines.append("# mystr vs std::string: CI benchmark")
    lines.append("")
    commit = f" for commit `{sha[:10]}`" if sha else ""
    lines.append(f"Generated {now:%Y-%m-%d %H:%M} UTC by GitHub Actions{commit}, "
                 "on every push to `main`. Release builds; each figure is the "
                 "median of 3 runs of `mystr_bench_test`.")
    lines.append("")
    lines.append("**The number is the speedup ratio**: `2.00x` means the winner "
                 "took half the time, `tie` is under 3%. These are shared cloud "
                 "runners, so figures move more from push to push than on an "
                 "idle machine: read the direction, and treat small ratios as "
                 "ties. Compare down a column, not across toolchains. Rows are "
                 "sorted by the size of the difference, largest first, "
                 "whichever side wins. The local, 5-run reports are "
                 "[release](mystr_vs_std_string_release.md) and "
                 "[debug](mystr_vs_std_string_debug.md).")
    lines.append("")
    for tag, title in TOOLCHAINS:
        cols = []
        for std in STANDARDS:
            files = sorted(glob.glob(os.path.join(runs_dir, f"{tag}-{std}.*.txt")))
            cols.append(medians(files))
        lines.append(f"## {title}")
        lines.append("")
        if not any(cols):
            lines.append("No results: the build or the benchmark failed. See "
                         "the Actions run.")
            lines.append("")
            continue
        keys = []
        for c in cols:
            for k in c:
                if k not in keys:
                    keys.append(k)
        keys.sort(key=lambda k: -gap(cols, k))
        lines.append("| operation | " +
                     " | ".join(f"C++{s}" for s in STANDARDS) + " |")
        lines.append("|---|" + "---|" * len(STANDARDS))
        for k in keys:
            size, op = k
            cells = [cell(c.get(k)) for c in cols]
            lines.append(f"| {op} ({size}) | " + " | ".join(cells) + " |")
        lines.append("")
    with open(out_path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(lines))


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else "")
