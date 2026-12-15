/* map_get_test.c - mystr_map_get: a hit returns the value, a miss is 0 and
 * leaves the out-parameter alone; lookups do not change the map. */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    /* Empty map: nothing is there. */
    MyStrMapValue out = map_val(77);
    assert(mystr_map_get(&map, map_key(arena, 0), &out) == 0);
    assert(out.v == 77);

    /* Three entries, one at a time. */
    assert(mystr_map_put(&map, map_key(arena, 1), map_val(10)) == 1);
    assert(mystr_map_put(&map, map_key(arena, 2), map_val(20)) == 1);
    assert(mystr_map_put(&map, map_key(arena, 3), map_val(30)) == 1);
    assert(mystr_map_len(&map) == 3);

    assert(mystr_map_get(&map, map_key(arena, 1), &out) == 1 && out.v == 10);
    assert(mystr_map_get(&map, map_key(arena, 2), &out) == 1 && out.v == 20);
    assert(mystr_map_get(&map, map_key(arena, 3), &out) == 1 && out.v == 30);

    /* A miss leaves `out` untouched and sets no message. */
    out = map_val(99);
    assert(mystr_map_get(&map, map_key(arena, 4), &out) == 0);
    assert(out.v == 99);

    /* NULL out is allowed for a lookup that only asks "is it there?". */
    assert(mystr_map_get(&map, map_key(arena, 2), NULL) == 1);
    assert(mystr_map_get(&map, map_key(arena, 9), NULL) == 0);

    /* A different MyStr* with equal bytes is the same key. */
    const MyStr* same = mystr_new(arena, "key-2");
    assert(mystr_map_get(&map, same, &out) == 1 && out.v == 20);

    mymem_arena_destroy(arena);
    return 0;
}
