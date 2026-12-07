#!/bin/bash
# build_windows.sh - Build and test mymem for Windows (MSVC under Wine), with
# a timestamped line for every step, so progress is always visible.
#
#   tools/build_windows.sh [debug|release] [all|check|configure|build|test] [--clean]
#
#   debug|release  which MSVC preset (msvc-wine-debug / msvc-wine-release);
#                  default debug
#   all            check, configure, build, test (the default)
#   check          tools present, no runaway Wine processes
#   configure      cmake --preset (--clean: delete the build folder first)
#   build          every compile and link, one [n/N] line each
#   test           every test, one line each, with output on failure
#
# Everything is also written to build/windows-<config>.log and
# build/live.log. Each phase has a time limit, so a hung cl.exe or Wine
# stops with a message instead of hanging forever. Exit status: 0 only if
# every phase run succeeded.
set -u
set -o pipefail
set -m # background jobs get their own process group, so a timeout kills all

config="debug"
phase="all"
clean=0
for arg in "$@"; do
    case "$arg" in
    debug | release) config="$arg" ;;
    all | check | configure | build | test) phase="$arg" ;;
    --clean) clean=1 ;;
    *)
        echo "usage: $0 [debug|release] [all|check|configure|build|test] [--clean]" >&2
        exit 2
        ;;
    esac
done

cd "$(dirname "$0")/.." || exit 1
preset="msvc-wine-$config"
build_dir="build/$preset"
mkdir -p build
log="build/windows-$config.log"
: >"$log"
: >build/live.log
exec > >(tee -a "$log" build/live.log) 2>&1

msvc_dir="${MSVC_WINE_DIR:-$HOME/msvc}"
wine="$HOME/wine-install/bin/wine"
start_all=$SECONDS

say() { printf '[%s] %s\n' "$(date +%H:%M:%S)" "$*"; }
step() { printf '\n[%s] ==> %s\n' "$(date +%H:%M:%S)" "$*"; }
fail() {
    say "FAILED: $*"
    say "full log: $log"
    exit 1
}

# Run a command with a time limit, passing each output line through
# `filter`. Returns the command's status, or 124 on timeout.
run_limited() {
    local limit="$1" filter="$2"
    shift 2
    ("$@" 2>&1 | "$filter") &
    local job=$!
    (
        sleep "$limit"
        kill -TERM -- "-$job" 2>/dev/null && echo "TIMEOUT"
    ) >"$log.watch" 2>&1 &
    local watcher=$!
    wait "$job"
    local status=$?
    kill "$watcher" 2>/dev/null
    wait "$watcher" 2>/dev/null
    if grep -q TIMEOUT "$log.watch" 2>/dev/null; then
        rm -f "$log.watch"
        return 124
    fi
    rm -f "$log.watch"
    return "$status"
}

# Filters: timestamp what matters, drop cl.exe's echo of each file name.
filter_configure() {
    while IFS= read -r line; do
        case "$line" in
        *"Build files have been written"* | *"Configuring done"* | \
            *"Generating done"* | *Error* | *error* | *WARNING* | *mymem:*)
            say "  $line" ;;
        esac
    done
}
filter_build() {
    while IFS= read -r line; do
        case "$line" in
        \[*/*\]*) say "  $line" ;;
        *error* | *warning* | *FAILED* | *Error*) say "  ! $line" ;;
        *.c | *.cpp | "") ;; # cl.exe prints each source file's name
        *) say "    $line" ;;
        esac
    done
}
filter_test() {
    while IFS= read -r line; do
        case "$line" in
        *"Start "*) ;; # the result line follows
        *Test*\#*Passed*) say "  ok    ${line#*: }" ;;
        *Test*\#*) say "  FAIL  ${line#*: }" ;;
        *"tests passed"* | *"tests failed"*) say "  $line" ;;
        *"Total Test time"*) say "  $line" ;;
        "") ;;
        *) say "    $line" ;;
        esac
    done
}

do_check() {
    step "check: tools and Wine ($preset)"
    [ -x "$msvc_dir/bin/x64/cl" ] || fail "msvc-wine not found in $msvc_dir (set MSVC_WINE_DIR)"
    say "  MSVC:  $msvc_dir"
    [ -x "$wine" ] || fail "wine not found at $wine"
    say "  Wine:  $("$wine" --version 2>/dev/null)"
    command -v cmake >/dev/null || fail "cmake not on PATH"
    say "  CMake: $(cmake --version | head -1)"
    # A crash under Wine once started a debugger loop of hundreds of
    # processes; never pile a build on top of that.
    local count
    count=$(pgrep -f 'wine|\.exe' | wc -l | tr -d ' ')
    say "  Wine processes running: $count"
    # Never `wineserver -k` here: killing the server orphans the prefix and
    # the next wine cannot connect to it, which then looks like a broken
    # compiler. Too many processes means a build from an earlier run is stuck;
    # stop that run, not the server.
    [ "$count" -le 30 ] ||
        fail "$count Wine processes running: a previous build is stuck; stop its processes (do not kill wineserver)"
    # A server must already be up, or parallel cl.exe deadlock racing to start
    # one. The LaunchAgent keeps it running (tools/wineserver-persistent.sh).
    if ! pgrep -qx wineserver; then
        say "  wineserver: NOT running"
        fail "no wineserver: run tools/wineserver-persistent.sh start, then retry"
    fi
    say "  wineserver: running (pid $(pgrep -x wineserver | head -1))"
}

do_configure() {
    if [ "$clean" -eq 1 ]; then
        step "configure: deleting $build_dir (--clean)"
        rm -rf "$build_dir"
    fi
    step "configure: cmake --preset $preset (limit 5 min)"
    local t=$SECONDS
    run_limited 300 filter_configure cmake --preset "$preset"
    local status=$?
    [ $status -eq 124 ] && fail "configure timed out after 5 min"
    [ $status -eq 0 ] || fail "configure (exit $status)"
    say "  configured in $((SECONDS - t))s"
}

do_build() {
    [ -f "$build_dir/build.ninja" ] || do_configure
    step "build: one MSVC tool at a time under Wine (limit 15 min)"
    local t=$SECONDS
    run_limited 900 filter_build cmake --build "$build_dir"
    local status=$?
    [ $status -eq 124 ] && fail "build timed out after 15 min (a cl.exe hung under Wine?)"
    [ $status -eq 0 ] || fail "build (exit $status)"
    local warnings
    warnings=$(grep -c 'warning C' "$log" | tr -d ' ')
    say "  built in $((SECONDS - t))s, $warnings MSVC warnings"
}

do_test() {
    [ -f "$build_dir/build.ninja" ] || fail "not built yet: run the build phase first"
    step "test: every test under Wine (limit 10 min, 5 min per test)"
    local t=$SECONDS
    run_limited 600 filter_test \
        ctest --test-dir "$build_dir" --timeout 300 --output-on-failure
    local status=$?
    [ $status -eq 124 ] && fail "tests timed out after 10 min"
    [ $status -eq 0 ] || fail "tests (exit $status)"
    say "  tested in $((SECONDS - t))s"
}

case "$phase" in
check) do_check ;;
configure) do_configure ;;
build) do_build ;;
test) do_test ;;
all)
    do_check
    do_configure
    do_build
    do_test
    ;;
esac
step "done: $preset $phase in $((SECONDS - start_all))s"
exit 0
