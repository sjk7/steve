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

#include <windows.h>
static CRITICAL_SECTION global_lock;
static INIT_ONCE global_lock_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK init_global_lock(PINIT_ONCE once, PVOID param,
                                      PVOID* ctx) {

    (void)once;
    (void)param;
    (void)ctx;
    InitializeCriticalSection(&global_lock);
    return TRUE;
}

void mymem_lock_global(void) {

    InitOnceExecuteOnce(&global_lock_once, init_global_lock, NULL, NULL);
    EnterCriticalSection(&global_lock);
}

void mymem_unlock_global(void) { LeaveCriticalSection(&global_lock); }
