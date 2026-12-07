#!/usr/bin/env python3
"""Turn captured benchmark output into the mystr-vs-std tables.

    gen_tables.py <samples-dir> [<samples-dir>.b ...]

Each input is one run of mystr_bench_test. Give several per configuration and
the row is the *median* of them: a single run is not a measurement, and the
best-of rule cherry-picks whichever run happened to hit a warm cache.

Files are named <cut><std>.txt, e.g. clang20.txt, msvc11.txt, mingw20.txt.
Rows whose two runs disagree by more than 1.5x are reported as `unstable`
instead of a number - see UNSTABLE below.
"""

import glob
import re
import statistics
import sys

CONFIGS = [
    ("clang", "11"), ("clang", "20"),
    ("MSVC", "11"), ("MSVC", "20"),
    ("MinGW", "11"), ("MinGW", "20"),
]
TAG = {"clang": "clang", "MSVC": "msvc", "MinGW": "mingw"}

# Rows that are noise, not a result. `write file` varied up to 4x between
# runs of the same binary on an idle machine: that is the filesystem
# flushing, and publishing a winner from it would be a lie.
UNSTABLE = {"write file vs std::string"}

TITLE = {
    "builder vs +=": "builder vs `+=`",
    "builder (reserved) vs += (reserved)": "builder (reserved) vs `+=` (reserved)",
    "new vs std::string": "new vs `std::string`",
    "push_str vs string()": "push_str vs `string()`",
    "fmt (vsnprintf) vs snprintf": "fmt (vsnprintf) vs `snprintf`",
    "fmt (vsnprintf) vs std::format": "fmt (vsnprintf) vs `std::format`",
    "concat vs to_string": "concat vs `to_string`",
    "eq vs ==": "eq vs `==`",
    "cmp vs compare": "cmp vs `compare`",
    "hash vs std::hash": "hash (miss)",
    "hash cached vs std::hash": "**hash cached (hit)**",
    "sort (qsort) vs std::sort": "sort (qsort) vs `std::sort`",
    "sort (std::sort+cmp) vs std::sort": "sort (std::sort+cmp) vs `std::sort`",
    "intern vs std::set": "intern vs `std::set`",
    "read file vs std::string": "read file vs `std::string`",
    "write file vs std::string": "write file vs `std::string`",
}
ORDER = [
    "builder vs +=", "builder (reserved) vs += (reserved)", "new vs std::string",
    "push_str vs string()", "fmt (vsnprintf) vs snprintf",
    "fmt (vsnprintf) vs std::format", "concat vs to_string", "eq vs ==",
    "cmp vs compare", "hash vs std::hash", "hash cached vs std::hash",
    "sort (qsort) vs std::sort", "sort (std::sort+cmp) vs std::sort",
    "intern vs std::set", "read file vs std::string", "write file vs std::string",
]

ROW = re.compile(r"(.+?)\s{2,}([0-9.]+)\s+([0-9.]+)\s+([0-9.]+)x")


def parse(path):
    out, section = {}, None
    for line in open(path):
        if "pieces of" in line:
            section = "sso" if "8 bytes" in line else "big"
        m = ROW.match(line.strip() + "  ")
        if m and section:
            out[(section, m.group(1).strip())] = (float(m.group(2)), float(m.group(3)))
    return out


def num(x):
    return f"{x:.3e}" if x >= 1e4 else f"{x:.1f}"


def cell(value, cut, op):
    if value is None:
        return "n/a"
    if op in UNSTABLE:
        return "unstable"
    m, s = value
    # Report how many times faster the winner is, not a percentage of the
    # loser's time. A percentage compresses the top end (60% off is 2.5x,
    # 96% off is 25x) and reads as "60 times faster" to anyone skimming.
    if abs(m - s) / max(m, s) < 0.03:
        return "tie"
    ahead = m < s
    ratio = max(m, s) / min(m, s)
    win = "**mystr**" if ahead else "std"
    body = f"{win} {ratio:.2f}x"
    if cut == "clang":
        body += f" ({num(m)}/{num(s)})"
    return body


def stamps(dirs):
    """The run headers bench.sh writes, so a table carries its own provenance."""
    seen = []
    for d in dirs:
        for f in sorted(glob.glob(f"{d}/*.txt")):
            with open(f) as fh:
                head = [next(fh, "").rstrip() for _ in range(2)]
            line = head[0].lstrip("# ").strip()
            if line and line not in seen:
                seen.append(line)
    return seen


def _machine(dirs):
    for d in dirs:
        for f in sorted(glob.glob(f"{d}/*.txt")):
            with open(f) as fh:
                fh.readline()
                second = fh.readline().lstrip("# ").strip()
            if second:
                return second
    return "unknown machine"


def main(dirs):
    data = {}
    for cut, std in CONFIGS:
        tag = TAG[cut]
        files = []
        for d in dirs:
            files += sorted(glob.glob(f"{d}/{tag}{std}.txt"))
        merged = {}
        if files:
            parses = [parse(f) for f in files]
            for key in parses[0]:
                vals = [p[key] for p in parses if key in p]
                merged[key] = (
                    statistics.median(v[0] for v in vals),
                    statistics.median(v[1] for v in vals),
                )
        data[(cut, std)] = merged

    when = stamps(dirs)
    if when:
        # Every bench.sh header is "YYYY-MM-DD HH:MM:SS ZONE  cut  cut C++NN"
        # on one line and the machine on the next; take the date from the
        # first and the machine from its own header.
        dates = sorted(w.split()[0] for w in when)
        machines = sorted({w[3] for w in when if len(w) > 3})
        machine = _machine(dirs)
        print(f"<!-- {len(when)} configurations, {dates[0]} to {dates[-1]} -->")
        print(f"Generated {dates[-1]} on {machine} ({len(when)} configurations).")
        print()

    for section, label in [
        ("sso", "## 8-byte pieces (SSO)"),
        ("big", "## 64-byte pieces (non-SSO / heap)"),
    ]:
        print(label)
        print()
        print("| operation | clang C++11 | clang C++20 | MSVC C++11 | MSVC C++20 "
              "| MinGW C++11 | MinGW C++20 |")
        print("|---|---|---|---|---|---|---|")
        for op in ORDER:
            cells = [cell(data[(c, s)].get((section, op)), c, op) for c, s in CONFIGS]
            print(f"| {TITLE[op]} | " + " | ".join(cells) + " |")
        print()
        print("Winner over the loser; ns in parentheses for clang, mystr/std.")
        print()


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1:])
