# mystr vs rapidstring: a separate comparison program, built only when asked
# for (-DMYMEM_BENCH_RAPIDSTRING=ON).
#
# rapidstring is a third-party library, and mymem and mystr use nothing
# outside this repo, so it is not vendored and nothing but this program sees
# it: CMake fetches the one header at configure time into the build tree,
# pinned to a commit so every run compares against the same code.
#
#   cmake --preset release -DMYMEM_BENCH_RAPIDSTRING=ON
#   cmake --build build/release --target rapidstring_bench
#   ./build/release/perf/rapidstring/rapidstring_bench [--checks] [calls]
include(FetchContent)
FetchContent_Declare(rapidstring
    GIT_REPOSITORY https://github.com/cenit/rapidstring.git
    GIT_TAG        2a5fa4a42b37b00e1388f4161b1a96876e25b555
    GIT_SHALLOW    FALSE)
# Only its header is wanted: populate, never add_subdirectory (its own
# CMakeLists builds tests and benchmarks this program has no use for).
FetchContent_GetProperties(rapidstring)
if(NOT rapidstring_POPULATED)
    if(POLICY CMP0169)
        cmake_policy(SET CMP0169 OLD) # FetchContent_Populate, header only
    endif()
    FetchContent_Populate(rapidstring)
endif()

add_executable(rapidstring_bench rapidstring_bench.c)
target_link_libraries(rapidstring_bench PRIVATE mystr::mystr)
# SYSTEM: rapidstring's header is not this repo's code, so its warnings are
# not this build's to fix. The program's own code is warned as usual.
target_include_directories(rapidstring_bench SYSTEM PRIVATE
                           ${rapidstring_SOURCE_DIR}/include)
if(MYMEM_WARNING_FLAGS)
    target_compile_options(rapidstring_bench PRIVATE ${MYMEM_WARNING_FLAGS})
endif()
if(MSVC)
    target_compile_definitions(rapidstring_bench PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(rapidstring_bench PRIVATE /O2)
else()
    # Optimised even in a Debug tree, as the std benchmark is: timing -O0
    # code measures the compiler. (It still refuses an unoptimised library.)
    target_compile_options(rapidstring_bench PRIVATE -O2)
endif()

# The checks (both sides make the same bytes) are a test; the timings are
# not, as a number means something only on an idle machine.
if(MYMEM_BUILD_TESTS)
    add_test(NAME rapidstring_bench_checks
             COMMAND rapidstring_bench --checks)
endif()
