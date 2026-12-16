cmake_minimum_required(VERSION 3.20)

# MSVC debug info format from CMAKE_MSVC_DEBUG_INFORMATION_FORMAT (CMake
# 3.25+), used by the msvc-wine toolchain. Must be set before project().
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()

project(mymem
    VERSION 0.1.0
    DESCRIPTION "Memory arena and type-punning helpers for C99"
    LANGUAGES C)

# Emit compile_commands.json for clangd / VS Code IntelliSense.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Release builds always carry symbols, so a crash or a profile of the
# optimised build can be read. Symbols do not change the code generated. Set
# here, before any target, so every target in every folder gets them, in C and
# C++ alike.
#  - gcc and clang: -g.
#  - MSVC: the toolchain compiles with /Z7 (debug info in the objects) in every
#    configuration; /DEBUG has the linker gather it into the program's .pdb.
#    /DEBUG turns off the linker's dead-code and identical-code folding by
#    default, so /OPT:REF and /OPT:ICF turn them back on, as in a normal
#    release.
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options($<$<CONFIG:Release>:-g>)
elseif(MSVC)
    if(NOT CMAKE_MSVC_DEBUG_INFORMATION_FORMAT)
        add_compile_options($<$<CONFIG:Release>:/Z7>)
    endif()
    add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF>
                     $<$<CONFIG:Release>:/OPT:ICF>)
endif()

option(MYMEM_BUILD_TESTS "Build the mymem runtime test executable" ON)
# Before any add_subdirectory: a directory's tests are recorded only if
# testing is already on when CMake reaches it, and mystr (with its example
# tests) is added well before the Tests section below.
if(MYMEM_BUILD_TESTS)
    enable_testing()
endif()
option(MYMEM_STRICT_WARNINGS "Enable -Wall -Wextra style warnings" ON)
# Every warning is an error in this repo's own targets (-Werror, /WX). Set
# as CMake's per-target default before any target exists, so it reaches the
# library, tests, examples and benchmarks, but never a program that links
# the library from outside: the warning flags are PUBLIC, this is not.
# Turn it off with -DMYMEM_WARNINGS_AS_ERRORS=OFF.
option(MYMEM_WARNINGS_AS_ERRORS "Treat warnings as errors in mymem's own targets" ON)
if(MYMEM_WARNINGS_AS_ERRORS)
    set(CMAKE_COMPILE_WARNING_AS_ERROR ON)
endif()
option(MYMEM_SANITIZE "Build with ASan/UBSan for debugging" OFF)
# Set here, before any add_subdirectory: mystr and the examples test it
# when they are configured, and the arena poisons memory that every
# instrumented caller then unpoisons. A plain variable, set either way, so a
# stale cache entry from an older build directory cannot override it.
if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(MYMEM_SANITIZE_FLAGS ON)
else()
    set(MYMEM_SANITIZE_FLAGS OFF)
endif()

# C99: declarations at first use, for (int i = ...), <stdint.h>,
# <stdbool.h>, snprintf, va_copy. Supported by every compiler targeted
# (MSVC since Visual Studio 2013).
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON) # __extension__ is used by the pointer-rejection checks

# --- Naming convention -------------------------------------------------------
# .clang-tidy holds the naming rules (snake_case functions and variables,
# PascalCase types, mymem_/My prefixes). With this on, clang-tidy checks
# every C file as it is compiled, and a broken rule fails the build.
# Clang/GCC builds only: clang-tidy cannot read cl.exe's flags under Wine,
# and a cross build targets another system, so its headers are not the ones
# clang-tidy would see. Must come before the targets are created.
find_program(MYMEM_CLANG_TIDY_EXE NAMES clang-tidy
             HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
option(MYMEM_ENFORCE_NAMING "Fail the build on naming-convention violations"
       ON)
if(MYMEM_ENFORCE_NAMING AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang"
   AND NOT CMAKE_CROSSCOMPILING)
    if(MYMEM_CLANG_TIDY_EXE)
        # The pipe is clang-tidy's regex alternation; CMake would take it
        # for shell, so keep the whole filter in one quoted argument.
        set(MYMEM_TIDY_HEADERS
            "--header-filter=${CMAKE_CURRENT_SOURCE_DIR}/(include|mystr/include)/.*")
        list(APPEND CMAKE_C_CLANG_TIDY
            ${MYMEM_CLANG_TIDY_EXE}
            --quiet
            --warnings-as-errors=readability-identifier-naming,cppcoreguidelines-init-variables
            ${MYMEM_TIDY_HEADERS})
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
file(GLOB MYMEM_COMMON_SOURCES CONFIGURE_DEPENDS src/common/myarena*.c)
if(NOT MYMEM_PLATFORM_SOURCES)
    message(FATAL_ERROR "mymem: no sources found in ${MYMEM_PLATFORM_DIR}")
endif()

add_library(mymem STATIC
    ${MYMEM_COMMON_SOURCES}
    ${MYMEM_PLATFORM_SOURCES}
    include/private/mymem_private.h)

# mystr: strings built on mymem, in its own folder and library. It depends
# on mymem and never the other way round.
add_subdirectory(mystr)
add_library(mymem::mymem ALIAS mymem)
# File names: libmymem.a / libmystr.a on POSIX (CMake's default), mymem.lib /
# mystr.lib on Windows, and mymemd.lib / mystrd.lib for a Windows Debug build
# (the Debug C runtime differs from Release, so the two must not be mistaken
# for each other). POSIX keeps one name: Debug and Release live in separate
# build trees there.
if(MSVC)
    set_target_properties(mymem PROPERTIES DEBUG_POSTFIX d)
endif()

# include/ is the public API (mymem.h, mypun.h, mytypes.h): users of the
# library get it. include/private/ is for the library's own sources only.
target_include_directories(mymem
    PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/private)

# Warning flags are PUBLIC so the library and everything linking it (the
# tests) are built with the same diagnostics. Implicit conversions are
# warned on everywhere (-Wconversion -Wsign-conversion); that is also what
# makes GCC report a PUN() size mismatch at compile time.
if(MYMEM_STRICT_WARNINGS)
    if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
        # clang-cl reads -Wall as /Wall, which is -Weverything; /W4 is
        # -Wall -Wextra.
        # clang-cl ignores -pedantic-errors (unknown argument), so the same
        # thing is spelled out.
        set(MYMEM_WARNING_FLAGS /W4 -Wpedantic -Werror=pedantic -Wshadow
                                -Wcast-align -Wconversion -Wsign-conversion)
    elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        # -pedantic-errors: code that is not standard C is an error, as
        # MSVC's /permissive- makes it below.
        set(MYMEM_WARNING_FLAGS -Wall -Wextra -pedantic-errors -Wshadow
                                -Wcast-align -Wconversion -Wsign-conversion)
    elseif(MSVC)
        # /W4 leaves the int-to-size_t class (C4267, a /W3 warning) off;
        # these three are the conversion warnings, named so the MSVC build
        # sees what clang-cl's -Wconversion sees. /WX makes them errors.
        # /permissive- is MSVC's -Wpedantic: standard C/C++ only, none of
        # Microsoft's non-conforming extensions.
        set(MYMEM_WARNING_FLAGS /W4 /permissive- /w44244 /w44267 /w44245)
    else()
        set(MYMEM_WARNING_FLAGS "")
    endif()
    target_compile_options(mymem PUBLIC ${MYMEM_WARNING_FLAGS})
endif()
# Set for the subdirectories that build their own libraries (mystr).
set(MYMEM_WARNING_FLAGS "${MYMEM_WARNING_FLAGS}" CACHE INTERNAL "")

# MSVC's C library flags fopen, strerror and similar as "unsafe" (C4996) in
# favour of its own _s variants. This code sticks to portable standard C.
if(MSVC)
    target_compile_definitions(mymem PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Tell anyone who asks that this library was built with optimisation. The
# benchmark needs to know: timing a -O0 library and reporting the numbers is
# worse than not reporting them, so it refuses unless this is defined.
if(CMAKE_BUILD_TYPE MATCHES "Release|RelWithDebInfo|MinSizeRel")
    target_compile_definitions(mymem PUBLIC MYMEM_OPTIMISED=1)
endif()

# Instrument the library code too, not just the tests, so ASan/UBSan catch
# bugs inside the arena implementation.
if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    # Every program that links the instrumented library needs the sanitizer
    # runtime too, whether or not it sets the flags itself.
    target_link_options(mymem INTERFACE -fsanitize=address,undefined)
endif()

# Link-time optimisation lets the optimiser see across the mymem/mystr object
# boundaries, so a hot call like mystr_builder_add can inline into its caller
# instead of staying an out-of-line call (measured: 5.5 -> 5.1 ns per append,
# about 8%). It is off for sanitizer builds: LTO and -fsanitize address are a
# poor pair, and a sanitizer build is for finding bugs, not for timing.
option(MYMEM_LTO "Enable link-time optimisation" ON)
# Also off for Debug: its whole point is to step through unoptimised code, and
# an LTO link both defeats that and leaves behind -flto objects that a later
# non-LTO link then complains it cannot read ("unable to open /tmp/lto.o").
if(MYMEM_LTO AND NOT MYMEM_SANITIZE AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(MYMEM_LTO_ACTIVE ON)
    # A multi-config generator (Visual Studio, Xcode) has no CMAKE_BUILD_TYPE,
    # so the test above cannot see its Debug configuration: the options below
    # are tied to the configuration instead (MSVC would otherwise warn
    # LNK4075, /INCREMENTAL against /LTCG, in every Debug link).
    set(MYMEM_IF_LTO "$<NOT:$<CONFIG:Debug>>")
    if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
        # clang-cl: compile to LLVM bitcode. CMake links with lld-link
        # directly, which optimises bitcode objects on its own (and has no
        # -flto switch), and archives them with llvm-lib, which keeps them.
        target_compile_options(mymem PUBLIC $<${MYMEM_IF_LTO}:-flto>)
    elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        # The library's objects are LTO IR, so every link that consumes them
        # must run the LTO plugin: a plain ld sees no code in the archive and
        # reports every symbol undefined. PUBLIC so the tests and examples
        # that link mymem inherit it.
        target_compile_options(mymem PUBLIC $<${MYMEM_IF_LTO}:-flto>)
        target_link_options(mymem PUBLIC $<${MYMEM_IF_LTO}:-flto>)
        # GCC's LTO step inlines mystr_cmp into the tests that compare the
        # failed string (16 bytes, length 0) and reads the memcmp for strings
        # over 16 bytes in mystr_bytes_order as an over-read: that branch
        # never runs for it, but the storage is not const, so GCC cannot
        # know. A pragma there is not honoured at link time; this is the
        # link step only, so compile-time warnings stay on.
        # A bare -flto makes GCC compile the LTRANS partitions one at a time
        # and warn so ("using serial compilation of N LTRANS jobs"); =auto
        # runs them in parallel (make's jobserver, else one per core). The
        # partitions, and so the code, are the same either way.
        # -Wno-stringop-overflow likewise: inlined into the map tests'
        # map_key, mystr_new_exact's word copy (mystr_copy_small) is read as
        # an 8-byte store into "a region of size 0", the failed string it
        # returns when the arena is full, which that path never writes.
        if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
            target_link_options(mymem PUBLIC
                $<${MYMEM_IF_LTO}:-flto=auto -Wno-stringop-overread
                -Wno-stringop-overflow>)
        endif()
        # Apple's linker compiles the LTO code into a temporary /tmp/lto.o
        # and deletes it after the link, but that object is where the debug
        # info lives: the program's debug map points at the deleted file, and
        # lldb and dsymutil find no symbols. Keep it, one per program, in the
        # build folder. ($<TARGET_PROPERTY:NAME> is the program being linked.)
        if(APPLE)
            file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/lto)
            target_link_options(mymem PUBLIC
                "LINKER:-object_path_lto,${CMAKE_BINARY_DIR}/lto/$<TARGET_PROPERTY:NAME>.o")
        endif()
        # GCC on macOS has no linker plugin: its LTO step reads only the
        # objects named on the command line, and takes a static archive's
        # members as plain machine code. Every mystr call stayed a call, even
        # the always_inline ones (starts_with: 4.8 ns against std's 0.5).
        # Programs get the libraries' objects as well, so the LTO step sees
        # them; the archives then supply nothing, so nothing is duplicated.
        # Linux GCC (plugin) and every other compiler are unaffected.
        if(APPLE AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
            target_link_options(mymem INTERFACE
                $<${MYMEM_IF_LTO}:$<TARGET_OBJECTS:mymem>>)
            target_link_options(mystr INTERFACE
                $<${MYMEM_IF_LTO}:$<TARGET_OBJECTS:mystr>>)
        endif()
    elseif(MSVC)
        # MSVC's form: /GL compiles to code the linker can still optimise, and
        # /LTCG links it. PUBLIC, so mystr and every program linking these
        # libraries are compiled the same way: mystr's MyStr and MyStrBuilder
        # are opaque, and its small accessors only inline into a program's
        # loops this way. lib.exe needs /LTCG too to archive /GL objects.
        target_compile_options(mymem PUBLIC $<${MYMEM_IF_LTO}:/GL>)
        target_link_options(mymem PUBLIC $<${MYMEM_IF_LTO}:/LTCG>)
        set_target_properties(mymem mystr PROPERTIES
            STATIC_LIBRARY_OPTIONS $<${MYMEM_IF_LTO}:/LTCG>)
    endif()
endif()

# The library itself is built at -O1 in Debug, as a C++ standard library is:
# libc++'s std::string::append is optimised code even in a debug program, so
# an unoptimised mystr lost to it (the debug builder ran at 0.96x of +=; at
# -O1 it ran at 1.27x, and every other debug row about doubled). Debug keeps
# everything it is for: -g, asserts, the 0xCD/0xDD fills and ASan, which
# depend on NDEBUG and the sanitizer flags, not on -O. Only the library's
# own sources are affected; a program built in Debug is still -O0. Turn it
# off to step through the library's code line by line, with every variable
# visible. gcc and clang only: MSVC's Debug runtime checks (/RTC1) cannot be
# combined with optimisation, and its debug builder already wins 1.7-2.2x.
option(MYMEM_OPTIMIZE_IN_DEBUG "Build mymem and mystr at -O1 in Debug" ON)
if(MYMEM_OPTIMIZE_IN_DEBUG AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem PRIVATE $<$<CONFIG:Debug>:-O1>)
    target_compile_options(mystr PRIVATE $<$<CONFIG:Debug>:-O1>)
endif()

# --- Formatting --------------------------------------------------------------
# Every build first formats all C files in place: clang-format with the repo's
# .clang-format, then tools/blank_line_after_brace.py, which adds the blank
# line after each function's `{` that clang-format cannot add. Files already
# formatted are not rewritten. VS Code does the same on save. The `format`
# tests check it. Builds on the Mac host only (not the Windows presets, which
# would race over the same files).
option(MYMEM_FORMAT_ON_BUILD "Format the C sources in place on every build" ON)
find_program(MYMEM_CLANG_FORMAT_EXE NAMES clang-format
             HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
find_package(Python3 COMPONENTS Interpreter)
set(MYMEM_BLANK_LINE_SCRIPT ${CMAKE_CURRENT_SOURCE_DIR}/tools/blank_line_after_brace.py)
file(GLOB_RECURSE MYMEM_FORMAT_FILES CONFIGURE_DEPENDS
     include/*.h src/*.c src/*.h mystr/include/*.h mystr/include/private/*.h
     mystr/src/*.c tests/*.c tests/*.h examples/*.c examples/*.h
     bindings/*.cpp bindings/*.hpp perf/*.c
     mystr/bindings/cpp/*.cpp mystr/bindings/cpp/*.hpp
     mystr/bindings/cpp/perf/*.cpp)
set(MYMEM_CAN_FORMAT OFF)
if(MYMEM_CLANG_FORMAT_EXE AND Python3_Interpreter_FOUND AND NOT WIN32)
    set(MYMEM_CAN_FORMAT ON)
endif()
if(MYMEM_FORMAT_ON_BUILD)
    if(MYMEM_CAN_FORMAT)
        add_custom_target(mymem_format
            COMMAND ${MYMEM_CLANG_FORMAT_EXE} -i ${MYMEM_FORMAT_FILES}
            COMMAND Python3::Interpreter ${MYMEM_BLANK_LINE_SCRIPT}
                    ${MYMEM_FORMAT_FILES}
            COMMENT "mymem: formatting C sources"
            VERBATIM)
        # Before the library compiles, so before everything that uses it.
        add_dependencies(mymem mymem_format)
    elseif(NOT WIN32)
        message(WARNING "mymem: clang-format or python3 not found; sources not formatted on build")
    endif()
endif()

# --- Tests -------------------------------------------------------------------
if(MYMEM_BUILD_TESTS)
    add_subdirectory(tests)

    # Fail if any C file is not formatted (see Formatting above).
    if(MYMEM_CAN_FORMAT)
        add_test(NAME format
                 COMMAND ${MYMEM_CLANG_FORMAT_EXE} --dry-run --Werror
                         ${MYMEM_FORMAT_FILES})
        add_test(NAME format_blank_line_after_brace
                 COMMAND Python3::Interpreter ${MYMEM_BLANK_LINE_SCRIPT}
                         --check ${MYMEM_FORMAT_FILES})
    endif()
endif()

# --- Examples ----------------------------------------------------------------
option(MYMEM_BUILD_EXAMPLES "Build the example programs in examples/" ON)
if(MYMEM_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# --- C++ bindings ------------------------------------------------------------
# Each library's wrapper lives in its own tree: bindings/cpp for mymem
# (mymem.hpp, exported as mymem::cpp) and mystr/bindings/cpp for mystr
# (mystr.hpp). The mystr example links mymem::cpp, so it includes
# "mymem.hpp" by name, with no relative path. C++ is enabled for those
# folders only; the libraries are C.
option(MYMEM_BUILD_CPP_BINDINGS "Build the C++ wrapper examples in bindings/cpp and mystr/bindings/cpp" ON)
if(MYMEM_BUILD_CPP_BINDINGS)
    enable_language(CXX)
    add_subdirectory(bindings/cpp)      # mymem: Arena, Scratch, Temp
    add_subdirectory(mystr/bindings/cpp) # mystr: Str, Pos, View
endif()
