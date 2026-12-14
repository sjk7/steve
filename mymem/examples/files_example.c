/* files_example.c - Moving bytes between arenas and files.
 *
 * Two kinds of file:
 *
 *   framed: mymem_arena_save writes a small header (what the file is, and
 *     how long) and then the arena's used bytes. mymem_arena_load and
 *     mymem_arena_append_file read it back, checking the header, so a file
 *     that is not one of these, or is cut short, is refused with a message.
 *     (save_load_example.c shows save and load with structs.)
 *
 *   raw: mymem_arena_write_file writes the used bytes with nothing added,
 *     and mymem_arena_read_file / mymem_arena_append_raw_file read any file
 *     at all: text, images, another program's output.
 *
 * Reading never replaces what is already in the arena except load, which
 * replaces everything. read_file and the appends add the file's bytes on
 * top and say at which offset they start.
 *
 * This program checks each claim it prints, so it fails (as a test) if one
 * ever stops being true. It writes its files in the current directory and
 * removes them at the end.
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

#define RAW_FILE "files_example_raw.txt"
#define FRAMED_FILE "files_example_framed.bin"

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

/* --- 1. Building bytes with write, reading them with read -----------------
 *
 * write appends bytes as they are. read returns a pointer to used bytes at
 * an offset, or NULL if the range is not all used bytes. */
static void write_and_read(MyArena* arena) {

    mymem_arena_clear(arena);
    const char* lines[] = {"first line\n", "second line\n", "third line\n"};
    for (int i = 0; i < 3; ++i) {
        mymem_arena_write(arena, lines[i], strlen(lines[i]));
    }
    const uchar* second = mymem_arena_read(arena, mymem_offset(11), 12);
    const uchar* past = mymem_arena_read(arena, mymem_offset(30), 10);

    printf("    3 lines written: %u bytes; read(11, 12) = \"%.11s\\n\"\n",
           mymem_arena_get_used(arena),
           (const char*)second);
    printf("    read(30, 10) past the end: %s (%s)\n",
           past == NULL ? "NULL" : "?",
           mymem_last_error());
    check(second != NULL && memcmp(second, "second line\n", 12) == 0,
          "read finds bytes by offset");
    check(past == NULL, "read refuses bytes that are not used");
}

/* --- 2. Raw out, raw in ---------------------------------------------------
 *
 * write_file writes exactly the used bytes, so any program can read the
 * file. read_file brings a whole file in at the arena's top. */
static void raw_round_trip(MyArena* arena) {

    const uint32_t size = mymem_arena_get_used(arena);
    const int wrote = mymem_arena_write_file(arena, RAW_FILE);

    MyArena* other = mymem_arena_create(64u * MYMEM_KIB);
    if (other == NULL) {
        check(0, "create a second arena");
        return;
    }
    mymem_arena_write(other, "HEADER:", 7); /* something already there */
    MyOffset at = mymem_offset_none();
    const int read = mymem_arena_read_file(other, RAW_FILE, &at);
    const uchar* bytes = (const uchar*)mymem_arena_at(other, at);

    printf("    wrote %u raw bytes; read them back at offset %u of another "
           "arena\n",
           size,
           at.v);
    check(wrote == 1 && read == 1, "write_file and read_file succeed");
    check(at.v == 7, "read_file adds after what is already there");
    check(bytes != NULL &&
              memcmp(bytes, mymem_arena_get_data(arena), size) == 0,
          "the bytes are the same");
    mymem_arena_destroy(other);
}

/* --- 3. Appending several files into one arena ----------------------------
 *
 * The append functions keep what is there and report where each file's
 * bytes start: keep those offsets to find each part again. */
static void append_several(MyArena* arena) {

    /* A framed file of a few bytes, to go with the raw one from section 2. */
    MyArena* part = mymem_arena_create(4096);
    if (part == NULL) {
        check(0, "create a small arena");
        return;
    }
    mymem_arena_write(part, "framed-part", 11);
    const int saved = mymem_arena_save(part, FRAMED_FILE);
    mymem_arena_destroy(part);

    mymem_arena_clear(arena);
    MyOffset raw_at = mymem_offset_none();
    MyOffset framed_at = mymem_offset_none(); //-V656
    const int a = mymem_arena_append_raw_file(arena, RAW_FILE, &raw_at);
    const int b = mymem_arena_append_file(arena, FRAMED_FILE, &framed_at);
    const uchar* framed = mymem_arena_read(arena, framed_at, 11);

    printf("    raw file at offset %u, framed file's data at offset %u, "
           "%u bytes in all\n",
           raw_at.v,
           framed_at.v,
           mymem_arena_get_used(arena));
    check(saved == 1 && a == 1 && b == 1, "both appends succeed");
    check(raw_at.v == 0 && framed_at.v >= 34,
          "the framed file goes after the raw one");
    check(framed != NULL && memcmp(framed, "framed-part", 11) == 0,
          "append_file adds the data, not the header");
}

/* --- 4. What fails, and why -----------------------------------------------
 *
 * Every file call returns 0 on failure and leaves the arena unchanged (load
 * is the exception: see mymem.h). mymem_last_error says what happened. */
static void failures_and_messages(MyArena* arena) {

    mymem_arena_clear(arena);
    mymem_arena_write(arena, "keep me", 7);

    const int missing = mymem_arena_read_file(arena, "no_such_file.txt", NULL);
    printf("    read_file of a missing file: %d\n      why: %s\n",
           missing,
           mymem_last_error());
    check(missing == 0, "a missing file fails");

    const int not_framed = mymem_arena_append_file(arena, RAW_FILE, NULL);
    printf("    append_file of a raw file: %d\n      why: %s\n",
           not_framed,
           mymem_last_error());
    check(not_framed == 0, "append_file checks the header");

    MyArena* tiny = mymem_arena_create(16);
    if (tiny != NULL) {
        const int too_big = mymem_arena_read_file(tiny, RAW_FILE, NULL);
        printf("    read_file of 34 bytes into 16: %d\n      why: %s\n",
               too_big,
               mymem_last_error());
        check(too_big == 0 && mymem_arena_get_used(tiny) == 0,
              "a file that does not fit fails, changing nothing");
        mymem_arena_destroy(tiny);
    }
    check(mymem_arena_get_used(arena) == 7 &&
              memcmp(mymem_arena_get_data(arena), "keep me", 7) == 0,
          "failed reads leave the arena as it was");
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        printf("create failed: %s\n", mymem_last_error());
        return 1;
    }
    printf("\n1. Building bytes with write, reading them with read\n");
    write_and_read(arena);
    printf("\n2. Raw out, raw in\n");
    raw_round_trip(arena);
    printf("\n3. Appending several files into one arena\n");
    append_several(arena);
    printf("\n4. What fails, and why\n");
    failures_and_messages(arena);

    remove(RAW_FILE);
    remove(FRAMED_FILE);
    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
