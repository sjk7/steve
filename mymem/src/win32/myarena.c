#include "mymem.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Windows counterpart of src/posix/myarena.c: reserves address space with
 * VirtualAlloc (MEM_COMMIT + PAGE_READWRITE matches the POSIX
 * PROT_READ | PROT_WRITE mapping). */
struct myarena mymem_arena_create(u32 size) {
    myarena arena;
    arena.capacity_bytes = size;
    arena.used_bytes = 0;
    arena.data = (uchar *)VirtualAlloc(
        NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    return arena;
}

void mymem_arena_destroy(struct myarena *arena) {
    assert(arena != NULL);
    VirtualFree(arena->data, 0, MEM_RELEASE);
    arena->data = NULL;
    return;
}
