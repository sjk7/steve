/* slice_example.c - Looking at bytes without copying them.
 *
 * A slice is a view: a pointer to some bytes and their length. Making one
 * copies nothing, and the bytes cannot be changed through it. It is how to
 * take a piece of a buffer (a field of a line, a word of a sentence, a
 * record of a file) and compare or pass it on as a unit.
 *
 * The bytes are not NUL-terminated: use the length, as with "%.*s".
 *
 * The rules:
 *   - the bytes belong to someone else, and must outlive the slice;
 *   - each slice takes sizeof(MySlice), 16 bytes, of the arena it is made
 *     in (the view itself, not the bytes);
 *   - never save a slice, or store one in an arena that is saved: after a
 *     load its pointer would be the old address. Save the offset and length
 *     instead, and make the view again with mymem_slice_at.
 *
 * This program checks each claim it prints, so it fails (as a test) if one
 * ever stops being true.
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

/* Print a slice: "%.*s" takes the length, so no NUL is needed. */
static void print_slice(const char* label, const MySlice* s) {

    printf("    %-10s \"%.*s\" (%u bytes)\n",
           label,
           (int)mymem_slice_len(s),
           (const char*)mymem_slice_data(s),
           mymem_slice_len(s));
}

/* --- 1. Fields of a line, without copying ---------------------------------
 *
 * Split a comma-separated line into views of each field. The line is never
 * copied or changed: each field points into it. */
static void split_fields(MyArena* arena) {

    static const char line[] = "id,name,city,country";
    MySlice* whole = mymem_slice_str(arena, line);
    MySlice* fields[4] = {NULL, NULL, NULL, NULL};
    uint32_t start = 0;
    int n = 0;
    const uint32_t len = mymem_slice_len(whole);
    for (uint32_t i = 0; i <= len && n < 4; ++i) {
        if (i == len || mymem_slice_data(whole)[i] == ',') {
            fields[n++] = mymem_slice_sub(
                arena, whole, mymem_offset(start), i - start);
            start = i + 1;
        }
    }
    for (int i = 0; i < n; ++i) {
        print_slice("field", fields[i]);
    }
    check(n == 4, "four fields");
    check(mymem_slice_data(fields[2]) == (const uchar*)line + 8,
          "a field points into the line: nothing was copied");
}

/* --- 2. Comparing ------------------------------------------------------------
 *
 * eq: same length and bytes. cmp: byte order, shorter first when one is a
 * prefix of the other, so slices sort as a dictionary does. */
static void comparing(MyArena* arena) {

    MySlice* apple = mymem_slice_str(arena, "apple");
    MySlice* apples = mymem_slice_str(arena, "apples");
    MySlice* pear = mymem_slice_view(arena, "pear and plum", 4);
    MySlice* also_apple = mymem_slice_view(arena, "apple pie", 5);

    printf("    eq(apple, \"apple pie\"[0,5]) = %d\n",
           mymem_slice_eq(apple, also_apple));
    printf("    cmp(apple, apples) %s 0, cmp(apples, pear) %s 0\n",
           mymem_slice_cmp(apple, apples) < 0 ? "<" : ">=",
           mymem_slice_cmp(apples, pear) < 0 ? "<" : ">=");
    check(mymem_slice_eq(apple, also_apple), "equal bytes from two places");
    check(mymem_slice_cmp(apple, apples) < 0, "a prefix sorts first");
    check(mymem_slice_cmp(apples, pear) < 0, "then by bytes");
}

/* --- 3. Keeping a position: offset and length, not the slice -------------
 *
 * A slice of arena bytes is good only while the arena is at this address.
 * To find the bytes again after save and load, keep where they are (offset
 * and length) and make a new view with mymem_slice_at. */
static void keep_offsets(MyArena* arena) {

    mymem_arena_clear(arena);
    mymem_arena_write(arena, "header:", 7);
    mymem_arena_write(arena, "payload", 7);
    const MyOffset offset = mymem_offset(7); /* where "payload" was written */
    const uint32_t length = 7;

    /* ... later, perhaps after mymem_arena_load into another arena ... */
    MySlice* again = mymem_slice_at(arena, offset, length);
    MySlice* past = mymem_slice_at(arena, offset, 100);
    print_slice("again", again);
    printf("    slice_at past the used bytes: %s\n      why: %s\n",
           past == NULL ? "NULL" : "?",
           mymem_last_error());
    check(again != NULL && memcmp(mymem_slice_data(again), "payload", 7) == 0,
          "slice_at rebuilds the view from offset and length");
    check(past == NULL, "slice_at refuses bytes that are not used");
}

/* --- 4. Views are cheap but not free ---------------------------------------
 *
 * Each view takes a few bytes of the arena it is made in. Making views in a
 * loop that runs for ever would fill it, so make them in a scratch or temp
 * scope when they are short-lived. */
static void views_cost(MyArena* arena) {

    const uint32_t before = mymem_arena_get_used(arena);
    MyArenaTemp t = mymem_arena_temp_begin(arena);
    for (int i = 0; i < 100; ++i) {
        (void)mymem_slice_str(arena, "short-lived");
    }
    const uint32_t during = mymem_arena_get_used(arena);
    mymem_arena_temp_end(t);
    printf("    100 views took %u bytes; back to %u after the temp scope\n",
           during - before,
           mymem_arena_get_used(arena));
    check(during > before, "each view takes arena space");
    check(mymem_arena_get_used(arena) == before, "the scope gives it back");
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        printf("create failed: %s\n", mymem_last_error());
        return 1;
    }
    printf("\n1. Fields of a line, without copying\n");
    split_fields(arena);
    printf("\n2. Comparing\n");
    comparing(arena);
    printf("\n3. Keeping a position: offset and length, not the slice\n");
    keep_offsets(arena);
    printf("\n4. Views are cheap but not free\n");
    views_cost(arena);

    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
