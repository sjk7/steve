#!/usr/bin/env python3
"""Median of several mystr_bench_test runs, one TSV row per (size, operation).

    median_runs.py <dir>        reads <dir>/run*.txt, writes TSV to stdout

Columns: size, operation, mystr ns, other ns, median speedup, range of
speedups across the runs (min-max), number of runs. Each cell is the median
across whole runs, so one run that hit a warm or cold machine does not
decide a row.
"""
import re,statistics,sys,glob
runs=sorted(glob.glob(sys.argv[1]+'/run*.txt'))
data={}  # (section,op)->list of (m,s,sp)
order=[]
for f in runs:
    sec=None
    for line in open(f):
        m=re.match(r'--- pieces of (\d+) bytes',line)
        if m: sec=m.group(1); continue
        m=re.match(r'(.+?)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)x(?:\s+<-- slower)?\s*$',line)
        if m and sec:
            k=(sec,m.group(1).strip())
            if k not in data: data[k]=[]; order.append(k)
            data[k].append(tuple(float(x) for x in m.groups()[1:]))
for k in order:
    v=data[k]; ms=statistics.median(x[0] for x in v); ss=statistics.median(x[1] for x in v)
    sps=[x[2] for x in v]
    print(f"{k[0]}\t{k[1]}\t{ms:.1f}\t{ss:.1f}\t{statistics.median(sps):.2f}x\t{min(sps):.2f}-{max(sps):.2f}x\t{len(v)}")
