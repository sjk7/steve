/* map_reserve_test.c - mystr_map_reserve: room made once is not grown
 * again by the puts it was made for, entries already there survive it, a
 * smaller reserve changes nothing, and one the arena cannot take fails
 * leaving the map as it was. Also: a lookup by the stored MyStr* and by an
 * equal string elsewhere both find the entry. */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(4 * MYMEM_MIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    /* Reserved for 1000: the table is made now, and 1000 puts keep it. */
    assert(mystr_map_reserve(&map, 1000) == 1);
    const MyOffset table = mystr_map_offset(&map);
    assert(mymem_offset_valid(table));
    assert(mystr_map_len(&map) == 0);
    const MyStr* keys[1000];
    for (unsigned i = 0; i < 1000; ++i) {
        keys[i] = map_key(arena, i);
        assert(mystr_map_put(&map, keys[i], map_val(i)) == 1);
    }
    assert(mystr_map_offset(&map).v == table.v);
    assert(mystr_map_len(&map) == 1000);

    /* A smaller (or equal) reserve leaves the table alone. */
    assert(mystr_map_reserve(&map, 10) == 1);
    assert(mystr_map_reserve(&map, 1000) == 1);
    assert(mystr_map_offset(&map).v == table.v);

    /* A bigger one moves every entry into the new table. */
    assert(mystr_map_reserve(&map, 5000) == 1);
    assert(mystr_map_offset(&map).v != table.v);
    assert(mystr_map_len(&map) == 1000);
    for (unsigned i = 0; i < 1000; ++i) {
        MyStrMapValue out;
        /* by the stored string, and by an equal one made after it */
        assert(mystr_map_get(&map, keys[i], &out) == 1 && out.v == i);
        assert(mystr_map_get(&map, map_key(arena, i), &out) == 1 && out.v == i);
    }
    uint64_t sum = 0;
    assert(map_walk(&map, &sum) == 1000);
    assert(sum == (uint64_t)999 * 1000 / 2);

    /* Too big for the arena: fails, and the map is unchanged. */
    const MyOffset before = mystr_map_offset(&map);
    assert(mystr_map_reserve(&map, 0x40000000u) == 0);
    assert(mystr_map_offset(&map).v == before.v);
    assert(mystr_map_len(&map) == 1000);

    /* Reserve on a map with no table yet, then a remove by stored key. */
    MyStrMap other;
    map_make(&other, arena);
    assert(mystr_map_reserve(&other, 3) == 1);
    assert(mystr_map_put(&other, keys[7], map_val(70)) == 1);
    assert(mystr_map_remove(&other, keys[7]) == 1);
    assert(mystr_map_len(&other) == 0);
    assert(mystr_map_get(&other, keys[7], NULL) == 0);

    mymem_arena_destroy(arena);
    return 0;
}
