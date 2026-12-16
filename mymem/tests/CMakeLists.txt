# One executable; test_main.c dispatches to the test named in argv[1]
# (or runs every test when given no argument).
add_executable(mymem_test
    test_main.c
    mymem_test.c
    mymem_failure_test.c
    mymem_bounds_test.c
    mypun_test.c
    myslice_test.c
    mystr_test.c
    mystr_failure_test.c)
# mystr links mymem PUBLIC, so naming both would link libmymem.a twice (and
# the linker warns about the duplicate). mystr::mystr brings mymem with it.
target_link_libraries(mymem_test PRIVATE mystr::mystr)
# The bounds test checks the library's size arithmetic directly
# (mymem_private.h), and starts a thread.
# mystr_test checks mystr's private byte helpers the same way.
target_include_directories(mymem_test PRIVATE ${PROJECT_SOURCE_DIR}/include/private
                                              ${PROJECT_SOURCE_DIR}/mystr/include/private)
find_package(Threads REQUIRED)
target_link_libraries(mymem_test PRIVATE Threads::Threads)

# Asserts are the actual test assertions: they must never be compiled out.
# So NDEBUG is taken out of the release flags here. These variables belong
# to this directory, so the library itself is still built with NDEBUG.
# (Adding -UNDEBUG after -DNDEBUG instead works, but MSVC warns D9025.)
foreach(config RELEASE RELWITHDEBINFO MINSIZEREL)
    string(REGEX REPLACE "[-/]DNDEBUG" "" CMAKE_C_FLAGS_${config}
           "${CMAKE_C_FLAGS_${config}}")
endforeach()

if(MSVC)
    target_compile_definitions(mymem_test PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Debug builds of the library fill discarded memory with 0xDD (NDEBUG turns
# it off, as for assert); tell the tests whether to expect that.
target_compile_definitions(mymem_test PRIVATE
    $<$<CONFIG:Debug>:MYMEM_TEST_EXPECT_FILL>)

if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem_test PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    target_link_options(mymem_test PRIVATE -fsanitize=address,undefined)
endif()

set(MYMEM_TESTS
    mymem_test_main
    mymem_write_read_test_main
    mymem_save_load_test_main
    mymem_append_test_main
    mymem_push_test_main
    mymem_get_test_main
    mymem_pop_test_main
    mymem_commit_test_main
    mymem_string_test_main
    mymem_slice_test_main
    mystr_test_main
    mystr_failure_test_main
    mymem_scratch_test_main
    mymem_failure_test_main
    mymem_overflow_test_main
    mymem_bounds_test_main
    mypun_test_main)
foreach(test IN LISTS MYMEM_TESTS)
    add_test(NAME ${test} COMMAND mymem_test ${test})
endforeach()

# One program per map function, each its own CTest entry: a break or a failed
# assert in one stops only that function. Uses the same flags as mystr
# itself, and with MYMEM_FORMAT_ON_BUILD the format target already covers
# these files.
set(MYMEM_MAP_TESTS
    map_map
    map_init
    map_get
    map_get_view
    map_put
    map_reserve
    map_random
    map_remove
    map_iterate
    map_save_load
    map_failure)
foreach(map_test IN LISTS MYMEM_MAP_TESTS)
    add_executable(mystr_${map_test}_test ${map_test}_test.c)
    target_link_libraries(mystr_${map_test}_test PRIVATE mystr::mystr)
    target_compile_options(mystr_${map_test}_test PRIVATE ${MYMEM_WARNING_FLAGS})
    if(MSVC)
        target_compile_definitions(mystr_${map_test}_test PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(mystr_${map_test}_test PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(mystr_${map_test}_test PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME mystr_${map_test}_test COMMAND mystr_${map_test}_test)
    if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
        set_tests_properties(mystr_${map_test}_test PROPERTIES FIXTURES_REQUIRED wine_server)
    endif()
endforeach()

# Under Wine (the msvc-wine build) the tests need a wineserver: starting
# one per test would cost ~4 s each, and parallel cold starts can deadlock.
# A setup step runs ensure-wineserver (see there), which starts one server
# if none is running and leaves it running, as the compiler launcher does.
# Running a single test with `ctest -R` still gets the setup step.
if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
    add_test(NAME wine_server_start COMMAND ${MYMEM_WINE_ENSURE_SERVER})
    get_filename_component(MYMEM_WINE_BIN "${MYMEM_WINE}" DIRECTORY)
    set_tests_properties(wine_server_start PROPERTIES
        FIXTURES_SETUP wine_server
        ENVIRONMENT "WINEPREFIX=${MYMEM_WINE_PREFIX};WINEDLLOVERRIDES=mscoree,mshtml=;WINEDEBUG=-all;PATH=${MYMEM_WINE_BIN}:$ENV{PATH}")
    set_tests_properties(${MYMEM_TESTS} PROPERTIES FIXTURES_REQUIRED wine_server)
endif()
