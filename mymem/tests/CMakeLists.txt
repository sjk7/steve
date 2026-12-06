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

if(MYMEM_SANITIZE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mymem_test PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mymem_test PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME mymem_test_main COMMAND mymem_test mymem_test_main)
add_test(NAME mymem_write_read_test_main COMMAND mymem_test mymem_write_read_test_main)
add_test(NAME mymem_save_load_test_main COMMAND mymem_test mymem_save_load_test_main)
add_test(NAME mypun_test_main COMMAND mymem_test mypun_test_main)
