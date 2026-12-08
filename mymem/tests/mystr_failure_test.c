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
    uint32_t used;
    uchar bytes[256];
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

/* A builder call that must return 0, with mymem_last_error naming the
 * problem: the builder's adds return a plain int, not a MyResult. */
static void expect_zero_saying(const char* what, int ok, const char* part1,
                               const char* part2) {

    assert(ok == 0);
    expect_failed(what, mymem_last_error(), part1, part2);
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
                       "available");
    expect_unchanged(a, &snap);
    expect_null_saying("fmt a string too long for the free space",
                       mystr_fmt(a, "%0300d", 1),
                       "cannot push",
                       "available");
    expect_unchanged(a, &snap);

    /* Longer than any arena can hold. A length near SIZE_MAX once wrapped
     * the size sum to a few bytes, passed the room check, and copied far
     * past the arena: it must fail before reading a byte of `too_long`. */
    expect_null_saying("new a string over the 4 GiB limit",
                       mystr_new_exact(a, too_long, (size_t)0xFFFFFFFFu),
                       "cannot make a string",
                       "4294967295");
    expect_null_saying("new a string whose size sum would wrap",
                       mystr_new_exact(a, too_long, (size_t)-1 - 4),
                       "cannot make a string",
                       "4294967295");
    expect_unchanged(a, &snap);

    printf("\nmystr: looking up what is not a string\n");

    /* Past the used bytes: mymem's message. */
    expect_null_saying("at past the used bytes",
                       mystr_at(a, mymem_arena_get_used(a) + 1),
                       "not inside",
                       NULL);
    /* Inside the used bytes but not where a string starts (the word
     * "hello" was pushed at 0, so byte 3 is the middle of it). */
    uint32_t before = mymem_arena_get_used(a);
    assert(mystr_at(a, 3) == NULL);
    printf("  at a byte inside a string -> NULL\n");
    assert(mymem_arena_get_used(a) == before);

    printf("\nmystr: an offset from another arena\n");
    const MyStr* hello = mystr_at(a, 0);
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
    assert(mystr_builder_add(b, "short", 5));
    expect_zero_saying("add past the free space",
                       mystr_builder_add(b, "x", 4096),
                       "cannot write",
                       "free");
    expect_null_saying(
        "end after a failed add", mystr_builder_end(b), "cannot write", NULL);

    /* A format that cannot fit. */
    b = mystr_builder_begin(a);
    assert(b != NULL);
    expect_zero_saying("add_fmt past the free space",
                       mystr_builder_add_fmt(b, "%0400d", 1),
                       "cannot push",
                       "available");
    assert(mystr_builder_end(b) == NULL);

    /* A failed builder stays failed: later adds report failure rather than
     * appending. (The message text is a pointer into the thread's shared
     * buffer, so a later failure elsewhere can change what it reads; only
     * success/failure is stable, which is what this checks.) */
    b = mystr_builder_begin(a);
    assert(b != NULL);
    assert(!mystr_builder_add(b, "x", 4096));
    assert(!mystr_builder_add(b, "y", 4096));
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

    /* Interning is per arena. A second arena's state is at the same offset as
     * the first's (each is an arena's first push), so a lookup that trusted
     * the offset alone would read this fresh arena's uncommitted memory and
     * fault. The id must keep them apart: the second arena gets its own state
     * and strings, and the first arena's are left alone. */
    printf("\nmystr: interning in two arenas at once\n");
    MyArena* one = mymem_arena_create(4096);
    MyArena* two = mymem_arena_create(4096);
    assert(one != NULL && two != NULL);
    MyStr* one_key = mystr_intern(one, "key");
    MyStr* two_key = mystr_intern(two, "key"); /* same bytes, other arena */
    assert(one_key != NULL && two_key != NULL);
    assert(one_key != two_key);
    assert(mystr_len(two_key) == 3 &&
           memcmp(mystr_cstr(two_key), "key", 3) == 0);
    /* Each arena still holds only its own string, found and deduplicated. */
    assert(mystr_intern(one, "key") == one_key);
    assert(mystr_intern(two, "key") == two_key);
    printf("  two arenas, each with its own state -> ** AS EXPECTED: no crash "
           "**\n");

    /* More than two arenas, and keys long enough that every arena's state
     * and table sit past its first committed page (64 KiB): a lookup that
     * used a wrong arena's offset would then land on the wrong page, not only
     * the wrong offset. 400 keys of ~220 bytes are ~90 KiB of strings, so
     * the table's later doublings land past the first page. */
    enum {
        ARENAS = 4,
        PER_ARENA = 400,
        KEY_BYTES = 200,
        CAPACITY = 1 << 20,
        HEAD = 256
    };
    MyArena* many[ARENAS];
    uchar head[HEAD];
    for (int k = 0; k < ARENAS; ++k) {
        many[k] = mymem_arena_create(CAPACITY);
        assert(many[k] != NULL);
    }
    for (int k = 0; k < ARENAS; ++k) {
        for (int i = 0; i < PER_ARENA; ++i) {
            char text[KEY_BYTES + 32];
            const int len = snprintf(
                text, sizeof text, "arena %d item %d ", k, i);
            memset(text + len, 'x', KEY_BYTES);
            text[len + KEY_BYTES] = '\0';
            assert(mystr_intern(many[k], text) != NULL);
        }
    }
    /* Snapshot arena 0's first bytes, then intern again in the last arena:
     * that must neither fault nor disturb arena 0 (whose state and table are
     * past its first page). */
    memcpy(head, mymem_arena_get_data(many[0]), HEAD);
    const uint32_t head_used = mymem_arena_get_used(many[0]);
    for (int i = 0; i < PER_ARENA; ++i) {
        char text[KEY_BYTES + 32];
        const int len = snprintf(
            text, sizeof text, "arena %d item %d ", ARENAS - 1, i);
        memset(text + len, 'x', KEY_BYTES);
        text[len + KEY_BYTES] = '\0';
        assert(mystr_intern(many[ARENAS - 1], text) != NULL);
    }
    assert(mymem_arena_get_used(many[0]) == head_used);
    assert(memcmp(mymem_arena_get_data(many[0]), head, HEAD) == 0);
    for (int k = 0; k < ARENAS; ++k) {
        assert(mymem_arena_get_committed(many[k]) > 65536); /* past a page */
        mymem_arena_destroy(many[k]);
    }
    printf(
        "  %d arenas, each interning past a page boundary -> ** AS EXPECTED: "
        "no crash **\n",
        (int)ARENAS);

    mymem_arena_destroy(two);

    /* Interning into a small arena that fills: the new string cannot be
     * pushed, so intern returns NULL with a message saying so, and nothing is
     * left half-done. (Intern needs room for the string and, when the table
     * doubles, a new table, so a small arena runs out quickly.) */
    printf("\nmystr: interning until the arena is full\n");
    MyArena* small = mymem_arena_create(512);
    assert(small != NULL);
    int interned = 0;
    char key[16];
    MyStr* last = NULL;
    for (; interned < 10000; ++interned) {
        snprintf(key, sizeof key, "item%d", interned);
        last = mystr_intern(small, key);
        if (last == NULL) {
            break;
        }
    }
    assert(interned > 0 && interned < 10000); /* it did fill */
    expect_null_saying(
        "intern with no room left", last, "cannot push", "available");
    assert(mymem_arena_get_used(small) <= mymem_arena_get_capacity(small));
    printf("  intern filled the arena after %d strings -> ** AS EXPECTED "
           "**\n",
           interned);
    mymem_arena_destroy(small);

    /* Interning again in a new arena after another is gone must not reuse the
     * freed arena's state either. */
    MyArena* three = mymem_arena_create(4096);
    assert(three != NULL);
    MyStr* three_key = mystr_intern(three, "key");
    assert(three_key != NULL && three_key != one_key);
    printf("  a new arena after one is destroyed -> ** AS EXPECTED: no crash "
           "**\n");
    mymem_arena_destroy(three);
    mymem_arena_destroy(one);

    /* A loaded arena has its own id, but the state it loaded records the id
     * it was saved under. Interning must still find that state and its table,
     * so a string saved before the load is the one interned after it. */
    printf("\nmystr: interning after a load\n");
    MyArena* source = mymem_arena_create(4096);
    assert(source != NULL);
    MyStr* saved = mystr_intern(source, "saved");
    assert(saved != NULL);
    const MyResult saved_at = mystr_offset_of(source, saved);
    assert(saved_at.success);
    assert(mymem_arena_save(source, "mystr_fail_reload.bin").success);
    MyArena* target = mymem_arena_create(4096);
    assert(target != NULL);
    assert(mymem_arena_load(target, "mystr_fail_reload.bin").success);
    const MyStr* reloaded = mystr_at(target, (uint32_t)saved_at.value);
    assert(reloaded != NULL);
    assert(mystr_intern(target, "saved") == reloaded);
    printf("  intern after load returns the loaded string -> ** AS EXPECTED "
           "**\n");
    remove("mystr_fail_reload.bin");
    mymem_arena_destroy(target);
    mymem_arena_destroy(source);

    mymem_arena_destroy(other);
    mymem_arena_destroy(a);
    printf("mystr_failure_test: every failure printed above is deliberate.\n");
    return 0;
}
