/* map_save_load_test.c - the map is the arena's own bytes: it saves and
 * loads with the arena, and the loaded table keeps every key and value. */
#include "map_common.h"

#define MAP_FILE "map_save_load.bin"

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    for (unsigned i = 0; i < 40; ++i) {
        assert(mystr_map_put(&map, map_key(arena, i), map_val(100 + i)) == 1);
    }
    assert(mystr_map_len(&map) == 40);
    const MyOffset offset = mystr_map_offset(&map);
    assert(mymem_offset_valid(offset));
    assert(mymem_arena_save(arena, MAP_FILE) != 0);

    /* A second arena loads the bytes; the handle is rebuilt from the offset. */
    MyArena* loaded = mymem_arena_create(64u * MYMEM_KIB);
    assert(loaded != NULL);
    assert(mymem_arena_load(loaded, MAP_FILE) != 0);
    MyStrMap copy;
    assert(mystr_map_load(&copy, loaded, offset) == 1);
    assert(mystr_map_len(&copy) == 40);

    /* Every key is in the loaded map with its value. */
    for (unsigned i = 0; i < 40; ++i) {
        MyStrMapValue out;
        assert(mystr_map_get(&copy, map_key(loaded, i), &out) == 1);
        assert(out.v == 100 + i);
    }
    /* A key added to the loaded map does not disturb the rest. */
    assert(mystr_map_put(&copy, map_key(loaded, 41), map_val(141)) == 1);
    assert(mystr_map_len(&copy) == 41);

    /* A bad offset fails cleanly and leaves the handle untouched. */
    MyStrMap untouched = copy;
    const MyStrMap saved = untouched;
    assert(mystr_map_load(&untouched,
                          loaded,
                          mymem_offset(mymem_arena_get_used(loaded) + 1)) == 0);
    assert(untouched.arena == saved.arena &&
           untouched.table_offset.v == saved.table_offset.v &&
           untouched.count.v == saved.count.v);

    remove(MAP_FILE);
    mymem_arena_destroy(loaded);
    mymem_arena_destroy(arena);
    return 0;
}
