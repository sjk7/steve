#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"
#include <string.h>

// Opaque: the fields are private to the library. Use the functions below.
typedef struct myarena myarena;

// Create an arena with `size` bytes of zeroed, read/write memory.
// Returns NULL if the memory could not be obtained.
myarena* mymem_arena_create(u32 size);

// 'blow away' the arena, and free the memory. `arena` may be NULL.
void mymem_arena_destroy(myarena* arena);

// 'blow away' the arena, but don't free the memory.
// This is useful for arenas that are reused.
void my_arena_clear(myarena* arena);

u32 myarena_get_capacity(const myarena* arena);
u32 myarena_get_used(const myarena* arena);
uchar* myarena_get_data(const myarena* arena);
