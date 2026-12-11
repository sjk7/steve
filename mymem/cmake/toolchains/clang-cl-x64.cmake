# clang-cl for x64 Windows, cross-compiling on a Mac: LLVM's clang-cl and
# lld-link (Homebrew's llvm), with the MSVC headers and libraries that
# msvc-wine installed, and Wine to run what it builds.
#
#   cmake -S . -B build/clang-cl-release -G Ninja -DCMAKE_BUILD_TYPE=Release \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/clang-cl-x64.cmake
#
# Unlike cl.exe, clang-cl runs natively, so nothing but the programs it
# builds goes through Wine, and parallel compiles are safe.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

if(DEFINED ENV{MSVC_WINE_DIR})
    set(MSVC_WINE_DIR "$ENV{MSVC_WINE_DIR}")
else()
    set(MSVC_WINE_DIR "$ENV{HOME}/msvc")
endif()
# /winsysroot wants the Visual Studio layout: VC/Tools/MSVC/<version> and
# "Windows Kits/10", which msvc-wine's install provides.
if(NOT EXISTS "${MSVC_WINE_DIR}/VC/Tools/MSVC"
   OR NOT EXISTS "${MSVC_WINE_DIR}/Windows Kits/10")
    message(FATAL_ERROR
        "No MSVC headers and libraries in ${MSVC_WINE_DIR} (set "
        "MSVC_WINE_DIR): install them with msvc-wine.")
endif()

set(_llvm_hints /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
find_program(MYMEM_CLANG_CL clang-cl HINTS ${_llvm_hints} REQUIRED)
find_program(MYMEM_LLD_LINK lld-link HINTS ${_llvm_hints} /opt/homebrew/bin
             REQUIRED)
find_program(MYMEM_LLVM_LIB llvm-lib HINTS ${_llvm_hints} REQUIRED)
find_program(MYMEM_LLVM_RC llvm-rc HINTS ${_llvm_hints} REQUIRED)
find_program(MYMEM_LLVM_MT llvm-mt HINTS ${_llvm_hints})

set(CMAKE_C_COMPILER "${MYMEM_CLANG_CL}")
set(CMAKE_CXX_COMPILER "${MYMEM_CLANG_CL}")
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_LINKER "${MYMEM_LLD_LINK}" CACHE FILEPATH "")
set(CMAKE_AR "${MYMEM_LLVM_LIB}" CACHE FILEPATH "")
set(CMAKE_RC_COMPILER "${MYMEM_LLVM_RC}")
if(MYMEM_LLVM_MT)
    set(CMAKE_MT "${MYMEM_LLVM_MT}" CACHE FILEPATH "")
endif()

set(_sysroot "/winsysroot${MSVC_WINE_DIR}")
set(CMAKE_C_FLAGS_INIT "${_sysroot}")
set(CMAKE_CXX_FLAGS_INIT "${_sysroot} /EHsc")
set(CMAKE_EXE_LINKER_FLAGS_INIT "/winsysroot:${MSVC_WINE_DIR}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "/winsysroot:${MSVC_WINE_DIR}")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "/winsysroot:${MSVC_WINE_DIR}")

# The static runtime, as the MSVC presets use: nothing to install in Wine.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)

# Run the programs (tests, the try_run checks) with the msvc-wine prefix's
# wineserver, as the MSVC toolchain does.
find_program(MYMEM_WINE wine HINTS "$ENV{HOME}/wine-install/bin"
             NO_CMAKE_FIND_ROOT_PATH)
set(MYMEM_WINE_PREFIX "${MSVC_WINE_DIR}/wine-prefix")
if(MYMEM_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR
        env
        "WINEPREFIX=${MYMEM_WINE_PREFIX}"
        "WINEDLLOVERRIDES=mscoree,mshtml="
        "WINEDEBUG=-all"
        ${MYMEM_WINE})
endif()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
