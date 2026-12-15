#!/usr/bin/env python3
"""Why was (or wasn't) a function inlined? Relink a target with LLVM's
inliner remarks and print the ones that mention a name. Mac/Linux clang LTO.

    inline_remarks.py <build-dir> <target-path> <name> [name...]

    inline_remarks.py build/bench-clang-release-23 \\
        mystr/bindings/cpp/mystr_bench_test mystr_new_exact

<target-path> is the output as ninja names it (relative to <build-dir>). The
link command comes from `ninja -t commands`; the relink writes to a temp file,
so the build's own binary is left alone. With LTO the inlining across the
library boundary is decided at this link, so this is where the answer is:

    'mystr_new_exact' not inlined into 'news_mystr' because too costly to
    inline (cost=230, threshold=225)

A cost a few units under the threshold is one small edit from a silent
slowdown: say so in the commit, or make the helper always-inline.
"""
import os, re, subprocess, sys, tempfile


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    build, target, names = sys.argv[1], sys.argv[2], sys.argv[3:]
    cmds = subprocess.run(['ninja', '-C', build, '-t', 'commands', target],
                          capture_output=True, text=True, check=True).stdout
    link = cmds.strip().splitlines()[-1]
    out = os.path.join(tempfile.mkdtemp(), 'relinked')
    # ninja's line is ": && <link> && :"; the -o is the target path.
    link = re.sub(r'\s-o\s+\S+', ' -o ' + out, link, count=1)
    link = link.replace(' -flto ', ' -flto -Wl,-mllvm,-pass-remarks=inline '
                        '-Wl,-mllvm,-pass-remarks-missed=inline ', 1)
    if '-pass-remarks' not in link:
        sys.exit('no -flto in the link command: nothing is inlined at link '
                 'time, so there are no link-time remarks')
    r = subprocess.run(link, shell=True, cwd=build, capture_output=True,
                       text=True)
    if r.returncode != 0:
        sys.exit('relink failed:\n' + r.stderr[-2000:])
    seen = set()
    for line in r.stderr.splitlines():
        if 'remark:' not in line or not any(n in line for n in names):
            continue
        text = line.split('remark:', 1)[1].strip()
        text = re.sub(r' at callsite .*', '', text)
        if text not in seen:
            seen.add(text)
            print(text)
    if not seen:
        print('no remarks mention', ', '.join(names))


if __name__ == '__main__':
    main()
