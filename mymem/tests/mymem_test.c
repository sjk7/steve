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

    /* Renew with keep_existing keeps the data, growing or shrinking. */
    assert(mymem_arena_renew(a, 4096, true).success);
    assert(mymem_arena_get_capacity(a) == 4096);
    assert(mymem_arena_get_used(a) == 8);
    assert(memcmp(mymem_arena_get_data(a), "abcdefgh", 8) == 0);
    assert(mymem_arena_renew(a, 3, true).success);
    assert(mymem_arena_get_used(a) == 3);
    assert(memcmp(mymem_arena_get_data(a), "abc", 3) == 0);
    assert(!mymem_arena_renew(a, 0, true).success);
    assert(mymem_arena_get_capacity(a) == 3); /* unchanged on failure */
    assert(mymem_arena_get_used(a) == 3);

    /* Without keep_existing the arena comes back empty (and zeroed). */
    assert(mymem_arena_renew(a, 16, false).success);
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

static void write_file(const char* name, const void* bytes, size_t n) {
    FILE* f = fopen(name, "wb");
    assert(f != NULL);
    assert(fwrite(bytes, 1, n, f) == n);
    assert(fclose(f) == 0);
}

int mymem_save_load_test_main(void) {
    MyArena* a = mymem_arena_create(64);
    MyArena* b = mymem_arena_create(16);
    MyResult r;
    char big[1000];
    assert(a != NULL && b != NULL);

    /* Round trip: contents and used size come back exactly. */
    assert(mymem_arena_write(a, "hello", 5).success);
    r = mymem_arena_save(a, ARENA_FILE);
    assert(r.success && r.message[0] == '\0');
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
    assert(mymem_arena_renew(a, sizeof(big), false).success);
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
    {
        u32 header[2];
        header[0] = 0xDEADBEEF;
        header[1] = 999;
        write_file(OTHER_FILE, header, sizeof(header));
        r = mymem_arena_load(b, OTHER_FILE);
        assert(!r.success && strstr(r.message, "version 999") != NULL);
    }

    /* Saving somewhere that cannot be written. */
    r = mymem_arena_save(a, "no/such/dir/" ARENA_FILE);
    assert(!r.success && strstr(r.message, "for writing") != NULL);

    remove(ARENA_FILE);
    remove(OTHER_FILE);
    mymem_arena_destroy(a);
    mymem_arena_destroy(b);
    return 0;
}
