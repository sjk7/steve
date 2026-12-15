#pragma once
// mystr_map.h - A string-to-word map in an arena, built on mystr.
//
// What std::unordered_map is for, with the strings mystr already stores. A
// key is looked up with the hash from its MyStr header (no bytes are hashed
// again), and the entries sit in one flat open-addressed table in the arena
// instead of a node per entry: no allocation per entry, no pointers inside,
// and the whole map saves and loads with the arena.
//
// The rules:
//  - The handle is a value the caller owns. `map->arena` is the pointer, the
//    rest is offsets, so it can be copied.
//  - Keys are compared by text, not by pointer: two MyStr* with the same
//    bytes are the same key. A put of a key that is there replaces the value
//    and adds nothing. Keys must live in `map->arena`.
//  - A slot is 16 bytes: hash, the key's offset, the value. A probe reads
//    the slot's hash first and only touches a key's bytes after a hash
//    match. The bytes decide; the hash is only a filter.
//  - Remove moves the slots after the hole back (backshift), so no tombstone
//    is ever stored and no lookup sees one. A pointer to a slot dies at any
//    remove and at any put that grows the table: find by key again after.
//  - An iteration is a slot index (MyStrMapIt), not a handle into the table:
//    a put or a remove moves slots under it. It visits in slot order.
//  - Not thread-safe, as anything in an arena: a table is written in place,
//    so one thread writing while another reads is a race.
//  - Where a call can fail it sets mymem_last_error and returns 0 (or a
//    "none" iteration from a first/next). A miss is not a failure and sets
//    nothing.
//
// Saving: the table is the arena's own bytes (a header and the slots);
// mystr_map_offset is the offset to save beside the arena. After a load,
// mystr_map_load rebuilds the handle from that offset. An empty map takes
// nothing from the arena: the first put pushes the first table.
#include "mystr.h"

#ifdef __cplusplus
extern "C" {
#endif

// The number of entries in a map. Its own type, so a count, an iteration,
// an offset and a value cannot be passed the wrong way round: the compiler
// refuses the call instead of the table taking the wrong field.
typedef struct MyStrMapCount {
    uint32_t v;
} MyStrMapCount;

static inline MyStrMapCount mystr_map_count(uint32_t v) {

    MyStrMapCount c;
    c.v = v;
    return c;
}

// A handle: the arena the table is in, the table's offset (none until the
// first put pushes one), and the number of entries. The fields have their
// own types, so a handle's fields cannot be swapped with one another.
typedef struct MyStrMap {
    MyArena* arena;
    MyOffset table_offset;
    MyStrMapCount count;
} MyStrMap;

// The iteration value meaning "no entry": what first returns for an empty
// map and next returns at the end.
#define MYSTR_MAP_NONE 0xFFFFFFFFu

// An iteration: an index into the slot array, meaningless across a put or a
// remove. Its own type, so a slot index and a byte offset cannot be swapped.
typedef struct MyStrMapIt {
    uint32_t v;
} MyStrMapIt;

static inline MyStrMapIt mystr_map_it(uint32_t v) {

    MyStrMapIt it;
    it.v = v;
    return it;
}

// An iteration that names no entry: the first of an empty map and the end
// of any map.
static inline MyStrMapIt mystr_map_it_none(void) {

    return mystr_map_it(MYSTR_MAP_NONE);
}

// 1 if `it` names a slot (it.v is in range) and 0 for "none".
static inline uint32_t mystr_map_it_found(MyStrMapIt it) {

    return it.v != MYSTR_MAP_NONE;
}

// The value a key holds: one word, so a slot is 16 bytes and no allocation
// is made for it. Its own type, so a value cannot be passed where a count or
// a slot index is wanted (or the other way round).
typedef struct MyStrMapValue {
    uint64_t v;
} MyStrMapValue;

static inline MyStrMapValue mystr_map_value(uint64_t v) {

    MyStrMapValue out;
    out.v = v;
    return out;
}

// One slot of the open-addressed table: the key's cached hash (0 = empty),
// the key's offset in the map's arena, and the value. 16 bytes, no pointers,
// so the table saves and loads with the arena.
typedef struct MyStrMapSlot {
    uint32_t hash;
    uint32_t key_offset;
    MyStrMapValue value;
} MyStrMapSlot;

// An empty map in `arena`. Pushes nothing and cannot fail. Returns 1.
uint32_t mystr_map_init(MyStrMap* map, MyArena* arena);

// The table's offset, to save beside the arena's bytes, or mymem's "no
// offset" (mymem_offset_valid is 0) for a map that has no table yet.
MyOffset mystr_map_offset(const MyStrMap* map);

// The map whose table is at `table_offset` in `arena` (a loaded arena, or a
// handle rebuilt from a saved offset). Returns 1 and fills `map`; returns 0
// with mymem_last_error set and `map` untouched when the bytes there are not
// a table this build understands, or name a key outside the arena's used
// bytes.
uint32_t mystr_map_load(MyStrMap* map, MyArena* arena, MyOffset table_offset);

// The number of entries.
static inline uint32_t mystr_map_len(const MyStrMap* map) {

    return map->count.v;
}

// 1 if the map has no entries, else 0.
static inline uint32_t mystr_map_empty(const MyStrMap* map) {

    return map->count.v == 0;
}

// 1 if `key` is in the map; on a hit `*out` is its value (when `out` is not
// NULL). 0 if it is not, leaving `*out` alone and setting no message.
// `value` is a MyStrMapValue: mystr_map_value(42) makes one.
uint32_t mystr_map_get(const MyStrMap* map, const MyStr* key,
                       MyStrMapValue* out);

// The same for bytes that are not a MyStr (a field from a split, a slice
// from a trim). The bytes are hashed here, once, as mystr_hash would.
// Nothing is kept: `key` may point anywhere for the length of the call.
uint32_t mystr_map_get_view(const MyStrMap* map, const MyStrView* key,
                            MyStrMapValue* out);

// Give `key` the value `value`, adding it when the key is new and replacing
// the value when it is there. Returns 1, or 0 (see mymem_last_error) when
// the arena cannot take the entry or a bigger table; then the map is
// unchanged.
uint32_t mystr_map_put(MyStrMap* map, const MyStr* key, MyStrMapValue value);

// Make room for `count` entries in all, so that many puts never grow the
// table (what std::unordered_map::reserve does). Returns 1, or 0 (see
// mymem_last_error) when the arena cannot take the table; then the map is
// unchanged. A map already that large is left alone.
uint32_t mystr_map_reserve(MyStrMap* map, uint32_t count);

// Remove `key`: 1 if an entry was removed, 0 if the key was not there (a
// miss is not an error). The slots after the hole move back to close it, so
// no empty mark is left behind.
uint32_t mystr_map_remove(MyStrMap* map, const MyStr* key);

// The first occupied slot, or "none" when the map is empty.
MyStrMapIt mystr_map_first(const MyStrMap* map);

// The occupied slot after `it`, or "none" at the end. Pass "none" to start
// over at the first.
MyStrMapIt mystr_map_next(const MyStrMap* map, MyStrMapIt it);

// The key and the value that `it` names. `key` is the string in the map's
// arena: its pointer lives as long as that string does, but the slot it was
// found in does not survive a put or a remove. Returns 1, or 0 (leaving
// both out-parameters alone) when `it` is not an occupied slot of `map`.
uint32_t mystr_map_it_key(const MyStrMap* map, MyStrMapIt it,
                          const MyStr** key);
uint32_t mystr_map_it_value(const MyStrMap* map, MyStrMapIt it,
                            MyStrMapValue* value);

// --- Walking every entry -----------------------------------------------------
//
// A map is a flat slot array with an occupancy bitmap (one bit per slot), so
// the walk jumps straight from one occupied slot to the next: a word of 64
// slots is tested at once and a bit scan names the entry. That makes the
// walk cost follow the entries, not the table's size. Start with
// mystr_map_walk_begin, then call mystr_map_walk_next until it returns 0.
// The call is inline: the loop body is in the header with no per-entry call.
// A cursor is valid until the map's next put or remove.
//
// The cursor holds the parts of the table it walks, so the loop does not look
// the map up again for every entry.
typedef struct MyStrMapWalk {
    const MyStrMapSlot* entries;
    const uchar* base;
    const uint64_t* bits;
    uint64_t left;
    uint32_t word;
    uint32_t words;
} MyStrMapWalk;

// Start a walk. 1 if the map has a table (even an empty one), 0 if it has no
// table yet; the cursor then yields nothing.
uint32_t mystr_map_walk_begin(const MyStrMap* map, MyStrMapWalk* walk);

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#pragma intrinsic(_BitScanForward64)
static inline uint32_t mystr_map_low_bit(uint64_t m) {

    unsigned long i = 0;
    _BitScanForward64(&i, m);
    return (uint32_t)i;
}
#else
static inline uint32_t mystr_map_low_bit(uint64_t m) {

    return (uint32_t)__builtin_ctzll(m);
}
#endif

// The next entry: `key`, `value` and the slot index it came from. Returns 1
// for an entry and 0 at the end (leaving the out-parameters alone).
static inline uint32_t mystr_map_walk_next(MyStrMapWalk* walk,
                                           const MyStr** key,
                                           MyStrMapValue* value,
                                           MyStrMapIt* it) {

    if (walk->left == 0) {
        do {
            ++walk->word;
            if (walk->word >= walk->words) {
                return 0;
            }
            walk->left = walk->bits[walk->word];
        } while (walk->left == 0);
    }
    const uint64_t bits = walk->left;
    walk->left = bits & (bits - 1u);
    const uint32_t at = walk->word * 64u + mystr_map_low_bit(bits);
    const MyStrMapSlot* s = &walk->entries[at];
    *key = (const MyStr*)(const void*)(walk->base + s->key_offset);
    *value = s->value;
    if (it != NULL) {
        *it = mystr_map_it(at);
    }
    return 1;
}

#ifdef __cplusplus
}
#endif
