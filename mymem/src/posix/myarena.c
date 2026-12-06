#include "mymem.h"
#include <sys/mman.h>

struct myarena mymem_arena_create(u32 size) {
    myarena arena = {};
    arena.capacity_bytes = size;
    arena.used_bytes = 0;
    // clang-format off
    arena.data = (uchar *)mmap(NULL, size, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    // clang-format on
    return arena;
}
void mymem_arena_destroy(struct myarena *arena) {
    assert(arena != NULL);
    return;
}