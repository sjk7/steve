# Build for 64-bit Windows with MinGW-w64 (x86_64-w64-mingw32-gcc), run under
# Wine. Unlike the MSVC-wine toolchain, the compiler itself is a native macOS
# binary, so only the .exe files need Wine.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(MINGW_PREFIX "x86_64-w64-mingw32" CACHE STRING "MinGW tool prefix")
find_program(CMAKE_C_COMPILER NAMES ${MINGW_PREFIX}-gcc REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES ${MINGW_PREFIX}-g++ REQUIRED)
find_program(CMAKE_RC_COMPILER NAMES ${MINGW_PREFIX}-windres REQUIRED)
# gcc-ar and gcc-ranlib, not plain ar and ranlib: with -flto the objects hold
# only gcc's LTO IR, and the plain tools write an archive index with none of
# their symbols in it, so the linker found nothing and reported every library
# symbol undefined. The gcc- wrappers load the LTO plugin and index them.
set(CMAKE_AR ${MINGW_PREFIX}-gcc-ar)
set(CMAKE_RANLIB ${MINGW_PREFIX}-gcc-ranlib)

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
