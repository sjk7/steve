#include "mymem_private.h"
#include <sys/mman.h>

uchar* mymem_os_map(u32 size) {
    // clang-format off
    void* p = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    // clang-format on
    return p == MAP_FAILED ? NULL : (uchar*)p;
}

void mymem_os_unmap(uchar* data, u32 size) {
    if (data != NULL) {
        munmap(data, size);
    }
}
