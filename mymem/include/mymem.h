#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"

// Opaque: the fields are private to the library. Use the functions below.
typedef struct MyArena MyArena;

// Create an arena with `size` bytes of zeroed, read/write memory.
// Returns NULL if the memory could not be obtained.
MyArena* mymem_arena_create(u32 size);

// Change the arena's capacity to `new_size` bytes (not 0). With
// `keep_existing`, the used data is kept, cut short if it no longer fits;
// without it, the arena is left empty. Pointers into the arena from
// mymem_arena_get_data or mymem_arena_read are invalid afterwards.
// On failure the arena is unchanged.
MyResult mymem_arena_renew(MyArena* arena, u32 new_size, bool keep_existing);

// 'blow away' the arena, and free the memory. `arena` may be NULL.
void mymem_arena_destroy(MyArena* arena);

// 'blow away' the arena, but don't free the memory.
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

// Write the arena's used bytes to `filename`, with a header identifying the
// file. The file is in native byte order: load it on the same kind of machine.
MyResult mymem_arena_save(const MyArena* arena, const char* filename);

// Replace the arena's contents with a file written by mymem_arena_save.
// The arena grows if the file does not fit (never shrinks). On failure the
// arena is either unchanged or left empty.
MyResult mymem_arena_load(MyArena* arena, const char* filename);
