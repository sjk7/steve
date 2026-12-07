#pragma once

// mytypes.h
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h> /* size_t */

typedef unsigned char uchar;

typedef struct MyResult {
    // 1 for success, 0 for failure
    uint32_t success;
    // Empty on success. On failure, what went wrong.
    // Owned by the library, so don't free it. Each thread has its own
    // message buffer: the thread's next failure overwrites it, and it is
    // gone when the thread ends. Copy it to keep it longer, or to hand it to
    // another thread.
    const char* message;
    // A value that goes with the result: the offset offset_of found. Only
    // meaningful when success is 1.
    uint32_t value;
} MyResult;
