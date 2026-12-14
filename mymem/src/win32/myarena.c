#include "mymem_private.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Windows counterpart of src/posix/myarena.c. MEM_RESERVE takes address
 * space only; MEM_COMMIT then charges pages against the system commit limit
 * as the arena fills, instead of the whole capacity up front. */
uchar* mymem_os_reserve(uint32_t size) {

    return (uchar*)VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_NOACCESS); //-V773
}

/* Newly committed pages read as zero. */
int mymem_os_commit(uchar* p, uint32_t size) {

    return VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE) != NULL; //-V773
}

void mymem_os_release(uchar* data, uint32_t size) {

    (void)size; /* MEM_RELEASE frees the whole reservation */
    if (data != NULL) {
        VirtualFree(data, 0, MEM_RELEASE);
    }
}
