/* map_put_test.c - mystr_map_put: adds new keys, replaces existing values,
 * grows past 70% load, and keys are compared by text. */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(MYMEM_MIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    /* A put on an empty map makes the table and the entry. */
    assert(mystr_map_put(&map, map_key(arena, 1), map_val(1)) == 1);
    assert(mystr_map_len(&map) == 1);
    assert(mymem_offset_valid(mystr_map_offset(&map)));

    /* Putting the same key replaces the value; the length does not grow. */
    assert(mystr_map_put(&map, map_key(arena, 1), map_val(2)) == 1);
    assert(mystr_map_len(&map) == 1);
    MyStrMapValue out;
    assert(mystr_map_get(&map, map_key(arena, 1), &out) == 1 && out.v == 2);

    /* A fresh MyStr of the same text is the same key. */
    assert(mystr_map_put(&map, mystr_new(arena, "key-1"), map_val(991)) == 1);
    assert(mystr_map_len(&map) == 1);
    assert(mystr_map_get(&map, map_key(arena, 1), &out) == 1 && out.v == 991);

    /* 500 distinct keys: several doublings, all entries still found. */
    for (unsigned i = 2; i <= 500; ++i) {
        assert(mystr_map_put(&map, map_key(arena, i), map_val(i + 500)) == 1);
    }
    assert(mystr_map_len(&map) == 500);
    for (unsigned i = 1; i <= 500; ++i) {
        assert(mystr_map_get(&map, map_key(arena, i), &out) == 1);
        assert(out.v == i + (i == 1 ? 990 : 500));
    }

    /* What is stored is what is read back: 500 distinct entries. */
    uint64_t sum = 0;
    assert(map_walk(&map, &sum) == 500);
    assert(sum == 991 + ((uint64_t)500 * 501 / 2 - 1) + 499u * 500);

    mymem_arena_destroy(arena);
    return 0;
}
