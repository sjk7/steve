/* map_iterate_test.c - mystr_map_first/next/it_key/it_value: an iteration
 * visits every entry exactly once, in slot order, and ignores empty slots. */
#include "map_common.h"

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    assert(arena != NULL);
    MyStrMap map;
    map_make(&map, arena);

    /* An empty map has no first entry. */
    assert(!mystr_map_it_found(mystr_map_first(&map)));

    /* A stale iteration is not an entry of this map. */
    const MyStr* key = NULL;
    MyStrMapValue value;
    assert(mystr_map_it_key(&map, mystr_map_it(0), &key) == 0);
    assert(mystr_map_it_value(&map, mystr_map_it(0), &value) == 0);

    /* Five entries. */
    for (unsigned i = 0; i < 5; ++i) {
        assert(mystr_map_put(&map, map_key(arena, i), map_val(10 + i)) == 1);
    }

    /* Visit every entry; each key and value is one that was put. */
    uint32_t seen = 0;
    uint64_t sum = 0;
    for (MyStrMapIt it = mystr_map_first(&map); mystr_map_it_found(it);
         it = mystr_map_next(&map, it)) {
        const MyStr* s = NULL;
        MyStrMapValue v;
        assert(mystr_map_it_key(&map, it, &s) == 1);
        assert(mystr_map_it_value(&map, it, &v) == 1);
        ++seen;
        sum += v.v;
        /* The value is the one put for the key it names. */
        MyStrMapValue looked;
        assert(mystr_map_get(&map, s, &looked) == 1);
        assert(looked.v == v.v);
    }
    assert(seen == 5);
    assert(sum == 10 + 11 + 12 + 13 + 14);

    /* The walk cursor visits the same entries in the same order. */
    MyStrMapWalk walk;
    assert(mystr_map_walk_begin(&map, &walk) == 1);
    uint32_t walked = 0;
    uint64_t wsum = 0;
    const MyStr* wkey = NULL;
    MyStrMapValue wval;
    MyStrMapIt wit;
    while (mystr_map_walk_next(&walk, &wkey, &wval, &wit)) {
        assert(mystr_ok(wkey));
        assert(mystr_map_it_found(wit));
        ++walked;
        wsum += wval.v;
    }
    assert(walked == 5 && wsum == sum);

    /* A cursor from an empty map yields nothing; a NULL it is allowed. */
    MyStrMap empty;
    map_make(&empty, arena);
    assert(mystr_map_walk_begin(&empty, &walk) == 0);
    while (mystr_map_walk_next(&walk, &wkey, &wval, NULL)) {
        ++walked;
    }
    assert(walked == 5);

    /* next("none") starts over at the first entry. */
    const MyStrMapIt first = mystr_map_first(&map);
    const MyStrMapIt again = mystr_map_next(&map, mystr_map_it_none());
    assert(again.v == first.v);

    /* Walking past the end gives "none", and "none" never names a slot. */
    MyStrMapIt end = first;
    for (;;) {
        MyStrMapIt nxt = mystr_map_next(&map, end);
        if (!mystr_map_it_found(nxt)) {
            break;
        }
        end = nxt;
    }
    assert(!mystr_map_it_found(mystr_map_next(&map, end)));

    mymem_arena_destroy(arena);
    return 0;
}
