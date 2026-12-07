#pragma once
// mymem_private.h - Private header for mymem library
#include "mymem.h"
#include <stddef.h> /* NULL, size_t */

// Defines the opaque type that mymem.h declares as `typedef struct MyArena`.
// An arena never grows or moves: `data` and `capacity_bytes` are const, set
// once in mymem_arena_create, so any code that tried to change them would
// not compile. Pointers into an arena stay valid until clear or destroy.
//
// The whole capacity is reserved (address space) at create, but memory is
// committed only as the arena fills: the first committed_bytes are usable,
// and always used_bytes <= committed_bytes <= capacity_bytes. Committing is
// not growing: the arena's address and capacity never change.
//
// `id` is unique for the life of the process and never reused: it catches a
// pointer or a temp mark from another arena (such as one loaded or moved)
// before it is used, and lets a string library tell arenas apart.
struct MyArena {
    uchar* const data;
    u32 used_bytes;
    u32 committed_bytes;
    const u32 capacity_bytes;
    const u32 id;
};

// Defines the opaque type that mymem.h declares as `typedef struct MySlice`.
// A slice is a borrowed view: `data` points at bytes owned elsewhere (usually
// an arena) and `len` is how many. The bytes are never changed through it.
struct MySlice {
    const uchar* data;
    u32 len;
};

// Per-thread variables: the scratch arenas and the failure message buffer.
// Thread-local storage arrived only in C11 (_Thread_local); in C99 use each
// compiler's own spelling.
#if defined(_MSC_VER)
#define MYMEM_THREAD_LOCAL __declspec(thread)
#elif defined(__GNUC__) || defined(__clang__)
#define MYMEM_THREAD_LOCAL __thread
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define MYMEM_THREAD_LOCAL _Thread_local
#else
#error "mymem: no thread-local storage on this compiler"
#endif

// The largest size anything in mymem can be: arenas, pushes, writes, reads
// and files. Sizes are taken as size_t (or u64) so that nothing larger is
// cut short on the way in; it fails with a message naming this limit.
#define MYMEM_MAX_SIZE 0xFFFFFFFFu

// Memory is committed in steps of this many bytes (a multiple of every page
// size in use: 4 KiB, 16 KiB on Apple silicon, 64 KiB Windows granularity).
#define MYMEM_COMMIT_STEP (64u * 1024u)

// Capacity of each per-thread scratch arena. Only reserved address space
// until used, so it can be generous. Override by building the library with
// -DMYMEM_SCRATCH_CAPACITY=<bytes>.
#ifndef MYMEM_SCRATCH_CAPACITY
#define MYMEM_SCRATCH_CAPACITY (64u * 1024u * 1024u)
#endif

// Size arithmetic (src/common/myarena_bounds.c). Pure functions, so they
// can be tested with any values. None of them can overflow or truncate.

// Do `size` bytes at `offset` lie within the first `used` bytes?
int mymem_range_ok(u32 used, u64 offset, u64 size);
// Do `size` more bytes fit after `used`, within `capacity`?
int mymem_room_for(u32 used, u32 capacity, u64 size);
// Can `count` elements of `size` bytes be pushed at the first address
// after base + used that is a multiple of `align` (a power of two), within
// `capacity`? If so, sets *start (offset) and *bytes (size * count).
int mymem_push_fits(uintptr_t base, u32 used, u32 capacity, u64 size, u64 count,
                    u32 align, u32* start, u32* bytes);
// How many bytes to have committed so the first `end` are usable: whole
// MYMEM_COMMIT_STEPs, but never past `capacity`. Needs end <= capacity.
u32 mymem_commit_target(u32 end, u32 capacity);

// A process-wide lock, for the few pieces of global state (arena ids, the
// intern slot table). Implemented once per platform with the OS primitives
// (src/posix, src/win32); not thread-local.
void mymem_lock_global(void);
void mymem_unlock_global(void);

// Implemented once per platform (src/posix, src/win32).
// Reserve `size` bytes of address space, not yet usable; NULL on failure.
uchar* mymem_os_reserve(u32 size);
// Make `size` bytes at `p` (inside a reservation, page-aligned) readable,
// writable and zeroed. Returns nonzero on success.
int mymem_os_commit(uchar* p, u32 size);
// Release a whole reservation obtained from mymem_os_reserve.
void mymem_os_release(uchar* data, u32 size);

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
