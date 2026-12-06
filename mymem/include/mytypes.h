#pragma once

// mytypes.h
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>

typedef unsigned char uchar;
typedef uint32_t u32;
typedef uint64_t u64;

typedef struct MyResult {
    // 1 for success, 0 for failure
    u32 success;
    // Empty on success. On failure, what went wrong.
    // Owned by the library, so don't free it. Each thread has its own
    // message buffer: the thread's next failure overwrites it, and it is
    // gone when the thread ends. Copy it to keep it longer, or to hand it to
    // another thread.
    const char* message;
} MyResult;
