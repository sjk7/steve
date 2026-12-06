// mymem_test.c - Tests for mymem library
#include "mymem.h"

#include <stdio.h>
#include <string.h>

int mymem_test_main(void) {
    MyArena* a = mymem_arena_create(1024);
    assert(a != NULL);
    assert(mymem_arena_get_capacity(a) == 1024);
    assert(mymem_arena_get_used(a) == 0);
    assert(mymem_arena_get_data(a) != NULL);

    /* Fresh OS memory is zeroed, and it is writable. */
    assert(mymem_arena_get_data(a)[0] == 0);
    assert(mymem_arena_get_data(a)[1023] == 0);
    mymem_arena_get_data(a)[0] = 0xAB;
    mymem_arena_get_data(a)[1023] = 0xCD;
    assert(mymem_arena_get_data(a)[0] == 0xAB);

    mymem_arena_clear(a);
    assert(mymem_arena_get_used(a) == 0);
    assert(mymem_arena_get_capacity(a) == 1024);

    mymem_arena_destroy(a);
    mymem_arena_destroy(NULL); /* allowed, does nothing */
    return 0;
}

int mymem_write_read_test_main(void) {
    MyArena* a = mymem_arena_create(8);
    MyResult r;
    assert(a != NULL);

    r = mymem_arena_write(a, "abcde", 5);
    assert(r.success && r.message[0] == '\0');
    assert(mymem_arena_get_used(a) == 5);

    /* Too big for the 3 bytes left: fails and writes nothing. */
    r = mymem_arena_write(a, "wxyz", 4);
    assert(!r.success && strstr(r.message, "full") != NULL);
    assert(mymem_arena_get_used(a) == 5);

    /* Exactly filling the arena is fine; so is writing nothing. */
    assert(mymem_arena_write(a, "fgh", 3).success);
    assert(mymem_arena_write(a, NULL, 0).success);
    assert(mymem_arena_get_used(a) == 8);

    assert(memcmp(mymem_arena_read(a, 0, 8), "abcdefgh", 8) == 0);
    assert(memcmp(mymem_arena_read(a, 5, 3), "fgh", 3) == 0);
    assert(mymem_arena_read(a, 8, 0) != NULL); /* empty range at the end */
    assert(mymem_arena_read(a, 6, 3) == NULL); /* runs past used bytes */
    assert(mymem_arena_read(a, 0, 9) == NULL);
    /* offset + size wraps around in u32: must still be rejected. */
    assert(mymem_arena_read(a, 0xFFFFFFFFu, 2) == NULL);

    /* Resize with keep_existing keeps the data, growing or shrinking. */
    assert(mymem_arena_resize(a, 4096, true).success);
    assert(mymem_arena_get_capacity(a) == 4096);
    assert(mymem_arena_get_used(a) == 8);
    assert(memcmp(mymem_arena_get_data(a), "abcdefgh", 8) == 0);
    assert(mymem_arena_resize(a, 3, true).success);
    assert(mymem_arena_get_used(a) == 3);
    assert(memcmp(mymem_arena_get_data(a), "abc", 3) == 0);
    assert(!mymem_arena_resize(a, 0, true).success);
    assert(mymem_arena_get_capacity(a) == 3); /* unchanged on failure */
    assert(mymem_arena_get_used(a) == 3);

    /* Without keep_existing the arena comes back empty (and zeroed). */
    assert(mymem_arena_resize(a, 16, false).success);
    assert(mymem_arena_get_capacity(a) == 16);
    assert(mymem_arena_get_used(a) == 0);
    assert(mymem_arena_get_data(a)[0] == 0);

    mymem_arena_destroy(a);
    return 0;
}

/* Files are written to the current directory (the build folder under
 * CTest) and removed again. */
#define ARENA_FILE "mymem_test_arena.bin"
#define OTHER_FILE "mymem_test_other.bin"

/* MYMEM_ARENA_MAGIC from the private header: "MYAR" as a little-endian u32. */
#define ARENA_MAGIC 0x5241594Du

static void write_file(const char* name, const void* bytes, size_t n) {
    FILE* f = fopen(name, "wb");
    assert(f != NULL);
    assert(fwrite(bytes, 1, n, f) == n);
    assert(fclose(f) == 0);
}

/* Read up to `max` bytes of a file; returns how many were read. */
static size_t read_file(const char* name, unsigned char* out, size_t max) {
    size_t n;
    FILE* f = fopen(name, "rb");
    assert(f != NULL);
    n = fread(out, 1, max, f);
    assert(fclose(f) == 0);
    return n;
}

/* A format-2 file header, built byte by byte in little-endian order so the
 * tests do not depend on this machine's byte order. */
static void make_header(unsigned char out[16], u32 magic, u32 version,
                        u64 length) {
    int i;
    for (i = 0; i < 4; ++i) {
        out[i] = (unsigned char)(magic >> (8 * i));
        out[4 + i] = (unsigned char)(version >> (8 * i));
    }
    for (i = 0; i < 8; ++i) {
        out[8 + i] = (unsigned char)(length >> (8 * i));
    }
}

int mymem_save_load_test_main(void) {
    MyArena* a = mymem_arena_create(64);
    MyArena* b = mymem_arena_create(16);
    MyResult r;
    char big[1000];
    unsigned char file[64];
    unsigned char expected[16];
    assert(a != NULL && b != NULL);

    /* Round trip: contents and used size come back exactly. */
    assert(mymem_arena_write(a, "hello", 5).success);
    r = mymem_arena_save(a, ARENA_FILE);
    assert(r.success && r.message[0] == '\0');

    /* The bytes on disk are the documented little-endian layout, whatever
     * this machine's byte order: magic, version 2, length 5, then data. */
    make_header(expected, ARENA_MAGIC, 2, 5);
    assert(memcmp(expected, "MYAR", 4) == 0); /* LE magic */
    assert(read_file(ARENA_FILE, file, sizeof(file)) == 16 + 5);
    assert(memcmp(file, expected, 16) == 0);
    assert(memcmp(file + 16, "hello", 5) == 0);

    assert(mymem_arena_write(b, "old", 3).success);
    r = mymem_arena_load(b, ARENA_FILE);
    assert(r.success);
    assert(mymem_arena_get_used(b) == 5);
    assert(memcmp(mymem_arena_get_data(b), "hello", 5) == 0);

    /* An empty arena round-trips too. */
    mymem_arena_clear(a);
    assert(mymem_arena_save(a, ARENA_FILE).success);
    assert(mymem_arena_load(b, ARENA_FILE).success);
    assert(mymem_arena_get_used(b) == 0);

    /* A file bigger than the arena grows it instead of being cut short. */
    memset(big, 'x', sizeof(big));
    assert(mymem_arena_resize(a, sizeof(big), false).success);
    assert(mymem_arena_write(a, big, sizeof(big)).success);
    assert(mymem_arena_save(a, ARENA_FILE).success);
    r = mymem_arena_load(b, ARENA_FILE);
    assert(r.success);
    assert(mymem_arena_get_used(b) == sizeof(big));
    assert(mymem_arena_get_capacity(b) >= sizeof(big));
    assert(memcmp(mymem_arena_get_data(b), big, sizeof(big)) == 0);

    /* Missing file: the message includes the system's reason. */
    r = mymem_arena_load(b, "no/such/dir/" ARENA_FILE);
    assert(!r.success);
    assert(strstr(r.message, "Failed to open") != NULL);
    assert(strstr(r.message, ": ") != NULL);
    assert(mymem_arena_get_used(b) == sizeof(big)); /* untouched */

    /* Too short to hold a header. */
    write_file(OTHER_FILE, "ab", 2);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r.success && strstr(r.message, "too short") != NULL);

    /* Not an arena file. */
    write_file(OTHER_FILE, "this is not an arena", 20);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r.success && strstr(r.message, "not an arena file") != NULL);

    /* Right magic, wrong version. */
    make_header(file, ARENA_MAGIC, 999, 0);
    write_file(OTHER_FILE, file, 16);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r.success && strstr(r.message, "version 999") != NULL);

    /* Header says 10 bytes, only 4 follow. */
    make_header(file, ARENA_MAGIC, 2, 10);
    memcpy(file + 16, "abcd", 4);
    write_file(OTHER_FILE, file, 16 + 4);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r.success && strstr(r.message, "cut short") != NULL);
    assert(mymem_arena_get_used(b) == 0); /* emptied, not half-loaded */

    /* Header says 2 bytes, 4 follow. */
    make_header(file, ARENA_MAGIC, 2, 2);
    write_file(OTHER_FILE, file, 16 + 4);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r.success && strstr(r.message, "more data than") != NULL);

    /* A length that is valid in the format but too big for an arena. */
    make_header(file, ARENA_MAGIC, 2, (u64)1 << 40);
    write_file(OTHER_FILE, file, 16);
    r = mymem_arena_load(b, OTHER_FILE);
    assert(!r.success && strstr(r.message, "more data than an arena") != NULL);

    /* Saving somewhere that cannot be written. */
    r = mymem_arena_save(a, "no/such/dir/" ARENA_FILE);
    assert(!r.success && strstr(r.message, "for writing") != NULL);

    remove(ARENA_FILE);
    remove(OTHER_FILE);
    mymem_arena_destroy(a);
    mymem_arena_destroy(b);
    return 0;
}

int mymem_append_test_main(void) {
    static unsigned char big[100000];
    unsigned char file[64];
    MyArena* a = mymem_arena_create(8);
    MyArena* src = mymem_arena_create(16);
    MyResult r;
    u32 offset = 12345;
    size_t i;
    assert(a != NULL && src != NULL);

    assert(mymem_arena_write(a, "abc", 3).success);
    assert(mymem_arena_write(src, "hello", 5).success);
    assert(mymem_arena_save(src, ARENA_FILE).success);

    /* An arena file goes after the existing data; old offsets still work. */
    r = mymem_arena_append_file(a, ARENA_FILE, &offset);
    assert(r.success);
    assert(offset == 3);
    assert(mymem_arena_get_used(a) == 8);
    assert(memcmp(mymem_arena_read(a, 0, 8), "abchello", 8) == 0);

    /* Again, growing the arena this time; offset may be NULL. */
    assert(mymem_arena_append_file(a, ARENA_FILE, NULL).success);
    assert(mymem_arena_get_used(a) == 13);
    assert(memcmp(mymem_arena_read(a, 0, 13), "abchellohello", 13) == 0);

    /* A bad arena file leaves the contents alone (load would empty it). */
    make_header(file, ARENA_MAGIC, 2, 10);
    memcpy(file + 16, "abcd", 4);
    write_file(OTHER_FILE, file, 16 + 4);
    offset = 12345;
    r = mymem_arena_append_file(a, OTHER_FILE, &offset);
    assert(!r.success && strstr(r.message, "cut short") != NULL);
    assert(offset == 12345); /* not written on failure */
    assert(mymem_arena_get_used(a) == 13);
    assert(memcmp(mymem_arena_read(a, 0, 13), "abchellohello", 13) == 0);

    write_file(OTHER_FILE, "not an arena file", 17);
    r = mymem_arena_append_file(a, OTHER_FILE, NULL);
    assert(!r.success && strstr(r.message, "not an arena file") != NULL);
    assert(mymem_arena_get_used(a) == 13);

    /* Raw append takes any file's bytes, header and all. */
    r = mymem_arena_append_raw_file(a, OTHER_FILE, &offset);
    assert(r.success);
    assert(offset == 13);
    assert(mymem_arena_get_used(a) == 13 + 17);
    assert(memcmp(mymem_arena_read(a, 13, 17), "not an arena file", 17) == 0);

    /* An empty file appends nothing. */
    write_file(OTHER_FILE, "", 0);
    assert(mymem_arena_append_raw_file(a, OTHER_FILE, &offset).success);
    assert(offset == 30);
    assert(mymem_arena_get_used(a) == 30);

    /* A file that exactly fills the free space does not grow the arena. */
    mymem_arena_destroy(a);
    a = mymem_arena_create(8);
    assert(a != NULL);
    assert(mymem_arena_write(a, "1234", 4).success);
    write_file(OTHER_FILE, "5678", 4);
    assert(mymem_arena_append_raw_file(a, OTHER_FILE, &offset).success);
    assert(offset == 4);
    assert(mymem_arena_get_capacity(a) == 8);
    assert(memcmp(mymem_arena_read(a, 0, 8), "12345678", 8) == 0);

    /* A large file grows a small arena several times over. */
    for (i = 0; i < sizeof(big); ++i) {
        big[i] = (unsigned char)(i * 7);
    }
    write_file(OTHER_FILE, big, sizeof(big));
    assert(mymem_arena_append_raw_file(a, OTHER_FILE, &offset).success);
    assert(offset == 8);
    assert(mymem_arena_get_used(a) == 8 + sizeof(big));
    assert(mymem_arena_get_capacity(a) >= 8 + sizeof(big));
    assert(memcmp(mymem_arena_read(a, 0, 8), "12345678", 8) == 0);
    assert(memcmp(mymem_arena_read(a, 8, sizeof(big)), big, sizeof(big)) == 0);

    /* Missing file: arena unchanged. */
    r = mymem_arena_append_raw_file(a, "no/such/dir/x.bin", &offset);
    assert(!r.success && strstr(r.message, "Failed to open") != NULL);
    assert(mymem_arena_get_used(a) == 8 + sizeof(big));

    remove(ARENA_FILE);
    remove(OTHER_FILE);
    mymem_arena_destroy(a);
    mymem_arena_destroy(src);
    return 0;
}
