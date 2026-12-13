#!/usr/bin/env python3
"""Five timed runs of one built benchmark, then the perf page. Any OS.

    run5.py <mystr_bench_test> <runs-dir> <page.md> <title> <env lines>
    run5.py --page-only <runs-dir> <page.md> <title> <env lines>

First `--checks` (it must print nothing and exit 0), then run1.txt .. run5.txt
into <runs-dir> (progress in <runs-dir>/progress.txt, "done" last), then the
page: <runs-dir>/runs.tsv (the medians), the losses at each size, the full
direct tables (64 bytes, then 8), and the operations std::string has no
single call for (trim, split, replace_all, cut, ...) as a section of their
own, each worst first. --page-only rebuilds the page from runs already there.

This is a timed run: nothing else may run while it does. Run it from inside
the repo (the page names the commit).
"""
import datetime, os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ENV = dict(os.environ, PYTHONUTF8='1', PYTHONIOENCODING='utf-8')


def py(script, *args):
    r = subprocess.run([sys.executable, os.path.join(HERE, script), *args],
                       capture_output=True, text=True, encoding='utf-8',
                       env=ENV)
    if r.returncode != 0:
        sys.exit(f'{script} failed:\n{r.stderr}')
    return r.stdout


def progress(d, msg):
    with open(os.path.join(d, 'progress.txt'), 'a') as f:
        f.write(msg + '\n')


def commit():
    """The commit, and whether the tree was clean while the runs were made.

    The build clone can be behind the source repo, so when MYMEM_SOURCE_REPO
    names that repo, its commit is the one the page records.
    """

    repo = os.environ.get('MYMEM_SOURCE_REPO')
    if repo:
        args = ['git', '-C', repo]
    else:
        args = ['git']
    try:
        head = subprocess.run(args + ['rev-parse', '--short', 'HEAD'],
                              capture_output=True, text=True,
                              check=True).stdout.strip()
        dirty = subprocess.run(args + ['status', '--porcelain'],
                               capture_output=True, text=True,
                               check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return 'unknown'
    where = f' ({repo})' if repo else ''
    return head + where + (' + uncommitted edits' if dirty else '')


def make_page(d, page, title, env_lines):
    tsv = os.path.join(d, 'runs.tsv')
    with open(tsv, 'w', encoding='utf-8', newline='\n') as f:
        f.write(py('median_runs.py', d))

    legend = ('**†** a loss within noise: the median is under 1x but some '
              'run reached it.\n')

    def wf(*a):
        text = py('worst_first_table.py', *a).rstrip('\n')
        return text + '\n' + legend if '†' in text else text + '\n'

    st = os.stat(os.path.join(d, 'run1.txt')).st_mtime
    en = os.stat(os.path.join(d, 'run5.txt')).st_mtime
    stamp = datetime.datetime.fromtimestamp
    out = [f'# {title}\n\n',
           f'Date {datetime.datetime.now():%Y-%m-%d %H:%M}. {env_lines}\n',
           f'Runs made {stamp(st):%Y-%m-%d %H:%M:%S} to '
           f'{stamp(en):%Y-%m-%d %H:%M:%S}. Library and harness commit '
           f'{commit()}. Median of 5 whole runs.\n',
           'A loss is a row under 1x in all 5 runs: those are in bold and '
           'listed first.\n'
           'A row under 1x whose range reaches 1x is within noise, is not a '
           'loss, and carries a dagger (†).\n',
           '\n## Losses, 64-byte pieces\n\n', wf('--losses', tsv, 'std', '5', '64'),
           '\n## Losses, 8-byte pieces (SSO)\n\n', wf('--losses', tsv, 'std', '5', '8'),
           '\n## 64-byte pieces\n\n', wf(tsv, 'std', '5', '64'),
           '\n## 8-byte pieces (SSO)\n\n', wf(tsv, 'std', '5', '8'),
           '\n## Operations std::string has no single call for\n\n',
           'The std side is the loop a caller would write (a find loop, a '
           'string_view trim, a split loop).\n',
           '\n### Losses\n\n', wf('--losses', '--composed', tsv, 'std', '5', '64', '8'),
           '\n### 64-byte pieces\n\n', wf('--composed', tsv, 'std', '5', '64'),
           '\n### 8-byte pieces (SSO)\n\n', wf('--composed', tsv, 'std', '5', '8')]
    with open(page, 'w', encoding='utf-8', newline='\n', errors='replace') as f:
        f.write(''.join(out))


def main():
    a = sys.argv[1:]
    page_only = a[:1] == ['--page-only']
    if page_only:
        a = a[1:]
    if (len(a) != 4) if page_only else (len(a) != 5):
        sys.exit(__doc__)
    if page_only:
        make_page(*a)
        return
    exe, d, page, title, env_lines = a
    os.makedirs(d, exist_ok=True)
    for name in os.listdir(d):
        if name.startswith('run') or name in ('runs.tsv', 'progress.txt'):
            os.remove(os.path.join(d, name))
    r = subprocess.run([exe, '--checks'], capture_output=True, text=True,
                       timeout=300)
    if r.returncode != 0 or r.stdout or r.stderr:
        progress(d, 'checks failed')
        sys.exit(f'--checks exit {r.returncode}:\n{r.stdout}{r.stderr}')
    for i in range(1, 6):
        r = subprocess.run([exe], capture_output=True, timeout=300)
        if r.returncode != 0:
            progress(d, f'run {i} failed')
            sys.exit(f'run {i} exit {r.returncode}')
        with open(os.path.join(d, f'run{i}.txt'), 'wb') as f:
            f.write(r.stdout)
        progress(d, f'run {i}/5 ok')
    make_page(d, page, title, env_lines)
    progress(d, 'done')


main()
