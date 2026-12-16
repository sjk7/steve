#!/usr/bin/env python3
"""Every losing row on CI's benchmark pages, worst first.

    ci_losses.py [run-id] [--all-cpus]

With no run id: the pages on the perf-latest release (the newest Intel page
of each platform, as bench.yml keeps them). With a bench.yml run id: that
run's perf-* artifacts. Reads each page's runner CPU, and prints each row that
lost in every run (the bold rows of the pages' Losses sections): speed,
page, size, row. The timings that count on CI are Intel x64 only
(AGENTS.md): a page made on any other CPU is listed as skipped, unless
--all-cpus is given. bench.yml only makes pages on Intel anyway, but a
retry is a run of its own: pass its id to read it.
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
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        if args:
            run_id = args[0]
            sha = json.loads(gh('run', 'view', run_id, '--json',
                                'headSha'))['headSha']
            print(f'bench.yml run {run_id}, commit {sha[:7]}')
            subprocess.run(['gh', 'run', 'download', run_id, '-D', tmp],
                           capture_output=True, text=True)
            pages = glob.glob(os.path.join(tmp, 'perf-*', '*.md'))
        else:
            print('the perf-latest release (each page names its commit)')
            subprocess.run(['gh', 'release', 'download', 'perf-latest', '-p',
                            '*.md', '-D', tmp], capture_output=True, text=True)
            pages = glob.glob(os.path.join(tmp, '*.md'))
        for page in sorted(pages):
            text = open(page, encoding='utf-8').read()
            m = re.search(r'runner \(([^)]*)\)', text)
            cpu = m.group(1) if m else 'CPU not logged'
            name = os.path.basename(page)
            if 'INTEL' not in cpu.upper() and '--all-cpus' not in sys.argv:
                print(f'  {name}: skipped, {cpu} (not Intel; --all-cpus)')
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
