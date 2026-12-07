/* mystr_failure_test.c - The strings library's unhappy paths.
 *
 * Same rule as mymem_failure_test.c: every failure the strings API can
 * report is provoked, and for each the result says so (NULL, or success 0),
 * the message is not empty and names the problem, and nothing else in the
 * arena moved. Every message is printed (ctest -V shows them).
 */
#include "mystr.h"

#include <stdio.h>
#include <string.h>

/* --- Helpers ----------------------------------------------------------------
 */

/* The arena's used bytes, to compare after a failure. */
typedef struct Snapshot {
    u32 used;
    unsigned char bytes[256];
} Snapshot;

static Snapshot take_snapshot(const MyArena* a) {

    Snapshot s;
    s.used = mymem_arena_get_used(a);
    assert(s.used <= sizeof(s.bytes));
    memcpy(s.bytes, mymem_arena_get_data(a), s.used);
    return s;
}

static void expect_unchanged(const MyArena* a, const Snapshot* s) {

    assert(mymem_arena_get_used(a) == s->used);
    assert(memcmp(mymem_arena_get_data(a), s->bytes, s->used) == 0);
}

/* A call that must return NULL, with a message that names the problem. */
static void expect_null_saying(const char* what, const void* p,
                               const char* part1, const char* part2) {

    assert(p == NULL);
    const MyResult why = mymem_last_error();
    assert(why.success == 0 && why.message[0] != '\0');
    assert(part1 == NULL || strstr(why.message, part1) != NULL);
    assert(part2 == NULL || strstr(why.message, part2) != NULL);
    printf("  %s -> NULL\n      ** AS EXPECTED **\n      %s\n\n",
           what,
           why.message);
}

/* A call that must fail, with a message that names the problem. */
static void expect_failed(const char* what, MyResult r, const char* part1,
                          const char* part2) {

    assert(r.success == 0);
    assert(r.message != NULL && r.message[0] != '\0');
    assert(part1 == NULL || strstr(r.message, part1) != NULL);
    assert(part2 == NULL || strstr(r.message, part2) != NULL);
    printf("  %s -> failed\n      ** AS EXPECTED **\n      %s\n\n",
           what,
           r.message);
}

/* --- The test ---------------------------------------------------------------
 */

int mystr_failure_test_main(void) {

    /* A string longer than the arena's free space, so "does not fit" is the
     * only possible answer. */
    static const char too_long[] =
        "0123456789012345678901234567890123456789012345678901234567890123"
        "4567890123456789012345678901234567890123456789012345678901234567"
        "8901234567890123456789012345678901234567890123456789012345678901"
        "2345678901234567890123456789012345678901234567890123456789012345"
        "6789012345678901234567890123456789";

    /* A small arena, so "does not fit" is easy to reach. */
    MyArena* a = mymem_arena_create(256);
    MyArena* other = mymem_arena_create(256);
    assert(a != NULL && other != NULL);
    assert(mystr_new(a, "hello") != NULL);

    printf("\nmystr: strings (NULL, nothing used)\n");

    /* A string needs its header, its bytes and a NUL. 250 of 256 bytes are
     * free, so 300 does not fit. */
    Snapshot snap = take_snapshot(a);
    expect_null_saying("new a string too long for the free space",
                       mystr_new_n(a, too_long, sizeof(too_long)),
                       "cannot push",
                       "free");
    expect_unchanged(a, &snap);
    expect_null_saying("fmt a string too long for the free space",
                       mystr_fmt(a, "%0300d", 1),
                       "cannot push",
                       "free");
    expect_unchanged(a, &snap);

    printf("\nmystr: looking up what is not a string\n");

    /* Past the used bytes: mymem's message. */
    expect_null_saying("at past the used bytes",
                       mystr_at(a, mymem_arena_get_used(a) + 1),
                       "not inside",
                       NULL);
    /* Inside the used bytes but not where a string starts (the word
     * "hello" was pushed at 0, so byte 3 is the middle of it). */
    u32 before = mymem_arena_get_used(a);
    assert(mystr_at(a, 3) == NULL);
    printf("  at a byte inside a string -> NULL\n");
    assert(mymem_arena_get_used(a) == before);

    printf("\nmystr: an offset from another arena\n");
    MyStr* hello = mystr_at(a, 0);
    assert(hello != NULL);
    MyResult off = mystr_offset_of(a, hello);
    assert(off.success);
    /* The same offset in `other` is not a string there: the whole thing
     * is inside its used bytes, but not where a string starts. */
    assert(mymem_arena_write(other, "0123456789abcdef", 16).success);
    expect_null_saying("at an offset that is not a string in this arena",
                       mystr_at(other, off.value + 1),
                       NULL,
                       NULL);
    /* A string from `a` is not found in `other` at all: offset_of must
     * refuse it rather than compute a wrong offset from the other base. */
    expect_failed("offset_of a string from another arena",
                  mystr_offset_of(other, hello),
                  "not inside",
                  NULL);

    printf("\nmystr: builders\n");

    /* Adding more than fits fails, and says so; end then fails too, and
     * the arena is back where the builder began. */
    MyStrBuilder* b = mystr_builder_begin(a);
    assert(b != NULL);
    assert(mystr_builder_add(b, "short", 5).success);
    expect_failed("add past the free space",
                  mystr_builder_add(b, "x", 4096),
                  "cannot write",
                  "free");
    expect_null_saying(
        "end after a failed add", mystr_builder_end(b), "cannot write", NULL);

    /* A format that cannot fit. */
    b = mystr_builder_begin(a);
    assert(b != NULL);
    expect_failed("add_fmt past the free space",
                  mystr_builder_add_fmt(b, "%0400d", 1),
                  "cannot push",
                  "free");
    assert(mystr_builder_end(b) == NULL);

    printf("\nmystr: save and load\n");

    /* Load into too small an arena: fails, and leaves it unchanged. */
    assert(mymem_arena_save(a, "mystr_fail_arena.bin").success);
    MyArena* too_small = mymem_arena_create(8);
    assert(too_small != NULL);
    const MyResult loaded = mymem_arena_load(too_small, "mystr_fail_arena.bin");
    assert(!loaded.success);
    printf("  load into too small an arena -> failed\n      ** AS EXPECTED "
           "**\n      %s\n\n",
           loaded.message);
    remove("mystr_fail_arena.bin");
    mymem_arena_destroy(too_small);

    mymem_arena_destroy(other);
    mymem_arena_destroy(a);
    printf("mystr_failure_test: every failure printed above is deliberate.\n");
    return 0;
}
