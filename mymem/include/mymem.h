#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"

// Opaque: the fields are private to the library. Use the functions below.
typedef struct MyArena MyArena;

// Create an empty arena with room for `size` bytes.
// Returns NULL if the memory could not be obtained.
//
// The capacity is fixed: an arena never grows or moves, so pointers into it
// stay valid until mymem_arena_clear or mymem_arena_destroy. Anything that
// does not fit in the free space fails (with a MyResult or NULL) instead.
//
// Only the used bytes (the first mymem_arena_get_used) are yours to touch,
// and only write/append add to them. The space after them is not:
//  - debug builds overwrite discarded data (after clear, or when load
//    replaces it) with 0xDD bytes, so stale pointers read DD DD DD DD;
//  - ASan builds poison all unused space, so any access to it through a
//    raw pointer is reported at the line that did it.
//
// Size limit: arena sizes are u32, so an arena holds at most 4 GiB - 1 byte
// (0xFFFFFFFF), on 32- and 64-bit builds alike. This applies to every size
// and offset below. Saved files can describe more (their length field is
// 64-bit), but mymem_arena_load rejects anything over this limit.
MyArena* mymem_arena_create(u32 size);

// 'blow away' the arena, and free the memory. `arena` may be NULL.
void mymem_arena_destroy(MyArena* arena);

// 'blow away' the arena, but don't free the memory. The old data is
// overwritten in debug builds (see mymem_arena_create).
// This is useful for arenas that are reused.
void mymem_arena_clear(MyArena* arena);

u32 mymem_arena_get_capacity(const MyArena* arena);
u32 mymem_arena_get_used(const MyArena* arena);
uchar* mymem_arena_get_data(const MyArena* arena);

// Append `size` bytes from `data`. Fails, writing nothing, if the arena
// does not have `size` bytes free.
MyResult mymem_arena_write(MyArena* arena, const void* data, u32 size);

// Pointer to `size` used bytes starting at `offset`, or NULL if that range
// is not inside the used part of the arena.
uchar* mymem_arena_read(const MyArena* arena, u32 offset, u32 size);

// --- Arrays --------------------------------------------------------------
//
// Reserve room for `count` elements of `size` bytes each, starting at an
// address that is a multiple of `align` (a power of two), and return a
// pointer to it. Returns NULL, changing nothing, if it does not fit (the
// arena never grows) or if size * count overflows.
//
// The pointer stays valid until mymem_arena_clear or mymem_arena_destroy.
// Bytes skipped to reach the alignment are zeroed and count as used.
// Usually called through the macros below, which work these numbers out
// from a type.

// The memory is not initialised: debug builds fill it with 0xCD, so a field
// you forget to set reads CD CD CD CD instead of a harmless-looking 0.
void* mymem_arena_push(MyArena* arena, u32 size, u32 count, u32 align);

// As mymem_arena_push, but the memory is zeroed, in every build.
void* mymem_arena_push_zero(MyArena* arena, u32 size, u32 count, u32 align);

// As mymem_arena_push, then copies size * count bytes from `src` into it.
void* mymem_arena_push_copy(MyArena* arena, const void* src, u32 size,
                            u32 count, u32 align);

// Alignment of a type: C11 _Alignof where available, else the compiler's
// own spelling (MSVC only defines __STDC_VERSION__ with /std:c11 or later).
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define MYMEM_ALIGNOF(T) _Alignof(T)
#elif defined(_MSC_VER)
#define MYMEM_ALIGNOF(T) __alignof(T)
#else
#define MYMEM_ALIGNOF(T) __alignof__(T)
#endif

// Push an array of `n` elements of type T; evaluates to a T* (NULL if it
// does not fit). T must be a type name that can be followed by `*`: for an
// array or function-pointer type, use a typedef.
//   double* xs = MYMEM_PUSH_ARRAY(arena, double, 100);
#define MYMEM_PUSH_ARRAY(arena, T, n)                                          \
    ((T*)mymem_arena_push(                                                     \
        (arena), (u32)sizeof(T), (u32)(n), (u32)MYMEM_ALIGNOF(T)))

// The same, zeroed.
#define MYMEM_PUSH_ARRAY_ZERO(arena, T, n)                                     \
    ((T*)mymem_arena_push_zero(                                                \
        (arena), (u32)sizeof(T), (u32)(n), (u32)MYMEM_ALIGNOF(T)))

// An alignment that is safe for any type of `size` bytes: the largest power
// of two dividing `size` (a type's size is always a multiple of its
// alignment), capped at 16 so big structs don't get big padding. Used where
// only an expression is at hand: _Alignof and MSVC's __alignof take a type.
// Types aligned beyond 16 bytes need MYMEM_PUSH_ARRAY instead.
#define MYMEM_ALIGN_FOR_SIZE(size)                                             \
    (((u32)(size) & (0u - (u32)(size))) < 16u                                  \
         ? ((u32)(size) & (0u - (u32)(size)))                                  \
         : 16u)

// Push a copy of `n` elements from the array or pointer `src`; the element
// type comes from `src` itself. Evaluates to a void* (C has no portable way
// to name src's type here), so assign it to the right pointer type.
//   int* saved = MYMEM_PUSH_COPY(arena, scores, MYMEM_COUNTOF(scores));
#define MYMEM_PUSH_COPY(arena, src, n)                                         \
    mymem_arena_push_copy((arena),                                             \
                          (src),                                               \
                          (u32)sizeof(*(src)),                                 \
                          (u32)(n),                                            \
                          MYMEM_ALIGN_FOR_SIZE(sizeof(*(src))))

// Number of elements in a real array (not a pointer: on a pointer this
// silently gives the wrong answer, so use it where the array is declared).
#define MYMEM_COUNTOF(arr) (sizeof(arr) / sizeof((arr)[0]))

// Write the arena's used bytes to `filename`, after a header identifying the
// file and giving the data length. The format is the same on every machine
// (little-endian, fixed-width fields), so a file loads anywhere.
MyResult mymem_arena_save(const MyArena* arena, const char* filename);

// Replace the arena's contents with a file written by mymem_arena_save.
// Fails, leaving the arena unchanged, if the data is larger than the
// arena's capacity. On other failures the arena is left empty.
MyResult mymem_arena_load(MyArena* arena, const char* filename);

// The two append functions add a file's bytes after the arena's used bytes,
// keeping what is already there. They fail if the file does not fit in the
// free space (the arena never grows). On success, if `offset` is not NULL,
// *offset is where the appended bytes start. On failure the arena is
// unchanged.

// Append the data from a file written by mymem_arena_save. The file's header
// is checked as mymem_arena_load does.
MyResult mymem_arena_append_file(MyArena* arena, const char* filename,
                                 u32* offset);

// Append the raw bytes of any file, such as an image or a text file. No
// header is expected or checked.
MyResult mymem_arena_append_raw_file(MyArena* arena, const char* filename,
                                     u32* offset);
