#!/usr/bin/env python3
"""A/B one benchmark row (or a few) between two binaries, alternating runs.

    ab_rows.py <old-exe> <new-exe> <only-text> [rounds=5]

Runs `<exe> --only <only-text>` for old, new, old, new, ... and prints, per
size and row, the range and median of mystr ns and of the speedup against
std for each binary. Alternating keeps drift (heat, other load) from
landing on one side. Same rules as any timed run: mains power, nothing else
running, no building meanwhile.
"""
import re, statistics, subprocess, sys

old, new, only = sys.argv[1:4]
rounds = int(sys.argv[4]) if len(sys.argv) > 4 else 5
data = {}  # (size, row) -> {'old': [(ns, x)], 'new': [...]}
order = []
for _ in range(rounds):
    for tag, exe in (('old', old), ('new', new)):
        out = subprocess.run([exe, '--only', only], capture_output=True,
                             text=True, timeout=600).stdout
        size = None
        last = None  # the row above, for its "(ns, 3 dp)" companion line
        for line in out.splitlines():
            m = re.match(r'--- pieces of (\d+) bytes', line)
            if m:
                size = m.group(1)
                continue
            m = re.match(r'(.+?)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)x', line)
            if m and size and m.group(1).strip() == '(ns, 3 dp)':
                # Under a row whose times are both under 2 ns: the same
                # times to 3 dp. Not a row: it refines the one above, and
                # comes only in the runs where that row is under 2 ns.
                if last:
                    data[last][tag][-1] = (float(m.group(2)),
                                           float(m.group(4)))
                continue
            if m and size:
                k = (size, m.group(1).strip())
                last = k
                if k not in data:
                    data[k] = {'old': [], 'new': []}
                    order.append(k)
                data[k][tag].append((float(m.group(2)), float(m.group(4))))


def cell(v, i, unit):
    xs = [t[i] for t in v]
    if not xs:
        return '-'  # the row came from the other binary only
    dp = 2 if statistics.median(xs) < 2.0 else 1  # sub-2 ns rows, 3dp-fed
    return (f'{statistics.median(xs):,.{dp}f}{unit} '
            f'({min(xs):,.{dp}f}-{max(xs):,.{dp}f})')


print('| size | row | old mystr ns | new mystr ns | old speedup '
      '| new speedup |')
print('|---:|---|---:|---:|---:|---:|')
for k in order:
    o, n = data[k]['old'], data[k]['new']
    print(f'| {k[0]} B | {k[1]} | {cell(o, 0, "")} | {cell(n, 0, "")} | '
          f'{cell(o, 1, "x")} | {cell(n, 1, "x")} |')
