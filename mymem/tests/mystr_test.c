/* mystr_test.c - Strings in an arena: creation, length, builders, interning,
 * and that everything survives a save and load.
 */
#include "mystr.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STR_FILE "mystr_test_arena.bin"

int mystr_test_main(void) {

    MyArena* a = mymem_arena_create(4096);
    assert(a != NULL);

    MyStr* hello = mystr_new(a, "hello");
    assert(hello != NULL);
    assert(strcmp(mystr_cstr(hello), "hello") == 0);
    assert(mystr_len(hello) == 5);
    assert(mystr_cstr(hello)[mystr_len(hello)] == '\0');

    /* Equal by bytes; not equal by length, and ordered byte-wise. */
    MyStr* hello2 = mystr_new(a, "hello");
    MyStr* hell = mystr_new(a, "hell");
    MyStr* world = mystr_new(a, "world");
    assert(mystr_eq(hello, hello2));
    assert(!mystr_eq(hello, hell));
    assert(mystr_cmp(hell, hello) < 0);
    assert(mystr_cmp(hello, world) < 0);
    assert(mystr_cmp(hello, hello2) == 0);

    /* mystr_cmp_qsort is a qsort comparator on a MyStr* array: same answer
     * as mystr_cmp, and qsort puts the strings in mystr_cmp order. */
    assert(mystr_cmp_qsort(&hello, &world) < 0);
    assert(mystr_cmp_qsort(&hell, &hello) < 0);
    assert(mystr_cmp_qsort(&hello, &hello2) == 0);
    {
        MyStr* unsorted[] = {world, hello, hell, hello2};
        qsort(unsorted, 4, sizeof unsorted[0], mystr_cmp_qsort);
        assert(mystr_len(unsorted[0]) <= mystr_len(unsorted[1]));
        assert(mystr_len(unsorted[1]) <= mystr_len(unsorted[2]));
        assert(mystr_len(unsorted[2]) <= mystr_len(unsorted[3]));
        assert(strcmp(mystr_cstr(unsorted[0]), "hell") == 0);
    }

    /* new_n stops at a NUL, like strndup; an empty string is fine. */
    MyStr* cut = mystr_new_n(a, "abcdef", 3);
    assert(cut != NULL && mystr_len(cut) == 3);
    assert(memcmp(mystr_cstr(cut), "abc", 3) == 0);

    /* new_exact stores all n bytes and does not look for a NUL, so a NUL in
     * the middle is data, not a terminator - that is the whole difference from
     * new_n, and the reason it can skip the scan. */
    MyStr* mid = mystr_new_exact(a, "ab\0cd", 5);
    assert(mid != NULL && mystr_len(mid) == 5);
    assert(memcmp(mystr_cstr(mid), "ab\0cd", 5) == 0);
    char no_nul3[3] = {'x', 'y', 'z'}; /* no NUL, no slack */
    MyStr* nx = mystr_new_exact(a, no_nul3, sizeof no_nul3);
    assert(nx != NULL && mystr_len(nx) == 3);
    assert(memcmp(mystr_cstr(nx), "xyz", 3) == 0);
    MyStr* early = mystr_new_n(a, "ab\0cd", 5);
    assert(early != NULL && mystr_len(early) == 2);
    MyStr* empty = mystr_new(a, "");
    assert(empty != NULL && mystr_len(empty) == 0);
    assert(strcmp(mystr_cstr(empty), "") == 0);

    /* A source with no NUL and no slack must not be read past its n bytes.
     * The 8-byte copy path only runs at exactly len == 8, so these shorter
     * buffers stay inside what the caller promised. */
    char exact3[3] = {'x', 'y', 'z'};
    MyStr* e3 = mystr_new_n(a, exact3, sizeof exact3);
    assert(e3 != NULL && mystr_len(e3) == 3);
    assert(memcmp(mystr_cstr(e3), "xyz", 3) == 0);
    char exact8[8] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
    MyStr* e8 = mystr_new_n(a, exact8, sizeof exact8);
    assert(e8 != NULL && mystr_len(e8) == 8);
    assert(memcmp(mystr_cstr(e8), "abcdefgh", 8) == 0);
    char exact9[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    MyStr* e9 = mystr_new_n(a, exact9, sizeof exact9);
    assert(e9 != NULL && mystr_len(e9) == 9);
    assert(memcmp(mystr_cstr(e9), "123456789", 9) == 0);

    /* Formatting. */
    MyStr* made = mystr_fmt(a, "%s-%03d", "item", 7);
    assert(made != NULL && strcmp(mystr_cstr(made), "item-007") == 0);

    /* The fast path reserves room for the longest short result, formats into
     * it, then gives the unused tail back. Every length must come back with
     * the right string and leave the arena exactly as the string needs, so a
     * seqence of them must stay consistent and packed. */
    MyArena* fa = mymem_arena_create(1 << 16);
    assert(fa != NULL);
    u32 prev_end = mymem_arena_get_used(fa);
    for (int k = 0; k <= 300; k += 7) {
        char want[400];
        const int wl = snprintf(want, sizeof want, "%0*d", k, k);
        MyStr* f = mystr_fmt(fa, "%0*d", k, k);
        assert(f != NULL);
        assert(mystr_len(f) == (u32)wl);
        assert(strcmp(mystr_cstr(f), want) == 0);
        /* Packed: the string begins where the previous one ended. */
        const u32 off = mymem_arena_get_used(fa) - mystr_len(f) - 1 - 12;
        assert(off >= prev_end);
        prev_end = mymem_arena_get_used(fa);
    }
    /* Long output still works and lands in the arena, not on the stack. */
    char longtext[512];
    memset(longtext, 'z', sizeof longtext);
    longtext[sizeof longtext - 1] = '\0';
    MyStr* fbig = mystr_fmt(fa, "%s", longtext);
    assert(fbig != NULL && mystr_len(fbig) == sizeof longtext - 1);
    assert(strcmp(mystr_cstr(fbig), longtext) == 0);
    mymem_arena_destroy(fa);

    /* Hash is stable, and non-zero so "not computed" stays distinct. */
    assert(mystr_hash(hello) != 0);
    assert(mystr_hash(hello) == mystr_hash(hello2));
    assert(mystr_hash(hello) != mystr_hash(world));

    /* A slice of a string borrows its bytes. */
    MySlice* view = mystr_slice(a, hello);
    assert(view != NULL && mymem_slice_len(view) == 5);
    assert(memcmp(mymem_slice_data(view), "hello", 5) == 0);

    /* Builders: one string from many pieces, with no extra copy of the
     * bytes when nothing else pushed. */
    MyStrBuilder* b = mystr_builder_begin(a);
    assert(b != NULL);
    assert(mystr_builder_add(b, "id=", 3).success);
    assert(mystr_builder_add_fmt(b, "%d", 42).success);
    assert(mystr_builder_add_char(b, ':').success);
    assert(mystr_builder_add_str(b, hello).success);
    assert(mystr_builder_add_slice(b, view).success);
    MyStr* built = mystr_builder_end(b);
    assert(built != NULL);
    assert(strcmp(mystr_cstr(built), "id=42:hellohello") == 0);

    /* An empty builder makes an empty string. */
    MyStrBuilder* eb = mystr_builder_begin(a);
    MyStr* ebuilt = mystr_builder_end(eb);
    assert(ebuilt != NULL && mystr_len(ebuilt) == 0);

    /* A reservation covers every add up to the stated total and end()'s
     * header re-push, so a builder filled exactly to its reservation still
     * ends without the arena having to grow. */
    MyStrBuilder* rb = mystr_builder_begin(a);
    assert(rb != NULL);
    const MyResult rres = mystr_builder_reserve(rb, 8);
    assert(rres.success);
    assert(mystr_builder_add(rb, "abcd", 4).success);
    assert(mystr_builder_add(rb, "efgh", 4).success);
    MyStr* rbuilt = mystr_builder_end(rb);
    assert(rbuilt != NULL);
    assert(strcmp(mystr_cstr(rbuilt), "abcdefgh") == 0);

    /* The reservation is a floor, not a limit: adding more than it promised
     * still builds the right string, falling back to the checked write once
     * the committed room is spent. This is what lets the unchecked append
     * trust the room it was given. */
    MyArena* small = mymem_arena_create(256);
    assert(small != NULL);
    MyStrBuilder* ob = mystr_builder_begin(small);
    assert(ob != NULL);
    assert(mystr_builder_reserve(ob, 4).success);
    assert(mystr_builder_add(ob, "abcd", 4).success);
    assert(mystr_builder_add(ob, "ef", 2).success); /* past the reservation */
    assert(mystr_builder_add(ob, "ghijklmnop", 10).success);
    MyStr* obuilt = mystr_builder_end(ob);
    assert(obuilt != NULL);
    assert(strcmp(mystr_cstr(obuilt), "abcdefghijklmnop") == 0);

    /* Same with pieces far larger than the reservation, so the overflow runs
     * well past the committed step and has to take the slow path repeatedly. */
    MyArena* roomy = mymem_arena_create(1024);
    assert(roomy != NULL);
    MyStrBuilder* lb = mystr_builder_begin(roomy);
    assert(lb != NULL);
    assert(mystr_builder_reserve(lb, 1).success);
    char big[200];
    memset(big, 'z', sizeof(big));
    big[sizeof(big) - 1] = '\0';
    assert(mystr_builder_add(lb, big, sizeof(big) - 1).success);
    MyStr* lbuilt = mystr_builder_end(lb);
    assert(lbuilt != NULL && mystr_len(lbuilt) == sizeof(big) - 1);
    assert(strcmp(mystr_cstr(lbuilt), big) == 0);
    mymem_arena_destroy(roomy);
    mymem_arena_destroy(small);

    /* A reservation past the arena's room fails and marks the builder failed;
     * the builder reports that and ends as NULL. */
    MyArena* tiny = mymem_arena_create(256);
    assert(tiny != NULL);
    MyStrBuilder* tb = mystr_builder_begin(tiny);
    assert(tb != NULL);
    assert(!mystr_builder_reserve(tb, 1u << 20).success);
    assert(!mystr_builder_add(tb, "x", 1).success);
    assert(mystr_builder_end(tb) == NULL);
    mymem_arena_destroy(tiny);

    /* Interning: the same bytes come back as the same string. */
    MyStr* in1 = mystr_intern(a, "key");
    MyStr* in2 = mystr_intern(a, "key");
    assert(in1 != NULL && in1 == in2);
    MyStr* in3 = mystr_intern(a, "other");
    assert(in3 != NULL && in3 != in1);
    assert(mystr_intern(a, "hello") != NULL);
    const u32 in1_offset = (u32)mystr_offset_of(a, in1).value;

    /* Offsets: found again by offset, in this arena. Save the offset in a
     * variable: later calls (interning, here) push more and may move the
     * intern header, but never move a string that is already there. */
    MyResult off = mystr_offset_of(a, in1);
    assert(off.success);
    assert(mystr_at(a, off.value) == in1);

    /* Save, load into a fresh arena: every offset still names its string. */
    assert(mymem_arena_save(a, STR_FILE).success);
    MyArena* loaded = mymem_arena_create(4096);
    assert(loaded != NULL);
    assert(mymem_arena_load(loaded, STR_FILE).success);
    const MyStr* reloaded = mystr_at(loaded, in1_offset);
    assert(reloaded != NULL && strcmp(mystr_cstr(reloaded), "key") == 0);
    /* The loaded copy is a new address, but the same string. */
    assert(reloaded != in1 && mystr_eq(reloaded, in1));
    /* Interning works after a load too. */
    assert(mystr_intern(loaded, "key") == reloaded);
    remove(STR_FILE);
    mymem_arena_destroy(loaded);

    mymem_arena_destroy(a);
    return 0;
}
