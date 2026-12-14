@echo off
rem Build the native Windows clang-cl Release tree (LLVM 23, winget LLVM.LLVM).
rem   build_clang_cl.bat <repo>\mymem [target]
rem Configure once with LLVM first on PATH (CMake wants llvm-mt, not mt.exe):
rem   cmake -S . -B build\win-clang-release -G Ninja -DCMAKE_BUILD_TYPE=Release ^
rem     -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl ^
rem     -DCMAKE_MT=llvm-mt -DCMAKE_RC_COMPILER=llvm-rc ^
rem     -DMYMEM_BENCH_CXX_STANDARD=23 -DMYMEM_FORMAT_ON_BUILD=OFF
rem Visual Studio moves (18\BuildTools, then E:\VS2026): ask vswhere where it is.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT (echo no Visual Studio with the C++ tools found & exit /b 1)
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul 2>&1
set "PATH=C:\Program Files\LLVM\bin;%PATH%"
cd /d %1
if "%2"=="" (cmake --build build\win-clang-release 2>&1) else (cmake --build build\win-clang-release --target %2 2>&1)
