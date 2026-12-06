cmake_minimum_required(VERSION 3.20)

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

# --- Library -----------------------------------------------------------------
# Platform-specific sources: POSIX (macOS/Linux) uses mmap, Windows uses
# VirtualAlloc. Each platform folder implements the same mymem.h API.
if(WIN32)
    file(GLOB MYMEM_PLATFORM_SOURCES CONFIGURE_DEPENDS src/win32/*.c)
else()
    file(GLOB MYMEM_PLATFORM_SOURCES CONFIGURE_DEPENDS src/posix/*.c)
endif()
if(NOT MYMEM_PLATFORM_SOURCES)
    message(FATAL_ERROR "mymem: no sources found for this platform")
endif()

add_library(mymem STATIC ${MYMEM_PLATFORM_SOURCES})
add_library(mymem::mymem ALIAS mymem)
target_include_directories(mymem PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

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
