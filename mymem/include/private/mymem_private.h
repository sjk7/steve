#pragma once
// mymem_private.h - Private header for mymem library
#include "mytypes.h"
#include <stddef.h> /* NULL, size_t */

struct myarena {
    uchar* data;
    u32 used_bytes;
    u32 capacity_bytes;
};

// Implemented once per platform (src/posix, src/win32).
// Map `size` bytes of zeroed read/write memory; NULL on failure.
uchar* mymem_os_map(u32 size);
// Release memory obtained from mymem_os_map.
void mymem_os_unmap(uchar* data, u32 size);
