#!/bin/bash
# One perf page from five runs.
#
#   make_page.sh <runs-dir> <page.md> <title> <compiler-and-machine-lines>
#
# <runs-dir> holds run1.txt .. run5.txt. Writes <runs-dir>/runs.tsv (the
# medians) and the page: the losses at each size, then the full direct tables
# (64 bytes, then 8), then the operations std::string has no single call for
# (trim, split, replace_all, cut, ...) as a section of their own, each worst
# first. Output is UTF-8 whatever the console's code page.
set -e
dir=$1; page=$2; title=$3; env_lines=$4
here=$(cd "$(dirname "$0")/.." && pwd)
export PYTHONUTF8=1 PYTHONIOENCODING=utf-8
python "$here/median_runs.py" "$dir" > "$dir/runs.tsv"
t=$dir/runs.tsv
wf() { python "$here/worst_first_table.py" "$@"; }
{
printf '# %s\n\n' "$title"
printf 'Date %s. %s\nLibrary and harness commit %s. Median of 5 whole runs.\n' \
    "$(date +%F)" "$env_lines" "$(git rev-parse --short HEAD)"
printf 'Losses in bold; a dagger marks a loss that some run won (within noise).\n'
printf '\n## Losses, 64-byte pieces\n\n';        wf --losses "$t" std 5 64
printf '\n## Losses, 8-byte pieces (SSO)\n\n';   wf --losses "$t" std 5 8
printf '\n## 64-byte pieces\n\n';                wf "$t" std 5 64
printf '\n## 8-byte pieces (SSO)\n\n';           wf "$t" std 5 8
printf '\n## Operations std::string has no single call for\n\n'
printf 'The std side is the loop a caller would write (a find loop, a '
printf 'string_view trim, a split loop).\n'
printf '\n### Losses\n\n';                       wf --losses --composed "$t" std 5 64 8
printf '\n### 64-byte pieces\n\n';               wf --composed "$t" std 5 64
printf '\n### 8-byte pieces (SSO)\n\n';          wf --composed "$t" std 5 8
} > "$page"
