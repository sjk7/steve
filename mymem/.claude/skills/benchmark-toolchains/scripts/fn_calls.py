#!/usr/bin/env python3
"""What a function compiled to, in one or more binaries: instruction count
and the calls it makes. Mac (objdump/nm from the command line tools).

    fn_calls.py <pattern> <binary> [binary...]

    fn_calls.py news_mystr old/mystr_bench_test new/mystr_bench_test

<pattern> matches the (mangled) symbol name; every symbol that contains it is
shown. A helper that should be inline in a row's loop shows up here as a
`bl` to it on every iteration, and a missing symbol means it was inlined
everywhere. Compare a binary from before a change with one from after: the
first thing to look at when a row moves and its source did not.
"""
import re, subprocess, sys
from collections import Counter


def symbols(binary, pattern):
    out = subprocess.run(['nm', binary], capture_output=True, text=True,
                         check=True).stdout
    return sorted({line.split()[-1] for line in out.splitlines()
                   if pattern in line and len(line.split()) == 3
                   and line.split()[1] in 'tT'})


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    pattern, binaries = sys.argv[1], sys.argv[2:]
    for binary in binaries:
        print(f'## {binary}')
        syms = symbols(binary, pattern)
        if not syms:
            print(f'   no symbol contains {pattern!r}: inlined everywhere, '
                  'or not in this binary')
        for sym in syms:
            dis = subprocess.run(['objdump', '-d', '--no-show-raw-insn',
                                  f'--disassemble-symbols={sym}', binary],
                                 capture_output=True, text=True).stdout
            body = [l for l in dis.splitlines() if re.match(r'\s*[0-9a-f]+:\s', l)]
            calls = Counter(m.group(1) for l in body
                            for m in [re.search(r'\sbl\s.*<([^>+]+)', l)] if m)
            print(f'   {sym}: {len(body)} instructions')
            for name, k in calls.most_common():
                print(f'      {k} x bl {name}')


if __name__ == '__main__':
    main()
