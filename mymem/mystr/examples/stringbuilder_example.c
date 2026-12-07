/* stringbuilder_example.c - Building a string from many pieces.
 *
 * Calling mystr_new and concatenating gives a new string each time and
 * leaves the old ones behind: for n pieces that is O(n^2) copying and n
 * strings of garbage. A builder writes straight into the arena and makes
 * one string at the end.
 *
 * The builder works in place: it starts where the arena's used bytes end,
 * each add appends, and end puts the string's header before the bytes it
 * wrote. If nothing else is pushed between begin and end, no piece is
 * copied twice.
 *
 * (Real code should check for NULL and .success. The examples skip that to
 * stay short.)
 */
#include "mystr.h"

#include <stdio.h>

/* --- 1. Pieces of different kinds ---------------------------------------- */
static void build_report(MyArena* arena) {

    MyStr* name = mystr_new(arena, "widget");
    MyStr* unit = mystr_new(arena, "units");

    MyStrBuilder* b = mystr_builder_begin(arena);
    mystr_builder_add_cstr(b, "item: ");
    mystr_builder_add_str(b, name);
    mystr_builder_add(b, ", ", 2);
    mystr_builder_add_fmt(b, "%d ", 42);
    mystr_builder_add_str(b, unit);
    mystr_builder_add_char(b, '.');
    MyStr* line = mystr_builder_end(b);

    printf("    \"%s\" (%u bytes)\n", mystr_cstr(line), mystr_len(line));
}

/* --- 2. Adding a slice ----------------------------------------------------
 *
 * A slice is a view of some bytes somewhere else; adding it copies those
 * bytes in, which is the point: the builder ends up with its own copy. */
static void build_from_slice(MyArena* arena) {

    MyStr* source = mystr_new(arena, "prefix-middle-suffix");
    /* The offset is the string's header; its bytes start after it. */
    const uint32_t at = (uint32_t)mystr_offset_of(arena, source).value +
                        (uint32_t)sizeof(MyStr);
    MySlice* middle = mymem_slice_at(arena, at + 7, 6); /* "middle" */

    MyStrBuilder* b = mystr_builder_begin(arena);
    mystr_builder_add_cstr(b, "[");
    mystr_builder_add_slice(b, middle);
    mystr_builder_add_cstr(b, "]");
    MyStr* wrapped = mystr_builder_end(b);

    printf("    \"%s\"\n", mystr_cstr(wrapped));
}

/* --- 3. Why not repeated cat ---------------------------------------------
 *
 * Each mystr_new or fmt copies the whole text again. Ten thousand appends
 * copy roughly 50 million bytes; the builder copies each byte once. */
static void build_count(MyArena* arena) {

    MyStrBuilder* b = mystr_builder_begin(arena);
    for (int i = 0; i < 5; ++i) {
        mystr_builder_add_fmt(b, "%d,", i);
    }
    MyStr* numbers = mystr_builder_end(b);

    printf("    \"%s\"\n", mystr_cstr(numbers));
}

/* --- 4. Builders nest ----------------------------------------------------
 *
 * A shorter builder inside a longer one works because each starts at the
 * arena's used size when it begins, and adds only after that. */
static void nested(MyArena* arena) {

    MyStrBuilder* outer = mystr_builder_begin(arena);
    mystr_builder_add_cstr(outer, "before (");
    MyStrBuilder* inner = mystr_builder_begin(arena);
    mystr_builder_add_cstr(inner, "inner");
    MyStr* inner_str = mystr_builder_end(inner);
    mystr_builder_add_str(outer, inner_str);
    mystr_builder_add_cstr(outer, ") after");
    MyStr* result = mystr_builder_end(outer);

    printf("    \"%s\"\n", mystr_cstr(result));
}

int main(void) {

    MyArena* arena = mymem_arena_create(4096);

    if (arena == NULL) {
        return 1;
    }
    printf("\n1. A string from pieces\n");
    build_report(arena);
    printf("\n2. From a slice\n");
    build_from_slice(arena);
    printf("\n3. Many small pieces, one string\n");
    build_count(arena);
    printf("\n4. Nested builders\n");
    nested(arena);

    mymem_arena_destroy(arena);
    return 0;
}
