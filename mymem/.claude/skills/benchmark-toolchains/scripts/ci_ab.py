#!/usr/bin/env python3
"""The results of perf-ab runs on CI (.github/workflows/perf-ab.yml), by label.

    ci_ab.py <label-regex> [--limit N] [--asm] [--all-cpus]

For each finished perf-ab run whose title matches the regex: its CPU, and
each row's old and new speedup (median and range), as ab_rows.py printed
them on the runner. --asm also prints the run's disassembly step, if any.
Needs `gh`, authenticated, run inside the repo. A runner's CPU differs from
run to run (GitHub mixes AMD and Intel hosts), so send each experiment more
than once and read it per CPU.

The timings that count on CI are Intel x64 only (AGENTS.md): a run on any
other CPU is listed as skipped, one line, unless --all-cpus is given.
perf-ab.yml already sends itself again from a non-Intel runner.
"""
import json, re, subprocess, sys


def gh(*args):
    return subprocess.run(['gh', *args], capture_output=True, text=True,
                          check=True).stdout


def job_log(run_id):
    jobs = json.loads(gh('run', 'view', str(run_id), '--json', 'jobs'))['jobs']
    if not jobs:
        return ''
    out = subprocess.run(['gh', 'api', '--allow-escape-sequences',
                          f'repos/{{owner}}/{{repo}}/actions/jobs/{jobs[0]["databaseId"]}/logs'],
                         capture_output=True, text=True).stdout
    out = re.sub(r'\x1b\[[0-9;]*m', '', out)
    return '\n'.join(re.sub(r'^\S+Z ', '', l) for l in out.splitlines())


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    if not args:
        print(__doc__)
        return 2
    limit = '60'
    if '--limit' in sys.argv:
        limit = sys.argv[sys.argv.index('--limit') + 1]
        args = [a for a in args if a != limit]
    pat = re.compile(args[0])
    runs = json.loads(gh('run', 'list', '--workflow', 'perf-ab.yml', '--limit',
                         limit, '--json',
                         'databaseId,displayTitle,status,conclusion'))
    for r in sorted(runs, key=lambda r: r['displayTitle']):
        if not pat.search(r['displayTitle']):
            continue
        title = r['displayTitle'].replace('perf-ab ', '')
        if r['status'] != 'completed':
            print(f'## {title}: {r["status"]}\n')
            continue
        log = job_log(r['databaseId'])
        cpu = next((l[5:] for l in log.splitlines() if l.startswith('CPU: ')),
                   'CPU not logged')
        if 'INTEL' not in cpu.upper() and '--all-cpus' not in sys.argv:
            print(f'## {title}: skipped, {cpu} (not Intel; --all-cpus)\n')
            continue
        print(f'## {title} [{r["conclusion"]}] {cpu}')
        for l in log.splitlines():
            if re.match(r'^\| \d+ B \|', l):
                c = [x.strip() for x in l.strip('|').split('|')]
                print(f'  {c[0]:5} {c[1][:48]:48} {c[4]:>20} -> {c[5]}')
        if '--asm' in sys.argv and '=== ' in log:
            print(log[log.index('=== '):])
        print()
    return 0


if __name__ == '__main__':
    sys.exit(main())
