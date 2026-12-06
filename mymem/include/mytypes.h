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
    // Owned by the library, so don't free it. It points at one buffer
    // shared by all mymem calls: the next failure overwrites it, and it is
    // not safe to use from more than one thread. Copy it to keep it.
    const char* message;
} MyResult;
