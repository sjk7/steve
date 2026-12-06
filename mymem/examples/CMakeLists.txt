# Small programs showing how to use mymem. Each is also run as a test, so
# they stay working.
add_executable(scratch_example scratch_example.c)
target_link_libraries(scratch_example PRIVATE mymem::mymem)

if(MSVC)
    target_compile_definitions(scratch_example PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(scratch_example PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(scratch_example PRIVATE -fsanitize=address,undefined)
endif()

if(MYMEM_BUILD_TESTS)
    add_test(NAME example_scratch COMMAND scratch_example)
    # Under Wine, use the wineserver the tests start (see tests/).
    if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
        set_tests_properties(example_scratch PROPERTIES FIXTURES_REQUIRED wine_server)
    endif()
endif()
