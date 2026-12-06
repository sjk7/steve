// mymem_test.c - Tests for mymem library
#include "mymem.h"

int mymem_test_main(void) {
    myarena arena = mymem_arena_create(1024);
    assert(arena.data != NULL && arena.capacity_bytes == 1024 &&
           arena.used_bytes == 0);
    return 0;
}