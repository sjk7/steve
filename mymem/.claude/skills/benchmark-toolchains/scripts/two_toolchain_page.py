#!/usr/bin/env python3
"""One page, two toolchains side by side, from two median_runs.py TSVs.

    two_toolchain_page.py <a-runs-dir> <a-name> <b-runs-dir> <b-name> \
        <page.md> <title> <env lines>

Per piece size: first the losses (a row under 1x in the median and in every
run, in either toolchain; bold), then every row worst first by its worse
toolchain. Each toolchain gets columns: mystr ns, std ns, speedup, range.
A row under 1x whose range reaches 1x is within noise and carries a dagger.
Reads <dir>/runs.tsv (made by run5.py). Any OS.
"""
import datetime, os, subprocess, sys


def commit():
    repo = os.environ.get('MYMEM_SOURCE_REPO')
    args = ['git', '-C', repo] if repo else ['git']
    try:
        head = subprocess.run(args + ['rev-parse', '--short', 'HEAD'],
                              capture_output=True, text=True,
                              check=True).stdout.strip()
        dirty = subprocess.run(args + ['status', '--porcelain'],
                               capture_output=True, text=True,
                               check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return 'unknown'
    return head + (' + uncommitted edits' if dirty else '')


def load(d):
    out = {}
    for line in open(os.path.join(d, 'runs.tsv'), encoding='utf-8'):
        f = line.rstrip('\n').split('\t')
        if len(f) >= 7:
            out[(f[0], f[1])] = f
    return out


def sp(r):
    return float(r[4].rstrip('x'))


def best(r):
    return max(float(x.rstrip('x')) for x in r[5].split('-'))


def loss(r):
    return sp(r) < 1.0 and best(r) < 1.0


def cells(r, ms=False):
    if r is None:
        return ['-'] * 4
    if ms:
        r = list(r)
        r[2] = f'{float(r[2]) / 1e6:.1f} ms'
        r[3] = f'{float(r[3]) / 1e6:.1f} ms'
    mark = '†' if sp(r) < 1.0 and best(r) >= 1.0 else ''
    s = f'{r[4]}{mark}'
    s = f'**{s}**' if loss(r) else s
    return [r[2], r[3], s, r[5]]


def main():
    if len(sys.argv) != 8:
        sys.exit(__doc__)
    da, na, db, nb, page, title, env = sys.argv[1:]
    a, b = load(da), load(db)
    keys = sorted(set(a) | set(b))
    nruns = max([int(r[6]) for r in list(a.values()) + list(b.values())] or [0])
    out = [f'# {title}\n\n',
           f'Date {datetime.datetime.now():%Y-%m-%d %H:%M}. {env}\n',
           f'Library and harness commit {commit()}. Median of {nruns} whole '
           f'runs per toolchain.\n',
           'A loss is a row under 1x in all runs (bold, listed first). A row '
           'under 1x whose range reaches 1x is within noise and carries a '
           'dagger (†).\n']
    head = ('| operation | ' + ' | '.join(
        f'{n} mystr ns | {n} std ns | {n} speedup | {n} range'
        for n in (na, nb)) + ' |\n|---|' + '---:|' * 8 + '\n')
    for size, label in (('64', '64-byte pieces'), ('8', '8-byte pieces (SSO)')):
        ops = [k[1] for k in keys if k[0] == size
               and not k[1].startswith('shakespeare')]
        def worst(op):
            return min(sp(r) for r in (a.get((size, op)), b.get((size, op)))
                       if r is not None)
        def row(op):
            return '| ' + ' | '.join([op] + cells(a.get((size, op)))
                                     + cells(b.get((size, op)))) + ' |\n'
        ops.sort(key=worst)
        lost = [op for op in ops if any(
            r is not None and loss(r)
            for r in (a.get((size, op)), b.get((size, op))))]
        out.append(f'\n## Losses, {label}\n\n')
        out.append(head + ''.join(row(op) for op in lost) if lost
                   else 'None.\n')
        out.append(f'\n## {label}\n\n' + head + ''.join(row(op) for op in ops))
    shake = [k for k in keys if k[1].startswith('shakespeare')]
    if shake:
        shake.sort(key=lambda k: min(sp(r) for r in (a.get(k), b.get(k))
                                     if r is not None))
        out.append('\n## Splitting shakespeare.txt (5.5 MB) by space\n\n'
                   'Per whole file, not per piece. Every row on both sides '
                   'produces the same pieces (checked: same count and same '
                   'content sums). Views make no strings; the string rows '
                   'make one per piece; interned makes one per distinct '
                   'word, against std::unordered_set.\n\n' + head.replace(' ns', ' time'))
        for k in shake:
            out.append('| ' + ' | '.join([k[1]] + cells(a.get(k), True)
                                          + cells(b.get(k), True)) + ' |\n')
    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(''.join(out))


main()
