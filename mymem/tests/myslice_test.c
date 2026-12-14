/* myslice_test.c - Borrowed views of bytes: slices.
 *
 * A slice copies nothing: it is a pointer and a length. Each slice
 * function takes sizeof(MySlice) bytes from the arena for the view itself,
 * so views are pushed like anything else and roll back with pop or a temp
 * scope.
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

/* Borrowed views of bytes (slices). */
int mymem_slice_test_main(void) {

    /* Each successful slice pushes a 16-byte view into the arena, so views
     * are made first and checked in range afterwards. */
    MyArena* a = mymem_arena_create(256);
    assert(a != NULL);
    assert(mymem_arena_write(a, "hello, world", 12));

    /* A view of nothing is not a failure: used bytes are zero and in
     * range. */
    assert(mymem_slice_at(a, mymem_offset(0), 0) != NULL);
    const uint32_t used = mymem_arena_get_used(a);

    MySlice* all = mymem_slice_at(a, mymem_offset(0), 12);
    MySlice* world = mymem_slice_at(a, mymem_offset(7), 5);
    assert(all != NULL && world != NULL); /* before they are used below */
    MySlice* empty = mymem_slice_at(a, mymem_offset(12), 0);
    MySlice* str = mymem_slice_str(a, "hello");
    MySlice* all2 = mymem_slice_str(a, "hello, world");
    MySlice* sub = mymem_slice_sub(a, all, mymem_offset(0), 5);
    MySlice* orl = mymem_slice_sub(a, world, mymem_offset(1), 3);
    assert(all != NULL && world != NULL && empty != NULL && str != NULL);
    assert(all2 != NULL && sub != NULL && orl != NULL);

    /* A view is a pointer and a uint32_t length, aligned up for the pointer. */
    assert(mymem_arena_get_used(a) == used + 7 * 16);

    /* The view points at the bytes it names; nothing was copied. */
    assert(mymem_slice_len(all) == 12);
    assert(mymem_slice_data(all) == mymem_arena_get_data(a));
    assert(mymem_slice_len(world) == 5 &&
           memcmp(mymem_slice_data(world), "world", 5) == 0);
    assert(mymem_slice_len(empty) == 0);
    assert(mymem_slice_len(str) == 5 &&
           memcmp(mymem_slice_data(str), "hello", 5) == 0);
    assert(mymem_slice_len(orl) == 3 &&
           memcmp(mymem_slice_data(orl), "orl", 3) == 0);

    /* Equality by bytes. */
    assert(mymem_slice_eq(all, all2));
    assert(mymem_slice_eq(str, sub));
    assert(!mymem_slice_eq(str, world));
    assert(!mymem_slice_eq(str, empty));

    /* Byte-wise order; a prefix sorts first. */
    assert(mymem_slice_cmp(str, all) < 0); /* 'hello' is a prefix */
    assert(mymem_slice_cmp(all, str) > 0);
    assert(mymem_slice_cmp(str, world) < 0); /* 'h' before 'w' */
    assert(mymem_slice_cmp(str, sub) == 0);
    assert(mymem_slice_cmp(empty, str) < 0);

    /* Views of anything, arena bytes or not; len 0 may be a NULL pointer. */
    const char outside[] = "outside";
    MySlice* lit = mymem_slice_view(a, outside, sizeof(outside) - 1);
    MySlice* nothing = mymem_slice_view(a, NULL, 0);
    assert(lit != NULL && memcmp(mymem_slice_data(lit), "outside", 7) == 0);
    assert(nothing != NULL && mymem_slice_len(nothing) == 0);

    /* Out of range, wrapping, or over the size limit: NULL, nothing used. */
    uint32_t before = mymem_arena_get_used(a);
    assert(mymem_slice_at(a,
                          mymem_offset((uint32_t)(mymem_arena_get_used(a))),
                          5) == NULL);
    assert(strstr(mymem_last_error(), "uses only") != NULL);
    assert(mymem_slice_at(a, mymem_offset(0xFFFFFFFFu), 2) ==
           NULL); /* offset + len wraps */
    assert(mymem_slice_sub(a, world, mymem_offset(4), 2) ==
           NULL); /* past the slice */
    assert(mymem_slice_view(a, "x", (size_t)0xFFFFFFFFu + 1) == NULL);
    assert(strstr(mymem_last_error(), "uint32 max") != NULL);
    assert(mymem_arena_get_used(a) == before);

    mymem_arena_destroy(a);
    return 0;
}
