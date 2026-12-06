#include "mymem_private.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* Windows counterpart of src/posix/myarena.c: MEM_RESERVE | MEM_COMMIT with
 * PAGE_READWRITE matches the POSIX PROT_READ | PROT_WRITE mapping. */
uchar* mymem_os_map(u32 size) {
    return (uchar*)VirtualAlloc(
        NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
}

void mymem_os_unmap(uchar* data, u32 size) {
    (void)size; /* MEM_RELEASE frees the whole allocation */
    if (data != NULL) {
        VirtualFree(data, 0, MEM_RELEASE);
    }
}
