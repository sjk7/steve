#!/usr/bin/env python3
"""The CPU's model name, on one line, on Linux, macOS or Windows.

    cpu_name.py

A CI runner's CPU differs from run to run (GitHub mixes AMD and Intel
hosts), and the speedups with it, so every CI page and A/B names it.
Prints 'unknown CPU' if it cannot tell.
"""
import platform, subprocess, sys


def name():
    try:
        if sys.platform.startswith('linux'):
            for line in open('/proc/cpuinfo'):
                if line.startswith('model name'):
                    return line.split(':', 1)[1].strip()
        elif sys.platform == 'darwin':
            return subprocess.run(['sysctl', '-n', 'machdep.cpu.brand_string'],
                                  capture_output=True, text=True,
                                  check=True).stdout.strip()
        elif sys.platform == 'win32':
            out = subprocess.run(
                ['powershell', '-NoProfile', '-Command',
                 '(Get-CimInstance Win32_Processor).Name'],
                capture_output=True, text=True, check=True).stdout.strip()
            if out:
                return out.splitlines()[0].strip()
    except Exception:
        pass
    return platform.processor() or 'unknown CPU'


if __name__ == '__main__':
    print(name())
