/* map_map_test.c - the handle: mystr_map_init, mystr_map_offset, and
 * mystr_map_load of a table already in an arena (no file involved). */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    assert(arena != NULL);

    MyStrMap probe = {0};
    assert(mystr_map_init(&probe, arena) == 1);
    assert(mystr_map_empty(&probe));
    assert(mystr_map_len(&probe) == 0);
    assert(!mymem_offset_valid(mystr_map_offset(&probe)));

    assert(mystr_map_put(&probe, map_key(arena, 1), map_val(11)) == 1);
    assert(mystr_map_put(&probe, map_key(arena, 2), map_val(22)) == 1);
    const MyOffset at = mystr_map_offset(&probe);
    assert(mymem_offset_valid(at));

    /* Rebuild the handle from the offset: same table, same entries. */
    MyStrMap rebuilt = {0};
    assert(mystr_map_load(&rebuilt, arena, at) == 1);
    assert(mystr_map_len(&rebuilt) == 2);
    MyStrMapValue out;
    assert(mystr_map_get(&rebuilt, map_key(arena, 1), &out) == 1 &&
           out.v == 11);
    assert(mystr_map_get(&rebuilt, map_key(arena, 2), &out) == 1 &&
           out.v == 22);
    assert(mystr_map_remove(&rebuilt, map_key(arena, 1)) == 1);
    assert(mystr_map_len(&rebuilt) == 1);

    /* The original handle sees the same table: the handle is a view. */
    assert(mystr_map_len(&probe) == 2);

    /* Bad offsets and wrong magic are refused, leaving the handle alone. */
    MyStrMap other = rebuilt;
    assert(mystr_map_load(&other, arena, mymem_offset_none()) == 0);
    assert(other.table_offset.v == rebuilt.table_offset.v);
    assert(mystr_map_load(
               &other, arena, mymem_offset(mymem_arena_get_used(arena))) == 0);
    assert(other.table_offset.v == rebuilt.table_offset.v);

    /* Bytes at the offset that are not a table (a string pushed over it)
     * cannot happen in the real arena, so check magic by writing to the
     * table's first word directly. */
    uchar* raw = mymem_arena_get_data(arena) + at.v;
    uchar saved[4];
    memcpy(saved, raw, 4);
    memcpy(raw, "NOPE", 4);
    assert(mystr_map_load(&other, arena, at) == 0);
    assert(other.table_offset.v == rebuilt.table_offset.v);
    memcpy(raw, saved, 4); /* put the layout's magic back for the next check */
    assert(mystr_map_load(&other, arena, at) == 1);
    assert(mystr_map_len(&other) == 1);

    mymem_arena_destroy(arena);
    return 0;
}
