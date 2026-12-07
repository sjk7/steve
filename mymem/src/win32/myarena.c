#include "mymem_private.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Windows counterpart of src/posix/myarena.c. MEM_RESERVE takes address
 * space only; MEM_COMMIT then charges pages against the system commit limit
 * as the arena fills, instead of the whole capacity up front. */
uchar* mymem_os_reserve(u32 size) {

    return (uchar*)VirtualAlloc(NULL, size, MEM_RESERVE, PAGE_NOACCESS);
}

/* Newly committed pages read as zero. */
int mymem_os_commit(uchar* p, u32 size) {

    return VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE) != NULL;
}

void mymem_os_release(uchar* data, u32 size) {

    (void)size; /* MEM_RELEASE frees the whole reservation */
    if (data != NULL) {
        VirtualFree(data, 0, MEM_RELEASE);
    }
}
