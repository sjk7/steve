#!/usr/bin/env python3
"""Rows of a median_runs.py TSV as a markdown table, worst first.

    worst_first_table.py [--composed] <tsv> <other-name> <runs> <size>
    worst_first_table.py --losses [--composed] <tsv> <other-name> <runs> <size> [<size>...]

--composed lists the operations std::string has no single call for (trim,
split, replace_all, cut, ...), compared against the loop a caller would
write; without it, only the direct comparisons are listed.

The first form is one piece size's full table. A search timed as "(hit)" and
"(miss)" stays together, hit first, the pair placed by the worse of its two
speedups, so the table is still worst first but a pair is never split.

--losses prints only the rows under 1x, largest loss first, from every size
named (with a size column when there is more than one), or "None." when
there are none. A row whose 5-run range reaches 1x is within noise and is
not a loss: it is left out of --losses, and listed unchanged in a full table
(a dagger marks it). Times get thousands separators.
"""
import re, sys

args = sys.argv[1:]
losses = args[:1] == ['--losses']
if losses:
    args = args[1:]
composed = '--composed' in args
args = [a for a in args if a != '--composed']
tsv, other, nruns, sizes = args[0], args[1], args[2], args[3:]
rows = [l.rstrip('\n').split('\t') for l in open(tsv)]
# Operations std::string has no single call for: the std side is what a
# caller would write (a find loop, a string_view trim, a split loop). They are
# a section of their own, not mixed into the direct comparisons. By default
# only the direct rows are listed; --composed lists only these.
COMPOSED = ('trim', 'slice_trim', 'split', 'replace_all', 'replace_first',
            'cut', 'rcut', 'fields', 'lines', 'count', 'join', 'intern')
rows = [r for r in rows if r[1].startswith(COMPOSED) == composed]


def sp(r): return float(r[4][:-1])


def best(r):

    if len(r) < 6:
        return sp(r)
    return max(float(x.rstrip('x')) for x in r[5].split('-'))


def is_loss(r):
    """Under 1x in the median and in every run, i.e. outside the noise."""

    return sp(r) < 1.0 and best(r) < 1.0


def base(name): return re.sub(r' \((hit|miss)\)', '', name)
def ns(x):
    """A time, keeping the 3 decimals median_runs gives a sub-nanosecond row."""

    v = float(x)
    return f'{v:,.3f}' if 0.0 < v < 2.0 else f'{v:,.1f}'


def cells(r):
    spc = r[4]
    if is_loss(r) and not best(r) >= 1.0:
        spc = f'**{spc}**'
    elif sp(r) < 1.0:
        spc = f'{spc} †'  # within noise: some run won
    return [r[1], ns(r[2]), ns(r[3]), spc, r[5] if len(r) > 5 else '']


head = ['operation', 'mystr ns', f'{other} ns', 'speedup', f'range ({nruns} runs)']
align = ['---', '---:', '---:', '---:', '---:']
if losses:
    sel = sorted((r for r in rows if r[0] in sizes and is_loss(r)),
                 key=lambda r: (sp(r), r[1]))
    many = len(sizes) > 1
    if many:
        head, align = ['size'] + head, ['---:'] + align
    out = []
    for r in sel:
        out.append(([f'{r[0]} B'] if many else []) + cells(r))
    if not out:
        print('None.')
        sys.exit(0)
else:
    sel = [r for r in rows if r[0] == sizes[0]]
    groups = {}
    for r in sel:
        groups.setdefault(base(r[1]), []).append(r)
    order = sorted(groups.values(),
                   key=lambda g: (min(sp(r) for r in g), base(g[0][1])))
    out = [cells(r) for g in order
           for r in sorted(g, key=lambda r: '(miss)' in r[1])]
lines = ['| ' + ' | '.join(head) + ' |', '|' + '|'.join(align) + '|']
lines += ['| ' + ' | '.join(c) + ' |' for c in out]
print('\n'.join(lines))
