#!/usr/bin/env python3
"""A page of one label's rows, mystr::Str against std::string, worst first.

    str_page.py <runs-dir> <page.md> <title> <env lines> <label> [label...]

The runs come from median_runs.py (<runs-dir>/run*.txt, five runs); a row is
kept when its operation label contains one of the given labels (default:
"[Str]", the class rows). Each size gets its losses (under 1x in every run,
bold, first) then the full table, worst first, with the 5-run range. The class
calls the same C function, so a [Str] row should sit on its C row's number; the
table is about beating std::string, not about the wrapper's cost. The page names
the commit, as run5.py's does, and says nothing about a row it did not time.
"""
import datetime, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)


def commit():
    repo = os.environ.get('MYMEM_SOURCE_REPO', '.')
    try:
        import subprocess
        head = subprocess.run(['git', '-C', repo, 'rev-parse', '--short', 'HEAD'],
                              capture_output=True, text=True,
                              check=True).stdout.strip()
        dirty = subprocess.run(['git', '-C', repo, 'status', '--porcelain'],
                               capture_output=True, text=True,
                               check=True).stdout.strip()
    except Exception:
        return 'unknown'
    return head + (' + uncommitted edits' if dirty else '')


def sp(r):
    return float(r[4][:-1])


def best(r):
    return max(float(x.rstrip('x')) for x in r[5].split('-'))


def is_loss(r):
    return sp(r) < 1.0 and best(r) < 1.0


def main():
    runs, page, title, env_lines = sys.argv[1:5]
    labels = sys.argv[5:] or ['[Str]']
    rows = []
    for line in open(os.path.join(runs, 'runs.tsv'), encoding='utf-8'):
        r = line.rstrip('\n').split('\t')
        if any(x in r[1] for x in labels):
            rows.append(r)
    if not rows:
        sys.exit(f'no rows carry {labels} in {runs}/runs.tsv')

    # The CPU, unless the env lines already name it (as run5.py).
    import subprocess
    cpu = subprocess.run([sys.executable,
                          os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                       'cpu_name.py')],
                         capture_output=True, text=True).stdout.strip()
    if cpu and cpu not in env_lines:
        env_lines = f'{env_lines} CPU: {cpu}.'
    stamp = datetime.datetime.fromtimestamp
    first = stamp(os.stat(os.path.join(runs, 'run1.txt')).st_mtime)
    last = stamp(os.stat(os.path.join(runs, 'run5.txt')).st_mtime)
    out = [f'# {title}\n\n',
           f'Date {datetime.datetime.now():%Y-%m-%d %H:%M}. {env_lines}\n',
           f'Runs made {first:%Y-%m-%d %H:%M:%S} to {last:%Y-%m-%d %H:%M:%S}. '
           f'Library and harness commit {commit()}. Median of 5 whole runs.\n',
           f'A row labelled {", ".join(labels)} calls the same C function the '
           'C column calls, through the class, in the same loop: its speedup '
           'is the class against std::string.\n',
           'A loss is a row under 1x in all 5 runs: bold, and listed first. A '
           'row under 1x whose range reaches 1x is within noise and carries a '
           'dagger (†).\n']

    for size, name in (('64', '64-byte pieces'), ('8', '8-byte pieces (SSO)')):
        sel = [r for r in rows if r[0] == size]
        if not sel:
            continue
        sel.sort(key=lambda r: (sp(r), r[1]))
        losses = [r for r in sel if is_loss(r)]
        out.append(f'\n## {name}\n\n')
        out.append(f'### Losses\n\n')
        if not losses:
            out.append('None.\n')
        else:
            out.append('| operation | mystr::Str ns | std ns | speedup '
                       '| range (5 runs) |\n|---:|---:|---:|---:|---:|\n')
            for r in losses:
                out.append(f'| {r[1]} | {float(r[2]):,.1f} | '
                           f'{float(r[3]):,.1f} | **{r[4]}** | {r[5]} |\n')
        out.append(f'\n### {name}\n\n')
        out.append('| operation | mystr::Str ns | std ns | speedup '
                   '| range (5 runs) |\n|---|---:|---:|---:|---:|\n')
        for r in sel:
            mark = '' if not (sp(r) < 1.0 and not is_loss(r)) else ' †'
            cell = f'**{r[4]}**' if is_loss(r) else r[4] + mark
            out.append(f'| {r[1]} | {float(r[2]):,.1f} | {float(r[3]):,.1f} '
                       f'| {cell} | {r[5]} |\n')
        if any(sp(r) < 1.0 and not is_loss(r) for r in sel):
            out.append('\n**†**: under 1x but some run reached it (noise).\n')

    with open(page, 'w', encoding='utf-8', newline='\n') as f:
        f.write(''.join(out))


main()
