#pragma once
// mymem_private.h - Private header for mymem library
#include "mytypes.h"
#include <stddef.h> /* NULL, size_t */

// Defines the opaque type that mymem.h declares as `typedef struct MyArena`.
// An arena never grows or moves: `data` and `capacity_bytes` are const, set
// once in mymem_arena_create, so any code that tried to change them would
// not compile. Pointers into an arena stay valid until clear or destroy.
struct MyArena {
    uchar* const data;
    u32 used_bytes;
    const u32 capacity_bytes;
};

// Implemented once per platform (src/posix, src/win32).
// Map `size` bytes of zeroed read/write memory; NULL on failure.
uchar* mymem_os_map(u32 size);
// Release memory obtained from mymem_os_map.
void mymem_os_unmap(uchar* data, u32 size);

// Debug builds (no NDEBUG, like assert) overwrite data the arena discards,
// on clear or when load replaces it, with this byte, so code still using
// stale pointers sees an obvious DD DD DD DD instead of plausible old values.
#ifndef NDEBUG
#define MYMEM_FILL_DISCARDED 1
#endif
#define MYMEM_DISCARDED_BYTE 0xDD

// Likewise, debug builds fill memory that mymem_arena_push hands out, before
// the caller writes it, with this byte ("clean" memory, as MSVC's debug heap
// does): forgetting to set a field then reads CD CD CD CD, not a harmless 0.
#ifndef NDEBUG
#define MYMEM_FILL_FRESH 1
#endif
#define MYMEM_FRESH_BYTE 0xCD

// ASan builds go further: everything past the used bytes is poisoned, so
// touching it through a raw pointer stops with a report at the exact line.
// Clang has __has_feature; GCC defines __SANITIZE_ADDRESS__.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define MYMEM_ASAN 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) && !defined(MYMEM_ASAN)
#define MYMEM_ASAN 1
#endif

#define MYMEM_ARENA_VERSION 2
// The bytes "MYAR" at the start of a saved file: 0x5241594D read as a
// little-endian u32. Readable in a hex dump, unlike 0xDEADBEEF, which is a
// common fill pattern for uninitialized memory.
#define MYMEM_ARENA_MAGIC 0x5241594DUL
