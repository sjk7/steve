#!/usr/bin/env python3
"""One piece size of a median_runs.py TSV as a markdown table, worst first.

    worst_first_table.py <tsv> <other-name> <runs> <size>

A search timed as "(hit)" and "(miss)" stays together, hit first, the pair
placed by the worse of its two speedups, so the table is still worst first
but a pair is never split. Losses (under 1x) are in bold.
"""
import re, sys
tsv, other, nruns, size = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
rows = [l.rstrip('\n').split('\t') for l in open(tsv)]
sel = [r for r in rows if r[0] == size]
def sp(r): return float(r[4][:-1])
def base(name): return re.sub(r' \((hit|miss)\)', '', name)
# A search's hit and miss rows stay together, hit first, placed by the worse
# of the two, so the table is still worst first but a pair is never split.
groups = {}
for r in sel: groups.setdefault(base(r[1]), []).append(r)
order = sorted(groups.values(), key=lambda g: (min(sp(r) for r in g), base(g[0][1])))
out = [f'| operation | mystr ns | {other} ns | speedup | range ({nruns} runs) |', '|---|---:|---:|---:|---:|']
for g in order:
    for r in sorted(g, key=lambda r: '(miss)' in r[1]):
        lose = sp(r) < 1.0
        op = f'**{r[1]}**' if lose else r[1]
        spc = f'**{r[4]}**' if lose else r[4]
        out.append(f'| {op} | {r[2]} | {r[3]} | {spc} | {r[5]} |')
print('\n'.join(out))
