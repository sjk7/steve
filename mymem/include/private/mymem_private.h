#pragma once
// mymem_private.h - Private header for mymem library
#include "mymem.h"
#include <stddef.h> /* NULL, size_t */
#include <string.h> /* memcpy, for the inline append below */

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
    uint32_t used_bytes;
    uint32_t committed_bytes;
    const uint32_t capacity_bytes;
    const uint32_t id;
    // The lowest used_bytes has been taken back to by a pop, clear or temp
    // end since a client last reset it (UINT32_MAX: nothing taken back).
    // mystr's intern index keys off it: index state below this mark is gone,
    // and one compare per intern call says so, where reading the stale bytes
    // would not.
    uint32_t low_water;
    // mystr's intern index in this arena: the state's offset, and the used
    // bytes after the index's last push (0: this arena has not interned).
    // Here rather than in a per-thread list so a lookup reads no TLS. Not
    // part of the data, so not saved: a loaded arena finds its index again.
    uint32_t intern_offset;
    uint32_t intern_high;
};

// Defines the opaque type that mymem.h declares as `typedef struct MySlice`.
// A slice is a borrowed view: `data` points at bytes owned elsewhere (usually
// an arena) and `len` is how many. The bytes are never changed through it.
struct MySlice {
    const uchar* data;
    uint32_t len; // at sizeof(void*): mystr_slice_len relies on it
};

// A compile-time check. _Static_assert is C11, and -pedantic-errors rejects it
// in C99 mode (gcc, clang); MSVC's C compiler takes it only with /std:c11. So
// below C11 a typedef of an array whose size is -1 when the check fails does
// the same.
#if !(defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L)
#define MYMEM_CAT_(a, b) a##b
#define MYMEM_CAT(a, b) MYMEM_CAT_(a, b)
#define MYMEM_STATIC_ASSERT(cond, msg)                                         \
    typedef char MYMEM_CAT(mymem_static_assert_, __LINE__)[(cond) ? 1 : -1]
#else
#define MYMEM_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

//-V:MYMEM_STATIC_ASSERT:547 // a static assert is meant to be constant

// mystr_slice_len in mystr.h reads the length in place; hold the two to one
// comment, and to sizeof(void*) for the offset it uses.
MYMEM_STATIC_ASSERT(offsetof(struct MySlice, len) == sizeof(const void*),
                    "mystr_slice_len's offset is wrong");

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

// Keep a function out of the caller's hot path. The failure paths build
// printf messages with snprintf, and LTO will happily inline that into
// mymem_arena_push and onward into mystr_new_n - measured as nine snprintf
// calls and a 464-byte frame (with the stack protector that the frame
// brings) inside a function that only copies eight bytes. Marking the cold
// path keeps it where it belongs.
#if defined(__GNUC__) || defined(__clang__)
#define MYMEM_COLD __attribute__((cold, noinline))
#define MYMEM_NOINLINE __attribute__((noinline))
// Write the definition into every caller that can see it. For the hottest
// calls, where the call itself (not the work) is most of the cost.
#define MYMEM_ALWAYS_INLINE __attribute__((always_inline)) inline
#elif defined(_MSC_VER)
#define MYMEM_COLD __declspec(noinline)
#define MYMEM_NOINLINE __declspec(noinline)
#define MYMEM_ALWAYS_INLINE __forceinline
#else
#define MYMEM_COLD
#define MYMEM_NOINLINE
#define MYMEM_ALWAYS_INLINE inline
#endif

// Forced inline for GCC only: a helper clang's LTO inlines on its own and
// GCC's does not (measured). Every other compiler builds it as before.
#if defined(__GNUC__) && !defined(__clang__)
#define MYMEM_GCC_ALWAYS_INLINE MYMEM_ALWAYS_INLINE
#else
#define MYMEM_GCC_ALWAYS_INLINE inline
#endif

// The largest size anything in mymem can be: arenas, pushes, writes, reads
// and files. Sizes are taken as size_t (or uint64_t) so that nothing larger is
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

// Set this thread's failure message (printf-style), which mymem_last_error
// returns, and return 0, as the arena's own failures do. For mystr.
uint32_t mymem_fail(const char* fmt, ...);

// Do `size` bytes at `offset` lie within the first `used` bytes?
int mymem_range_ok(uint32_t used, uint64_t offset, uint64_t size);
// Do `size` more bytes fit after `used`, within `capacity`?
int mymem_room_for(uint32_t used, uint32_t capacity, uint64_t size);
// Can `count` elements of `size` bytes be pushed at the first address
// after base + used that is a multiple of `align` (a power of two), within
// `capacity`? If so, sets *start (offset) and *bytes (size * count).
int mymem_push_fits(uintptr_t base, uint32_t used, uint32_t capacity,
                    uint64_t size, uint64_t count, uint32_t align,
                    uint32_t* start, uint32_t* bytes);
// How many bytes to have committed so the first `end` are usable: whole
// MYMEM_COMMIT_STEPs, but never past `capacity`. Needs end <= capacity.
uint32_t mymem_commit_target(uint32_t end, uint32_t capacity);

// Implemented once per platform (src/posix, src/win32).
// Reserve `size` bytes of address space, not yet usable; NULL on failure.
uchar* mymem_os_reserve(uint32_t size);
// Make `size` bytes at `p` (inside a reservation, page-aligned) readable,
// writable and zeroed. Returns nonzero on success.
int mymem_os_commit(uchar* p, uint32_t size);
// Release a whole reservation obtained from mymem_os_reserve.
void mymem_os_release(uchar* data, uint32_t size);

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
#ifdef MYMEM_ASAN
#include <sanitizer/asan_interface.h>
#endif

// Give back the used bytes from `from` on, exactly as a pop or a clear does:
// fill them in debug builds, poison them for ASan, and lower the low-water
// mark. Inline for the library's own hot paths (a builder giving back the
// rest of its room on every string), which know from <= used_bytes;
// mymem_arena_pop_to checks that, then does the same.
static inline void mymem_arena_discard_to(MyArena* arena, uint32_t from) {

    const uint32_t n = arena->used_bytes - from;
#ifdef MYMEM_FILL_DISCARDED
    memset(arena->data + from, MYMEM_DISCARDED_BYTE, n);
#endif
#ifdef MYMEM_ASAN
    ASAN_POISON_MEMORY_REGION(arena->data + from, n);
#endif
    (void)n;
    arena->used_bytes = from;
    if (from < arena->low_water) {
        arena->low_water = from;
    }
}

// A fast, inline append for hot loops (mystr's builder). It takes the common
// case straight through: the bytes fit in already-committed space, so no
// commit, no error formatting, no cross-unit call. Anything else (needs
// committing, does not fit) goes to the real mymem_arena_write, which handles
// it exactly as before. Returns 1 on success. Internal, not public API.
static inline int mymem_arena_write_fast(MyArena* arena, const void* data,
                                         size_t size) {

    if (size == 0) {
        return 1;
    }
    // size <= committed - used, in one comparison (used <= committed always),
    // so no addition can wrap.
    if (size > (size_t)(arena->committed_bytes - arena->used_bytes)) {
        return mymem_arena_write(arena, data, size);
    }
#ifdef MYMEM_ASAN
    ASAN_UNPOISON_MEMORY_REGION(arena->data + arena->used_bytes, size);
#endif
    uchar* dst = arena->data + arena->used_bytes;
    // Copy short pieces with fixed-size word moves rather than a call to
    // memcpy. A builder appends many short pieces, and a memcpy with a
    // runtime size cannot be inlined: every add paid a full call, with its
    // prologue and epilogue, to move a handful of bytes. Word copies use
    // memcpy internally so they stay alignment-safe.
    if (size <= 16) {
        size_t left = size;
        uchar* to = dst;
        const uchar* from = (const uchar*)data;
        while (left >= 8) {
            uint64_t v = 0;
            memcpy(&v, from, 8);
            memcpy(to, &v, 8);
            from += 8;
            to += 8;
            left -= 8;
        }
        while (left != 0) {
            // 1..7 bytes left: one at a time, which is still a handful of
            // instructions and never reads past the caller's buffer.
            *to++ = *from++;
            --left;
        }
    } else {
        memcpy(dst, data, size);
    }
    arena->used_bytes += (uint32_t)size;
    return 1;
}

// The same append for a caller that has already reserved the room, so the
// bounds check write_fast makes is known to hold: it appends `size` bytes
// with no comparison at all and no slow path. The caller promises that
// arena->committed_bytes - arena->used_bytes >= size; mystr's builder makes
// that promise from its reservation. Internal, not public API.
static inline void mymem_arena_write_reserved(MyArena* arena, const void* data,
                                              size_t size) {

#ifdef MYMEM_ASAN
    ASAN_UNPOISON_MEMORY_REGION(arena->data + arena->used_bytes, size);
#endif
    uchar* dst = arena->data + arena->used_bytes;
    if (size <= 16) {
        size_t left = size;
        uchar* to = dst;
        const uchar* from = (const uchar*)data;
        while (left >= 8) {
            uint64_t v = 0;
            memcpy(&v, from, 8);
            memcpy(to, &v, 8);
            from += 8;
            to += 8;
            left -= 8;
        }
        while (left != 0) {
            *to++ = *from++;
            --left;
        }
    } else {
        memcpy(dst, data, size);
    }
    arena->used_bytes += (uint32_t)size;
}

// A fast, inline push for hot paths that are about to write the space
// themselves (mystr_new_n). It is mymem_arena_push for the common case: the
// request fits in already-committed space at an address that is already
// aligned, so there is nothing to commit, pad or report. Anything else goes
// to the real mymem_arena_push, which handles it exactly as before.
//
// Returns the space, or NULL. On NULL the caller must go through
// mymem_last_error for the message only if `*fast` is 1; a NULL with `*fast`
// set to 0 came from the slow path and has a message already.
//
// `align` must be a power of two. Alignment padding is only skipped when
// used_bytes already lands on it, which is the case for the strings this
// library pushes (every push is at least 4-aligned, and MyStr needs 4).
// GCC 16 kept it a call in mystr_split and mystr_lines: forced there.
static MYMEM_GCC_ALWAYS_INLINE void*
mymem_arena_push_fast(MyArena* arena, size_t size, uint32_t align, int* fast) {

    *fast = 0;
    // Push sizes here are not multiples of the alignment (a MyStr is 12 bytes
    // of header, its bytes, then a NUL), so the top often needs a few bytes
    // of padding to reach `align`. Account for it up front: the whole request
    // must still fit in committed space.
    const uintptr_t base = (uintptr_t)arena->data; //-V522
    const uint32_t used = arena->used_bytes;
    const uint32_t misalign = (uint32_t)((base + used) &
                                         (uintptr_t)(align - 1));
    const uint32_t pad = misalign != 0 ? align - misalign : 0;
    if ((size_t)pad + size < (size_t)(arena->committed_bytes - used)) {
        if (pad != 0) {
            // The skipped bytes count as used, so zero them: save() writes
            // every used byte and ASan must not see them as poisoned.
#ifdef MYMEM_ASAN
            ASAN_UNPOISON_MEMORY_REGION(arena->data + used, pad);
#endif
            memset(arena->data + used, 0, pad);
        }
        uchar* const p = arena->data + used + pad;
#ifdef MYMEM_ASAN
        ASAN_UNPOISON_MEMORY_REGION(p, size);
#endif
        arena->used_bytes = used + pad + (uint32_t)size;
        *fast = 1;
        return p;
    }
    return mymem_arena_push(arena, size, mymem_count(1), mymem_align(align));
}

// As mymem_arena_push_fast, for a caller that has already made the request a
// multiple of the alignment, so no padding can ever be needed. Every push
// keeps used_bytes a multiple of 4 (sizes are rounded up), so a caller that
// rounds its size to 4 and asks for align 4 never pads. That is exactly what
// mystr_new_n does, and working the padding out anyway cost 2.7 ns a call -
// the alignment arithmetic, not the copy, was most of the push.
static inline void* mymem_arena_push_fast_aligned(MyArena* arena, size_t size,
                                                  int* fast) {

    *fast = 0;
    const uint32_t used = arena->used_bytes;
    // size < room, not <=: keeps the slow path for the exact-fit case, where
    // committed and used would be equal and a later push would need a commit.
    if (size < (size_t)(arena->committed_bytes - used)) {
        uchar* const p = arena->data + used;
#ifdef MYMEM_ASAN
        ASAN_UNPOISON_MEMORY_REGION(p, size);
#endif
        arena->used_bytes = used + (uint32_t)size;
        *fast = 1;
        return p;
    }
    return mymem_arena_push(arena, size, mymem_count(1), mymem_align(4));
}

#define MYMEM_ARENA_VERSION 2
// The bytes "MYAR" at the start of a saved file: 0x5241594D read as a
// little-endian uint32_t. Readable in a hex dump, unlike 0xDEADBEEF, which is a
// common fill pattern for uninitialized memory.
#define MYMEM_ARENA_MAGIC 0x5241594DUL
