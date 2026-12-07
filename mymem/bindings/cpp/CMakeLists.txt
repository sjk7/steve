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

# --- Benchmark ---------------------------------------------------------------
# The mystr vs std::string comparison. It is built with optimisation even in a
# Debug tree, and that is the point: a timing harness compiled -O0 measures
# the compiler, not the code. Building it here rather than compiling it by
# hand also means every configuration gets the same flags as the library it
# links (including LTO), which a hand-written command line silently did not.
#
# It is not a ctest: it prints a table and has no pass/fail, and a reported
# number is only meaningful on an idle machine. Run it directly:
#   ./bindings/cpp/mystr_bench_test [--checks] [calls]
add_executable(mystr_bench_test perf/mystr_bench_test.cpp)
target_link_libraries(mystr_bench_test PRIVATE mystr::mystr)
target_include_directories(mystr_bench_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(mystr_bench_test PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
if(NOT MSVC)
    # C++20 unlocks the std::format row; C++11 is the floor. The link happens
    # at the standard the file asks for, so build it as C++20 when the
    # compiler has it, and it degrades to C++11 rows otherwise.
    set_target_properties(mystr_bench_test PROPERTIES CXX_STANDARD 20)
endif()
if(MSVC)
    target_compile_options(mystr_bench_test PRIVATE /W4 /EHsc /O2 /DNDEBUG)
    if(MYMEM_LTO_ACTIVE)
        target_compile_options(mystr_bench_test PRIVATE /GL)
        target_link_options(mystr_bench_test PRIVATE /LTCG)
    endif()
else()
    target_compile_options(mystr_bench_test PRIVATE -Wall -Wextra -Wpedantic -O2 -DNDEBUG)
    if(MYMEM_LTO_ACTIVE)
        target_compile_options(mystr_bench_test PRIVATE -flto)
        target_link_options(mystr_bench_test PRIVATE -flto)
    endif()
endif()
