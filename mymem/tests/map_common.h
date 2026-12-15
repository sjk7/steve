/* map_common.h - Shared test helpers for the mystr_map tests.
 *
 * Everything here is static inline, so each per-function test program stays
 * a single translation unit with no extra object to link.
 */
#pragma once
#include "mystr_map.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static inline MyStrMapValue map_val(uint64_t v) { return mystr_map_value(v); }

/* A map in `arena`, its keys made in it too. */
static inline void map_make(MyStrMap* map, MyArena* arena) {

    assert(mystr_map_init(map, arena) == 1);
    assert(mystr_map_len(map) == 0);
    assert(mystr_map_empty(map));
}

/* The key `"k<n>"` in `arena`. */
static inline const MyStr* map_key(MyArena* arena, unsigned n) {

    char text[24];
    const int len = snprintf(text, sizeof text, "key-%u", n);
    assert(len > 0);
    const MyStr* s = mystr_new_exact(arena, text, (size_t)len);
    assert(mystr_ok(s));
    return s;
}

/* The count of entries an iteration walks, and the sum of their values. */
static inline uint32_t map_walk(const MyStrMap* map, uint64_t* sum) {

    uint32_t n = 0;
    uint64_t total = 0;
    for (MyStrMapIt it = mystr_map_first(map); mystr_map_it_found(it);
         it = mystr_map_next(map, it)) {
        const MyStr* s = NULL;
        MyStrMapValue v;
        assert(mystr_map_it_key(map, it, &s) == 1);
        assert(mystr_map_it_value(map, it, &v) == 1);
        assert(mystr_ok(s));
        total += v.v;
        ++n;
    }
    if (sum != NULL) {
        *sum = total;
    }
    return n;
}
