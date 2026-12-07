#include "mymem_private.h"
#include <sys/mman.h>

// Reserve: address space only. PROT_NONE pages cost no memory and fault if
// touched; mymem_os_commit makes them usable as the arena fills.
uchar* mymem_os_reserve(u32 size) {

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
int mymem_os_commit(uchar* p, u32 size) {

    return mprotect(p, size, PROT_READ | PROT_WRITE) == 0;
}

void mymem_os_release(uchar* data, u32 size) {

    if (data != NULL) {
        munmap(data, size);
    }
}

#include <pthread.h>
static pthread_mutex_t global_lock = PTHREAD_MUTEX_INITIALIZER;

void mymem_lock_global(void) { pthread_mutex_lock(&global_lock); }

void mymem_unlock_global(void) { pthread_mutex_unlock(&global_lock); }
