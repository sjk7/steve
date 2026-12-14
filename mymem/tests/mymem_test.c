// mymem_test.c - Tests for mymem library
#include "mymem.h"

#include <stdio.h>
#include <string.h>

/* How the library treats discarded and unused memory depends on the build
 * (see mymem_arena_create in mymem.h); check whichever applies. */
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define TEST_ASAN 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) && !defined(TEST_ASAN)
#define TEST_ASAN 1
#endif
#ifdef TEST_ASAN
#include <sanitizer/asan_interface.h>
#endif

/* `n` bytes the arena no longer uses: poisoned under ASan, else filled with
 * 0xDD in debug builds of the library (MYMEM_TEST_EXPECT_FILL, set by CMake
 * for Debug), else nothing to check. */
static void expect_discarded(const uchar* p, size_t n) {

#if defined(TEST_ASAN)
    /* Poisoned from its first byte. ASan works in 8-byte granules and can
     * only poison a granule's tail, so up to 7 bytes at the end of a region
     * that stops mid-granule may stay open: do not check the last byte. */
    assert(__asan_region_is_poisoned((void*)p, n) == (void*)p);
#elif defined(MYMEM_TEST_EXPECT_FILL)
    for (size_t i = 0; i < n; ++i) {
        assert(p[i] == 0xDD);
    }
#else
    (void)p;
    (void)n;
#endif
}

/* Under ASan, the space past the used bytes is poisoned. */
static void expect_unused(const uchar* p) {

#ifdef TEST_ASAN
    assert(__asan_address_is_poisoned(p));
#else
    (void)p;
#endif
}

int mymem_test_main(void) {

    static uchar fill[1024];
    MyArena* a = mymem_arena_create(1024);
    assert(a != NULL);
    assert(mymem_arena_get_capacity(a) == 1024);
    assert(mymem_arena_get_used(a) == 0);
    assert(mymem_arena_get_data(a) != NULL);

    /* The whole capacity is writable, first byte to last. */
    memset(fill, 0xAB, sizeof(fill));
    assert(mymem_arena_write(a, fill, sizeof(fill)));
    assert(mymem_arena_get_used(a) == 1024);
    assert(mymem_arena_get_data(a)[0] == 0xAB);
    assert(mymem_arena_get_data(a)[1023] == 0xAB);

    mymem_arena_clear(a);
    assert(mymem_arena_get_used(a) == 0);
    assert(mymem_arena_get_capacity(a) == 1024);
    expect_discarded(mymem_arena_get_data(a), 1024);

    mymem_arena_destroy(a);
    mymem_arena_destroy(NULL); /* allowed, does nothing */

    /* Identity and offsets: an id is never reused, and an offset survives
     * an arena that moves. */
    MyArena* first = mymem_arena_create(64);
    MyArena* second = mymem_arena_create(64);
    assert(first != NULL && second != NULL);
    assert(mymem_arena_id(first) != 0 && mymem_arena_id(second) != 0);
    assert(mymem_arena_id(first) != mymem_arena_id(second));
    const uint32_t first_id = mymem_arena_id(first);
    mymem_arena_destroy(first);
    MyArena* third = mymem_arena_create(64); /* may reuse the address */
    assert(third != NULL && mymem_arena_id(third) != first_id);

    assert(mymem_arena_write(second, "abcdef", 6));
    uchar* data = mymem_arena_get_data(second);
    MyOffset r = mymem_arena_offset_of(second, data + 2);
    assert(r.v == 2);
    assert(mymem_arena_at(second, mymem_offset(2)) == data + 2);
    assert(mymem_arena_at(second, mymem_offset(6)) ==
           data + 6); /* the end is allowed */
    assert(mymem_arena_at(second, mymem_offset(7)) ==
           NULL); /* past it is not */

    /* Past the used bytes, or not in an arena at all: refused. */
    r = mymem_arena_offset_of(second, data + 7);
    assert(!mymem_offset_valid(r) &&
           strstr(mymem_last_error(), "not inside") != NULL);
    const int not_in_any_arena = 0;
    r = mymem_arena_offset_of(second, &not_in_any_arena);
    assert(!mymem_offset_valid(r) &&
           strstr(mymem_last_error(), "not inside") != NULL);

    mymem_arena_destroy(second);
    mymem_arena_destroy(third);
    return 0;
}

int mymem_write_read_test_main(void) {

    MyArena* a = mymem_arena_create(8);
    int r = 0;
    assert(a != NULL);

    r = mymem_arena_write(a, "abcde", 5);
    assert(r);
    assert(mymem_arena_get_used(a) == 5);

    /* Too big for the 3 bytes left: fails and writes nothing. */
    r = mymem_arena_write(a, "wxyz", 4);
    assert(!r && strstr(mymem_last_error(), "full") != NULL);
    assert(mymem_arena_get_used(a) == 5);

    /* Exactly filling the arena is fine; so is writing nothing. */
    assert(mymem_arena_write(a, "fgh", 3));
    assert(mymem_arena_write(a, NULL, 0));
    assert(mymem_arena_get_used(a) == 8);

    assert(memcmp(mymem_arena_read(a, mymem_offset(0), 8), "abcdefgh", 8) == 0);
    assert(memcmp(mymem_arena_read(a, mymem_offset(5), 3), "fgh", 3) == 0);
    assert(mymem_arena_read(a, mymem_offset(8), 0) !=
           NULL); /* empty range at the end */
    assert(mymem_arena_read(a, mymem_offset(6), 3) ==
           NULL); /* runs past used bytes */
    assert(mymem_arena_read(a, mymem_offset(0), 9) == NULL);
    /* offset + size wraps around in uint32_t: must still be rejected. */
    assert(mymem_arena_read(a, mymem_offset(0xFFFFFFFFu), 2) == NULL);

    /* The arena never grows or moves: same memory, same capacity, through
     * writes, a failed write and a clear. */
    uchar* data = mymem_arena_get_data(a);
    assert(mymem_arena_get_capacity(a) == 8);
    assert(!mymem_arena_write(a, "x", 1)); /* full */
    mymem_arena_clear(a);
    assert(mymem_arena_get_data(a) == data);
    assert(mymem_arena_get_capacity(a) == 8);
    assert(mymem_arena_get_used(a) == 0);
    expect_unused(data);

    /* Writes open up exactly the bytes they use. */
    assert(mymem_arena_write(a, "xyz", 3));
    assert(memcmp(mymem_arena_get_data(a), "xyz", 3) == 0);
    expect_unused(mymem_arena_get_data(a) + 3);

    mymem_arena_destroy(a);
    return 0;
}

/* Files are written to the current directory (the build folder under
 * CTest) and removed again. */
#define ARENA_FILE "mymem_test_arena.bin"
#define OTHER_FILE "mymem_test_other.bin"

/* MYMEM_ARENA_MAGIC from the private header: "MYAR" as a little-endian
 * uint32_t. */
#define ARENA_MAGIC 0x5241594Du

static void write_file(const char* name, const void* bytes, size_t n) {

    FILE* f = fopen(name, "wb");
    assert(f != NULL);
    assert(fwrite(bytes, 1, n, f) == n);
    assert(fclose(f) == 0);
}

/* Read up to `max` bytes of a file; returns how many were read. */
static size_t read_file(const char* name, uchar* out, size_t max) {

    FILE* f = fopen(name, "rb");
    assert(f != NULL);
    size_t n = fread(out, 1, max, f); //-V575
    assert(fclose(f) == 0);
    return n;
}

/* A format-2 file header, built byte by byte in little-endian order so the
 * tests do not depend on this machine's byte order. */
static void make_header(uchar out[16], uint32_t magic, uint32_t version,
                        uint64_t length) {

    int i = 0;
    for (i = 0; i < 4; ++i) {
        out[i] = (uchar)(magic >> (8 * i));
        out[4 + i] = (uchar)(version >> (8 * i));
    }
    for (i = 0; i < 8; ++i) {
        out[8 + i] = (uchar)(length >> (8 * i));
    }
}

int mymem_save_load_test_main(void) {

    MyArena* a = mymem_arena_create(64);
    MyArena* b = mymem_arena_create(16);
    MyArena* c = mymem_arena_create(1000);
    int r = 0;
    char big[1000];
    uchar file[64];
    uchar expected[16];
    assert(a != NULL && b != NULL && c != NULL);

    /* Round trip: contents and used size come back exactly. */
    assert(mymem_arena_write(a, "hello", 5));
    r = mymem_arena_save(a, ARENA_FILE);
    assert(r);

    /* The bytes on disk are the documented little-endian layout, whatever
     * this machine's byte order: magic, version 2, length 5, then data. */
    make_header(expected, ARENA_MAGIC, 2, 5);
    assert(memcmp(expected, "MYAR", 4) == 0); /* LE magic */
    assert(read_file(ARENA_FILE, file, sizeof(file)) == 16 + 5);
    assert(memcmp(file, expected, 16) == 0);
    assert(memcmp(file + 16, "hello", 5) == 0);

    assert(mymem_arena_write(b, "old", 3));
    r = mymem_arena_load(b, ARENA_FILE);
    assert(r);
    assert(mymem_arena_get_used(b) == 5);
    assert(memcmp(mymem_arena_get_data(b), "hello", 5) == 0);

    /* An empty arena round-trips too. */
    mymem_arena_clear(a);
    assert(mymem_arena_save(a, ARENA_FILE));
    assert(mymem_arena_load(b, ARENA_FILE));
    assert(mymem_arena_get_used(b) == 0);

    /* A file bigger than the arena fails, and the arena is untouched: same
     * contents, same capacity (it never grows). */
    memset(big, 'x', sizeof(big));
    assert(mymem_arena_write(c, big, sizeof(big)));
    assert(mymem_arena_save(c, ARENA_FILE));
    assert(mymem_arena_write(b, "keep", 4));
    r = mymem_arena_load(b, ARENA_FILE);
    assert(!r && strstr(mymem_last_error(), "does not fit") != NULL);
    assert(mymem_arena_get_capacity(b) == 16);
    assert(mymem_arena_get_used(b) == 4);
    assert(memcmp(mymem_arena_get_data(b), "keep", 4) == 0);

    /* The same file loads into an arena big enough for it. */
    mymem_arena_clear(c);
    assert(mymem_arena_load(c, ARENA_FILE));
    assert(mymem_arena_get_used(c) == sizeof(big));
    assert(memcmp(mymem_arena_get_data(c), big, sizeof(big)) == 0);

    /* Missing file: the message includes the system's reason. */
    r = mymem_arena_load(b, "no/such/dir/" ARENA_FILE);
    assert(!r);
    assert(strstr(mymem_last_error(), "Failed to open") != NULL);
    assert(strstr(mymem_last_error(), ": ") != NULL);
    assert(mymem_arena_get_used(b) == 4); /* untouched */

    /* Too short to hold a header. */
    write_file(OTHER_FILE, "ab", 2);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r && strstr(mymem_last_error(), "too short") != NULL);

    /* Not an arena file. */
    write_file(OTHER_FILE, "this is not an arena", 20);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r && strstr(mymem_last_error(), "not an arena file") != NULL);

    /* Right magic, wrong version. */
    make_header(file, ARENA_MAGIC, 999, 0);
    write_file(OTHER_FILE, file, 16);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r && strstr(mymem_last_error(), "version 999") != NULL);

    /* Header says 10 bytes, only 4 follow. */
    make_header(file, ARENA_MAGIC, 2, 10);
    memcpy(file + 16, "abcd", 4);
    write_file(OTHER_FILE, file, 16 + 4);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r && strstr(mymem_last_error(), "cut short") != NULL);
    assert(mymem_arena_get_used(b) == 0); /* emptied, not half-loaded */
    expect_discarded(mymem_arena_get_data(b), 10); /* the partial read too */

    /* Header says 2 bytes, 4 follow. */
    make_header(file, ARENA_MAGIC, 2, 2);
    write_file(OTHER_FILE, file, 16 + 4);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r && strstr(mymem_last_error(), "more data than") != NULL);

    /* A length that is valid in the format but too big for an arena. */
    make_header(file, ARENA_MAGIC, 2, (uint64_t)1 << 40);
    write_file(OTHER_FILE, file, 16);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r &&
           strstr(mymem_last_error(),
                  "uint32 max is the maximum size: 4294967295 bytes") != NULL);

    /* Saving somewhere that cannot be written. */
    r = mymem_arena_save(a, "no/such/dir/" ARENA_FILE);
    assert(!r && strstr(mymem_last_error(), "for writing") != NULL);

    remove(ARENA_FILE);
    remove(OTHER_FILE);
    mymem_arena_destroy(a);
    mymem_arena_destroy(b);
    mymem_arena_destroy(c);
    return 0;
}

/* Own file names: ctest -j runs tests in parallel, in the same folder. */
#define APPEND_ARENA_FILE "mymem_test_append_arena.bin"
#define APPEND_OTHER_FILE "mymem_test_append_other.bin"

int mymem_append_test_main(void) {

    static uchar big[100000];
    uchar file[64];
    MyArena* a = mymem_arena_create(64);
    MyArena* src = mymem_arena_create(16);
    int r = 0;
    MyOffset offset = mymem_offset(12345);
    assert(a != NULL && src != NULL);

    assert(mymem_arena_write(a, "abc", 3));
    assert(mymem_arena_write(src, "hello", 5));
    assert(mymem_arena_save(src, APPEND_ARENA_FILE));

    /* An arena file goes after the existing data; old offsets still work. */
    r = mymem_arena_append_file(a, APPEND_ARENA_FILE, &offset);
    assert(r);
    assert(offset.v == 3);
    assert(mymem_arena_get_used(a) == 8);
    assert(memcmp(mymem_arena_read(a, mymem_offset(0), 8), "abchello", 8) == 0);

    /* Again; offset may be NULL. */
    assert(mymem_arena_append_file(a, APPEND_ARENA_FILE, NULL));
    assert(mymem_arena_get_used(a) == 13);
    assert(memcmp(mymem_arena_read(a, mymem_offset(0), 13),
                  "abchellohello",
                  13) == 0);

    /* A bad arena file leaves the contents alone (load would empty it). */
    make_header(file, ARENA_MAGIC, 2, 10);
    memcpy(file + 16, "abcd", 4);
    write_file(APPEND_OTHER_FILE, file, 16 + 4);
    offset = mymem_offset(12345);
    r = mymem_arena_append_file(a, APPEND_OTHER_FILE, &offset);
    assert(!r && strstr(mymem_last_error(), "cut short") != NULL);
    assert(offset.v == 12345); /* not written on failure */
    assert(mymem_arena_get_used(a) == 13);
    expect_discarded(mymem_arena_get_data(a) + 13, 10); /* partial read */
    assert(memcmp(mymem_arena_read(a, mymem_offset(0), 13),
                  "abchellohello",
                  13) == 0);

    write_file(APPEND_OTHER_FILE, "not an arena file", 17);
    r = mymem_arena_append_file(a, APPEND_OTHER_FILE, NULL);
    assert(!r && strstr(mymem_last_error(), "not an arena file") != NULL);
    assert(mymem_arena_get_used(a) == 13);

    /* Raw append takes any file's bytes, header and all. */
    r = mymem_arena_append_raw_file(a, APPEND_OTHER_FILE, &offset);
    assert(r);
    assert(offset.v == 13);
    assert(mymem_arena_get_used(a) == 13 + 17);
    assert(memcmp(mymem_arena_read(a, mymem_offset(13), 17),
                  "not an arena file",
                  17) == 0);

    /* An empty file appends nothing. */
    write_file(APPEND_OTHER_FILE, "", 0);
    assert(mymem_arena_append_raw_file(a, APPEND_OTHER_FILE, &offset));
    assert(offset.v == 30);
    assert(mymem_arena_get_used(a) == 30);

    /* A file that exactly fills the free space does not grow the arena. */
    mymem_arena_destroy(a);
    a = mymem_arena_create(8);
    assert(a != NULL);
    assert(mymem_arena_write(a, "1234", 4));
    write_file(APPEND_OTHER_FILE, "5678", 4);
    assert(mymem_arena_append_raw_file(a, APPEND_OTHER_FILE, &offset));
    assert(offset.v == 4);
    assert(mymem_arena_get_capacity(a) == 8);
    assert(memcmp(mymem_arena_read(a, mymem_offset(0), 8), "12345678", 8) == 0);

    /* The arena is now full. Neither kind of append grows it: both fail
     * and leave it exactly as it was. */
    for (size_t i = 0; i < sizeof(big); ++i) {
        big[i] = (uchar)(i * 7);
    }
    write_file(APPEND_OTHER_FILE, big, sizeof(big));
    r = mymem_arena_append_raw_file(a, APPEND_OTHER_FILE, &offset);
    assert(!r && strstr(mymem_last_error(), "does not fit") != NULL);
    r = mymem_arena_append_file(a, APPEND_ARENA_FILE, &offset);
    assert(!r && strstr(mymem_last_error(), "does not fit") != NULL);
    assert(mymem_arena_get_capacity(a) == 8);
    assert(mymem_arena_get_used(a) == 8);
    assert(memcmp(mymem_arena_read(a, mymem_offset(0), 8), "12345678", 8) == 0);

    /* A large raw file fits an arena made big enough for it. */
    mymem_arena_destroy(a);
    a = mymem_arena_create(8 + sizeof(big));
    assert(a != NULL);
    assert(mymem_arena_write(a, "12345678", 8));
    assert(mymem_arena_append_raw_file(a, APPEND_OTHER_FILE, &offset));
    assert(offset.v == 8);
    assert(mymem_arena_get_used(a) == 8 + sizeof(big));
    assert(memcmp(mymem_arena_read(a, mymem_offset(8), sizeof(big)),
                  big,
                  sizeof(big)) == 0);

    /* Missing file: arena unchanged. */
    r = mymem_arena_append_raw_file(a, "no/such/dir/x.bin", &offset);
    assert(!r && strstr(mymem_last_error(), "Failed to open") != NULL);
    assert(mymem_arena_get_used(a) == 8 + sizeof(big));

    /* The raw whole-file pair: write_file writes used bytes with no header,
     * read_file reads them back, so a binary file survives a round trip. */
    mymem_arena_clear(a);
    for (size_t i = 0; i < sizeof(big); ++i) {
        big[i] = (uchar)(i * 31 + 7); /* 0x00..0xFF, mixed */
    }
    assert(mymem_arena_write(a, big, sizeof(big)));
    assert(mymem_arena_write_file(a, APPEND_OTHER_FILE));
    MyArena* back = mymem_arena_create(sizeof(big));
    assert(back != NULL);
    MyOffset at = mymem_offset_none();
    assert(mymem_arena_read_file(back, APPEND_OTHER_FILE, &at));
    assert(at.v == 0);
    assert(mymem_arena_get_used(back) == sizeof(big));
    assert(memcmp(mymem_arena_read(back, mymem_offset(0), sizeof(big)),
                  big,
                  sizeof(big)) == 0);
    mymem_arena_destroy(back);

    /* read_file into an arena too small fails and changes nothing. */
    MyArena* tiny = mymem_arena_create(8);
    assert(tiny != NULL);
    assert(!mymem_arena_read_file(tiny, APPEND_OTHER_FILE, &at));
    assert(mymem_arena_get_used(tiny) == 0);
    mymem_arena_destroy(tiny);

    /* write_file to a bad path reports the failure. */
    r = mymem_arena_write_file(a, "no/such/dir/out.bin");
    assert(!r && strstr(mymem_last_error(), "Failed to open") != NULL);

    remove(APPEND_ARENA_FILE);
    remove(APPEND_OTHER_FILE);
    mymem_arena_destroy(a);
    mymem_arena_destroy(src);
    return 0;
}

/* Memory push has just handed out: 0xCD in debug builds of the library. */
static void expect_fresh(const void* p, size_t n) {

#ifdef MYMEM_TEST_EXPECT_FILL
    const uchar* b = (const uchar*)p;
    for (size_t i = 0; i < n; ++i) {
        assert(b[i] == 0xCD);
    }
#else
    (void)p;
    (void)n;
#endif
}

#define PUSH_FILE "mymem_test_push_arena.bin"

int mymem_push_test_main(void) {

    typedef int Vec4[4];
    int scores[5] = {10, 20, 30, 40, 50};
    MyArena* a = mymem_arena_create(256);
    MyArena* b = mymem_arena_create(256);
    MyArena* big = mymem_arena_create(3 * 4096);
    assert(a != NULL && b != NULL && big != NULL);

    /* After 3 bytes, a double array is pushed at the next multiple of its
     * alignment; the 5 bytes skipped are zeroed and count as used. */
    assert(mymem_arena_write(a, "abc", 3));
    double* xs = MYMEM_PUSH_ARRAY(a, double, 4);
    assert(xs != NULL);
    assert((uintptr_t)xs % MYMEM_ALIGNOF(double) == 0);
    assert((uchar*)xs == mymem_arena_get_data(a) + 8);
    assert(mymem_arena_get_used(a) == 8 + 4 * sizeof(double));
    assert(memcmp(mymem_arena_read(a, mymem_offset(3), 5), "\0\0\0\0\0", 5) ==
           0);
    expect_fresh(xs, 4 * sizeof(double)); /* not yet written */
    int i = 0;
    for (i = 0; i < 4; ++i) {
        xs[i] = i * 1.5;
    }
    expect_unused(mymem_arena_get_data(a) + mymem_arena_get_used(a));

    /* Zeroed and copied variants. */
    int* zeros = MYMEM_PUSH_ARRAY_ZERO(a, int, 10);
    assert(zeros != NULL);
    for (i = 0; i < 10; ++i) {
        assert(zeros[i] == 0);
    }
    int* copy = MYMEM_PUSH_COPY(a, int, scores, MYMEM_COUNTOF(scores));
    assert(copy != NULL && copy != scores);
    assert((uintptr_t)copy % MYMEM_ALIGNOF(int) == 0);
    assert(memcmp(copy, scores, sizeof(scores)) == 0);

    /* An array type works through a typedef. */
    Vec4* rows = MYMEM_PUSH_ARRAY(a, Vec4, 3);
    assert(rows != NULL);
    rows[2][3] = 7;
    assert(rows[2][3] == 7); //-V547

    /* Earlier pointers are still good: the arena never moves. */
    assert(xs[3] == 4.5); //-V550

    /* Too big, or size * count overflowing: NULL, nothing changes. */
    uint32_t used = mymem_arena_get_used(a);
    assert(MYMEM_PUSH_ARRAY(a, double, 1000) == NULL);
    assert(mymem_arena_push(a, 0x10000, mymem_count(0x10000), mymem_align(1)) ==
           NULL);
    /* A negative count, or one too big for a uint32_t, is refused, not cut
     * short: (uint32_t)0x100000002 would have been 2. */
    assert(MYMEM_PUSH_ARRAY(a, char, -1) == NULL);
#if SIZE_MAX > 0xFFFFFFFFu
    assert(MYMEM_PUSH_ARRAY(a, char, (size_t)0xFFFFFFFFu + 3) == NULL);
#endif
    assert(mymem_arena_get_used(a) == used);

    /* Saving includes the zeroed padding (ASan must not see it as unused),
     * and loading gives the same bytes back. */
    assert(mymem_arena_save(a, PUSH_FILE));
    assert(mymem_arena_load(b, PUSH_FILE));
    assert(mymem_arena_get_used(b) == used);
    assert(memcmp(mymem_arena_get_data(b), mymem_arena_get_data(a), used) == 0);
    remove(PUSH_FILE);

    /* Clear discards pushed memory like any other. */
    uchar* p = (uchar*)xs;
    mymem_arena_clear(a);
    expect_discarded(p, 4 * sizeof(double));

    /* Large alignments are honoured by address, not just by offset. */
    assert(mymem_arena_write(big, "x", 1));
    p = (uchar*)mymem_arena_push(big, 16, mymem_count(1), mymem_align(4096));
    assert(p != NULL);
    assert((uintptr_t)p % 4096 == 0);
    assert(mymem_arena_push(big, 1, mymem_count(4096 * 3), mymem_align(1)) ==
           NULL); /* no room left */

    mymem_arena_destroy(a);
    mymem_arena_destroy(b);
    mymem_arena_destroy(big);
    return 0;
}

/* Typed values out of arena bytes, the PUN way: copied, never cast. */
int mymem_get_test_main(void) {

    struct Pair {
        int a;
        double b;
    };
    struct Pair in = {7, 2.5};
    struct Pair out = {0, 0.0};
    double d = 1.25;
    double d_out = 0.0;
    char name[3];
    MyArena* a = mymem_arena_create(64);
    int r = 0;
    assert(a != NULL);

    /* Bytes put in with write, at offsets no double or struct could be
     * aligned to (3 and 3 + sizeof(double)). */
    assert(mymem_arena_write(a, "abc", 3));
    assert(mymem_arena_write(a, &d, sizeof(d)));
    assert(mymem_arena_write(a, &in, sizeof(in)));

    assert(MYMEM_GET(a, mymem_offset(3), d_out));
    assert(d_out == 1.25); //-V550
    assert(MYMEM_GET(
        a, mymem_offset((uint32_t)(3 + (uint32_t)sizeof(double))), out));
    assert(out.a == 7 && out.b == 2.5);          //-V550
    assert(MYMEM_GET(a, mymem_offset(0), name)); /* an array: all 3 bytes */
    assert(memcmp(name, "abc", 3) == 0);

    /* Past the used bytes: fails and leaves the variable alone. */
    d_out = -1.0;
    r = MYMEM_GET(
        a, mymem_offset((uint32_t)(mymem_arena_get_used(a) - 4)), d_out);
    assert(!r);
    assert(strstr(mymem_last_error(), "only") != NULL);
    assert(d_out == -1.0); //-V550
    assert(
        !MYMEM_GET(a, mymem_offset(0xFFFFFFFFu), d_out)); /* no wrap-around */
    assert(d_out == -1.0);                                //-V550

    mymem_arena_destroy(a);
    return 0;
}

/* Pop, pop_to and temp scopes: bulk rollback. */
int mymem_pop_test_main(void) {

    MyArena* a = mymem_arena_create(4096);
    MyArenaTemp outer;
    MyArenaTemp inner;
    assert(a != NULL);
    uchar* base = mymem_arena_get_data(a);

    int* keep = MYMEM_PUSH_ARRAY(a, int, 4);
    assert(keep != NULL);
    keep[0] = 42;

    /* pop_to a mark drops exactly what came after it, padding included. */
    const MyMark point = mymem_arena_mark(a);
    const uint32_t mark = point.v;
    assert(mymem_arena_write(a, "x", 1));
    int* tmp = MYMEM_PUSH_ARRAY(a, int, 100);
    assert(tmp != NULL);
    mymem_arena_pop_to(a, point);
    assert(mymem_arena_get_used(a) == mark);
    expect_discarded(base + mark, 1 + 3 + 100 * sizeof(int));
    expect_unused(base + mark);
    assert(keep[0] == 42); /* earlier data untouched */ //-V547

    /* pop drops a byte count from the end. */
    assert(mymem_arena_write(a, "abcdef", 6));
    mymem_arena_pop(a, 4);
    assert(mymem_arena_get_used(a) == mark + 2);
    assert(memcmp(mymem_arena_read(a, mymem_offset(mark), 2), "ab", 2) == 0);
    expect_discarded(base + mark + 2, 4);
    mymem_arena_pop(a, 0); /* nothing */
    assert(mymem_arena_get_used(a) == mark + 2);

    /* Temp scopes nest and roll back in reverse order. */
    outer = mymem_arena_temp_begin(a);
    assert(mymem_arena_push_str(a, "outer") != NULL);
    inner = mymem_arena_temp_begin(a);
    assert(mymem_arena_push_str(a, "inner") != NULL);
    mymem_arena_temp_end(inner);
    assert(mymem_arena_get_used(a) == outer.mark + 6);
    assert(strcmp((char*)base + outer.mark, "outer") == 0);
    mymem_arena_temp_end(outer);
    assert(mymem_arena_get_used(a) == mark + 2);

    /* Committed memory is kept for reuse. */
    assert(mymem_arena_get_committed(a) == 4096);
    mymem_arena_pop_to(a, mymem_mark(0));
    assert(mymem_arena_get_used(a) == 0);
    assert(mymem_arena_get_committed(a) == 4096);

    mymem_arena_destroy(a);
    return 0;
}

/* Address space is reserved at create; memory is committed as used. */
int mymem_commit_test_main(void) {

    const uint32_t step = 64u * 1024u;
    const uint32_t big = 1024u * 1024u * 1024u; /* 1 GiB: reserved, not used */
    MyArena* a = mymem_arena_create(big);
    MyArena* small = mymem_arena_create(1000);
    assert(a != NULL && small != NULL);

    assert(mymem_arena_get_capacity(a) == big);
    assert(mymem_arena_get_committed(a) == 0);

    /* The first byte commits one step; filling it exactly commits no more. */
    assert(mymem_arena_write(a, "x", 1));
    assert(mymem_arena_get_committed(a) == step);
    uchar* p = MYMEM_PUSH_ARRAY(a, uchar, step - 1);
    assert(p != NULL);
    memset(p, 1, step - 1);
    assert(mymem_arena_get_committed(a) == step);

    /* One more byte: the next step. A big push: whole steps, rounded up. */
    assert(mymem_arena_write(a, "y", 1));
    assert(mymem_arena_get_committed(a) == 2 * step);
    p = MYMEM_PUSH_ARRAY(a, uchar, 8 * step + 5);
    assert(p != NULL);
    p[8 * step + 4] = 7; /* the last byte is really usable */
    /* used = 1 + (step - 1) + 1 + (8 * step + 5) = 9 steps + 6 bytes. */
    assert(mymem_arena_get_committed(a) == 10 * step);
    expect_unused(mymem_arena_get_data(a) + mymem_arena_get_used(a));

    /* Clear keeps it; pushes reuse it without committing more. */
    mymem_arena_clear(a);
    assert(mymem_arena_get_committed(a) == 10 * step);
    assert(MYMEM_PUSH_ARRAY(a, uchar, 10 * step) != NULL);
    assert(mymem_arena_get_committed(a) == 10 * step);

    /* The last commit stops at the capacity, not a whole step past it. */
    assert(mymem_arena_write(small, "z", 1));
    assert(mymem_arena_get_committed(small) == 1000);

    mymem_arena_destroy(a);
    mymem_arena_destroy(small);
    return 0;
}

/* String pushes. */
int mymem_string_test_main(void) {

    MyArena* a = mymem_arena_create(64);
    assert(a != NULL);

    char* s = mymem_arena_push_str(a, "hello");
    assert(s != NULL && strcmp(s, "hello") == 0);
    assert(mymem_arena_get_used(a) == 6);

    s = mymem_arena_push_str(a, "");
    assert(s != NULL && s[0] == '\0');

    s = mymem_arena_push_strn(a, "abcdef", 3); /* cut at n */
    assert(s != NULL && strcmp(s, "abc") == 0);
    s = mymem_arena_push_strn(a, "ab", 10); /* stops at the NUL */
    assert(s != NULL && strcmp(s, "ab") == 0);

    s = mymem_arena_push_fmt(a, "%s-%03d", "item", 7);
    assert(s != NULL && strcmp(s, "item-007") == 0);

    /* Does not fit (23 of 64 bytes used, 41 free): NULL, nothing used. */
    uint32_t used = mymem_arena_get_used(a);
    assert(used == 23);
    assert(mymem_arena_push_fmt(a, "%060d", 1) == NULL);
    assert(mymem_arena_push_str(
               a, "this string, at fifty-four bytes, is too long for it") ==
           NULL);
    assert(mymem_arena_get_used(a) == used);

    mymem_arena_destroy(a);
    return 0;
}

/* Per-thread scratch arenas. */
int mymem_scratch_test_main(void) {

    MyArenaTemp s1;
    MyArenaTemp s2;
    MyArenaTemp s3;
    MyArena* both[2];
    MyArena* out = mymem_arena_create(256);
    assert(out != NULL);

    /* No conflicts: the first scratch arena, rolled back at end. */
    s1 = mymem_scratch_begin(NULL, 0);
    assert(s1.arena != NULL);
    int* tmp = MYMEM_PUSH_ARRAY(s1.arena, int, 1000);
    assert(tmp != NULL);
    assert(mymem_arena_get_used(s1.arena) >= 1000 * sizeof(int));
    mymem_scratch_end(s1);
    assert(mymem_arena_get_used(s1.arena) == s1.mark);

    /* The same arena comes back next time. */
    s2 = mymem_scratch_begin(NULL, 0);
    assert(s2.arena == s1.arena);
    mymem_scratch_end(s2);

    /* A scratch arena in use is a conflict: the other one is returned. */
    s1 = mymem_scratch_begin(NULL, 0);
    s2 = mymem_scratch_begin(&s1.arena, 1);
    assert(s2.arena != NULL && s2.arena != s1.arena);
    both[0] = s1.arena;
    both[1] = s2.arena;
    s3 = mymem_scratch_begin(both, 2); /* no third one */
    assert(s3.arena == NULL);
    mymem_scratch_end(s3); /* harmless */
    mymem_scratch_end(s2);
    mymem_scratch_end(s1);

    /* The usual pattern: result in `out`, temporaries in scratch. */
    s1 = mymem_scratch_begin(&out, 1);
    assert(s1.arena != out);
    assert(mymem_arena_push_fmt(s1.arena, "temp %d", 1) != NULL);
    char* result = mymem_arena_push_str(out, "kept");
    mymem_scratch_end(s1);
    assert(strcmp(result, "kept") == 0);

    /* Release frees them; the next begin creates fresh ones. */
    mymem_scratch_release();
    s1 = mymem_scratch_begin(NULL, 0);
    assert(s1.arena != NULL && mymem_arena_get_used(s1.arena) == 0);
    mymem_scratch_end(s1);
    mymem_scratch_release();

    mymem_arena_destroy(out);
    return 0;
}
