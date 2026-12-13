#!/usr/bin/env python3
"""Two median_runs.py TSVs side by side, biggest change first.

    compare_runs.py <before.tsv> <after.tsv> [<size>...]
    compare_runs.py --page <title> <before.tsv> <after.tsv> [<size>...]

One row per (size, operation): mystr ns before and after, speedup against
std before and after, and the change in speedup (after / before). Rows are
ordered worst first by the speedup after; a row that was a loss and is now a
win is marked FIXED, a row that got worse by more than 10% is marked WORSE,
and a loss that remains is in bold. Sizes limit the rows (default: all).

--page writes a whole page instead of the table: the title, the date and
time, the two runs' first and last file times (when each set was made) and
their row counts, then the table.
"""
import datetime, os, sys


def num_rows(tsv):

    with open(tsv) as f:
        return len(f.readlines())


def span(tsv):

    d = os.path.dirname(os.path.abspath(tsv))
    best, worst = {}, {}
    for name in os.listdir(d):
        if name.startswith('run') and name.endswith('.txt'):
            t = os.path.getmtime(os.path.join(d, name))
            best[name], worst[name] = t, t
    if not best:
        return f'{tsv} has no run*.txt files, so its time is unknown'
    fmt = '%Y-%m-%d %H:%M:%S'
    first = datetime.datetime.fromtimestamp(min(best.values())).strftime(fmt)
    last = datetime.datetime.fromtimestamp(max(worst.values())).strftime(fmt)
    return f'`{os.path.abspath(tsv)}`: runs made {first} to {last}'


def page(title, before, after):

    print(f'# {title}\n')
    print(f'Date {datetime.datetime.now():%Y-%m-%d %H:%M}. '
          'Median of 5 whole runs, before and after.\n')
    print(f'Before: {span(before)}.\n')
    print(f'After: {span(after)}.\n')
    print(f'Rows: {num_rows(before)} before, {num_rows(after)} after.')
    print('Version differences count here too: an older run set may hold rows '
          'the\nlibrary no longer has, or measure code that has since '
          'changed.\n')
    print('Rows ordered worst first by the speedup after. WORSE: the speedup '
          'fell more than 10%.\n')
    print('Bold: under 1x in all 5 after runs. A row under 1x whose range '
          'reaches 1x is within noise, not a loss.\n')
    old, new = set(load(before)), set(load(after))
    for label, keys in (('Only in the before runs (not compared)',
                         old - new),
                        ('Only in the after runs (not compared)',
                         new - old)):
        if keys:
            print(f'{label}: '
                  + ', '.join(f'{k[1]} ({k[0]} B)' for k in sorted(keys)))
            print()


def load(path):
    rows = {}
    for line in open(path):
        f = line.rstrip('\n').split('\t')
        rows[(f[0], f[1])] = (float(f[2]), float(f[3]), float(f[4][:-1]), f[5])
    return rows


def best_after(row):
    """The best speedup of the after runs: 1x or more means it is noise."""

    return max(float(x.rstrip('x')) for x in row[3].split('-'))


args = sys.argv[1:]
if args[:1] == ['--page']:
    if len(args) < 4:
        sys.exit(__doc__)
    title, before_tsv, after_tsv, sizes = args[1], args[2], args[3], args[4:]
    page(title, before_tsv, after_tsv)
else:
    before_tsv, after_tsv, sizes = args[0], args[1], args[2:]
before, after = load(before_tsv), load(after_tsv)
out = []
for k, (m1, s1, x1, r1) in after.items():
    if sizes and k[0] not in sizes or k not in before:
        continue
    m0, s0, x0, _ = before[k]
    out.append((x1, k, m0, m1, x0, x1))
after_ranges = {k: r for k, (_, _, _, r) in after.items()}
out.sort()
if args[:1] == ['--page']:
    print()
tbl = []
tbl.append('| size | operation | mystr ns before | after | speedup before '
           '| after | change | |')
tbl.append('|---:|---|---:|---:|---:|---:|---:|---|')
for _, k, m0, m1, x0, x1 in out:
    ch = x1 / x0
    note = ('FIXED' if x0 < 1 <= x1 else 'WORSE' if ch < 0.9 else '')
    # A "loss" needs the after runs to be under 1x too, not just the median.
    lost = x1 < 1 and best_after(after_ranges[k]) < 1.0
    sp = f'**{x1:.2f}x**' if lost else f'{x1:.2f}x'
    tbl.append(f'| {k[0]} B | {k[1]} | {m0:,.1f} | {m1:,.1f} | {x0:.2f}x | '
               f'{sp} | {ch:.2f}x | {note} |')
print('\n'.join(tbl))
print()
if any('†' in line for line in tbl):
    print('**†**: the median is under 1x but some run reached it (noise).')
