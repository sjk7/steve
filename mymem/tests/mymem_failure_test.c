/* mymem_failure_test.c - The unhappy paths.
 *
 * Provokes every failure the API can report and checks, for each:
 *   1. the result says so (success == 0, or NULL);
 *   2. the message is not empty and names the problem: the file, the
 *      sizes involved, and the OS's reason (strerror) where there is one;
 *   3. nothing was damaged: where the API promises "unchanged", the used
 *      size and every used byte are as before, and out-parameters are not
 *      written.
 * Every message is printed (see it with ctest -V), so they can be read.
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

#define FILE_ARENA "mymem_fail_arena.bin"
/* Its own file: ctest runs each test function as a separate process, in
 * parallel, in the same folder, and sharing FILE_ARENA with
 * mymem_failure_test_main let one delete or overwrite the other's file. */
#define FILE_OVERFLOW "mymem_overflow_arena.bin"
#define FILE_RAW "mymem_fail_raw.bin"
#define FILE_MISSING "mymem_fail_missing.bin"
#define FILE_NO_DIR "mymem_fail_no_such_dir/x.bin"
#define ARENA_MAGIC 0x5241594Du
#define UNTOUCHED 12345u /* an out-parameter's value before the call */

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

/* A failure whose message contains each non-NULL part. Printed only after
 * every check passed, so each line is a passing test of a failure. */
static void expect_failure(const char* what, int r, const char* part1,
                           const char* part2, const char* part3) {

    assert(r == 0);
    const char* why = mymem_last_error();
    assert(why[0] != '\0');
    assert(part1 == NULL || strstr(why, part1) != NULL);
    assert(part2 == NULL || strstr(why, part2) != NULL);
    assert(part3 == NULL || strstr(why, part3) != NULL);
    printf("  %s -> failed\n      ** AS EXPECTED **\n      %s\n\n", what, why);
}

/* A call that must return NULL; mymem_last_error says why. */
static void expect_null(const char* what, const void* p) {

    assert(p == NULL);
    const char* why = mymem_last_error();
    assert(why[0] != '\0');
    printf("  %s -> NULL\n      ** AS EXPECTED **\n      %s\n\n", what, why);
}

/* A call that must return NULL, with a message that names the problem. */
static void expect_null_saying(const char* what, const void* p,
                               const char* part1, const char* part2,
                               const char* part3) {

    assert(p == NULL);
    const char* why = mymem_last_error();
    assert(why[0] != '\0');
    assert(part1 == NULL || strstr(why, part1) != NULL);
    assert(part2 == NULL || strstr(why, part2) != NULL);
    assert(part3 == NULL || strstr(why, part3) != NULL);
    printf("  %s -> NULL\n      ** AS EXPECTED **\n      %s\n\n", what, why);
}

/* Says, before a test's output, that its failures are deliberate. */
static void explain_expected_failures(const char* test) {

    printf("%s: every failure printed below is deliberate. Each line marked "
           "** AS EXPECTED ** is a check that PASSED: the call failed the way "
           "it should, with that message.\n\n",
           test);
}

static void write_bytes(const char* name, const void* bytes, size_t n) {

    FILE* f = fopen(name, "wb");
    assert(f != NULL);
    assert(n == 0 || fwrite(bytes, 1, n, f) == n);
    assert(fclose(f) == 0);
}

/* A saved-arena file: 16-byte little-endian header, then `n` data bytes. */
static void write_arena_file(const char* name, uint32_t magic, uint32_t version,
                             uint64_t length, const void* data, size_t n) {

    uchar file[64];
    assert(16 + n <= sizeof(file));
    int i = 0;
    for (i = 0; i < 4; ++i) {
        file[i] = (uchar)(magic >> (8 * i));
        file[4 + i] = (uchar)(version >> (8 * i));
    }
    for (i = 0; i < 8; ++i) {
        file[8 + i] = (uchar)(length >> (8 * i));
    }
    if (n != 0) {
        memcpy(file + 16, data, n); //-V522
    }
    write_bytes(name, file, 16 + n);
}

/* --- The test ---------------------------------------------------------------
 */

int mymem_failure_test_main(void) {

    MyArena* a = mymem_arena_create(16);
    MyArena* empty_arena = mymem_arena_create(16);
    Snapshot snap;
    int r = 0;
    int r2 = 0;
    char first_message[512];
    MyArena* both[2];
    MyArenaTemp s1;
    MyArenaTemp s2;
    assert(a != NULL && empty_arena != NULL);
    explain_expected_failures("mymem_failure_test_main");

    printf("create\n");
    expect_null("create(0)", mymem_arena_create(0));

    /* Every test below starts from this: 10 known bytes, 6 free. */
    assert(mymem_arena_write(a, "0123456789", 10));
    snap = take_snapshot(a);

    printf("write\n");
    expect_failure("write 7 bytes, 6 free",
                   mymem_arena_write(a, "abcdefg", 7),
                   "Arena full",
                   "7 bytes",
                   "6 free");
    expect_unchanged(a, &snap);

    printf("read and get\n");
    expect_null("read past the used bytes",
                mymem_arena_read(a, mymem_offset(8), 5));
    expect_null("read with offset + size wrapping",
                mymem_arena_read(a, mymem_offset(0xFFFFFFFFu), 2));
    uint32_t value = UNTOUCHED;
    expect_failure("get 4 bytes at offset 8",
                   MYMEM_GET(a, mymem_offset(8), value),
                   "4 bytes",
                   "offset 8",
                   "uses only 10 bytes");
    assert(value == UNTOUCHED);
    expect_failure("get with offset + size wrapping",
                   MYMEM_GET(a, mymem_offset(0xFFFFFFFFu), value),
                   "cannot get",
                   NULL,
                   NULL);
    assert(value == UNTOUCHED);
    expect_unchanged(a, &snap);

    printf("push (NULL, nothing used)\n");
    /* The message names what was wanted and what is available, and says what
     * to do, not just that it failed. */
    expect_null_saying("push 7 bytes, 6 free",
                       mymem_arena_push(a, 1, mymem_count(7), mymem_align(1)),
                       "wanted 7 bytes",
                       "only 6 bytes are available",
                       "create a larger arena");
    expect_null(
        "push size * count overflowing",
        mymem_arena_push(a, 0x10000, mymem_count(0x10000), mymem_align(1)));
    expect_null("push a negative count", MYMEM_PUSH_ARRAY(a, int, -1));
    /* Aligning to 4096 pads from the 10 used bytes to the next 4096 boundary,
     * which is past the 16-byte capacity: the message shows the padding. */
    expect_null_saying(
        "push aligned past the capacity",
        mymem_arena_push(a, 1, mymem_count(1), mymem_align(4096)),
        "of padding",
        "only 6 bytes are available",
        "create a larger arena");
    expect_null_saying("push aligned to 0",
                       mymem_arena_push(a, 1, mymem_count(1), mymem_align(0)),
                       "cannot push 1 byte",
                       "alignment 0 is not a power of two",
                       NULL);
    expect_null_saying("push aligned to 3",
                       mymem_arena_push(a, 1, mymem_count(1), mymem_align(3)),
                       "alignment 3 is not a power of two",
                       NULL,
                       NULL);
    expect_null_saying("push aligned to 6",
                       mymem_arena_push(a, 1, mymem_count(1), mymem_align(6)),
                       "alignment 6 is not a power of two",
                       NULL,
                       NULL);
    expect_null_saying("push aligned to 12",
                       mymem_arena_push(a, 1, mymem_count(1), mymem_align(12)),
                       "alignment 12 is not a power of two",
                       NULL,
                       NULL);
    expect_null_saying(
        "push aligned to 2^32 - 1",
        mymem_arena_push(a, 1, mymem_count(1), mymem_align(0xFFFFFFFFu)),
        "alignment 4294967295 is not a power of two",
        NULL,
        NULL);
    expect_null_saying(
        "push_zero aligned to 3",
        mymem_arena_push_zero(a, 1, mymem_count(1), mymem_align(3)),
        "alignment 3 is not a power of two",
        NULL,
        NULL);
    expect_null_saying(
        "push_copy aligned to 12",
        mymem_arena_push_copy(a, "x", 1, mymem_count(1), mymem_align(12)),
        "alignment 12 is not a power of two",
        NULL,
        NULL);
    expect_null("push_zero too big",
                mymem_arena_push_zero(a, 1, mymem_count(7), mymem_align(1)));
    expect_null("push_copy too big",
                mymem_arena_push_copy( //-V666
                    a,
                    "abcdefg",
                    1,
                    mymem_count(7),
                    mymem_align(1)));
    expect_null("push_str too big", mymem_arena_push_str(a, "abcdef"));
    expect_null("push_strn too big", mymem_arena_push_strn(a, "abcdefgh", 6));
    expect_null("push_fmt too big", mymem_arena_push_fmt(a, "%d", 1234567));
    expect_unchanged(a, &snap);

    printf("slice (NULL, nothing used)\n");
    expect_null_saying("slice past the used bytes",
                       mymem_slice_at(a, mymem_offset(8), 5),
                       "cannot slice 5 bytes at offset 8",
                       "the arena uses only 10 bytes",
                       NULL);
    expect_null_saying("slice with offset + len wrapping",
                       mymem_slice_at(a, mymem_offset(0xFFFFFFFFu), 2),
                       "cannot slice 2 bytes at offset 4294967295",
                       NULL,
                       NULL);
    printf("save\n");
    expect_failure("save into a missing folder",
                   mymem_arena_save(a, FILE_NO_DIR),
                   "Failed to open",
                   "'" FILE_NO_DIR "'",
                   "for writing: ");
    expect_failure(
        "save onto a folder", mymem_arena_save(a, "."), "'.'", NULL, NULL);
    expect_unchanged(a, &snap);

    /* Load: failures found before reading the data leave the arena
     * unchanged. Once the data is being read, the old contents are gone
     * and a failure leaves the arena empty (see mymem.h). */
    printf("load (unchanged)\n");
    remove(FILE_MISSING);
    expect_failure("load a missing file",
                   mymem_arena_load(a, FILE_MISSING),
                   "Failed to open",
                   "'" FILE_MISSING "'",
                   "for reading: ");
    expect_unchanged(a, &snap);

    write_bytes(FILE_ARENA, "", 0);
    expect_failure("load an empty file",
                   mymem_arena_load(a, FILE_ARENA),
                   "'" FILE_ARENA "'",
                   "too short to be an arena file",
                   NULL);
    expect_unchanged(a, &snap);

    write_bytes(FILE_ARENA, "MYAR\2\0\0\0\5\0", 10);
    expect_failure("load a 10-byte file",
                   mymem_arena_load(a, FILE_ARENA),
                   "too short to be an arena file",
                   NULL,
                   NULL);
    expect_unchanged(a, &snap);

    write_bytes(FILE_ARENA, "This is not an arena!", 21);
    expect_failure("load a text file",
                   mymem_arena_load(a, FILE_ARENA),
                   "'" FILE_ARENA "'",
                   "is not an arena file",
                   NULL);
    expect_unchanged(a, &snap);

    write_arena_file(FILE_ARENA, ARENA_MAGIC, 99, 3, "abc", 3);
    expect_failure("load format version 99",
                   mymem_arena_load(a, FILE_ARENA),
                   "version 99",
                   "expected 2",
                   NULL);
    expect_unchanged(a, &snap);

    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, 1000, NULL, 0);
    expect_failure("load 1000 bytes into 16",
                   mymem_arena_load(a, FILE_ARENA),
                   "does not fit",
                   "1000 bytes",
                   "capacity is 16");
    expect_unchanged(a, &snap);

    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, ~(uint64_t)0, NULL, 0);
    expect_failure("load a header claiming 2^64 - 1",
                   mymem_arena_load(a, FILE_ARENA),
                   "uint32 max is the maximum size: 4294967295 bytes",
                   "18446744073709551615 bytes",
                   NULL);
    expect_unchanged(a, &snap);

    expect_failure(
        "load a folder", mymem_arena_load(a, "."), "'.'", NULL, NULL);
    expect_unchanged(a, &snap);

    printf("load (left empty)\n");
    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, 8, "abc", 3);
    expect_failure("load: header says 8, file has 3",
                   mymem_arena_load(a, FILE_ARENA),
                   "'" FILE_ARENA "'",
                   "cut short",
                   NULL);
    assert(mymem_arena_get_used(a) == 0);

    assert(mymem_arena_write(a, "0123456789", 10));
    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, 3, "abcdefgh", 8);
    expect_failure("load: header says 3, file has 8",
                   mymem_arena_load(a, FILE_ARENA),
                   "more data than its header says",
                   NULL,
                   NULL);
    assert(mymem_arena_get_used(a) == 0);

    /* Back to the 10 known bytes for the appends. */
    assert(mymem_arena_write(a, "0123456789", 10));
    expect_unchanged(a, &snap);

    printf("append_file (unchanged, offset not written)\n");
    MyOffset offset = mymem_offset(UNTOUCHED);
    expect_failure("append a missing file",
                   mymem_arena_append_file(a, FILE_MISSING, &offset),
                   "Failed to open",
                   "'" FILE_MISSING "'",
                   NULL);
    write_bytes(FILE_ARENA, "This is not an arena!", 21);
    expect_failure("append a text file",
                   mymem_arena_append_file(a, FILE_ARENA, &offset),
                   "is not an arena file",
                   NULL,
                   NULL);
    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, 10, "abcdefghij", 10);
    expect_failure("append 10 bytes, 6 free",
                   mymem_arena_append_file(a, FILE_ARENA, &offset),
                   "does not fit",
                   "10 bytes",
                   "6 free");
    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, 5, "ab", 2);
    expect_failure("append: header says 5, file has 2",
                   mymem_arena_append_file(a, FILE_ARENA, &offset),
                   "cut short",
                   NULL,
                   NULL);
    write_arena_file(FILE_ARENA, ARENA_MAGIC, 2, 2, "abcd", 4);
    expect_failure("append: header says 2, file has 4",
                   mymem_arena_append_file(a, FILE_ARENA, &offset),
                   "more data than its header says",
                   NULL,
                   NULL);
    assert(offset.v == UNTOUCHED);
    expect_unchanged(a, &snap);

    printf("append_raw_file (unchanged, offset not written)\n");
    expect_failure("append_raw a missing file",
                   mymem_arena_append_raw_file(a, FILE_MISSING, &offset),
                   "Failed to open",
                   "'" FILE_MISSING "'",
                   "for reading: ");
    write_bytes(FILE_RAW, "abcdefg", 7);
    expect_failure("append_raw 7 bytes, 6 free",
                   mymem_arena_append_raw_file(a, FILE_RAW, &offset),
                   "'" FILE_RAW "'",
                   "does not fit",
                   "6 bytes free");
    expect_failure("append_raw a folder",
                   mymem_arena_append_raw_file(a, ".", &offset),
                   "'.'",
                   NULL,
                   NULL);
    assert(offset.v == UNTOUCHED);
    expect_unchanged(a, &snap);

    /* The edge: exactly the free space fits; then nothing more does. */
    write_bytes(FILE_RAW, "abcdef", 6);
    assert(mymem_arena_append_raw_file(a, FILE_RAW, &offset));
    assert(offset.v == 10 && mymem_arena_get_used(a) == 16);
    write_bytes(FILE_RAW, "z", 1);
    offset = mymem_offset(UNTOUCHED);
    expect_failure("append_raw 1 byte to a full arena",
                   mymem_arena_append_raw_file(a, FILE_RAW, &offset),
                   "does not fit",
                   "0 bytes free",
                   NULL);
    assert(offset.v == UNTOUCHED && mymem_arena_get_used(a) == 16);
    expect_failure("write 1 byte to a full arena",
                   mymem_arena_write(a, "z", 1),
                   "Arena full",
                   "cannot write 1 byte,",
                   "0 free");
    expect_null("push 1 byte to a full arena",
                mymem_arena_push(a, 1, mymem_count(1), mymem_align(1)));
    mymem_arena_pop(a, 6);
    expect_unchanged(a, &snap);

    /* Asserts catch a bad pop in debug builds; release builds (where the
     * library has NDEBUG) must then change nothing. */
#ifndef MYMEM_TEST_EXPECT_FILL
    printf("pop out of range (release: no change)\n");
    mymem_arena_pop(a, 11);
    mymem_arena_pop_to(a, mymem_mark(11));
    expect_unchanged(a, &snap);
#endif

    printf("scratch\n");
    s1 = mymem_scratch_begin(NULL, 0);
    s2 = mymem_scratch_begin(&s1.arena, 1);
    both[0] = s1.arena;
    both[1] = s2.arena;
    expect_null("scratch with both in conflicts",
                mymem_scratch_begin(both, 2).arena);
    mymem_scratch_end(s2);
    mymem_scratch_end(s1);
    mymem_scratch_release();

    printf("last error\n");
    /* Each thread has one message buffer, written only on failure: a
     * success leaves the last failure's text alone, and a later failure on
     * the same thread replaces it. Copy a message to keep it. */
    r = mymem_arena_load(a, FILE_MISSING);
    assert(r == 0);
    strcpy(first_message, mymem_last_error());
    r = mymem_arena_save(empty_arena, FILE_ARENA);
    assert(r == 1 && strcmp(mymem_last_error(), first_message) == 0);
    r2 = mymem_arena_write(a, "abcdefg", 7);
    assert(r2 == 0);
    assert(strcmp(mymem_last_error(), first_message) != 0);
    assert(strstr(first_message, FILE_MISSING) != NULL);
    printf("  this thread's buffer: copied message kept\n"
           "      ** AS EXPECTED **\n      %s\n\n",
           first_message);

    remove(FILE_ARENA);
    remove(FILE_RAW);
    mymem_arena_destroy(a);
    mymem_arena_destroy(empty_arena);
    return 0;
}

/* --- uint32_t limits
 * ---------------------------------------------------------------
 *
 * Sizes and offsets are uint32_t. Each case below is chosen so that careless
 * arithmetic would wrap around to a small number that looks fine (and the
 * call would wrongly succeed): it must fail, report the real number, and
 * change nothing. */
int mymem_overflow_test_main(void) {

    const uint32_t max = 0xFFFFFFFFu;    /* 2^32 - 1: the largest uint32_t */
    const int wide = sizeof(size_t) > 4; /* size_t can exceed a uint32_t */
    MyArena* a = mymem_arena_create(16);
    Snapshot snap;
    uint32_t value = UNTOUCHED;
    MyOffset offset = mymem_offset(UNTOUCHED);
    assert(a != NULL);
    explain_expected_failures("mymem_overflow_test_main");
    assert(mymem_arena_write(a, "0123456789", 10)); /* 6 free */
    snap = take_snapshot(a);

    printf("write: used + size\n");
    expect_failure("write 2^32 - 1 bytes",
                   mymem_arena_write(a, "x", max),
                   "4294967295 bytes",
                   "6 free",
                   NULL);
    /* 10 + (2^32 - 6) = 2^32 + 4: wraps to 4, which would "fit". */
    expect_failure("write 2^32 - 6 bytes (sum wraps to 4)",
                   mymem_arena_write(a, "x", max - 5),
                   "4294967290 bytes",
                   NULL,
                   NULL);
    expect_unchanged(a, &snap);

    printf("read and get: offset + size\n");
    expect_null("read at 2^32 - 1, 2 bytes (wraps to 1)",
                mymem_arena_read(a, mymem_offset(max), 2));
    expect_null("read at 2, 2^32 - 1 bytes (wraps to 1)",
                mymem_arena_read(a, mymem_offset(2), max));
    expect_failure("get 4 bytes at 2^32 - 1 (wraps to 3)",
                   MYMEM_GET(a, mymem_offset(max), value),
                   "offset 4294967295",
                   NULL,
                   NULL);
    if (wide) {
        /* A size_t size of 2^32 + 4 must not be cut to a uint32_t 4. */
        expect_failure(
            "get 2^32 + 4 bytes (uint32_t would be 4)",
            mymem_arena_get(a, mymem_offset(0), &value, (size_t)max + 5),
            "4294967300 bytes",
            NULL,
            NULL);
    }
    assert(value == UNTOUCHED);
    expect_unchanged(a, &snap);

    printf("push: used + bytes, size * count, truncation\n");
    expect_null(
        "push 2^32 - 6 bytes (sum wraps to 4)",
        mymem_arena_push(a, 1, mymem_count((size_t)max - 5), mymem_align(1)));
    expect_null(
        "push 2 * 2^31 (product is 2^32: uint32_t 0)",
        mymem_arena_push(a, 2, mymem_count(0x80000000u), mymem_align(1)));
    expect_null(
        "push (2^31 + 1) * 2 (uint32_t product 2)",
        mymem_arena_push(a, 0x80000001u, mymem_count(2), mymem_align(1)));
    expect_null(
        "push SIZE_MAX * 2 (size_t wraps)",
        mymem_arena_push(a, (size_t)-1, mymem_count(2), mymem_align(1)));
    expect_null(
        "push 2 * SIZE_MAX (size_t wraps)",
        mymem_arena_push(a, 2, mymem_count((size_t)-1), mymem_align(1)));
    if (wide) {
        expect_null("push count 2^32 + 2 (uint32_t would be 2)",
                    mymem_arena_push(
                        a, 1, mymem_count((size_t)max + 3), mymem_align(1)));
        expect_null("push size 2^32 + 2 (uint32_t would be 2)",
                    mymem_arena_push(
                        a, (size_t)max + 3, mymem_count(1), mymem_align(1)));
        expect_null("MYMEM_PUSH_ARRAY count 2^32 + 2",
                    MYMEM_PUSH_ARRAY(a, char, (size_t)max + 3));
    }
    expect_null(
        "push aligned to 2^31",
        mymem_arena_push(a, 1, mymem_count(1), mymem_align(0x80000000u)));
    if (wide) {
        /* Alignments a uint32_t cannot hold. Cut to a uint32_t, 2^32 would be 0
         * and 2^32 + 8 a perfectly good 8: both must fail, naming the limit. */
        const size_t two_32 = (size_t)max + 1;
        expect_null_saying(
            "push aligned to 2^32 (uint32_t would be 0)",
            mymem_arena_push(a, 1, mymem_count(1), mymem_align(two_32)),
            "alignment 4294967296",
            "uint32 max is the maximum size: 4294967295 bytes",
            NULL);
        expect_null_saying(
            "push aligned to 2^32 + 8 (uint32_t would be 8)",
            mymem_arena_push(a, 1, mymem_count(1), mymem_align(two_32 + 8)),
            "alignment 4294967304",
            "uint32 max is the maximum size: 4294967295 bytes",
            NULL);
        expect_null_saying("push_zero aligned to 2^63",
                           mymem_arena_push_zero(
                               a, 1, mymem_count(1), mymem_align(two_32 << 31)),
                           "alignment 9223372036854775808",
                           "uint32 max is the maximum size: 4294967295 bytes",
                           NULL);
        expect_null_saying(
            "push_copy aligned to SIZE_MAX",
            mymem_arena_push_copy(
                a, "x", 1, mymem_count(1), mymem_align((size_t)-1)),
            "alignment 18446744073709551615",
            "uint32 max is the maximum size: 4294967295 bytes",
            NULL);
        expect_unchanged(a, &snap);
    }
    expect_unchanged(a, &snap);
    /* Not a failure: push_strn with n = SIZE_MAX stops at the string's end. */
    char* s = mymem_arena_push_strn(a, "abc", (size_t)-1);
    assert(s != NULL && strcmp(s, "abc") == 0);
    mymem_arena_pop(a, 4);
    expect_unchanged(a, &snap);

    printf("files: 64-bit lengths that do not fit a uint32_t\n");
    write_arena_file(FILE_OVERFLOW, ARENA_MAGIC, 2, (uint64_t)max + 1, NULL, 0);
    expect_failure("load a header of 2^32 (uint32_t would be 0)",
                   mymem_arena_load(a, FILE_OVERFLOW),
                   "uint32 max is the maximum size: 4294967295 bytes",
                   "4294967296 bytes",
                   NULL);
    expect_unchanged(a, &snap);
    /* The header claims 2^32 + 3 and 3 bytes follow: cut to a uint32_t, that
     * would be a perfectly good 3-byte file. */
    write_arena_file(
        FILE_OVERFLOW, ARENA_MAGIC, 2, (uint64_t)max + 4, "abc", 3);
    expect_failure("load a header of 2^32 + 3 (uint32_t would be 3)",
                   mymem_arena_load(a, FILE_OVERFLOW),
                   "uint32 max is the maximum size: 4294967295 bytes",
                   "4294967299 bytes",
                   NULL);
    expect_unchanged(a, &snap);
    expect_failure("append a header of 2^32 + 3",
                   mymem_arena_append_file(a, FILE_OVERFLOW, &offset),
                   "uint32 max is the maximum size: 4294967295 bytes",
                   "4294967299 bytes",
                   NULL);
    assert(offset.v == UNTOUCHED);
    expect_unchanged(a, &snap);
    remove(FILE_OVERFLOW);
    mymem_arena_destroy(a);

    printf("a 4 GiB - 1 arena\n");
    MyArena* big = mymem_arena_create(max); /* address space only: cheap */
    if (big == NULL) {
        fprintf(stderr,
                "NOTE: cannot reserve 4 GiB of address space here: the "
                "4 GiB checks were skipped\n");
        return 0;
    }
    assert(mymem_arena_get_capacity(big) == max);
    assert(mymem_arena_get_committed(big) == 0);
    assert(mymem_arena_write(big, "x", 1));
    assert(mymem_arena_get_committed(big) == 64u * 1024u);
    /* This arena is already the largest a uint32_t size allows, so "create a
     * larger arena" would be useless advice: the message says so and offers
     * what does apply instead. */
    expect_null_saying(
        "push 2^32 - 1 bytes into 2^32 - 2 free",
        mymem_arena_push(big, 1, mymem_count(max), mymem_align(1)),
        "cannot be made any larger",
        "pop or clear it",
        "split the data across several");
    expect_failure("write 2^32 - 1 bytes into 2^32 - 2 free",
                   mymem_arena_write(big, "x", max),
                   "4294967295 bytes",
                   "4294967294 free",
                   NULL);
    assert(mymem_arena_get_used(big) == 1);
    assert(mymem_arena_get_committed(big) == 64u * 1024u);

    /* Fill it to the very last byte. Release builds only: there a push
     * just commits pages without touching them, so this costs no real
     * memory; debug builds would fill all 4 GiB with 0xCD. */
#ifndef MYMEM_TEST_EXPECT_FILL
    if (mymem_arena_push(big, 1, mymem_count(max - 1), mymem_align(1)) ==
        NULL) {
        fprintf(stderr,
                "NOTE: the OS refused to commit 4 GiB: the top-end checks "
                "were skipped\n");
    } else {
        uchar* data = mymem_arena_get_data(big);
        /* Commit rounds up to 64 KiB steps; at the top it must stop at the
         * capacity (2^32 - 1), not wrap past it. */
        assert(mymem_arena_get_used(big) == max);
        assert(mymem_arena_get_committed(big) == max);
        data[max - 1] = 7; /* the last byte is real memory */
        assert(mymem_arena_read(big, mymem_offset((uint32_t)(max - 1)), 1) !=
               NULL);
        expect_null("read 1 byte at 2^32 - 1 (past the end)",
                    mymem_arena_read(big, mymem_offset(max), 1));
        expect_null(
            "read 2 bytes at 2^32 - 2",
            mymem_arena_read(big, mymem_offset((uint32_t)(max - 1)), 2));
        expect_failure("write 1 byte into a full 4 GiB arena",
                       mymem_arena_write(big, "x", 1),
                       "cannot write 1 byte,",
                       "0 free",
                       NULL);
        expect_null("push 1 byte into a full 4 GiB arena",
                    mymem_arena_push(big, 1, mymem_count(1), mymem_align(1)));
        mymem_arena_pop_to(big, mymem_mark(1));
        assert(mymem_arena_get_used(big) == 1);
        assert(mymem_arena_get_committed(big) == max); /* kept for reuse */
        printf("  filled to 2^32 - 1, checked the top end, rolled back\n");
    }
#endif
    mymem_arena_destroy(big);
    return 0;
}
