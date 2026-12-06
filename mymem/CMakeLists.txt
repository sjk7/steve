cmake_minimum_required(VERSION 3.20)

# MSVC debug info format from CMAKE_MSVC_DEBUG_INFORMATION_FORMAT (CMake
# 3.25+), used by the msvc-wine toolchain. Must be set before project().
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()

project(mymem
    VERSION 0.1.0
    DESCRIPTION "Memory arena and type-punning helpers for C89"
    LANGUAGES C)

# Emit compile_commands.json for clangd / VS Code IntelliSense.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(MYMEM_BUILD_TESTS "Build the mymem runtime test executable" ON)
option(MYMEM_STRICT_WARNINGS "Enable -Wall -Wextra style warnings (never -Werror)" ON)
option(MYMEM_SIZE_MISMATCH_WARNINGS
       "Enable -Wconversion so PUN() reports size mismatches at compile time" OFF)
option(MYMEM_SANITIZE "Build with ASan/UBSan for debugging" OFF)

# The header is C89-clean; keep consumers on the same dialect.
set(CMAKE_C_STANDARD 90)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON) # __extension__ is used by the pointer-rejection checks

# --- Naming convention -------------------------------------------------------
# .clang-tidy holds the naming rules (snake_case functions and variables,
# PascalCase types, mymem_/My prefixes). With this on, clang-tidy checks
# every C file as it is compiled, and a broken rule fails the build.
# Clang/GCC builds only: clang-tidy cannot read cl.exe's flags under Wine.
# Must come before the targets are created.
find_program(MYMEM_CLANG_TIDY_EXE NAMES clang-tidy
             HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
option(MYMEM_ENFORCE_NAMING "Fail the build on naming-convention violations"
       ON)
if(MYMEM_ENFORCE_NAMING AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    if(MYMEM_CLANG_TIDY_EXE)
        set(CMAKE_C_CLANG_TIDY
            ${MYMEM_CLANG_TIDY_EXE}
            --quiet
            --warnings-as-errors=readability-identifier-naming
            --header-filter=${CMAKE_CURRENT_SOURCE_DIR}/include/.*)
        message(STATUS "mymem: naming convention enforced (${MYMEM_CLANG_TIDY_EXE})")
    else()
        message(WARNING "mymem: clang-tidy not found; naming convention not checked")
    endif()
endif()

# --- Library -----------------------------------------------------------------
# src/common/ is built on every platform; the platform folder supplies the
# OS-specific parts of the mymem.h API: src/posix (macOS/Linux, mmap) or
# src/win32 (Windows, VirtualAlloc).
if(WIN32)
    set(MYMEM_PLATFORM_DIR src/win32)
else()
    set(MYMEM_PLATFORM_DIR src/posix)
endif()
file(GLOB MYMEM_PLATFORM_SOURCES CONFIGURE_DEPENDS ${MYMEM_PLATFORM_DIR}/*.c)
file(GLOB MYMEM_COMMON_SOURCES CONFIGURE_DEPENDS src/common/*.c)
if(NOT MYMEM_PLATFORM_SOURCES)
    message(FATAL_ERROR "mymem: no sources found in ${MYMEM_PLATFORM_DIR}")
endif()

add_library(mymem STATIC
    ${MYMEM_COMMON_SOURCES}
    ${MYMEM_PLATFORM_SOURCES}
    include/private/mymem_private.h)
add_library(mymem::mymem ALIAS mymem)

# include/ is the public API (mymem.h, mypun.h, mytypes.h): users of the
# library get it. include/private/ is for the library's own sources only.
target_include_directories(mymem
    PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/private)

# Warning flags are PUBLIC so the library and everything linking it (the
# tests) are built with the same diagnostics.
if(MYMEM_STRICT_WARNINGS)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        set(MYMEM_WARNING_FLAGS -Wall -Wextra -Wshadow -Wcast-align)
    elseif(MSVC)
        set(MYMEM_WARNING_FLAGS /W4)
    else()
        set(MYMEM_WARNING_FLAGS "")
    endif()
    target_compile_options(mymem PUBLIC ${MYMEM_WARNING_FLAGS})
endif()

# MSVC's C library flags fopen, strerror and similar as "unsafe" (C4996) in
# favour of its own _s variants. This code sticks to portable standard C.
if(MSVC)
    target_compile_definitions(mymem PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# PUN()'s size-mismatch diagnostic is a -Wconstant-conversion warning. Clang
# enables that by default; GCC reports it only with -Wconversion, so turn this
# on for GCC builds (or to be explicit about it).
if(MYMEM_SIZE_MISMATCH_WARNINGS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem PUBLIC -Wconversion)
endif()

# Instrument the library code too, not just the tests, so ASan/UBSan catch
# bugs inside the arena implementation.
if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
endif()

# --- Tests -------------------------------------------------------------------
if(MYMEM_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# --- Examples ----------------------------------------------------------------
option(MYMEM_BUILD_EXAMPLES "Build the example programs in examples/" ON)
if(MYMEM_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
