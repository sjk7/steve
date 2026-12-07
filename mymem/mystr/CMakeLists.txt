# mystr: strings in an arena, built on mymem. Its own library, so a program
# that needs only the arena links mymem alone and never pays for strings.
#
# The parent (mymem/CMakeLists.txt) passes the warning and sanitizer flags
# that mymem itself was built with, as cache variables, so both libraries
# and their tests see the same diagnostics.
add_library(mystr STATIC
    src/mystr.c
    include/private/mystr_private.h)
add_library(mystr::mystr ALIAS mystr)

# Public: mystr.h. Private: the layouts behind the opaque types, for
# mystr's own sources only.
target_include_directories(mystr
    PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/private
            $<TARGET_PROPERTY:mymem,INCLUDE_DIRECTORIES>)

# The one dependency: an arena, and nothing else.
target_link_libraries(mystr PUBLIC mymem::mymem)

if(MYMEM_WARNING_FLAGS)
    target_compile_options(mystr PUBLIC ${MYMEM_WARNING_FLAGS})
endif()
if(MSVC)
    target_compile_definitions(mystr PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
if(MYMEM_SANITIZE_FLAGS AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(mystr PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
endif()

# Formatting (the mymem_format target) runs from the parent for every
# source, including these, before mymem is built and so before this.
if(TARGET mymem_format)
    add_dependencies(mystr mymem_format)
endif()

# Example programs (also run as tests).
add_subdirectory(examples)
