#!/usr/bin/env bash
# Build and run the mystr benchmark for one toolchain, cut, and standard.
#
#   bench.sh [--release|--debug] <clang|msvc|mingw> <17|23> [outfile]
#
# Cut defaults to release, which is all the numbers in perf/ use now. Pass
# --debug only when you specifically want the unoptimised comparison.
#
# Prints the benchmark table to stdout (and to `outfile` when given).
#
# Everything this script knows that is easy to get wrong is written down here
# rather than in a shell history:
#
#  - Wine must reuse the prefix the running wineserver already owns. A bare
#    `wine` defaults to ~/.wine and starts a second, slow wineserver.
#  - MinGW cannot use LTO (its gcc leaves only .gnu.lto_* IR in the archive
#    and PE/COFF ld resolves nothing), so its toolchain file turns it off.
#  - Debug wants an unoptimised library *and* an unoptimised harness, which
#    is MYMEM_BENCH_UNOPTIMISED=ON; the harness otherwise forces -O2.
#  - MSVC needs /Zc:__cplusplus or the std::format rows vanish silently.
set -euo pipefail

kind=release
case "${1:-}" in
--release) kind=release; shift ;;
--debug) kind=debug; shift ;;
esac
# CMake wants "Release"/"Debug"; the flag spelling is case-insensitive.
build_type=Release
[ "$kind" = debug ] && build_type=Debug

usage="usage: bench.sh [--release|--debug] <clang|msvc|mingw> <17|23> [outfile]"
cut=${1:?$usage}
std=${2:?$usage}
out=${3:-}

root=$(cd "$(dirname "$0")/../../../.." && pwd)
cd "$root"

# Always the persistent msvc-wine prefix. A bare `wine` would default to
# ~/.wine and start a second wineserver, which is slow and has no MSVC
# runtime in it. Refuse rather than silently make a new one.
wine_prefix=${MYMEM_WINE_PREFIX:-$HOME/msvc/wine-prefix}
if [ ! -d "$wine_prefix" ]; then
    echo "bench.sh: no Wine prefix at $wine_prefix" >&2
    echo "  set MYMEM_WINE_PREFIX, or create it with msvc-wine's install.sh" >&2
    exit 2
fi
cpp_flags=(-DMYMEM_BENCH_CXX_STANDARD="$std")
if [ "$kind" = debug ]; then
    cpp_flags+=(-DMYMEM_BENCH_UNOPTIMISED=ON)
fi

tree=build/bench-$cut-$kind-$std
# MYMEM_BENCH_NO_LTO=1 times the build without link-time optimisation, in
# its own tree, to see what LTO is worth (mystr's accessors are only inlined
# into the program by it).
if [ -n "${MYMEM_BENCH_NO_LTO:-}" ]; then
    cpp_flags+=(-DMYMEM_LTO=OFF)
    tree=$tree-nolto
fi

run_exe() {
    # Reuse the live wineserver's prefix; WINEDEBUG=-all drops its chatter.
    WINEPREFIX="$wine_prefix" WINEDLLOVERRIDES=mscoree,mshtml= \
        WINEDEBUG=-all wine "$1"
}

# Stamp the header with when and where the numbers came from: a results file
# with no date is the reason the old tables could not be told apart.
stamp() {
    printf '# %s  %s  %s C++%s\n' \
        "$(date '+%Y-%m-%d %H:%M:%S %Z')" "$cut" "$kind" "$std"
    printf '# %s\n' "$(uname -sm)"
}

emit() {
    if [ -n "$out" ]; then
        # Shown as each row lands, not after the run: the user watches it.
        { stamp; cat; } | tee "$out"
    else
        { stamp; cat; }
    fi
}

case "$cut" in
clang)
    cmake -S . -B "$tree" -G Ninja -DCMAKE_BUILD_TYPE="$build_type" "${cpp_flags[@]}" >/dev/null
    cmake --build "$tree" -j"$(sysctl -n hw.ncpu)" --target mystr_bench_test
    ./"$tree"/bindings/cpp/mystr_bench_test | emit
    ;;
mingw)
    cmake -S . -B "$tree" -G Ninja -DCMAKE_BUILD_TYPE="$build_type" \
        -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-x64.cmake \
        "${cpp_flags[@]}" >/dev/null
    cmake --build "$tree" -j"$(sysctl -n hw.ncpu)" --target mystr_bench_test
    run_exe "$tree/bindings/cpp/mystr_bench_test.exe" | emit
    ;;
msvc)
    # The MSVC presets carry the Wine toolchain, so no toolchain file here.
    preset=msvc-wine-$kind
    cmake --preset "$preset" -B "$tree" "${cpp_flags[@]}" >/dev/null
    cmake --build "$tree" --target mystr_bench_test
    run_exe "$tree/bindings/cpp/mystr_bench_test.exe" | emit
    ;;
*)
    echo "unknown toolchain: $cut (want clang, msvc or mingw)" >&2
    exit 2
    ;;
esac
