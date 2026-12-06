# One executable; test_main.c dispatches to the test named in argv[1]
# (or runs every test when given no argument).
add_executable(mymem_test
    test_main.c
    mymem_test.c
    mypun_test.c)
target_link_libraries(mymem_test PRIVATE mymem::mymem)

# Asserts are the actual test assertions: they must never be compiled out.
target_compile_options(mymem_test PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-UNDEBUG>
    $<$<C_COMPILER_ID:MSVC>:/UNDEBUG>)

if(MSVC)
    target_compile_definitions(mymem_test PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Debug builds of the library fill discarded memory with 0xDD (NDEBUG turns
# it off, as for assert); tell the tests whether to expect that.
target_compile_definitions(mymem_test PRIVATE
    $<$<CONFIG:Debug>:MYMEM_TEST_EXPECT_FILL>)

if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem_test PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mymem_test PRIVATE -fsanitize=address,undefined)
endif()

set(MYMEM_TESTS
    mymem_test_main
    mymem_write_read_test_main
    mymem_save_load_test_main
    mymem_append_test_main
    mypun_test_main)
foreach(test IN LISTS MYMEM_TESTS)
    add_test(NAME ${test} COMMAND mymem_test ${test})
endforeach()

# Under Wine (the msvc-wine build), starting Wine's server costs ~4 s, and
# each test is its own process, so every test would pay it. Instead a
# fixture starts one persistent wineserver before the tests, warms it up,
# and stops it after them: the tests then take well under a second in all.
# Running a single test with `ctest -R` still gets the fixture.
if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINESERVER)
    set(MYMEM_WINE_ENV
        "WINEPREFIX=${MYMEM_WINE_PREFIX}"
        "WINEDLLOVERRIDES=mscoree,mshtml="
        "WINEDEBUG=-all")
    # -p 60: the server stays up for 60 s after its last client, so it
    # outlives the gaps between tests and still goes away by itself if the
    # stop step never runs. `wine cmd /c exit` waits until it is ready.
    add_test(NAME wine_server_start
        COMMAND sh -c "\"$1\" -p 60 >/dev/null 2>&1 & \"$2\" cmd /c exit >/dev/null 2>&1"
                sh ${MYMEM_WINESERVER} ${MYMEM_WINE})
    add_test(NAME wine_server_stop
        COMMAND sh -c "\"$1\" -k 2>/dev/null; exit 0" sh ${MYMEM_WINESERVER})
    set_tests_properties(wine_server_start PROPERTIES
        FIXTURES_SETUP wine_server ENVIRONMENT "${MYMEM_WINE_ENV}")
    set_tests_properties(wine_server_stop PROPERTIES
        FIXTURES_CLEANUP wine_server ENVIRONMENT "${MYMEM_WINE_ENV}")
    set_tests_properties(${MYMEM_TESTS} PROPERTIES FIXTURES_REQUIRED wine_server)
endif()
