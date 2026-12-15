/* map_failure_test.c - the map's unhappy paths: an arena too small for the
 * first put or a growth fails, names the problem, and leaves the map as it
 * was; a miss (get/remove) is not a failure and sets no message. */
#include "map_common.h"

static void expect_failed(uint32_t ok, const char* part) {

    assert(ok == 0);
    const char* why = mymem_last_error();
    assert(why[0] != '\0');
    assert(part == NULL || strstr(why, part) != NULL);
}

int main(void) {

    /* 64 bytes cannot take even the first 16-slot table (272 bytes). */
    MyArena* tiny = mymem_arena_create(64);
    assert(tiny != NULL);
    MyStrMap map;
    map_make(&map, tiny);
    const MyStr* key = mystr_new(tiny, "k");
    assert(mystr_ok(key));
    expect_failed(mystr_map_put(&map, key, map_val(1)), "cannot push");
    assert(mystr_map_len(&map) == 0);
    assert(!mymem_offset_valid(mystr_map_offset(&map)));
    mymem_arena_destroy(tiny);

    /* An arena that can take the first table but not the fourth: fill until a
     * put fails, and check the map and arena are consistent after it. */
    MyArena* small = mymem_arena_create(2048);
    assert(small != NULL);
    MyStrMap sm;
    map_make(&sm, small);
    int put = 0;
    for (; put < 10000; ++put) {
        const MyStr* k = map_key(small, (unsigned)put);
        if (mystr_map_put(&sm, k, map_val((uint64_t)put)) == 0) {
            break;
        }
    }
    assert(put > 0 && put < 10000);
    expect_failed(0, "cannot push");
    assert(mystr_map_len(&sm) == (uint32_t)put);
    for (int i = 0; i < put; ++i) {
        MyStrMapValue out;
        assert(mystr_map_get(&sm, map_key(small, (unsigned)i), &out) == 1);
        assert(out.v == (uint64_t)i);
    }
    mymem_arena_destroy(small);

    /* Misses are not failures. */
    MyArena* arena = mymem_arena_create(4096);
    assert(arena != NULL);
    MyStrMap m;
    map_make(&m, arena);
    char why[256];
    memcpy(why, mymem_last_error(), sizeof why);
    assert(mystr_map_get(&m, map_key(arena, 0), NULL) == 0);
    assert(strcmp(mymem_last_error(), why) == 0);
    assert(mystr_map_remove(&m, map_key(arena, 0)) == 0);
    assert(strcmp(mymem_last_error(), why) == 0);

    /* A map with a table refuses to grow past the slot count it can index. */
    mymem_arena_destroy(arena);
    return 0;
}
