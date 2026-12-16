/* map_init_test.c - mystr_map_init: an empty map in an arena takes nothing
 * from it, has no table yet, and reports itself empty. */
#include "mymem.h"
#include "mystr_map.h"

#include <assert.h>
#include <stdint.h>

int main(void) {

    MyArena* arena = mymem_arena_create(4096);
    assert(arena != NULL);
    const uint32_t used = mymem_arena_get_used(arena);

    MyStrMap map;
    assert(mystr_map_init(&map, arena) == 1);
    assert(map.arena == arena);
    assert(map.count.v == 0);
    assert(!mymem_offset_valid(map.table_offset));
    assert(mystr_map_len(&map) == 0);
    assert(mystr_map_empty(&map));
    assert(!mystr_map_it_found(mystr_map_first(&map)));
    assert(mymem_arena_get_used(arena) == used);

    /* Offset of an unbuilt map is "none", which cannot load. A failed load
     * leaves its output untouched. */
    assert(!mymem_offset_valid(mystr_map_offset(&map)));
    MyStrMap other;
    mymem_arena_destroy(arena);
    arena = mymem_arena_create(4096);
    assert(arena != NULL);
    other.arena = arena;
    other.table_offset = mymem_offset(123);
    other.count.v = 9;
    assert(mystr_map_load(&other, arena, mymem_offset_none()) == 0);
    assert(other.arena == arena);
    assert(other.table_offset.v == 123 && other.count.v == 9);
    assert(mymem_last_error()[0] != '\0');

    mymem_arena_destroy(arena);
    return 0;
}
