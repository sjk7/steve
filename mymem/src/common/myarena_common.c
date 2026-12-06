#include "mymem.h"
#include "mymem_private.h"
#include <stdlib.h>

myarena* mymem_arena_create(u32 size) {
    myarena* arena = (myarena*)malloc(sizeof(myarena));
    if (arena == NULL) {
        return NULL;
    }
    arena->data = mymem_os_map(size);
    if (arena->data == NULL) {
        free(arena);
        return NULL;
    }
    arena->capacity_bytes = size;
    arena->used_bytes = 0;
    return arena;
}

void mymem_arena_destroy(myarena* arena) {
    if (arena == NULL) {
        return;
    }
    mymem_os_unmap(arena->data, arena->capacity_bytes);
    free(arena);
}

void my_arena_clear(myarena* arena) {
    assert(arena != NULL);
    arena->used_bytes = 0;
}

u32 myarena_get_capacity(const myarena* arena) {
    assert(arena != NULL);
    return arena->capacity_bytes;
}

u32 myarena_get_used(const myarena* arena) {
    assert(arena != NULL);
    return arena->used_bytes;
}

uchar* myarena_get_data(const myarena* arena) {
    assert(arena != NULL);
    return arena->data;
}
