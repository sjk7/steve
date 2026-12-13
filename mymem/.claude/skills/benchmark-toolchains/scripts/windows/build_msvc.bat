@echo off
rem Build the native Windows MSVC (cl.exe) Release tree. Run from anywhere.
rem   build_msvc.bat <repo>\mymem [target]
rem The tree is build\win-release: configure once with
rem   cmake -S . -B build\win-release -G Ninja -DCMAKE_BUILD_TYPE=Release ^
rem     -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl ^
rem     -DMYMEM_BENCH_CXX_STANDARD=23 -DMYMEM_FORMAT_ON_BUILD=OFF
rem Keep LLVM off PATH here: with clang's rc/link tools first, the MSVC link
rem fails (RC1106).
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
cd /d %1
if "%2"=="" (cmake --build build\win-release 2>&1) else (cmake --build build\win-release --target %2 2>&1)
