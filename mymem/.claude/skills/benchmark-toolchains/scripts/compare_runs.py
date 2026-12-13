#!/usr/bin/env python3
"""Two median_runs.py TSVs side by side, biggest change first.

    compare_runs.py <before.tsv> <after.tsv> [<size>...]

One row per (size, operation): mystr ns before and after, speedup against
std before and after, and the change in speedup (after / before). Rows are
ordered worst first by the speedup after; a row that was a loss and is now a
win is marked FIXED, a row that got worse by more than 10% is marked WORSE,
and a loss that remains is in bold. Sizes limit the rows (default: all).
"""
import sys


def load(path):
    rows = {}
    for line in open(path):
        f = line.rstrip('\n').split('\t')
        rows[(f[0], f[1])] = (float(f[2]), float(f[3]), float(f[4][:-1]))
    return rows


args = sys.argv[1:]
before, after, sizes = load(args[0]), load(args[1]), args[2:]
out = []
for k, (m1, s1, x1) in after.items():
    if sizes and k[0] not in sizes or k not in before:
        continue
    m0, s0, x0 = before[k]
    out.append((x1, k, m0, m1, x0, x1))
out.sort()
print('| size | operation | mystr ns before | after | speedup before '
      '| after | change | |')
print('|---:|---|---:|---:|---:|---:|---:|---|')
for _, k, m0, m1, x0, x1 in out:
    ch = x1 / x0
    note = ('FIXED' if x0 < 1 <= x1 else 'WORSE' if ch < 0.9 else '')
    sp = f'**{x1:.2f}x**' if x1 < 1 else f'{x1:.2f}x'
    print(f'| {k[0]} B | {k[1]} | {m0:,.1f} | {m1:,.1f} | {x0:.2f}x | '
          f'{sp} | {ch:.2f}x | {note} |')
