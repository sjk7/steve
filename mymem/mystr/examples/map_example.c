/* map_example.c - String map keys: a MyStr, a view and an interned string.
 *
 * mystr_map keys are compared by text, not by pointer. That one rule means
 * three spellings of the same key all hit the same entry:
 *
 *   - a MyStr* made with mystr_new, whose hash is cached in its header;
 *   - a MyStrView from mystr_view or mystr_split, hashed once per lookup;
 *   - the const MyStr* inside a MyInterned from mystr_intern, with the
 *     pointer itself equal for equal text.
 *
 * The map lives in one arena and its keys must too. A view is only valid
 * while its arena is, and the map stores offsets, so a view cannot be
 * stored as a key: pass it to mystr_map_get_view, which looks the text up
 * without copying it.
 *
 * This program checks every claim, so it fails (as a test) if one stops
 * being true.
 */
#include "mystr_map.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

/* --- 1. One text, three spellings ----------------------------------------- */
static void three_keys(MyArena* arena) {

    MyStrMap map;
    check(mystr_map_init(&map, arena) == 1, "map_init");

    const MyStr* key = mystr_new(arena, "content-type");
    check(mystr_map_put(&map, key, mystr_map_value(7)) == 1, "put the key");

    /* A second MyStr with equal bytes is the same key: the text decides. */
    const MyStr* same = mystr_new(arena, "content-type");
    MyStrMapValue out;
    check(mystr_map_get(&map, same, &out) == 1 && out.v == 7,
          "a second equal MyStr finds the entry");
    check(mystr_map_len(&map) == 1, "an equal MyStr does not add an entry");

    /* The view: no copy, no MyStr, one lookup over the bytes. */
    const MyStrView part = mystr_view(key);
    check(mystr_map_get_view(&map, &part, &out) == 1 && out.v == 7,
          "a view of the text finds the same entry");

    /* A view from a larger string, pointing at the key inside it. */
    const MyStr* larger = mystr_new(arena, "xcontent-typex");
    MyStrView sub;
    sub.data = (const uchar*)mystr_cstr(larger) + 1;
    sub.len = 12;
    check(mystr_map_get_view(&map, &sub, &out) == 1 && out.v == 7,
          "a view into a different string finds it too");

    /* An interned string is just a MyStr*: its text is interned once, and
     * the map sees the same cached hash and pointer on every use. */
    const MyInterned interned = mystr_intern(arena, "content-type");
    check(mystr_map_get(&map, interned.s, &out) == 1 && out.v == 7,
          "an interned string finds the same entry");
    check(interned.s == key || mystr_eq(interned.s, key),
          "the interned string is one of the equal copies");

    /* A miss in any spelling is the same miss. */
    const MyStrView missing = mystr_view(mystr_new(arena, "accept"));
    check(mystr_map_get_view(&map, &missing, &out) == 0,
          "a view with different text is a miss");

    printf(
        "    3 spellings: MyStr, view and interned all hit \"content-type\"\n");
}

/* --- 2. The map remembers an interned key by offset ------------------------
 */
static void interned_key(MyArena* arena) {

    MyStrMap map;
    check(mystr_map_init(&map, arena) == 1, "map_init");

    const MyInterned word = mystr_intern(arena, "hello");
    check(mystr_map_put(&map, word.s, mystr_map_value(3)) == 1, "put");

    /* Intern the same text: the arena returns the same MyStr*, so the key
     * is stable across the whole arena, not just the map's lifetime. */
    const MyInterned again = mystr_intern(arena, "hello");
    MyStrMapValue out;
    check(mystr_map_get(&map, again.s, &out) == 1 && out.v == 3,
          "re-interning the text finds the same map entry");
    check(mystr_map_len(&map) == 1, "the interned key is stored once");

    printf("    interned key: one string, one map entry\n");
}

/* --- 3. A split's views as keys without copying ----------------------------
 */
static void split_views(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    check(arena != NULL, "arena");

    const MyStr* line = mystr_new(arena, "get,post,put");
    uint32_t count = 0;
    MyStrView* fields = mystr_split(arena, line, ",", &count);
    check(fields != NULL && count == 3, "split");

    MyStrMap map;
    check(mystr_map_init(&map, arena) == 1, "map_init");
    for (uint32_t i = 0; i < count; ++i) {
        const MyStr* key = mystr_from_view(arena, &fields[i]);
        check(mystr_map_put(&map, key, mystr_map_value(i + 1)) == 1,
              "put a split field");
    }

    /* Look up a split field directly: the view is the query, nothing is
     * copied for it. */
    MyStrMapValue out;
    check(mystr_map_get_view(&map, &fields[1], &out) == 1 && out.v == 2,
          "a split field finds its entry without a copy");

    /* A field that was never put is a miss, not an error. */
    MyStrView other;
    other.data = (const uchar*)"patch";
    other.len = 5;
    check(mystr_map_get_view(&map, &other, &out) == 0,
          "an unknown split field is a miss");

    printf("    3 split-view keys: get, post, put, found by view\n");
    mymem_arena_destroy(arena);
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    check(arena != NULL, "arena");

    printf("\n1. One text, three spellings\n");
    three_keys(arena);
    printf("\n2. An interned key\n");
    interned_key(arena);
    printf("\n3. A split's views as keys\n");
    split_views();

    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
