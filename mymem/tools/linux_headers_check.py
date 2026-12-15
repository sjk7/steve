#!/usr/bin/env python3
"""Compile every source as Ubuntu would see it, on a Mac: Ubuntu's glibc,
libstdc++ and GCC headers, Linux's macros, our own flags and warnings.
Syntax and warnings only, nothing is linked or run.

    linux_headers_check.py <gcc-build-dir> <ubuntu-root> [file-substring...]

<gcc-build-dir> is a Ninja tree configured with Homebrew GCC (CC=gcc-13
CXX=g++-13, the GCC that ubuntu-latest ships), so its compile_commands.json
holds GCC's flags: -Wshadow, -Werror and the rest exactly as CI passes them.

<ubuntu-root> holds the unpacked arm64 packages, from
http://ports.ubuntu.com/ubuntu-ports/pool/main (noble, 24.04):
    libc6-dev (g/glibc), linux-libc-dev (l/linux),
    libstdc++-13-dev and libgcc-13-dev (g/gcc-13)
Unpack each: `ar x pkg.deb && tar -xf data.tar.* -C <ubuntu-root>`.

Why: GCC on the Mac compiles against Apple's headers, so a warning that only
glibc's declarations trigger (a name glibc declares that a local then
shadows, say) never shows here, and CI was the only place to find it. Prints
each file's warnings and errors; exit 1 if any.
"""
import json, os, re, shlex, subprocess, sys


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    build, root = sys.argv[1], os.path.abspath(sys.argv[2])
    only = sys.argv[3:]
    inc = os.path.join(root, 'usr', 'include')
    multi = os.path.join(inc, 'aarch64-linux-gnu')
    gcc_inc = os.path.join(root, 'usr', 'lib', 'gcc', 'aarch64-linux-gnu', '13',
                           'include')
    cxx = [os.path.join(inc, 'c++', '13'),
           os.path.join(multi, 'c++', '13'),
           os.path.join(inc, 'c++', '13', 'backward')]
    for path in [inc, multi, gcc_inc] + cxx:
        if not os.path.isdir(path):
            sys.exit(f'missing {path}: unpack the four packages (see --help)')
    # Linux's predefined macros in place of Darwin's.
    linux = ['-U__APPLE__', '-U__MACH__', '-U__APPLE_CC__',
             '-D__linux__=1', '-D__linux=1', '-Dlinux=1', '-D__gnu_linux__=1',
             '-D__unix__=1', '-D__unix=1', '-Dunix=1', '-D__ELF__=1']
    entries = json.load(open(os.path.join(build, 'compile_commands.json')))
    bad = 0
    for e in entries:
        src = e['file']
        if only and not any(o in src for o in only):
            continue
        args = shlex.split(e['command'])
        is_cxx = src.endswith(('.cpp', '.cc', '.cxx'))
        keep = []
        skip = False
        for a in args[1:]:
            if skip:
                skip = False
                continue
            if a in ('-o', '-MF', '-MT', '-arch'):
                skip = True
                continue
            if a in ('-c', '-MD', '-flto') or a.startswith('-isysroot'):
                continue
            keep.append(a)
        sysinc = []
        if is_cxx:
            # g++ on Linux always predefines _GNU_SOURCE (libstdc++ needs
            # it), so glibc declares its GNU extras in every C++ file.
            sysinc += ['-D_GNU_SOURCE=1', '-nostdinc++']
            sysinc += sum([['-isystem', p] for p in cxx], [])
        sysinc += ['-nostdinc', '-isystem', gcc_inc, '-isystem', multi,
                   '-isystem', inc]
        cmd = [args[0], '-fsyntax-only'] + linux + sysinc + keep
        r = subprocess.run(cmd, cwd=e['directory'], capture_output=True,
                           text=True)
        out = (r.stdout + r.stderr).strip()
        name = src.split('/mymem/')[-1]
        if r.returncode != 0 or re.search(r'warning:|error:', out):
            bad += 1
            print(f'## {name}')
            print('\n'.join(l for l in out.splitlines()
                            if re.search(r'warning:|error:|note:', l))[:6000])
        else:
            print(f'ok {name}')
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
