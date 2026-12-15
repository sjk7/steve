/* map_random_test.c - mystr_map against a plain array model: 60,000 random
 * puts, removes and gets over 3,000 keys (many collisions at every table
 * size, every grow), with reserve now and then. After each batch every key
 * is checked, the walk agrees, and the live table reloads (mystr_map_load
 * checks its slots, bitmap and probe order). */
#include "map_common.h"

#include <stdlib.h>

enum { KEYS = 3000, OPS = 60000, BATCH = 4000 };

static unsigned next(unsigned* seed) {

    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 8;
}

int main(void) {

    MyArena* arena = mymem_arena_create(64 * MYMEM_MIB);
    assert(arena != NULL);
    static const MyStr* keys[KEYS];
    static uint64_t model[KEYS]; /* 0: absent, else the value */
    for (unsigned i = 0; i < KEYS; ++i) {
        keys[i] = map_key(arena, i);
    }
    MyStrMap map;
    map_make(&map, arena);
    unsigned seed = 2024u;
    uint32_t live = 0;
    for (unsigned op = 1; op <= OPS; ++op) {
        const unsigned k = next(&seed) % KEYS;
        const unsigned what = next(&seed) % 10;
        if (what < 5) {
            const uint64_t v = op;
            /* a stored key, or an equal string made now */
            const MyStr* key = next(&seed) % 2 ? keys[k] : map_key(arena, k);
            /* a put of a fresh string stores that string: keep it */
            assert(mystr_map_put(&map, key, map_val(v)) == 1);
            live += model[k] == 0;
            model[k] = v;
        } else if (what < 8) {
            const uint32_t had = mystr_map_remove(&map, keys[k]);
            assert(had == (uint32_t)(model[k] != 0));
            live -= had;
            model[k] = 0;
        } else if (what < 9) {
            MyStrMapValue out;
            const uint32_t hit = mystr_map_get(&map, keys[k], &out);
            assert(hit == (uint32_t)(model[k] != 0));
            assert(!hit || out.v == model[k]);
        } else if (next(&seed) % 50 == 0) {
            assert(mystr_map_reserve(&map, live + next(&seed) % 5000) == 1);
        }
        assert(mystr_map_len(&map) == live);
        if (op % BATCH == 0) {
            uint64_t want = 0;
            for (unsigned i = 0; i < KEYS; ++i) {
                MyStrMapValue out;
                const uint32_t hit = mystr_map_get(&map, keys[i], &out);
                assert(hit == (uint32_t)(model[i] != 0));
                assert(!hit || out.v == model[i]);
                /* by bytes, as a key from outside the map */
                const MyStrView view = {(const uchar*)mystr_cstr(keys[i]),
                                        mystr_len(keys[i])};
                assert(mystr_map_get_view(&map, &view, NULL) == hit);
                want += model[i];
            }
            uint64_t sum = 0;
            assert(map_walk(&map, &sum) == live && sum == want);
            MyStrMap again;
            assert(mystr_map_load(&again, arena, mystr_map_offset(&map)) == 1);
            assert(mystr_map_len(&again) == live);
        }
    }
    /* A table that says every slot is taken has no empty slot to end a
     * probe: loading it is refused. The count is the third word of the
     * table's header (magic, slots, count). */
    {
        uint32_t* head = (uint32_t*)(void*)(mymem_arena_get_data(arena) +
                                            mystr_map_offset(&map).v);
        const uint32_t count = head[2];
        head[2] = head[1];
        MyStrMap full;
        assert(mystr_map_load(&full, arena, mystr_map_offset(&map)) == 0);
        head[2] = count;
        assert(mystr_map_load(&full, arena, mystr_map_offset(&map)) == 1);
    }
    mymem_arena_destroy(arena);
    return 0;
}
