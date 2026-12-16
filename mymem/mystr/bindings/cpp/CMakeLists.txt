# mystr::Str from C++: a one-pointer value over mystr, with the C functions as
# members and static_asserts that the class adds no size. Run as a test too.
add_executable(mystr_cpp_example mystr_example.cpp)
target_include_directories(mystr_cpp_example PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# The arena wrapper, by its include folder: #include "mymem.hpp".
target_link_libraries(mystr_cpp_example PRIVATE mystr::mystr mymem::cpp)
set_target_properties(mystr_cpp_example PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mystr_cpp_example PRIVATE
        /W4 /EHsc -Wconversion -Wsign-conversion -Wno-format-security)
elseif(MSVC)
    # The conversion warnings clang-cl gets from -Wconversion (-WX errors).
    target_compile_options(mystr_cpp_example PRIVATE
        /W4 /EHsc /w44244 /w44267 /w44245)
else()
    target_compile_options(mystr_cpp_example PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        -Wno-format-security)
endif()

# mystr::Str by example: one function per task, printed and checked as it
# runs, so it is both the tutorial and a test of what the tutorial claims.
add_executable(mystr_examples mystr_examples.cpp)
target_include_directories(mystr_examples PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mystr_examples PRIVATE mystr::mystr mymem::cpp)
set_target_properties(mystr_examples PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mystr_examples PRIVATE
        /W4 /EHsc -Wconversion -Wsign-conversion -Wno-format-security)
elseif(MSVC)
    target_compile_options(mystr_examples PRIVATE
        /W4 /EHsc /w44244 /w44267 /w44245)
else()
    target_compile_options(mystr_examples PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        -Wno-format-security)
endif()

# mystr::Str's members and rules, each against the C function and against
# std::string. A test, so it exits non-zero on a failure; it prints how many
# checks ran and how many failed.
add_executable(mystr_cpp_test mystr_test.cpp)
target_include_directories(mystr_cpp_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mystr_cpp_test PRIVATE mystr::mystr mymem::cpp)
set_target_properties(mystr_cpp_test PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mystr_cpp_test PRIVATE
        /W4 /EHsc -Wconversion -Wsign-conversion -Wno-format-security)
elseif(MSVC)
    # The conversion warnings clang-cl gets from -Wconversion (-WX errors).
    target_compile_options(mystr_cpp_test PRIVATE
        /W4 /EHsc /w44244 /w44267 /w44245)
else()
    target_compile_options(mystr_cpp_test PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        -Wno-format-security)
endif()

# The NULL-argument checks, in a program of their own built with NDEBUG in every
# configuration: a Debug build of the class asserts on a NULL arena or text, so
# those cases cannot run beside the rest of the tests there. This is what a
# release caller sees.
add_executable(mystr_cpp_null_test mystr_null_test.cpp)
target_include_directories(mystr_cpp_null_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mystr_cpp_null_test PRIVATE mystr::mystr mymem::cpp)
target_compile_definitions(mystr_cpp_null_test PRIVATE NDEBUG)
set_target_properties(mystr_cpp_null_test PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)
if(MSVC AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mystr_cpp_null_test PRIVATE
        /W4 /EHsc -Wconversion -Wsign-conversion -Wno-format-security)
elseif(MSVC)
    target_compile_options(mystr_cpp_null_test PRIVATE
        /W4 /EHsc /w44244 /w44267 /w44245)
else()
    target_compile_options(mystr_cpp_null_test PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        -Wno-format-security)
endif()

if(MYMEM_BUILD_TESTS)
    add_test(NAME example_cpp_mystr COMMAND mystr_cpp_example)
    add_test(NAME examples_cpp_mystr COMMAND mystr_examples)
    add_test(NAME test_cpp_mystr COMMAND mystr_cpp_test)
    add_test(NAME test_cpp_mystr_null COMMAND mystr_cpp_null_test)
    if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
        set_tests_properties(example_cpp_mystr test_cpp_mystr
            PROPERTIES FIXTURES_REQUIRED wine_server)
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
# Two programs from one harness: mystr_bench_test (everything) and
# str_vs_std_bench (only the mystr::Str rows against std::string, so it can be
# run alone, pinned to its own core): the same perf/mystr_bench_test.cpp,
# built again with MYSTR_STR_VS_STD, which picks its main().
# A Debug tree builds the benchmarks unoptimised, with symbols, to match its
# Debug library (the harness refuses to time an optimised harness against an
# unoptimised library, and MSVC will not take /O2 beside Debug's /RTC1). Any
# other build type is optimised. Either can be forced with the option.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(MYMEM_BENCH_UNOPTIMISED_DEFAULT ON)
else()
    set(MYMEM_BENCH_UNOPTIMISED_DEFAULT OFF)
endif()
option(MYMEM_BENCH_UNOPTIMISED "Build the benchmark unoptimised, to match a Debug library" ${MYMEM_BENCH_UNOPTIMISED_DEFAULT})
# CI turns this off: it runs the tests only, never the comparison benches.
option(MYMEM_BUILD_BENCHMARKS "Build the mystr vs std::string benchmarks" ON)
if(MYMEM_BUILD_BENCHMARKS)
foreach(bench_tgt mystr_bench_test str_vs_std_bench)
    add_executable(${bench_tgt} perf/mystr_bench_test.cpp)
    # mymem::cpp for "mymem.hpp" (the Str rows' arenas), as the example does.
    target_link_libraries(${bench_tgt} PRIVATE mystr::mystr mymem::cpp)
    # The text the shakespeare rows load and split.
    target_compile_definitions(${bench_tgt} PRIVATE
        MYSTR_TESTDATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../testdata")
    target_include_directories(${bench_tgt} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    if(bench_tgt STREQUAL "str_vs_std_bench")
        target_compile_definitions(${bench_tgt} PRIVATE MYSTR_STR_VS_STD=1)
    endif()
    # Which standard the benchmark is built at. The reports compare C++17 and
    # C++23; C++20 and later add the std::format row, and C++11 is the floor (a
    # build below 20 simply omits that row). A knob: -DMYMEM_BENCH_CXX_STANDARD=17
    # in a separate build tree produces the C++17 column. MSVC needs
    # /Zc:__cplusplus or __cplusplus stays 199711 and the std::format row vanishes
    # silently, so that is set below for the whole target.
    set(MYMEM_BENCH_CXX_STANDARD "23" CACHE STRING
        "C++ standard to build the mystr benchmark at (11 or later: 11, 17, 20, 23)")
    set_target_properties(${bench_tgt} PROPERTIES
        CXX_STANDARD ${MYMEM_BENCH_CXX_STANDARD}
        CXX_STANDARD_REQUIRED ON)
    # The harness is normally optimised even in a Debug tree, because timing -O0
    # code measures the compiler. The debug results table is the deliberate
    # exception: it wants the harness and the library both at -O0, so that what is
    # timed is the unoptimised code a debugger would step through. That has to be
    # asked for explicitly, and MYSTR_BENCH_ALLOW_UNOPTIMISED then waives the
    # harness's own refusal to time an unoptimised library.
        if(MYMEM_BENCH_UNOPTIMISED)
        target_compile_definitions(${bench_tgt} PRIVATE MYSTR_BENCH_ALLOW_UNOPTIMISED)
    endif()
    if(MSVC)
        # Conversion warnings as clang-cl's -Wconversion gives them (C4244,
        # C4267, C4245); -WX makes every warning an error.
        set(MYSTR_BENCH_CONVERSION_FLAGS /w44244 /w44267 /w44245)
        if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            set(MYSTR_BENCH_CONVERSION_FLAGS -Wconversion -Wsign-conversion
        -Wno-format-security)
        endif()
        if(MYMEM_BENCH_UNOPTIMISED)
            # No /Od: the Debug configuration's own flags (notably /RTC1, which
            # conflicts with any /O switch) already give an unoptimised build. No
            # debug-info switch either: the toolchain sets /Z7 on purpose (see
            # msvc-wine-x64.cmake), and /Zi here would override it and start the
            # mspdbsrv helper that hangs under Wine.
            target_compile_options(${bench_tgt} PRIVATE /W4 /EHsc
                /Zc:__cplusplus ${MYSTR_BENCH_CONVERSION_FLAGS})
        else()
            target_compile_options(${bench_tgt} PRIVATE /W4 /EHsc /O2
                /DNDEBUG /Zc:__cplusplus ${MYSTR_BENCH_CONVERSION_FLAGS})
        endif()
        if(MYMEM_LTO_ACTIVE AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            target_compile_options(${bench_tgt} PRIVATE -flto) # clang-cl
        elseif(MYMEM_LTO_ACTIVE)
            target_compile_options(${bench_tgt} PRIVATE /GL)
            target_link_options(${bench_tgt} PRIVATE /LTCG)
        endif()
    else()
        if(MYMEM_BENCH_UNOPTIMISED)
            target_compile_options(${bench_tgt} PRIVATE -Wall -Wextra
                -Wpedantic -Wconversion -Wsign-conversion -O0 -g)
        else()
            target_compile_options(${bench_tgt} PRIVATE -Wall -Wextra
                -Wpedantic -Wconversion -Wsign-conversion -O2 -DNDEBUG)
        endif()
        if(MYMEM_LTO_ACTIVE)
            target_compile_options(${bench_tgt} PRIVATE -flto)
            target_link_options(${bench_tgt} PRIVATE -flto)
        endif()
    endif()
endforeach()
endif()

# ASan and UBSan on this folder's programs too (the binding tests, the
# examples and the benches, whose --checks load and split shakespeare.txt),
# as on the library: a UB report fails the program (no recovery).
if(MYMEM_SANITIZE_FLAGS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    foreach(san_tgt mystr_cpp_example mystr_examples mystr_cpp_test
            mystr_cpp_null_test mystr_bench_test str_vs_std_bench)
        if(TARGET ${san_tgt})
            target_compile_options(${san_tgt} PRIVATE
                -fsanitize=address,undefined -fno-sanitize-recover=undefined
                -fno-omit-frame-pointer)
            target_link_options(${san_tgt} PRIVATE -fsanitize=address,undefined)
        endif()
    endforeach()
endif()
