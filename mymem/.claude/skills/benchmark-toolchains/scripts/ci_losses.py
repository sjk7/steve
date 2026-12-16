#!/usr/bin/env python3
"""Every losing row on the benchmark pages a tests.yml run made, worst first.

    ci_losses.py [run-id] [--all-cpus]

With no run id: the latest finished tests.yml run. Downloads its perf-*
artifacts (the C API and mystr::Str pages of each Release job) into a
temporary folder, reads each page's runner CPU, and prints each row that
lost in every run (the bold rows of the pages' Losses sections): speed,
page, size, row. The timings that count are Intel x64 and Apple M1
(AGENTS.md): a page made on an AMD CPU is listed as skipped, unless
--all-cpus is given; rerun the workflow until its jobs land on Intel.
Needs `gh`, authenticated, run inside the repo.
"""
import glob, json, os, re, subprocess, sys, tempfile


def gh(*args):
    return subprocess.run(['gh', *args], capture_output=True, text=True,
                          check=True).stdout


def losses(page):
    """(speed, size, row) for each bold row in the page's Losses sections."""
    out = []
    size = ''
    in_losses = False
    for line in open(page, encoding='utf-8'):
        if line.startswith('#'):
            in_losses = 'Losses' in line
            m = re.search(r'(\d+)-byte', line)
            if m:
                size = m.group(1) + ' B'
            continue
        if not in_losses or '**' not in line:
            continue
        cells = [c.strip() for c in line.strip().strip('|').split('|')]
        if re.fullmatch(r'\d+ B', cells[0]):  # a table with a size column
            row_size, cells = cells[0], cells[1:]
        else:
            row_size = size
        speed = float(re.sub(r'[^0-9.]', '', cells[3]))
        out.append((speed, row_size, cells[0]))
    return out


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if args:
        run_id = args[0]
    else:
        runs = json.loads(gh('run', 'list', '--workflow', 'tests.yml',
                             '--limit', '10', '--json',
                             'databaseId,status,headSha'))
        done = [r for r in runs if r['status'] == 'completed']
        if not done:
            print('no finished tests.yml run')
            return 1
        run_id = str(done[0]['databaseId'])
    sha = json.loads(gh('run', 'view', run_id, '--json', 'headSha'))['headSha']
    print(f'tests.yml run {run_id}, commit {sha[:7]}')
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(['gh', 'run', 'download', run_id, '-D', tmp],
                       capture_output=True, text=True)
        for page in sorted(glob.glob(os.path.join(tmp, 'perf-*', '*.md'))):
            text = open(page, encoding='utf-8').read()
            m = re.search(r'runner \(([^)]*)\)', text)
            cpu = m.group(1) if m else 'CPU not logged'
            name = os.path.basename(page)
            if 'AMD' in cpu.upper() and '--all-cpus' not in sys.argv:
                print(f'  {name}: skipped, {cpu} (AMD; --all-cpus to show)')
                continue
            found = losses(page)
            print(f'  {name}: {len(found)} losing rows, {cpu}')
            rows += [(s, name, z, r) for s, z, r in found]
    print()
    for speed, name, size, row in sorted(rows):
        print(f'{speed:5.2f}x  {name:18} {size:5} {row}')
    if not rows:
        print('no losing rows on the pages that count')
    return 0


if __name__ == '__main__':
    sys.exit(main())
