# Cross-compile for 64-bit Windows with the MinGW-w64 toolchain (Homebrew: mingw-w64).
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(MINGW_TRIPLE x86_64-w64-mingw32)
set(CMAKE_C_COMPILER   ${MINGW_TRIPLE}-gcc)
set(CMAKE_CXX_COMPILER ${MINGW_TRIPLE}-g++)
set(CMAKE_RC_COMPILER  ${MINGW_TRIPLE}-windres)

# Search the MinGW sysroot for libraries/headers, but the host for programs.
set(CMAKE_FIND_ROOT_PATH /opt/homebrew/opt/mingw-w64/toolchain-x86_64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

# Static runtime: the .exe runs under Wine or on Windows without MinGW DLLs.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")

# Let CTest run the Windows test executables through Wine, if installed.
find_program(MINGW_WINE wine HINTS "$ENV{HOME}/wine-install/bin" NO_CMAKE_FIND_ROOT_PATH)
if(MINGW_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR ${MINGW_WINE})
endif()
