#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"
#include <string.h>

typedef struct myarena {
    uchar *data;
    u32 used_bytes;
    u32 capacity_bytes;

} myarena;

myarena mymem_arena_create(u32 size);
void mymem_arena_destroy(myarena *arena);