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
