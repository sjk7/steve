#!/usr/bin/env bash
# Build and run the mystr benchmark for one toolchain, cut, and standard.
#
#   bench.sh <clang|msvc|mingw> <release|debug> <11|20> [outfile]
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

cut=${1:?usage: bench.sh <clang|msvc|mingw> <release|debug> <11|20> [outfile]}
kind=${2:?usage: bench.sh <clang|msvc|mingw> <release|debug> <11|20> [outfile]}
std=${3:?usage: bench.sh <clang|msvc|mingw> <release|debug> <11|20> [outfile]}
out=${4:-}

root=$(cd "$(dirname "$0")/../../../.." && pwd)
cd "$root"

wine_prefix=${MYMEM_WINE_PREFIX:-$HOME/msvc/wine-prefix}
cpp_flags=(-DMYMEM_BENCH_CXX_STANDARD="$std")
if [ "$kind" = debug ]; then
    cpp_flags+=(-DMYMEM_BENCH_UNOPTIMISED=ON)
fi

tree=build/bench-$cut-$kind-$std

run_exe() {
    # Reuse the live wineserver's prefix; WINEDEBUG=-all drops its chatter.
    WINEPREFIX="$wine_prefix" WINEDLLOVERRIDES=mscoree,mshtml= \
        WINEDEBUG=-all wine "$1"
}

emit() {
    if [ -n "$out" ]; then
        tee "$out"
    else
        cat
    fi
}

case "$cut" in
clang)
    cmake -S . -B "$tree" -G Ninja -DCMAKE_BUILD_TYPE="$kind" "${cpp_flags[@]}" >/dev/null
    cmake --build "$tree" -j"$(sysctl -n hw.ncpu)" --target mystr_bench_test
    ./"$tree"/bindings/cpp/mystr_bench_test | emit
    ;;
mingw)
    cmake -S . -B "$tree" -G Ninja -DCMAKE_BUILD_TYPE="$kind" \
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
