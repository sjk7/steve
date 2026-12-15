#include "mystr_map.h"
#include "mystr_private.h"
#include "mymem_private.h"
#include <stdio.h>
#include <string.h>

// The table in the arena. It has no pointers: a slot names its key by the
// key's offset, so the whole thing saves and loads with the arena. hash is
// the key's cached mystr_hash, read from its header, so a lookup does not
// hash the key's bytes again. 0 in hash means an empty slot, because a real
// hash is never 0 (see mystr_hash_fold). The slot layout is in mystr_map.h,
// where the inline walk reads it.

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
// The slots, then one occupancy bit per slot: a word per 64 slots, 0 bit
// empty, 1 bit occupied. Walking follows the bits a word at a time (one
// ctz per entry) instead of testing every slot's hash, so a sparse table
// still iterates at the speed of its entries.
typedef struct MyStrMapTable {
    uint32_t magic; // MYSTR_MAP_MAGIC
    uint32_t slots; // a power of two
    uint32_t count; // entries in use
    uint32_t reserved;
    MyStrMapSlot entries[];
} MyStrMapTable;
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

// "MSM2": the {hash, offset, value} slots plus the occupancy bitmap. A
// different layout gets a new value, so a table loaded from an old save is
// refused rather than misread.
#define MYSTR_MAP_MAGIC 0x324D534Du
#define MYSTR_MAP_MIN 16u

// Slots are followed by `bits_for(slots)` bitmap words. Kept in a helper so
// the table's size and the walk's word count can never disagree.
static size_t map_bit_words(uint32_t slots) {

    return ((size_t)slots + 63u) / 64u;
}

static size_t map_table_bytes(uint32_t slots) {

    return sizeof(MyStrMapTable) + (size_t)slots * sizeof(MyStrMapSlot) +
           map_bit_words(slots) * sizeof(uint64_t);
}

static uint64_t* table_bits(MyStrMapTable* t) {

    return (uint64_t*)(void*)(t->entries + t->slots);
}

static const uint64_t* table_bits_const(const MyStrMapTable* t) {

    return (const uint64_t*)(const void*)(t->entries + t->slots);
}

static void bit_set(uint64_t* bits, uint32_t slot) {

    bits[slot >> 6] |= 1ull << (slot & 63u);
}

static void bit_clear(uint64_t* bits, uint32_t slot) {

    bits[slot >> 6] &= ~(1ull << (slot & 63u));
}

// Internal single-member types: the hash, a key's offset, a key's length and
// a slot index are all uint32_t, and passing one where another belongs would
// silently corrupt a probe. Wrapping them costs nothing (same size and
// calling convention) and lets the compiler reject the swap.
typedef struct MyStrMapHash {
    uint32_t v;
} MyStrMapHash;

typedef struct MyStrMapKeyOffset {
    uint32_t v;
} MyStrMapKeyOffset;

typedef struct MyStrMapLen {
    uint32_t v;
} MyStrMapLen;

typedef struct MyStrMapSlotIndex {
    uint32_t v;
} MyStrMapSlotIndex;

static MyStrMapHash map_hash(uint32_t v) {

    MyStrMapHash h;
    h.v = v;
    return h;
}

static MyStrMapKeyOffset map_key_offset(uint32_t v) {

    MyStrMapKeyOffset o;
    o.v = v;
    return o;
}

static MyStrMapLen map_len(uint32_t v) {

    MyStrMapLen n;
    n.v = v;
    return n;
}

static MyStrMapSlotIndex map_slot(uint32_t v) {

    MyStrMapSlotIndex i;
    i.v = v;
    return i;
}

static const uchar* arena_bytes(const MyStrMap* map) {

    return mymem_arena_get_data(map->arena);
}

static MyStrMapTable* table_at(const MyStrMap* map) {

    return mymem_offset_valid(map->table_offset)
               ? (MyStrMapTable*)(void*)(arena_bytes(map) + map->table_offset.v)
               : NULL;
}

static uint32_t table_mask(const MyStrMapTable* t) { return t->slots - 1; }

static const MyStr* slot_key(const MyStrMap* map, const MyStrMapTable* t,
                             MyStrMapSlotIndex i) {

    return (const MyStr*)(const void*)(arena_bytes(map) +
                                       t->entries[i.v].key_offset);
}

// 1 if slot `i` of `t` holds `hash` and exactly the bytes `text` of `len`.
// Called only after the slot's hash matched, so the key's bytes are read
// only for a real match or a hash collision (never on a miss).
static int slot_matches(const MyStrMap* map, const MyStrMapTable* t,
                        MyStrMapSlotIndex i, const char* text,
                        MyStrMapLen len) {

    const MyStr* there = slot_key(map, t, i);
    if (there->head.len != len.v) {
        return 0;
    }
    return mystr_bytes_equal(there->bytes, text, len.v) != 0;
}

// The slot holding `hash` and `(text, len)` in `t`, or `t->slots` if the key
// is not there. A probe reads a slot's hash before a key's bytes, so a miss
// never touches a key's memory.
static MyStrMapSlotIndex slot_find(const MyStrMap* map, const MyStrMapTable* t,
                                   MyStrMapHash hash, const char* text,
                                   MyStrMapLen len) {

    const uint32_t mask = table_mask(t);
    uint32_t i = hash.v & mask;
    while (t->entries[i].hash != 0) {
        if (t->entries[i].hash == hash.v &&
            slot_matches(map, t, map_slot(i), text, len)) {
            return map_slot(i);
        }
        i = (i + 1) & mask;
    }
    return map_slot(t->slots);
}

static MyStrMapHash key_hash(const MyStr* s) {

    return map_hash((uint32_t)mystr_hash(s));
}

// A new zeroed table of `slots` in `arena`, or NULL (see mymem_last_error).
static MyStrMapTable* new_table(MyArena* arena, uint32_t slots) {

    MyStrMapTable* t = (MyStrMapTable*)mymem_arena_push_zero(
        arena,
        map_table_bytes(slots),
        mymem_count(1),
        mymem_align((uint32_t)MYMEM_ALIGNOF(MyStrMapTable)));
    if (t != NULL) {
        t->magic = MYSTR_MAP_MAGIC;
        t->slots = slots;
    }
    return t;
}

// Insert into a slot whose key is known to be absent.
static void table_put_raw(MyStrMapTable* t, MyStrMapHash hash,
                          MyStrMapKeyOffset key_offset, MyStrMapValue value) {

    const uint32_t mask = table_mask(t);
    uint32_t i = hash.v & mask;
    while (t->entries[i].hash != 0) {
        i = (i + 1) & mask;
    }
    t->entries[i].hash = hash.v;
    t->entries[i].key_offset = key_offset.v;
    t->entries[i].value = value;
    bit_set(table_bits(t), i);
    ++t->count;
}

// Grow the table to twice its size and move every entry into the new one.
// The old table stays in the arena (an arena never frees); the map now names
// the new one. Returns 1, or 0 and leaves the map unchanged if the new table
// does not fit.
static uint32_t grow_table(MyStrMap* map) {

    MyStrMapTable* old = table_at(map);
    const uint32_t slots = old != NULL ? old->slots * 2 : MYSTR_MAP_MIN;
    if (old != NULL && slots <= old->slots) {
        (void)mymem_fail("cannot grow a string map past %u slots", slots);
        return 0;
    }
    MyStrMapTable* grown = new_table(map->arena, slots);
    if (grown == NULL) {
        return 0;
    }
    if (old != NULL) {
        for (uint32_t i = 0; i < old->slots; ++i) {
            if (old->entries[i].hash != 0) {
                table_put_raw(grown,
                              map_hash(old->entries[i].hash),
                              map_key_offset(old->entries[i].key_offset),
                              old->entries[i].value);
            }
        }
    }
    map->table_offset = mymem_offset(
        (uint32_t)((const uchar*)grown - arena_bytes(map)));
    return 1;
}

uint32_t mystr_map_init(MyStrMap* map, MyArena* arena) {

    map->arena = arena;
    map->table_offset = mymem_offset_none();
    map->count.v = 0;
    return 1;
}

MyOffset mystr_map_offset(const MyStrMap* map) { return map->table_offset; }

// A loaded table is trusted only after every slot is shown to be right: a
// whole string at an aligned offset, a NUL after its bytes, and a hash that
// matches the string's own. A bad offset in the file would be read as a
// pointer by the probe, so it is refused here rather than believed.
static int table_holds(const MyStrMap* map, const MyStrMapTable* t,
                       MyOffset table_offset) {

    const uint32_t used = mymem_arena_get_used(map->arena);
    if (table_offset.v >= used ||
        (uint64_t)table_offset.v + sizeof(MyStrMapTable) > used) {
        return 0;
    }
    if ((uint64_t)map_table_bytes(t->slots) > used - table_offset.v) {
        return 0;
    }
    const uint64_t* bits = table_bits_const(t);
    const size_t words = map_bit_words(t->slots);
    for (size_t w = 0; w < words; ++w) {
        const uint64_t tail = w + 1 == words && (t->slots & 63u) != 0
                                  ? (1ull << (t->slots & 63u)) - 1ull
                                  : ~0ull;
        if ((bits[w] & ~tail) != 0) {
            return 0; // a bit past the last slot
        }
    }
    uint32_t occupied = 0;
    for (uint32_t i = 0; i < t->slots; ++i) {
        const MyStrMapSlot* slot = &t->entries[i];
        const uint32_t bit = (uint32_t)((bits[i >> 6] >> (i & 63u)) & 1u);
        if (slot->hash == 0) {
            if (bit != 0) {
                return 0; // an occupied bit on an empty slot
            }
            continue;
        }
        if (bit == 0) {
            return 0; // a filled slot with no occupied bit
        }
        ++occupied;
        if (slot->key_offset >= used ||
            slot->key_offset % (uint32_t)MYMEM_ALIGNOF(MyStr) != 0) {
            return 0;
        }
        const MyStr* key = (const MyStr*)(const void*)(arena_bytes(map) +
                                                       slot->key_offset);
        if ((uint64_t)slot->key_offset + sizeof(MyStr) + 1 > used ||
            key->head.len >
                used - slot->key_offset - (uint32_t)sizeof(MyStr) - 1) {
            return 0;
        }
        const char* nul = (const char*)key + sizeof(MyStr) + key->head.len;
        if (*nul != '\0') {
            return 0;
        }
        if (mystr_hash(key) != slot->hash) {
            return 0;
        }
    }
    return occupied == t->count;
}

uint32_t mystr_map_load(MyStrMap* map, MyArena* arena, MyOffset offset) {

    if (!mymem_offset_valid(offset)) {
        (void)mymem_fail("cannot load a string map: no table to load");
        return 0;
    }
    const uint32_t used = mymem_arena_get_used(arena);
    if (offset.v >= used || (uint64_t)offset.v + sizeof(MyStrMapTable) > used) {
        (void)mymem_fail("cannot load a string map: table at offset %u is "
                         "not inside the arena",
                         offset.v);
        return 0;
    }
    const MyStrMapTable* t =
        (const MyStrMapTable*)(const void*)(mymem_arena_get_data(arena) +
                                            offset.v);
    if (t->magic != MYSTR_MAP_MAGIC || t->slots < MYSTR_MAP_MIN ||
        (t->slots & (t->slots - 1)) != 0) {
        (void)mymem_fail("cannot load a string map: the table at offset %u "
                         "is not a string map table",
                         offset.v);
        return 0;
    }
    MyStrMap probe;
    probe.arena = arena;
    probe.table_offset = offset;
    probe.count.v = t->count;
    if (!table_holds(&probe, t, offset)) {
        (void)mymem_fail("cannot load a string map: the table at offset %u "
                         "names a key that is not in the arena",
                         offset.v);
        return 0;
    }
    *map = probe;
    return 1;
}

uint32_t mystr_map_get(const MyStrMap* map, const MyStr* key,
                       MyStrMapValue* out) {

    const MyStrMapTable* t = table_at(map);
    if (t == NULL) {
        return 0;
    }
    const MyStrMapSlotIndex i = slot_find(
        map, t, key_hash(key), key->bytes, map_len(key->head.len));
    if (i.v == t->slots) {
        return 0;
    }
    if (out != NULL) {
        *out = t->entries[i.v].value;
    }
    return 1;
}

uint32_t mystr_map_get_view(const MyStrMap* map, const MyStrView* key,
                            MyStrMapValue* out) {

    const MyStrMapTable* t = table_at(map);
    if (t == NULL) {
        return 0;
    }
    const char* text = (const char*)key->data;
    const MyStrMapSlotIndex i = slot_find(
        map,
        t,
        map_hash(mystr_hash_bytes(text, key->len)),
        text,
        map_len(key->len));
    if (i.v == t->slots) {
        return 0;
    }
    if (out != NULL) {
        *out = t->entries[i.v].value;
    }
    return 1;
}

uint32_t mystr_map_put(MyStrMap* map, const MyStr* key, MyStrMapValue value) {

    const MyStrMapHash hash = key_hash(key);
    MyStrMapTable* t = table_at(map);
    if (t != NULL) {
        const MyStrMapSlotIndex i = slot_find(
            map, t, hash, key->bytes, map_len(key->head.len));
        if (i.v != t->slots) {
            t->entries[i.v].value = value;
            return 1;
        }
        // A put that would take the load factor past 80% grows first, so
        // the new entry goes straight into the bigger table. The higher
        // ceiling keeps the table half the size at 50,000 entries (65,536
        // slots instead of 131,072), which is what makes iteration fast;
        // linear probing still keeps lookups within a few probes.
        if ((uint64_t)(t->count + 1) * 10 >= (uint64_t)t->slots * 8) {
            if (!grow_table(map)) {
                return 0;
            }
            t = table_at(map);
        }
    } else if (!grow_table(map)) {
        return 0;
    } else {
        t = table_at(map);
    }
    const MyStrMapKeyOffset key_offset = map_key_offset(
        (uint32_t)((const uchar*)key - arena_bytes(map)));
    table_put_raw(t, hash, key_offset, value);
    map->count.v = t->count;
    return 1;
}

// Close the hole at `hole` by moving the run of slots after it back where
// they belong. A slot moves into the hole when its home does not lie strictly
// between them: its probe run passed through the hole, so it would otherwise
// be looked for there and found late. A slot whose home does lie between
// stays put, and the hole advances to it. The walk stops at the first empty
// slot: no slot past an empty one can have probed back here.
static void backshift(MyStrMapTable* t, MyStrMapSlotIndex hole) {

    const uint32_t mask = table_mask(t);
    uint32_t hole_at = hole.v;
    uint32_t scan = (hole_at + 1) & mask;
    while (t->entries[scan].hash != 0) {
        const uint32_t home = t->entries[scan].hash & mask;
        // The slot belongs before the hole when its home is closer to the
        // hole than to the slot, walking forward: then the hole lies in the
        // middle of its probe run, so it moves into the hole and the hole
        // becomes the slot's old position.
        if (((hole_at - home) & mask) < ((scan - home) & mask)) {
            uint64_t* bits = table_bits(t);
            t->entries[hole_at] = t->entries[scan];
            t->entries[scan].hash = 0;
            bit_set(bits, hole_at);
            bit_clear(bits, scan);
            hole_at = scan;
        }
        scan = (scan + 1) & mask;
    }
}

uint32_t mystr_map_remove(MyStrMap* map, const MyStr* key) {

    MyStrMapTable* t = table_at(map);
    if (t == NULL) {
        return 0;
    }
    const MyStrMapSlotIndex i = slot_find(
        map, t, key_hash(key), key->bytes, map_len(key->head.len));
    if (i.v == t->slots) {
        return 0;
    }
    t->entries[i.v].hash = 0;
    bit_clear(table_bits(t), i.v);
    backshift(t, i);
    --t->count;
    --map->count.v;
    return 1;
}

uint32_t mystr_map_walk_begin(const MyStrMap* map, MyStrMapWalk* walk) {

    const MyStrMapTable* t = table_at(map);
    walk->entries = t != NULL ? t->entries : NULL;
    walk->base = arena_bytes(map);
    walk->bits = t != NULL ? table_bits_const(t) : NULL;
    walk->left = 0;
    walk->word = 0xFFFFFFFFu;
    walk->words = t != NULL ? (uint32_t)map_bit_words(t->slots) : 0;
    return t != NULL ? 1u : 0u;
}

// The first occupied slot at or after `from` (or "none"), through the
// occupancy bitmap: a word per 64 slots, a bit scan per entry.
static MyStrMapIt map_bit_find(const MyStrMapTable* t, uint32_t from) {

    if (t == NULL || from >= t->slots) {
        return mystr_map_it_none();
    }
    const uint64_t* bits = table_bits_const(t);
    const uint32_t words = (uint32_t)map_bit_words(t->slots);
    uint32_t w = from >> 6;
    uint64_t b = bits[w];
    const uint32_t in_word = from & 63u;
    if (in_word != 0) {
        b &= ~0ull << in_word;
    }
    while (b == 0) {
        ++w;
        if (w >= words) {
            return mystr_map_it_none();
        }
        b = bits[w];
    }
    return mystr_map_it(w * 64u + mystr_map_low_bit(b));
}

MyStrMapIt mystr_map_first(const MyStrMap* map) {

    return map_bit_find(table_at(map), 0);
}

MyStrMapIt mystr_map_next(const MyStrMap* map, MyStrMapIt it) {

    const MyStrMapTable* t = table_at(map);
    if (t == NULL) {
        return mystr_map_it_none();
    }
    if (!mystr_map_it_found(it)) {
        return map_bit_find(t, 0);
    }
    return map_bit_find(t, it.v + 1u);
}

uint32_t mystr_map_it_key(const MyStrMap* map, MyStrMapIt it,
                          const MyStr** key) {

    const MyStrMapTable* t = table_at(map);
    if (t == NULL || !mystr_map_it_found(it) || it.v >= t->slots ||
        t->entries[it.v].hash == 0) {
        return 0;
    }
    *key = slot_key(map, t, map_slot(it.v));
    return 1;
}

uint32_t mystr_map_it_value(const MyStrMap* map, MyStrMapIt it,
                            MyStrMapValue* value) {

    const MyStrMapTable* t = table_at(map);
    if (t == NULL || !mystr_map_it_found(it) || it.v >= t->slots ||
        t->entries[it.v].hash == 0) {
        return 0;
    }
    *value = t->entries[it.v].value;
    return 1;
}
