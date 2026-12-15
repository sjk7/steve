/* map_remove_test.c - mystr_map_remove: removes by key, backshifts the probe
 * runs so no tombstone is left, and keeps every other key findable. */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(MYMEM_MIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    /* Removing from an empty map is a miss, not an error. */
    assert(mystr_map_remove(&map, map_key(arena, 0)) == 0);
    assert(map.count.v == 0);

    /* Add 60 keys, then remove every other one. */
    for (unsigned i = 0; i < 60; ++i) {
        assert(mystr_map_put(&map, map_key(arena, i), map_val(i + 1)) == 1);
    }
    assert(mystr_map_len(&map) == 60);
    for (unsigned i = 0; i < 60; i += 2) {
        assert(mystr_map_remove(&map, map_key(arena, i)) == 1);
    }
    assert(mystr_map_len(&map) == 30);
    assert(mystr_map_len(&map) == map.count.v);

    /* Every odd key is still found; every even one is gone. */
    for (unsigned i = 0; i < 60; ++i) {
        MyStrMapValue out;
        const uint32_t got = mystr_map_get(&map, map_key(arena, i), &out);
        assert(got == (i % 2 == 1 ? 1u : 0u));
        if (got == 1) {
            assert(out.v == i + 1);
        }
    }

    /* Iteration sees exactly the 30 survivors. */
    uint64_t sum = 0;
    assert(map_walk(&map, &sum) == 30);
    uint64_t want = 0;
    for (unsigned i = 1; i < 60; i += 2) {
        want += i + 1;
    }
    assert(sum == want);

    /* Remove the rest: the map comes back empty and still usable. */
    for (unsigned i = 1; i < 60; i += 2) {
        assert(mystr_map_remove(&map, map_key(arena, i)) == 1);
    }
    assert(mystr_map_empty(&map));
    assert(!mystr_map_it_found(mystr_map_first(&map)));
    assert(mystr_map_put(&map, map_key(arena, 99), map_val(99)) == 1);
    assert(mystr_map_len(&map) == 1);

    mymem_arena_destroy(arena);
    return 0;
}
