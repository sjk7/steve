# Small programs showing how to use mystr. Each is also run as a test, so
# they stay working.
set(MYSTR_EXAMPLES string_example stringbuilder_example sort_example
    intern_example builder_storage_example numbers_example
    string_functions_example split_example str_len_example map_example)

foreach(example IN LISTS MYSTR_EXAMPLES)
    add_executable(${example} ${example}.c)
    target_link_libraries(${example} PRIVATE mystr::mystr)
    if(MSVC)
        target_compile_definitions(${example} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    if(MYMEM_WARNING_FLAGS)
        target_compile_options(${example} PRIVATE ${MYMEM_WARNING_FLAGS})
    endif()
    if(MYMEM_SANITIZE_FLAGS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${example} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(${example} PRIVATE -fsanitize=address,undefined)
    endif()

    if(MYMEM_BUILD_TESTS)
        add_test(NAME example_${example} COMMAND ${example})
        # Under Wine, use the wineserver the tests start (see tests/).
        if(CMAKE_CROSSCOMPILING_EMULATOR AND MYMEM_WINE AND MYMEM_WINE_ENSURE_SERVER)
            set_tests_properties(example_${example} PROPERTIES FIXTURES_REQUIRED wine_server)
        endif()
    endif()
endforeach()
