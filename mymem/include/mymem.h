#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"

// Opaque: the fields are private to the library. Use the functions below.
typedef struct MyArena MyArena;

// Create an empty arena with room for `size` bytes.
// Returns NULL if the memory could not be obtained.
//
// Only the used bytes (the first mymem_arena_get_used) are yours to touch,
// and only through write/append do they grow. The space after them is not:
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

// Change the arena's capacity to `new_size` bytes (not 0, at most
// 0xFFFFFFFF: see mymem_arena_create). With
// `keep_existing`, the used data is kept, cut short if it no longer fits;
// without it, the arena is left empty. Pointers into the arena from
// mymem_arena_get_data or mymem_arena_read are invalid afterwards.
// On failure the arena is unchanged.
MyResult mymem_arena_resize(MyArena* arena, u32 new_size, bool keep_existing);

u32 mymem_arena_get_capacity(const MyArena* arena);
u32 mymem_arena_get_used(const MyArena* arena);
uchar* mymem_arena_get_data(const MyArena* arena);

// Append `size` bytes from `data`. Fails, writing nothing, if the arena
// does not have `size` bytes free.
MyResult mymem_arena_write(MyArena* arena, const void* data, u32 size);

// Pointer to `size` used bytes starting at `offset`, or NULL if that range
// is not inside the used part of the arena.
uchar* mymem_arena_read(const MyArena* arena, u32 offset, u32 size);

// Write the arena's used bytes to `filename`, after a header identifying the
// file and giving the data length. The format is the same on every machine
// (little-endian, fixed-width fields), so a file loads anywhere.
MyResult mymem_arena_save(const MyArena* arena, const char* filename);

// Replace the arena's contents with a file written by mymem_arena_save.
// The arena grows if the file does not fit (never shrinks). On failure the
// arena is either unchanged or left empty.
MyResult mymem_arena_load(MyArena* arena, const char* filename);

// The two append functions add a file's bytes after the arena's used bytes,
// keeping what is already there; arenas only grow at the end, so existing
// offsets stay valid. The arena grows if needed (pointers into it are then
// invalid: re-fetch them). On success, if `offset` is not NULL, *offset is
// where the appended bytes start. On failure the arena's contents are
// unchanged, though its capacity may have grown.

// Append the data from a file written by mymem_arena_save. The file's header
// is checked as mymem_arena_load does.
MyResult mymem_arena_append_file(MyArena* arena, const char* filename,
                                 u32* offset);

// Append the raw bytes of any file, such as an image or a text file. No
// header is expected or checked. The arena's capacity at least doubles each
// time it has to grow, so it may end up larger than the data.
MyResult mymem_arena_append_raw_file(MyArena* arena, const char* filename,
                                     u32* offset);
