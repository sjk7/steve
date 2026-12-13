#!/bin/bash
# Five whole runs of one built benchmark, then the page. Git Bash on Windows.
#
#   run5.sh <mystr_bench_test.exe> <runs-dir> <page.md> <title> <env lines>
#
# --checks first (it must print nothing and exit 0), then run1..run5 into
# <runs-dir> (progress in <runs-dir>/progress.txt, "done" last), then
# make_page.sh. Nothing else may run while this does: it is a timed run.
set -e
exe=$1; dir=$2; page=$3; title=$4; env_lines=$5
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$dir"; rm -f "$dir"/run*.txt "$dir"/runs.tsv "$dir"/progress.txt
"$exe" --checks > "$dir/checks.txt" 2>&1 || { echo "checks failed" >> "$dir/progress.txt"; exit 1; }
[ -s "$dir/checks.txt" ] && { echo "checks printed output" >> "$dir/progress.txt"; exit 1; }
for i in 1 2 3 4 5; do
    timeout 300 "$exe" > "$dir/run$i.txt"
    echo "run $i/5 ok" >> "$dir/progress.txt"
done
"$here/make_page.sh" "$dir" "$page" "$title" "$env_lines"
echo done >> "$dir/progress.txt"
