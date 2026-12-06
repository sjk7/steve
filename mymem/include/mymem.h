#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"
#include <string.h>

typedef struct myarena {
    uchar *data;
    size_t size;
} myarena;


myarena *mymem_arena_create(size_t size);
void mymem_arena_destroy(myarena *arena);