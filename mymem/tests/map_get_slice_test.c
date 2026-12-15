/* map_get_slice_test.c - mystr_map_get_slice: a lookup keyed by bytes that
 * are not a MyStr, hashed the same way the stored key was. */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    const MyStr* k1 = map_key(arena, 1);
    assert(mystr_map_put(&map, k1, map_val(111)) == 1);

    /* The slice is the key's own bytes. */
    MyStrView v = mystr_slice(k1);
    MyStrMapValue out = map_val(0);
    assert(mystr_map_get_slice(&map, &v, &out) == 1 && out.v == 111);

    /* A slice of a longer string that holds the same key works too. */
    MyStr* longer = mystr_new(arena, "xxkey-1yy");
    MyStrView part;
    part.data = (const uchar*)mystr_cstr(longer) + 2;
    part.len = 5;
    assert(mystr_map_get_slice(&map, &part, &out) == 1 && out.v == 111);

    /* A miss is 0 and does not touch out. */
    out = map_val(5);
    part.data = (const uchar*)"key-9";
    part.len = 5;
    assert(mystr_map_get_slice(&map, &part, &out) == 0);
    assert(out.v == 5);

    /* An empty slice matches nothing unless "" is a key. */
    part.data = (const uchar*)"";
    part.len = 0;
    assert(mystr_map_get_slice(&map, &part, &out) == 0);

    /* NULL out is allowed. */
    v = mystr_slice(k1);
    assert(mystr_map_get_slice(&map, &v, NULL) == 1);

    mymem_arena_destroy(arena);
    return 0;
}
