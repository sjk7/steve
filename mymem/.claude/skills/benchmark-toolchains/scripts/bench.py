#!/usr/bin/env python3
"""Five timed runs of a built benchmark, one at a time, each reported.

    bench.py <mystr_bench_test> <runs-dir> [runs=5] [--timeout SECS]
             [--cores 0,1]

--cores (or the env var MYMEM_BENCH_CORES) pins this process, and so the
benchmark it starts, to those cores: Linux sched_setaffinity, Windows
SetProcessAffinityMask. Best effort; macOS has no affinity and ignores it.
The convention: the Str-vs-std::string bench on core 2, every other test and
bench on cores 0 and 1, so they can all run at once.

Runs `--checks` first (it must print nothing and exit 0), then writes
run1.txt .. runN.txt. After every run it prints and flushes one line, so the
output shows progress while the command is still going:

    run 3/5: ok, 39 s, 198 lines
    run 4/5: FAILED (exit 1)

A failed or timed-out run stops the loop and exits non-zero. Nothing else may
run while a timed run is going, so this is the only thing a timing step
should do.
"""
import os, subprocess, sys, time

args = sys.argv[1:]
timeout = 600
if '--timeout' in args:
    j = args.index('--timeout')
    timeout = int(args[j + 1])
    del args[j:j + 2]
cores = os.environ.get('MYMEM_BENCH_CORES', '')
if '--cores' in args:
    j = args.index('--cores')
    cores = args[j + 1]
    del args[j:j + 2]
exe, d = args[0], args[1]
runs = int(args[2]) if len(args) > 2 else 5


def say(msg):
    print(msg, flush=True)


def pin(spec):
    ids = {int(c) for c in spec.split(',') if c.strip()}
    if not ids:
        return
    try:
        if hasattr(os, 'sched_setaffinity'):
            os.sched_setaffinity(0, ids)
        elif sys.platform == 'win32':
            import ctypes
            mask = sum(1 << c for c in ids)
            k = ctypes.windll.kernel32
            k.SetProcessAffinityMask(k.GetCurrentProcess(),
                                     ctypes.c_size_t(mask))
        else:
            say(f'pin: not supported on {sys.platform}, ignored')
            return
        say(f'pinned to cores {sorted(ids)}')
    except (OSError, ValueError, AttributeError) as e:
        say(f'pin: failed ({e}), running unpinned')


if cores:
    pin(cores)
os.makedirs(d, exist_ok=True)
for name in os.listdir(d):
    if name.startswith('run') or name == 'progress.txt':
        os.remove(os.path.join(d, name))

say(f'checks: {os.path.basename(exe)}')
r = subprocess.run([exe, '--checks'], capture_output=True, text=True,
                   timeout=300)
if r.returncode != 0 or r.stdout or r.stderr:
    say(f'checks FAILED (exit {r.returncode}): {r.stdout}{r.stderr}'.strip())
    sys.exit(1)
say('checks: ok')

for i in range(1, runs + 1):
    started = time.time()
    try:
        r = subprocess.run([exe], capture_output=True, timeout=timeout)  # stderr kept for a failure
    except subprocess.TimeoutExpired:
        say(f'run {i}/{runs}: TIMED OUT after {timeout} s')
        sys.exit(1)
    took = time.time() - started
    if r.returncode != 0:
        say(f'run {i}/{runs}: FAILED (exit {r.returncode}, {took:.0f} s)')
        err = r.stderr.decode('utf-8', 'replace').strip()
        if err:
            say(err)
        sys.exit(1)
    out = os.path.join(d, f'run{i}.txt')
    with open(out, 'wb') as f:
        f.write(r.stdout)
    lines = r.stdout.count(b'\n')
    say(f'run {i}/{runs}: ok, {took:.0f} s, {lines} lines')
say('done')
