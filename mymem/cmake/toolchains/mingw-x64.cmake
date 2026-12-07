# Build for 64-bit Windows with MinGW-w64 (x86_64-w64-mingw32-gcc), run under
# Wine. Unlike the MSVC-wine toolchain, the compiler itself is a native macOS
# binary, so only the .exe files need Wine.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(MINGW_PREFIX "x86_64-w64-mingw32" CACHE STRING "MinGW tool prefix")
find_program(CMAKE_C_COMPILER NAMES ${MINGW_PREFIX}-gcc REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES ${MINGW_PREFIX}-g++ REQUIRED)
find_program(CMAKE_RC_COMPILER NAMES ${MINGW_PREFIX}-windres REQUIRED)
set(CMAKE_AR ${MINGW_PREFIX}-ar)
set(CMAKE_RANLIB ${MINGW_PREFIX}-ranlib)

# No LTO. With -flto, MinGW-w64's gcc leaves only the .gnu.lto_* IR in each
# archive member - no .text symbol - and GNU ld for PE/COFF does not run the
# LTO plugin over archive members here, so every library symbol comes out
# undefined at link time. The native macOS and MSVC builds do use LTO; this is
# the one toolchain that cannot, and it is the compiler's limitation, not a
# setting worth working around.
set(MYMEM_LTO OFF CACHE BOOL "Link-time optimisation (unavailable for MinGW)" FORCE)

# Static libstdc++/libgcc/winpthread, so the .exe needs no MinGW runtime DLLs
# and runs on any Windows (and under any Wine prefix) without DLL hunting.
add_link_options(-static-libgcc -static-libstdc++ -static)

# Tests: run the .exe files under Wine, same as the MSVC-wine toolchain.
find_program(MYMEM_WINE wine HINTS "$ENV{HOME}/wine-install/bin" NO_CMAKE_FIND_ROOT_PATH)
if(MYMEM_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR
        env
        "WINEDEBUG=-all"
        ${MYMEM_WINE})
endif()
