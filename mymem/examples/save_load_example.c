/* save_load_example.c - Save an array of structs, load it back, and use it
 * in place through a cast pointer.
 *
 * The arena's bytes go to a file as they are, so loading needs no parsing:
 * the loaded bytes *are* the structs. Point a MyStruct* at them and use
 * them directly. This is safe when:
 *
 *   1. the bytes really are there: check the used size first;
 *   2. the address is aligned for the type: the arena's data starts on a
 *      page boundary, so an offset that is a multiple of the type's
 *      alignment gives an aligned address;
 *   3. the bytes came from the same struct layout: the same program (or
 *      compiler and platform) saved them. Padding, sizes and byte order
 *      can differ elsewhere, and pointers inside a struct would be
 *      meaningless after loading, so store offsets or ids instead;
 *   4. the pointer is not used after clear, load or destroy.
 *
 * Loaded bytes come from fread, which gives them no type of their own, so
 * reading them as Particle is well-defined C (C11 6.5p6).
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

#define SAVE_FILE "particles_example.bin"
#define SAVE_MAGIC 0x50415254u /* "TRAP" read little-endian: any tag works */

/* A small header in front of the array: how many particles follow. */
typedef struct SaveHeader {
    uint32_t magic;
    uint32_t count;
} SaveHeader;

/* What we save: plain values only, no pointers (see 3 above). */
typedef struct Particle {
    float x;
    float y;
    uint32_t id;
} Particle;

/* Where the array starts: just after the header, rounded up to Particle's
 * alignment. MYMEM_PUSH_ARRAY does the same rounding when saving, and
 * loading puts every byte back at the same offset, so both sides agree. */
static MyOffset particles_offset(void) {

    uint32_t align = (uint32_t)MYMEM_ALIGNOF(Particle);
    return mymem_offset(((uint32_t)sizeof(SaveHeader) + align - 1) / align *
                        align);
}

/* (2) Checked, not assumed: the address must be a multiple of the type's
 * alignment. */
static int is_aligned(const void* p, uint32_t align) {

    return (uintptr_t)p % align == 0;
}

static int save_particles(const char* filename) {

    MyArena* arena = mymem_arena_create(64 * 1024);
    int r = 0;

    if (arena == NULL) {
        return 0;
    }
    SaveHeader* header = MYMEM_PUSH_ARRAY(arena, SaveHeader, 1);
    Particle* ps = MYMEM_PUSH_ARRAY(arena, Particle, 5);
    if (header == NULL || ps == NULL) {
        mymem_arena_destroy(arena);
        return 0;
    }
    header->magic = SAVE_MAGIC;
    header->count = 5;
    for (uint32_t i = 0; i < 5; ++i) {
        ps[i].x = (float)i * 1.5f;
        ps[i].y = (float)i * -2.0f;
        ps[i].id = 100 + i;
    }
    printf("saved %lu particles (%lu bytes, array at offset %lu)\n",
           (unsigned long)header->count,
           (unsigned long)mymem_arena_get_used(arena),
           (unsigned long)((uchar*)ps - mymem_arena_get_data(arena)));

    r = mymem_arena_save(arena, filename);
    if (!r) {
        printf("save failed: %s\n", mymem_last_error());
    }
    mymem_arena_destroy(arena);
    return (int)r;
}

int main(void) {

    int r = 0;
    Particle first;
    const MyOffset at = particles_offset();
    const uint32_t offset = at.v;

    if (!save_particles(SAVE_FILE)) {
        return 1;
    }

    /* A brand new arena: nothing in it but what we load. */
    MyArena* arena = mymem_arena_create(64 * 1024);
    if (arena == NULL) {
        return 1;
    }
    r = mymem_arena_load(arena, SAVE_FILE);
    remove(SAVE_FILE);
    if (!r) {
        printf("load failed: %s\n", mymem_last_error());
        mymem_arena_destroy(arena);
        return 1;
    }
    uchar* data = mymem_arena_get_data(arena);
    uint32_t used = mymem_arena_get_used(arena);

    /* (1) Is the header there, and is it ours? */
    if (used < sizeof(SaveHeader)) {
        printf("file too short for a header\n");
        mymem_arena_destroy(arena);
        return 1;
    }
    /* (2) Offset 0 is page-aligned, but check rather than assume. The
     * cast goes through void*: that tells the compiler (-Wcast-align) the
     * alignment has been taken care of, as it just has. */
    if (!is_aligned(data, (uint32_t)MYMEM_ALIGNOF(SaveHeader))) {
        mymem_arena_destroy(arena);
        return 1;
    }
    const SaveHeader* header = (const SaveHeader*)(const void*)data;
    if (header->magic != SAVE_MAGIC) {
        printf("not a particle file\n");
        mymem_arena_destroy(arena);
        return 1;
    }

    /* (1) Is the whole array there? Check before trusting the count. */
    if (header->count > (used - offset) / sizeof(Particle)) {
        printf("file says %lu particles but holds fewer\n",
               (unsigned long)header->count);
        mymem_arena_destroy(arena);
        return 1;
    }

    /* (2) The cast: the array's offset is a multiple of its alignment, and
     * the data starts page-aligned. Checked all the same. */
    if (!is_aligned(data + offset, (uint32_t)MYMEM_ALIGNOF(Particle))) {
        printf("particle array is misaligned\n");
        mymem_arena_destroy(arena);
        return 1;
    }
    Particle* ps = (Particle*)(void*)(data + offset);
    printf("loaded %lu particles, used in place:\n",
           (unsigned long)header->count);
    uint32_t i = 0;
    for (i = 0; i < header->count; ++i) {
        printf("  id %lu at (%4.1f, %4.1f)\n",
               (unsigned long)ps[i].id,
               (double)ps[i].x,
               (double)ps[i].y);
    }

    /* In place means writable too: no copy to update and write back. */
    for (i = 0; i < header->count; ++i) {
        ps[i].y += 10.0f;
    }
    printf("after moving them all up by 10: first y = %.1f\n", (double)ps[0].y);

    /* The alternative when you only want to read one: copy it out (the
     * arena's PUN). Bounds-checked, any offset, no cast at all. */
    if (!MYMEM_GET(arena, at, first)) {
        mymem_arena_destroy(arena);
        return 1;
    }
    printf("MYMEM_GET copy of the first: id %lu, y = %.1f\n",
           (unsigned long)first.id,
           (double)first.y);

    const int failed = (ps[4].id == 104 && ps[4].x == 6.0f && //-V550
                        first.y == 10.0f)                     //-V550
                           ? 0
                           : 1;
    mymem_arena_destroy(arena); /* (4) ps and header are dead from here */
    return failed;
}
