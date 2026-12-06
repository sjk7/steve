// mymem_test.c - Tests for mymem library
#include "mymem.h"

int mymem_test_main(void) {
    myarena* a = mymem_arena_create(1024);
    assert(a != NULL);
    assert(myarena_get_capacity(a) == 1024);
    assert(myarena_get_used(a) == 0);
    assert(myarena_get_data(a) != NULL);

    /* Fresh OS memory is zeroed, and it is writable. */
    assert(myarena_get_data(a)[0] == 0);
    assert(myarena_get_data(a)[1023] == 0);
    myarena_get_data(a)[0] = 0xAB;
    myarena_get_data(a)[1023] = 0xCD;
    assert(myarena_get_data(a)[0] == 0xAB);

    my_arena_clear(a);
    assert(myarena_get_used(a) == 0);
    assert(myarena_get_capacity(a) == 1024);

    mymem_arena_destroy(a);
    mymem_arena_destroy(NULL); /* allowed, does nothing */
    return 0;
}
