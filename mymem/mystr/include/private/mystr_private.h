#pragma once
// mystr_private.h - The layouts behind mystr.h's opaque types.
//
// A string is one push: a MyStr header, its bytes, and a NUL. It holds no
// pointers, so it survives mymem_arena_save and mymem_arena_load unchanged.
//    mystr-> len  hash  arena  bytes...  NUL
//
// hash is 0 until first asked for (see mystr_hash). arena is the id of the
// arena the string was made in (mymem_arena_id): a MyStr* from a different
// arena, or one that has been popped and reused, is caught rather than read.
#include "mystr.h"

struct MyStr {
    u32 len;
    u32 hash;     // 0 until computed; a real hash is never 0
    u32 arena;    // mymem_arena_id of the arena holding it
    char bytes[]; // len bytes, then a NUL
};

// A builder's state: the arena, where its bytes start (its mark), how many
// bytes are there, and whether an add failed.
struct MyStrBuilder {
    MyArena* arena;
    u32 start; // used_bytes when the builder began
    u32 len;   // bytes added so far
    MyResult failed;
};

// The first intern call in an arena pushes this once, so the index can be
// found again after a load: the library's per-thread slot table remembers
// each arena's state by the arena's id and the state's offset, and this
// state names its own offset and the arena it belongs to. The id is what
// tells two arenas apart, since every arena's state starts near the top.
// mymem_arena_load gives the loading arena a new id, so the state it loads
// still records the id it was saved under; the loading arena's first intern
// finds that state by its offset, checks it, rewrites its id to the arena's
// own, and records it under that id, so from then on the id alone names it.
#define MYSTR_INTERN_MAGIC 0x534E4953u // "SINS" little-endian

typedef struct MyInternState {
    u32 magic;        // MYSTR_INTERN_MAGIC
    u32 arena;        // mymem_arena_id of the arena it was made in
    u32 offset;       // its own offset in the arena
    u32 table_offset; // 0 until the first table is pushed
} MyInternState;
