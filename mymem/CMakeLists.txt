cmake_minimum_required(VERSION 3.20)

project(mymem
    VERSION 0.1.0
    DESCRIPTION "Debuggable type-punning helpers for C89"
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

# --- Library (header-only) ---------------------------------------------------
add_library(mymem INTERFACE)
add_library(mymem::mymem ALIAS mymem)
target_include_directories(mymem INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

if(MYMEM_STRICT_WARNINGS)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        set(MYMEM_WARNING_FLAGS -Wall -Wextra -Wshadow -Wcast-align)
    elseif(MSVC)
        set(MYMEM_WARNING_FLAGS /W4)
    else()
        set(MYMEM_WARNING_FLAGS "")
    endif()
    target_compile_options(mymem INTERFACE ${MYMEM_WARNING_FLAGS})
endif()

# PUN()'s size-mismatch diagnostic is a -Wconstant-conversion warning. Clang
# enables that by default; GCC reports it only with -Wconversion, so turn this
# on for GCC builds (or to be explicit about it).
if(MYMEM_SIZE_MISMATCH_WARNINGS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem INTERFACE -Wconversion)
endif()

# --- Tests -------------------------------------------------------------------
if(MYMEM_BUILD_TESTS)
    enable_testing()

    add_executable(mymem_test src/mymem_test.c)
    target_link_libraries(mymem_test PRIVATE mymem::mymem)

    # Asserts are the actual test assertions: they must never be compiled out.
    target_compile_options(mymem_test PRIVATE
        $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-UNDEBUG>
        $<$<C_COMPILER_ID:MSVC>:/UNDEBUG>)

    if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(mymem_test PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(mymem_test PRIVATE -fsanitize=address,undefined)
    endif()

    add_test(NAME mymem.runtime COMMAND mymem_test)
endif()
