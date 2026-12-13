# C++ wrapper example: scratch scopes and arenas freed by destructors. The
# library stays C; only this example is C++ (C++11). Run as a test too.
add_executable(mymem_cpp_scratch_example scratch_example.cpp)
target_include_directories(mymem_cpp_scratch_example PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mymem_cpp_scratch_example PRIVATE mymem::mymem)
set_target_properties(mymem_cpp_scratch_example PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(mymem_cpp_scratch_example PRIVATE /W4 /EHsc)
else()
    target_compile_options(mymem_cpp_scratch_example PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(MYMEM_SANITIZE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem_cpp_scratch_example PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mymem_cpp_scratch_example PRIVATE -fsanitize=address,undefined)
endif()

if(MYMEM_BUILD_TESTS)
    add_test(NAME example_cpp_scratch COMMAND mymem_cpp_scratch_example)
    # Under Wine, use the wineserver the tests start (see tests/).
    if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
        set_tests_properties(example_cpp_scratch PROPERTIES FIXTURES_REQUIRED wine_server)
    endif()
endif()

# mystr::Str from C++: a one-pointer value over mystr, with the C functions as
# members and static_asserts that the class adds no size. Run as a test too.
add_executable(mystr_cpp_example mystr_example.cpp)
target_include_directories(mystr_cpp_example PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mystr_cpp_example PRIVATE mystr::mystr)
set_target_properties(mystr_cpp_example PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(mystr_cpp_example PRIVATE /W4 /EHsc)
else()
    target_compile_options(mystr_cpp_example PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MYMEM_BUILD_TESTS)
    add_test(NAME example_cpp_mystr COMMAND mystr_cpp_example)
    if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
        set_tests_properties(example_cpp_mystr PROPERTIES FIXTURES_REQUIRED wine_server)
    endif()
endif()

# --- Benchmark ---------------------------------------------------------------
# The mystr vs std::string comparison. It is built with optimisation even in a
# Debug tree, and that is the point: a timing harness compiled -O0 measures
# the compiler, not the code. Building it here rather than compiling it by
# hand also means every configuration gets the same flags as the library it
# links (including LTO), which a hand-written command line silently did not.
#
# It is not a ctest: it prints a table and has no pass/fail, and a reported
# number is only meaningful on an idle machine. Run it directly:
#   ./mystr/bindings/cpp/mystr_bench_test [--checks] [calls]
# The benchmark harness lives next to this file, in perf/.
add_executable(mystr_bench_test perf/mystr_bench_test.cpp)
target_link_libraries(mystr_bench_test PRIVATE mystr::mystr)
target_include_directories(mystr_bench_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# Which standard the benchmark is built at. The reports compare C++17 and
# C++23; C++20 and later add the std::format row, and C++11 is the floor (a
# build below 20 simply omits that row). A knob: -DMYMEM_BENCH_CXX_STANDARD=17
# in a separate build tree produces the C++17 column. MSVC needs
# /Zc:__cplusplus or __cplusplus stays 199711 and the std::format row vanishes
# silently, so that is set below for the whole target.
set(MYMEM_BENCH_CXX_STANDARD "23" CACHE STRING
    "C++ standard to build the mystr benchmark at (11 or later: 11, 17, 20, 23)")
set_target_properties(mystr_bench_test PROPERTIES
    CXX_STANDARD ${MYMEM_BENCH_CXX_STANDARD}
    CXX_STANDARD_REQUIRED ON)
# The harness is normally optimised even in a Debug tree, because timing -O0
# code measures the compiler. The debug results table is the deliberate
# exception: it wants the harness and the library both at -O0, so that what is
# timed is the unoptimised code a debugger would step through. That has to be
# asked for explicitly, and MYSTR_BENCH_ALLOW_UNOPTIMISED then waives the
# harness's own refusal to time an unoptimised library.
option(MYMEM_BENCH_UNOPTIMISED "Build the benchmark unoptimised, to match a Debug library" OFF)
if(MYMEM_BENCH_UNOPTIMISED)
    target_compile_definitions(mystr_bench_test PRIVATE MYSTR_BENCH_ALLOW_UNOPTIMISED)
endif()
if(MSVC)
    if(MYMEM_BENCH_UNOPTIMISED)
        # No /Od: the Debug configuration's own flags (notably /RTC1, which
        # conflicts with any /O switch) already give an unoptimised build. No
        # debug-info switch either: the toolchain sets /Z7 on purpose (see
        # msvc-wine-x64.cmake), and /Zi here would override it and start the
        # mspdbsrv helper that hangs under Wine.
        target_compile_options(mystr_bench_test PRIVATE /W4 /EHsc /Zc:__cplusplus)
    else()
        target_compile_options(mystr_bench_test PRIVATE /W4 /EHsc /O2 /DNDEBUG /Zc:__cplusplus)
    endif()
    if(MYMEM_LTO_ACTIVE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(mystr_bench_test PRIVATE -flto) # clang-cl
    elseif(MYMEM_LTO_ACTIVE)
        target_compile_options(mystr_bench_test PRIVATE /GL)
        target_link_options(mystr_bench_test PRIVATE /LTCG)
    endif()
else()
    if(MYMEM_BENCH_UNOPTIMISED)
        target_compile_options(mystr_bench_test PRIVATE -Wall -Wextra -Wpedantic -O0 -g)
    else()
        target_compile_options(mystr_bench_test PRIVATE -Wall -Wextra -Wpedantic -O2 -DNDEBUG)
    endif()
    if(MYMEM_LTO_ACTIVE)
        target_compile_options(mystr_bench_test PRIVATE -flto)
        target_link_options(mystr_bench_test PRIVATE -flto)
    endif()
endif()
