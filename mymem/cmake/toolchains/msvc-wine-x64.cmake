# Build for 64-bit Windows with the real MSVC compiler (cl.exe), run under
# Wine via msvc-wine (https://github.com/mstorsjo/msvc-wine), installed in
# $MSVC_WINE_DIR (default ~/msvc). Tests run under the same Wine.
#
# The tools are reached through msvc-wine/msvc-tool (see there), which pins
# the Wine prefix so builds work from any shell or editor.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

if(DEFINED ENV{MSVC_WINE_DIR})
    set(MSVC_WINE_DIR "$ENV{MSVC_WINE_DIR}")
else()
    set(MSVC_WINE_DIR "$ENV{HOME}/msvc")
endif()
if(NOT EXISTS "${MSVC_WINE_DIR}/bin/x64/cl")
    message(FATAL_ERROR
        "msvc-wine not found in ${MSVC_WINE_DIR} (set MSVC_WINE_DIR). "
        "Install it with msvc-wine's vsdownload.py and install.sh.")
endif()

set(_msvc_tools "${CMAKE_CURRENT_LIST_DIR}/msvc-wine")
set(CMAKE_C_COMPILER   "${_msvc_tools}/cl")
set(CMAKE_CXX_COMPILER "${_msvc_tools}/cl")
set(CMAKE_LINKER       "${_msvc_tools}/link" CACHE FILEPATH "")
set(CMAKE_AR           "${_msvc_tools}/lib" CACHE FILEPATH "")
set(CMAKE_RC_COMPILER  "${_msvc_tools}/rc")
set(CMAKE_MT           "${_msvc_tools}/mt" CACHE FILEPATH "")

# Run one MSVC tool at a time. Several cl.exe starting together under Wine
# on macOS can hang, and can leave the wineserver wedged so that every later
# Wine program hangs too. This build is small, so serial costs little.
set_property(GLOBAL PROPERTY JOB_POOLS msvc_wine=1)
set(CMAKE_JOB_POOL_COMPILE msvc_wine)
set(CMAKE_JOB_POOL_LINK msvc_wine)

# Static C runtime, so the .exe needs no MSVC runtime DLLs: Wine has no
# debug ones (ucrtbased.dll, vcruntime140d.dll).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Debug info inside the .obj files (/Z7), not a .pdb via /Zi: /Zi starts the
# mspdbsrv.exe helper, which needs winbind under Wine and fails on macOS.
# Takes effect through policy CMP0141, set in the top-level CMakeLists.txt.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)

# Tests: run the .exe files under the same Wine and prefix as the compiler.
# MYMEM_WINE* are used by tests/CMakeLists.txt.
find_program(MYMEM_WINE wine HINTS "$ENV{HOME}/wine-install/bin" NO_CMAKE_FIND_ROOT_PATH)
set(MYMEM_WINE_PREFIX "${MSVC_WINE_DIR}/wine-prefix")
# Starts the always-running wineserver the tests need (see the script).
set(MYMEM_WINE_ENSURE_SERVER "${_msvc_tools}/ensure-wineserver")
if(MYMEM_WINE)
    set(CMAKE_CROSSCOMPILING_EMULATOR
        env
        "WINEPREFIX=${MYMEM_WINE_PREFIX}"
        "WINEDLLOVERRIDES=mscoree,mshtml="
        "WINEDEBUG=-all"
        ${MYMEM_WINE})
endif()

# For clangd (see .clangd): the MSVC and Windows SDK headers that cl.exe
# finds through Wine's INCLUDE, linked into <build>/msvc-include under fixed
# names, so .clangd can name them by a path relative to the build folder,
# with no home directory and no version number in it. The newest installed
# MSVC and SDK. Not in try_compile's scratch projects.
get_property(_msvc_in_try GLOBAL PROPERTY IN_TRY_COMPILE)
if(NOT _msvc_in_try AND CMAKE_BINARY_DIR)
    file(GLOB _msvc_vers LIST_DIRECTORIES true
        "${MSVC_WINE_DIR}/VC/Tools/MSVC/*")
    file(GLOB _msvc_sdks LIST_DIRECTORIES true
        "${MSVC_WINE_DIR}/kits/10/include/*")
    list(SORT _msvc_vers COMPARE NATURAL)
    list(SORT _msvc_sdks COMPARE NATURAL)
    list(POP_BACK _msvc_vers _msvc_ver)
    list(POP_BACK _msvc_sdks _msvc_sdk)
    if(_msvc_ver AND _msvc_sdk)
        set(_msvc_links "${CMAKE_BINARY_DIR}/msvc-include")
        file(MAKE_DIRECTORY "${_msvc_links}")
        foreach(_pair "vc=${_msvc_ver}/include" "ucrt=${_msvc_sdk}/ucrt"
                      "um=${_msvc_sdk}/um" "shared=${_msvc_sdk}/shared")
            string(REPLACE "=" ";" _pair "${_pair}")
            list(GET _pair 0 _name)
            list(GET _pair 1 _target)
            file(REMOVE "${_msvc_links}/${_name}")
            file(CREATE_LINK "${_target}" "${_msvc_links}/${_name}" SYMBOLIC)
        endforeach()
    endif()
endif()
