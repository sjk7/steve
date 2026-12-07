#include "mymem_private.h"
#include <sys/mman.h>

// Reserve: address space only. PROT_NONE pages cost no memory and fault if
// touched; mymem_os_commit makes them usable as the arena fills.
uchar* mymem_os_reserve(uint32_t size) {

    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#ifdef MAP_NORESERVE
    flags |= MAP_NORESERVE; // Linux: don't count it against overcommit yet
#endif
    {
        void* p = mmap(NULL, size, PROT_NONE, flags, -1, 0);
        return p == MAP_FAILED ? NULL : (uchar*)p;
    }
}

// `p` is page-aligned: it is the arena's start plus a multiple of
// MYMEM_COMMIT_STEP. Newly committed anonymous pages read as zero.
int mymem_os_commit(uchar* p, uint32_t size) {

    return mprotect(p, size, PROT_READ | PROT_WRITE) == 0;
}

void mymem_os_release(uchar* data, uint32_t size) {

    if (data != NULL) {
        munmap(data, size);
    }
}
