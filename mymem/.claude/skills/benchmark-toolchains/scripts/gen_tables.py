#!/usr/bin/env python3
"""Turn captured benchmark output into the mystr-vs-std tables.

    gen_tables.py [--build release|debug] <samples-dir> [<samples-dir>.b ...]

--build names the build the samples came from; it goes into every table's
heading, so a table pasted anywhere still says which build it measured.

Each input is one run of mystr_bench_test. Give several per configuration and
the row is the *median* of them: a single run is not a measurement, and the
best-of rule cherry-picks whichever run happened to hit a warm cache.

Files are named <cut><std>.txt, e.g. clang23.txt, msvc17.txt, mingw23.txt.
Rows whose two runs disagree by more than 1.5x are reported as `unstable`
instead of a number - see UNSTABLE below.
"""

import glob
import math
import re
import statistics
import sys

CONFIGS = [
    ("clang", "17"), ("clang", "23"),
    ("MSVC", "17"), ("MSVC", "23"),
    ("MinGW", "17"), ("MinGW", "23"),
]
TAG = {"clang": "clang", "MSVC": "msvc", "MinGW": "mingw"}

# Rows that are noise, not a result: reported `unstable`, never a winner.
# `write file` was here while it varied up to 4x between runs of the same
# binary (the filesystem flushing on one side's turn). The bench now times
# the two sides of a file row alternately, 50 runs each, and ten runs of it
# agreed within 0.90-1.09x, so it is measured again.
UNSTABLE = set()

TITLE = {
    "find (hit) vs find": "find (hit) vs `find`",
    "find (miss) vs find": "find (miss) vs `find`",
    "find_from (hit) vs find(pos)": "find_from (hit) vs `find(s, pos)`",
    "find_from (miss) vs find(pos)": "find_from (miss) vs `find(s, pos)`",
    "rfind (hit) vs rfind": "rfind (hit) vs `rfind`",
    "rfind (miss) vs rfind": "rfind (miss) vs `rfind`",
    "find_char (hit) vs find(char)": "find_char (hit) vs `find(char)`",
    "find_char (miss) vs find(char)": "find_char (miss) vs `find(char)`",
    "rfind_char (hit) vs rfind(char)": "rfind_char (hit) vs `rfind(char)`",
    "rfind_char (miss) vs rfind(char)": "rfind_char (miss) vs `rfind(char)`",
    "find_any (hit) vs find_first_of": "find_any (hit) vs `find_first_of`",
    "find_any (miss) vs find_first_of": "find_any (miss) vs `find_first_of`",
    "contains (hit) vs contains": "contains (hit) vs `contains`",
    "contains (miss) vs contains": "contains (miss) vs `contains`",
    "starts_with (hit) vs starts_with": "starts_with (hit) vs `starts_with`",
    "starts_with (miss) vs starts_with": "starts_with (miss) vs `starts_with`",
    "ends_with (hit) vs ends_with": "ends_with (hit) vs `ends_with`",
    "ends_with (miss) vs ends_with": "ends_with (miss) vs `ends_with`",
    "builder vs +=": "builder vs `+=`",
    "builder (reserved) vs += (reserved)": "builder (reserved) vs `+=` (reserved)",
    "new vs std::string": "new vs `std::string`",
    "push_str vs string()": "push_str vs `string()`",
    "fmt vs snprintf": "fmt vs `snprintf`",
    "fmt vs std::format": "fmt vs `std::format`",
    "concat vs to_string": "concat vs `+ to_string +`",
    "from_i64 vs to_string": "from_i64 vs `to_string(long long)`",
    "from_i32 vs to_string": "from_i32 vs `to_string(int)`",
    "from_u32 vs to_string": "from_u32 vs `to_string(unsigned)`",
    "eq vs ==": "eq vs `==`",
    "cmp vs compare": "cmp vs `compare`",
    "hash vs std::hash": "hash (make + hash) vs `std::hash`",
    "hash cached vs std::hash": "**hash again (cached)** vs `std::hash`",
    "sort (mystr_sort) vs std::sort": "sort (`mystr_sort`, C API) vs `std::sort`",
    "sort (std::sort+cmp) vs std::sort": "sort (`std::sort`) vs `std::sort`",
    "intern vs std::unordered_set": "intern vs `std::unordered_set`",
    "read file vs std::string": "read file vs `std::string`",
    "write file vs std::string": "write file vs `std::string`",
    "find vs find": "find vs `find`",
    "find_from vs find(pos)": "find_from vs `find(s, pos)`",
    "rfind vs rfind": "rfind vs `rfind`",
    "find_char vs find(char)": "find_char vs `find(char)`",
    "rfind_char vs rfind(char)": "rfind_char vs `rfind(char)`",
    "find_any vs find_first_of": "find_any vs `find_first_of`",
    "contains vs contains": "contains vs `contains` (C++23; else `find`)",
    "starts_with vs starts_with": "starts_with vs `starts_with` (C++20; else `compare`)",
    "ends_with vs ends_with": "ends_with vs `ends_with` (C++20; else `compare`)",
    "count vs find loop": "count vs a `find` loop",
    "eq_cstr vs == const char*": "eq_cstr vs `== const char*`",
    "cmp_lex vs compare": "cmp_lex vs `compare`",
    "eq_nocase vs std::equal": "eq_nocase vs `std::equal` (ASCII fold)",
    "cmp_nocase vs lexicographical_compare": "cmp_nocase vs `lexicographical_compare` (ASCII fold)",
    "substr vs substr": "substr vs `substr`",
    "join vs reserve+append": "join vs `reserve` + `append`",
    "to_upper vs std::transform": "to_upper vs `std::transform`",
    "to_lower vs std::transform": "to_lower vs `std::transform`",
    "to_i64 vs stoll": "to_i64 vs `stoll`",
    "to_u64 vs stoull": "to_u64 vs `stoull`",
    "to_double vs stod": "to_double vs `stod`",
    "to_i64 vs from_chars": "to_i64 vs `from_chars`",
    "to_u64 vs from_chars": "to_u64 vs `from_chars`",
    "slice_to_i64 vs from_chars": "slice_to_i64 vs `from_chars`",
    "slice_to_u64 vs from_chars": "slice_to_u64 vs `from_chars`",
    "to_double vs from_chars": "to_double vs `from_chars`",
    "slice_to_double vs from_chars": "slice_to_double vs `from_chars`",
    "sub vs string_view::substr": "sub vs `string_view::substr`",
    "trim vs string_view trim": "trim vs `string_view` trim",
    "trim_left vs string_view trim": "trim_left vs `string_view` trim",
    "trim_right vs string_view trim": "trim_right vs `string_view` trim",
    "slice_trim vs string_view trim": "slice_trim vs `string_view` trim",
    "from_slice vs string(string_view)": "from_slice vs `string(string_view)`",
    "intern_slice vs unordered_set": "intern_slice vs `std::unordered_set`",
    "split vs string_view split": "split vs `string_view` split",
    "split_next vs find loop": "split_next vs a `find` loop",
}
ORDER = list(TITLE)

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


def _rel_spread(vals):
    lo, hi = min(vals), max(vals)
    return (hi - lo) / lo if lo > 0 else 0.0


def num(x):
    return f"{x:.3e}" if x >= 1e4 else f"{x:.1f}"


def cell(value, cut, op):
    if value is None:
        return "n/a"
    if op in UNSTABLE:
        return "unstable"
    m, s, n, spread = value
    # Report how many times faster the winner is, not a percentage of the
    # loser's time. A percentage compresses the top end (60% off is 2.5x,
    # 96% off is 25x) and reads as "60 times faster" to anyone skimming.
    noisy = spread > 0.15
    if abs(m - s) / max(m, s) < 0.03:
        return "tie~" if noisy else "tie"
    ahead = m < s
    ratio = max(m, s) / min(m, s)
    win = "**mystr**" if ahead else "std"
    body = f"{win} {ratio:.2f}x"
    if noisy:
        body += "~"
    if cut == "clang":
        body += f" ({num(m)}/{num(s)})"
    return body


def gap(data, section, op):
    """How far apart the two sides are on a row, whoever wins: the mean of
    |log(std / mystr)| over the columns that measured it. A 2x win either way
    counts the same, and 0 is a tie everywhere. Rows sort on it, largest
    first, so the biggest differences head each table."""
    logs = []
    for c, s in CONFIGS:
        v = data[(c, s)].get((section, op))
        if v is not None and v[0] > 0 and v[1] > 0 and op not in UNSTABLE:
            logs.append(abs(math.log(v[1] / v[0])))
    return sum(logs) / len(logs) if logs else 0.0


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


def main(dirs, build):
    data = {}
    for cut, std in CONFIGS:
        tag = TAG[cut]
        files = []
        for d in dirs:
            # Accept clang20.txt, clang20.b.txt and clang20.1.txt alike: every
            # run of the same configuration is one more sample.
            files += sorted(glob.glob(f"{d}/{tag}{std}.*.txt")) + sorted(
                glob.glob(f"{d}/{tag}{std}.txt"))
        merged = {}
        if files:
            parses = [parse(f) for f in files if parse(f)]
            for key in parses[0]:
                vals = [p[key] for p in parses if key in p]
                ms = [v[0] for v in vals]
                ss = [v[1] for v in vals]
                # The ratio is taken from the medians, and its reliability is
                # the worst run-to-run spread of the two sides: a ratio built
                # from numbers that moved 40% between runs is not a ratio.
                spread = max(_rel_spread(ms), _rel_spread(ss))
                merged[key] = (statistics.median(ms), statistics.median(ss),
                               len(vals), spread)
        data[(cut, std)] = merged

    when = stamps(dirs)
    if when:
        # Every bench.sh header is "YYYY-MM-DD HH:MM:SS ZONE  cut  cut C++NN"
        # on one line and the machine on the next; take the date from the
        # first and the machine from its own header.
        # Each header is "YYYY-MM-DD HH:MM:SS ZONE  cut  cut C++NN": keep the
        # whole stamp, not just the date, so a table says when it was measured.
        stamps_all = sorted(" ".join(w.split()[:3]) for w in when)
        machine = _machine(dirs)
        per = len(when) // 6 if len(when) >= 6 else len(when)
        first, last = stamps_all[0], stamps_all[-1]
        print(f"<!-- {len(when)} runs, {first} to {last} -->")
        span = first if first == last else f"{first} to {last}"
        print(f"Generated {span} on {machine}: {len(when)} runs, "
              f"median of {per} per configuration.")
        print()

    tag = f" — {build} build" if build else ""
    for section, label in [
        ("sso", f"## 8-byte pieces (SSO){tag}"),
        ("big", f"## 64-byte pieces (non-SSO / heap){tag}"),
    ]:
        print(label)
        print()
        print("| operation | clang C++17 | clang C++23 | MSVC C++17 | MSVC C++23 "
              "| MinGW C++17 | MinGW C++23 |")
        print("|---|---|---|---|---|---|---|")
        # Largest difference first (see gap); ties keep the ORDER above.
        ops = sorted(ORDER, key=lambda o: -gap(data, section, o))
        for op in ops:
            cells = [cell(data[(c, s)].get((section, op)), c, op) for c, s in CONFIGS]
            print(f"| {TITLE[op]} | " + " | ".join(cells) + " |")
        print()
        print(f"{build.capitalize() + ' build. ' if build else ''}"
              "Winner over the loser; ns in parentheses for clang, mystr/std. "
              "Rows are sorted by the size of the difference, averaged over "
              "the columns, largest first, whichever side wins.")
        print()


if __name__ == "__main__":
    args = sys.argv[1:]
    build = ""
    if len(args) >= 2 and args[0] == "--build":
        build, args = args[1], args[2:]
    if not args:
        sys.exit(__doc__)
    main(args, build)
