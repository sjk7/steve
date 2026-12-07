#include "mystr.h"
#include "mystr_private.h"
#include "mymem_private.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A loaded arena holds copies of strings from the arena they were made in,
// so their recorded id is the old one. The check that matters after a load
// is that the pointer is inside this arena with room for the header and the
// NUL; the recorded id catches a live pointer from a different arena.
static int in_arena(const MyArena* arena, const MyStr* s) {

    // A string's bytes end at the arena's used bytes or before, and its
    // header plus those bytes must all be inside. The bound is compared as
    // offsets from the arena's start so no pointer arithmetic can wrap.
    //
    // `s` may point anywhere in the arena, including a byte that is not a
    // string's start (mystr_at is asked to prove exactly that). The header
    // is therefore read with memcpy, which has no alignment requirement, not
    // by dereferencing `s`: a misaligned header must be reported as "not a
    // string", not read as a MyStr.
    const uintptr_t base = (uintptr_t)mymem_arena_get_data(arena);
    const uintptr_t at = (uintptr_t)s;
    const u32 used = mymem_arena_get_used(arena);
    if (s == NULL || at < base || at - base >= used) {
        return 0;
    }
    const u32 off = (u32)(at - base);
    // Header, bytes and the NUL must all be used bytes of this arena.
    if (off + sizeof(MyStr) + 1 > used) {
        return 0;
    }
    // Address each byte through `at`, not through `s`: `s` names a MyStr but
    // may be misaligned, and even &s->len would be member access through it.
    u32 len = 0;
    memcpy(&len, (const void*)at, sizeof len);
    if (len > used - off - (u32)sizeof(MyStr) - 1) {
        return 0;
    }
    const uintptr_t nul_at = at + sizeof(MyStr) + len;
    char nul = 0;
    memcpy(&nul, (const void*)nul_at, 1);
    return nul == '\0';
}

// Room for the header, `n` bytes, and the NUL, aligned for the header.
// Reserves a string of exactly `n` bytes. The caller fills the bytes and
// calls finish.
static MyStr* alloc(MyArena* arena, size_t n) {

    if ((u64)n > (u64)MYMEM_MAX_SIZE - sizeof(MyStr) - 1) {
        return NULL;
    }
    return (MyStr*)mymem_arena_push(
        arena, sizeof(MyStr) + n + 1, 1, (u32)MYMEM_ALIGNOF(MyStr));
}

static MyStr* finish(MyArena* arena, MyStr* s, u32 n) {

    s->len = n;
    s->hash = 0;
    s->arena = mymem_arena_id(arena);
    s->bytes[n] = '\0';
    return s;
}

// The string's length, if it starts within `n` bytes of `s` and has a NUL
// within n. memchr finds the NUL with a vectorised scan; a byte-at-a-time
// loop cost 1.8 ns against 0.5 for an 8-byte piece, on a call that is on the
// path of every string made.
static size_t bounded_len(const char* s, size_t n) {

    // memchr is an out-of-line call whose cost is the call, not the scan: it
    // measures the same for 8 bytes as for 64. A byte loop for short inputs
    // was tried and was consistently *slower* (6.9-7.4 ns against 6.2-7.1 for
    // mystr_new_n at 8 bytes), so memchr stays.
    const char* const nul = (const char*)memchr(s, '\0', n);
    return nul != NULL ? (size_t)(nul - s) : n;
}

// Store `len` bytes that are known to contain no NUL, so nothing is scanned.
// This is the whole body of new_n; the scan that decides `len` lives in the
// callers. Measured at 8 bytes: scanning with memchr cost 2.05 ns of a 3.95 ns
// call, over half of it, because bounded_len has to look for a NUL the caller
// already knew about.
static MyStr* new_exact(MyArena* arena, const char* s, size_t len) {

    // One push, then the bytes and the header written in place. The space is
    // pushed uninitialised and filled below, so the inline fast path (which
    // skips the commit check, alignment padding and error formatting when the
    // room is already committed) does exactly what this needs.
    //
    // The size is rounded up so the NEXT string starts aligned. A MyStr is
    // 12 bytes of header, the bytes, then a NUL: that is 4-aligned only when
    // len is 3 mod 4, so three strings in four used to leave the top
    // misaligned and every later push paid a padded memset. Rounding costs at
    // most 3 bytes of slack and takes the padding off the hot path.
    const size_t need = (sizeof(MyStr) + len + 1 + 3) & ~(size_t)3;
    // The size is a multiple of 4 and align is 4, so no padding can be
    // needed: the aligned fast path skips working it out.
    int fast = 0;
    MyStr* out = (MyStr*)mymem_arena_push_fast_aligned(arena, need, &fast);
    if (out == NULL) {
        return NULL; // the slow path set the message
    }
    // Exactly one word moves without a memcpy call. A memcpy with a runtime
    // size cannot be inlined, and at 8 bytes the call and its prologue cost
    // more than the copy itself. Only len == 8 qualifies: the load must not
    // read past what the caller promised, and it may promise as little as len
    // bytes with no NUL, so reading 8 from a shorter `s` is out of bounds.
    // Interleaved A/B of the same binary: 6.2-7.1 -> 4.6-5.0 ns per string at
    // 8 bytes, and no change at 64 (11.2-12.0 either way).
    if (len == 8) {
        u64 v = 0;
        memcpy(&v, s, 8);
        memcpy(out->bytes, &v, 8);
    } else if (len != 0) {
        memcpy(out->bytes, s, len);
    }
    out->len = (u32)len;
    out->hash = 0;
    out->arena = mymem_arena_id(arena);
    out->bytes[len] = '\0';
    return out;
}

MyStr* mystr_new_n(MyArena* arena, const char* s, size_t n) {

    return new_exact(arena, s, bounded_len(s, n));
}

MyStr* mystr_new_exact(MyArena* arena, const char* s, size_t n) {

    return new_exact(arena, s, n);
}

MyStr* mystr_new(MyArena* arena, const char* s) {

    // strlen already found the length and the NUL, so skip new_n's rescan of
    // the same bytes and store straight away with the exact length.
    return new_exact(arena, s, strlen(s));
}

// A formatted string first tries to fit here (on the stack), so the common
// short case needs one vsnprintf, not two. Output at least this long falls
// back to measuring, then formatting into the arena.
#define MYSTR_FMT_STACK 256

MyStr* mystr_fmt(MyArena* arena, const char* fmt, ...) {

    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt);

    // Fast path: one vsnprintf, straight into the arena. Reserve room for the
    // largest short result, format into it, then give back what was not used.
    // Formatting into a stack buffer and copying cost a second pass over the
    // bytes: 68 -> 61 ns per string for "item %ld;", and one buffer fewer.
    const u32 mark = mymem_arena_get_used(arena);
    MyStr* quick = alloc(arena, MYSTR_FMT_STACK);
    if (quick == NULL) {
        va_end(args);
        return NULL; // the slow path set the message
    }
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list once;
    va_copy(once, args);
    const int short_len = vsnprintf(
        quick->bytes, (size_t)MYSTR_FMT_STACK + 1, fmt, once);
    va_end(once);
    if (short_len >= 0 && (size_t)short_len <= MYSTR_FMT_STACK) {
        // Trim the reservation to what was written, keeping the rounding that
        // alloc applies so the next push stays aligned. The target is taken
        // from the string's own start, not from a difference of two rounded
        // sizes: the reserve and the trim must agree exactly or the trim eats
        // bytes that were written.
        // The string's start is the mark plus whatever padding push added to
        // reach the header alignment, so derive it from the pointer alloc
        // returned rather than recomputing push's arithmetic here.
        const u32 start = (u32)((uintptr_t)quick -
                                (uintptr_t)mymem_arena_get_data(arena));
        const u32 keep = (u32)((sizeof(MyStr) + (size_t)short_len + 1 + 3) &
                               ~(size_t)3);
        mymem_arena_pop_to(arena, (size_t)start + keep);
        (void)mark;
        finish(arena, quick, (u32)short_len);
        va_end(args);
        return quick;
    }
    if (short_len < 0) {
        va_end(args);
        return NULL; // malformed format
    }

    // Long path: it did not fit, so measure with the original args and format
    // straight into the arena. (Rare: only for output >= MYSTR_FMT_STACK.)
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list measure;
    va_copy(measure, args);
    const int len = vsnprintf(NULL, 0, fmt, measure);
    va_end(measure);
    if (len < 0) {
        va_end(args);
        return NULL;
    }
    MyStr* out = alloc(arena, (size_t)len);
    if (out != NULL) {
        vsnprintf(out->bytes, (size_t)len + 1, fmt, args);
        finish(arena, out, (u32)len);
    }
    va_end(args);
    return out;
}

MySlice* mystr_slice(MyArena* arena, const MyStr* s) {

    return mymem_slice_view(arena, s->bytes, s->len);
}

int mystr_eq(const MyStr* a, const MyStr* b) {

    // Interning hands out one pointer per distinct string, so equal pointers
    // are equal strings. The length test then rules out most of the rest
    // before any bytes are read.
    if (a == b) {
        return 1;
    }
    return a->len == b->len &&
           (a->len == 0 || memcmp(a->bytes, b->bytes, a->len) == 0);
}

int mystr_cmp(const MyStr* a, const MyStr* b) {

    // Only the sign is promised, so memcmp's value can go straight out
    // instead of being folded to -1/1: that saves a branch, and qsort and
    // every other comparator only test the sign anyway.
    //
    // Different lengths answer it without reading a byte, and sorting by
    // length first groups a string set by size, which is what a sorted set
    // wants. Comparing the shorter prefix first cost 1.3 ns against 0.5 on
    // 64-byte strings that differ only in length.
    if (a->len != b->len) {
        return a->len < b->len ? -1 : 1;
    }
    // Interning hands out one pointer per distinct string, so equal pointers
    // mean equal strings and there is nothing to compare.
    if (a == b || a->len == 0) {
        return 0;
    }
    return memcmp(a->bytes, b->bytes, a->len);
}

int mystr_cmp_qsort(const void* a, const void* b) {

    return mystr_cmp(*(const MyStr* const*)a, *(const MyStr* const*)b);
}

// FNV-1a over 64-bit words, with each word avalanched before it is folded in.
// Result 0 is mapped to 1, so 0 means "not computed yet".
//
// The textbook form mixes one byte per multiply, so every byte waits on the
// multiply before it: measured 42 ns for 64 bytes, which was most of the cost
// of a cold mystr_hash. Hashing a word at a time removes the dependency chain,
// but xor-ing a raw word and multiplying once is not enough mixing - measured
// bucket occupancy fell far below the old form (max 84 per bucket against 12),
// and that is exactly what interning does not tolerate. Running each word
// through a 64-bit finalizer first restores the distribution (max 14, no
// collisions between strings that differ only in length) at 2.7 ns for the
// same 64 bytes.
//
// Hashes differ from the old form. Nothing persists them, so that is fine.
static u64 mix64(u64 h) {

    h ^= h >> 33;
    h *= 0xFF51AFD7ED558CCDu;
    h ^= h >> 33;
    h *= 0xC4CEB9FE1A85EC53u;
    h ^= h >> 33;
    return h;
}

static u32 hash_of(const char* s, u32 n) {

    u64 h = 0xcbf29ce484222325u;
    u32 i = 0;
    for (; i + 8 <= n; i += 8) {
        u64 w = 0;
        memcpy(&w, s + i, 8); // alignment-safe
        h ^= mix64(w);
        h *= 0x100000001b3u;
        h ^= h >> 32;
    }
    for (; i < n; ++i) {
        h ^= (uchar)s[i];
        h *= 0x100000001b3u;
    }
    return (u32)(h ^ (h >> 32)) | 1u;
}

u64 mystr_hash(const MyStr* s) {

    // A MyStr is exposed as const, but its hash is a cache: fill it in once.
    MyStr* m = (MyStr*)s;
    if (m->hash == 0) {
        m->hash = hash_of(m->bytes, m->len);
    }
    return m->hash;
}

MyResult mystr_offset_of(const MyArena* arena, const MyStr* s) {

    if (!in_arena(arena, s)) {
        // Pass a pointer that cannot be in the arena: the message says so.
        return mymem_arena_offset_of(arena, (const void*)(uintptr_t)1);
    }
    return mymem_arena_offset_of(arena, s);
}

const MyStr* mystr_at(const MyArena* arena, u32 offset) {

    const void* p = mymem_arena_at(arena, offset);
    if (p == NULL) {
        mymem_arena_offset_of(arena, (const void*)(uintptr_t)-1);
        return NULL;
    }
    const MyStr* s = (const MyStr*)p;
    if (!in_arena(arena, s)) {
        // Not where a string starts: make the message say so, instead of
        // mymem's (which would be about the offset).
        mymem_arena_offset_of(arena, (const void*)(uintptr_t)1);
        return NULL;
    }
    return s;
}

// --- Interning ---------------------------------------------------------------
//
// One copy of each string per arena. The index is a table of offsets (no
// pointers) in the arena, so it saves and loads with it.
//
// Finding the table later is the hard part: the arena has no free list. The
// answer is to keep the table at the very top of the arena: every intern
// call pushes its result, then a fresh table including it, so the last
// thing used is always the table. When anything else has been pushed since,
// the table is rebuilt from the strings, whose count is known: the strings
// are every MyStr in the arena, found by walking from the start. To avoid
// that walk in the common case, the table's offset is also kept in a small
// header pushed once, whose offset is remembered in a per-arena slot in the
// library's own table (below).

typedef struct MyStrTable {
    u32 magic; // MYSTR_TABLE_MAGIC; the newest table has the highest offset
    u32 slots; // a power of two
    u32 count;
    u32 entries[]; // offset of a MyStr, 0 for an empty slot
} MyStrTable;

#define MYSTR_TABLE_MAGIC 0x4C525354u // "TSRL" little-endian
#define MYSTR_TABLE_MIN 16u

// Where one arena's intern state is: one entry per arena that has interned.
// Kept in the library rather than the arena, because entries hold pointers
// and pointers cannot be saved. The list is per thread: each thread has its
// own, so two threads never touch the same entry and no lock is needed. A
// thread that interns in more than the fixed number of arenas gets another
// page of entries.
#define INTERN_PAGE 32u

typedef struct MyInternEntry {
    u32 arena_id;
    u32 offset; // where the state was pushed in that arena
} MyInternEntry;

typedef struct MyInternPage {
    MyInternEntry entries[INTERN_PAGE];
    u32 used;
    struct MyInternPage* next;
} MyInternPage;

static MYMEM_THREAD_LOCAL MyInternPage* intern_pages;

// This arena's intern state, if it already has one, else NULL.
//
// A slot recorded under this arena's id names this arena's state: an id is
// unique for its life and mymem_arena_load changes it, so a slot with another
// id belongs to another arena, or to this one before a load, and is skipped
// by its id alone. Its offset is never used, which matters because a fresh
// arena has committed nothing: another arena's offset could point at a page
// that is PROT_NONE and fault if read.
static MyInternState* state_at(MyArena* arena, u32 offset) {

    assert(offset + sizeof(MyInternState) <= mymem_arena_get_used(arena));
    MyInternState* state = (MyInternState*)(uintptr_t)mymem_arena_at(arena,
                                                                     offset);
    assert(state != NULL && state->magic == MYSTR_INTERN_MAGIC &&
           state->offset == offset);
    return state;
}

// Record `state` as this arena's intern state, under this arena's id, so
// later lookups find it by id alone. A state adopted after a load still
// records the id it was saved under; rewriting it here is what makes the id
// name this arena from now on.
static MyInternState* bind_state(MyArena* arena, MyInternState* state) {

    const u32 id = mymem_arena_id(arena);
    state->arena = id;
    if (intern_pages == NULL || intern_pages->used == INTERN_PAGE) {
        MyInternPage* page = (MyInternPage*)malloc(sizeof(MyInternPage));
        if (page == NULL) {
            return NULL;
        }
        page->used = 0;
        page->next = intern_pages;
        intern_pages = page;
    }
    intern_pages->entries[intern_pages->used].arena_id = id;
    intern_pages->entries[intern_pages->used].offset = state->offset;
    ++intern_pages->used;
    return state;
}

static MyInternState* find_state(MyArena* arena) {

    const u32 id = mymem_arena_id(arena);
    for (MyInternPage* p = intern_pages; p != NULL; p = p->next) {
        for (u32 i = 0; i < p->used; ++i) {
            if (p->entries[i].arena_id == id) {
                return state_at(arena, p->entries[i].offset);
            }
        }
    }
    return NULL;
}

// An arena just loaded: mymem_arena_load gave it a new id, and no slot of its
// own yet, but the bytes it now holds were written by the source arena and
// include that arena's state, at some offset within these used bytes, still
// recording the source's id. Find that state, checking it holds together at
// its offset, and bind it to this arena under the new id. An offset that does
// not hold a state is simply not it: the bytes are this arena's own and
// committed, just not all of them a state.
static MyInternState* adopt_state(MyArena* arena) {

    const u32 used = mymem_arena_get_used(arena);
    for (MyInternPage* p = intern_pages; p != NULL; p = p->next) {
        for (u32 i = 0; i < p->used; ++i) {
            const u32 offset = p->entries[i].offset;
            if (offset + sizeof(MyInternState) > used) {
                continue;
            }
            const MyInternState* state = (const MyInternState*)(uintptr_t)
                mymem_arena_at(arena, offset);
            if (state != NULL && state->magic == MYSTR_INTERN_MAGIC &&
                state->offset == offset) {
                return bind_state(arena, (MyInternState*)(uintptr_t)state);
            }
        }
    }
    return NULL;
}

static MyInternState* intern_state(MyArena* arena) {

    MyInternState* found = find_state(arena);
    if (found != NULL) {
        return found;
    }
    found = adopt_state(arena);
    if (found != NULL) {
        return found;
    }
    MyInternState* state = (MyInternState*)mymem_arena_push_zero(
        arena, sizeof(MyInternState), 1, (u32)MYMEM_ALIGNOF(MyInternState));
    if (state == NULL) {
        return NULL;
    }
    state->magic = MYSTR_INTERN_MAGIC;
    state->offset = (u32)mymem_arena_offset_of(arena, state).value;
    return bind_state(arena, state);
}

static MyStrTable* new_str_table(MyArena* arena, u32 slots) {

    MyStrTable* t = (MyStrTable*)mymem_arena_push_zero(
        arena,
        sizeof(MyStrTable) + (size_t)slots * sizeof(u32),
        1,
        (u32)MYMEM_ALIGNOF(MyStrTable));
    if (t != NULL) {
        t->magic = MYSTR_TABLE_MAGIC;
        t->slots = slots;
    }
    return t;
}

static u32 bucket(u32 hash, u32 slots) { return hash & (slots - 1); }

static void table_put(MyStrTable* t, const MyArena* arena, const MyStr* s) {

    u32 i = bucket(s->hash != 0 ? s->hash : (u32)mystr_hash(s), t->slots);
    while (t->entries[i] != 0) {
        i = (i + 1) & (t->slots - 1);
    }
    t->entries[i] = (u32)mymem_arena_offset_of(arena, s).value;
    ++t->count;
}

static MyStr* intern_in(MyArena* arena, const char* s, size_t n) {

    const size_t len = bounded_len(s, n);
    MyInternState* state = intern_state(arena);
    if (state == NULL) {
        return NULL;
    }
    const MyStrTable* t = state->table_offset != 0
                              ? (const MyStrTable*)mymem_arena_at(
                                    arena, state->table_offset)
                              : NULL;
    if (t != NULL) {
        const u32 h = (u32)hash_of(s, (u32)len);
        for (u32 i = bucket(h, t->slots); t->entries[i] != 0;
             i = (i + 1) & (t->slots - 1)) {
            const MyStr* there = mystr_at(arena, t->entries[i]);
            if (there != NULL && there->len == (u32)len &&
                memcmp(there->bytes, s, len) == 0) {
                return (MyStr*)there;
            }
        }
    }
    MyStr* made = mystr_new_n(arena, s, len);
    if (made == NULL) {
        return NULL;
    }
    // Copy the table out with one more entry: the old table stays as it was,
    // untouched, which keeps pointers to it valid for readers that have one.
    const u32 slots = t == NULL ? MYSTR_TABLE_MIN : t->slots;
    const u32 count = t == NULL ? 0 : t->count;
    const u32 wanted = (count + 1) * 10 >= slots * 7 ? slots * 2 : slots;
    MyStrTable* grown = new_str_table(arena, wanted);
    if (grown == NULL) {
        return NULL;
    }
    if (t != NULL) {
        for (u32 i = 0; i < t->slots; ++i) {
            const MyStr* there = t->entries[i] != 0
                                     ? mystr_at(arena, t->entries[i])
                                     : NULL;
            if (there != NULL) {
                table_put(grown, arena, there);
            }
        }
    }
    table_put(grown, arena, made);
    state->table_offset = (u32)mymem_arena_offset_of(arena, grown).value;
    return made;
}

MyStr* mystr_intern_n(MyArena* arena, const char* s, size_t n) {

    return intern_in(arena, s, n);
}

MyStr* mystr_intern(MyArena* arena, const char* s) {

    return intern_in(arena, s, strlen(s));
}

// --- Builders ----------------------------------------------------------------

MyStrBuilder* mystr_builder_begin(MyArena* arena) {

    // Every field is written here, so the space need not be zeroed first:
    // push_zero would memset 24 bytes that are then overwritten.
    MyStrBuilder* b = (MyStrBuilder*)mymem_arena_push(
        arena, sizeof(MyStrBuilder), 1, (u32)MYMEM_ALIGNOF(MyStrBuilder));
    if (b != NULL) {
        b->arena = arena;
        b->start = mymem_arena_get_used(arena);
        b->len = 0;
        b->failed.success = 1;
        b->failed.message = "";
        b->failed.value = 0;
        b->header = MYSTR_NO_RESERVED_HEADER;
        b->reserved = 0;
    }
    return b;
}

// The part of mystr_builder_add that can fail, kept out of line so the
// success path below needs no stack frame and no 24-byte MyResult return
// slot. A builder appends many short pieces; the prologue and the struct
// copy cost more than moving the bytes.
static MyResult builder_add_slow(MyStrBuilder* b) {

    if (b == NULL || b->arena == NULL) {
        return mymem_last_error();
    }
    // Already failed: report that, exactly as the check at the top of the
    // old single-function version did.
    if (!b->failed.success) {
        return b->failed;
    }
    b->failed = mymem_last_error();
    return b->failed;
}

MyResult mystr_builder_reserve(MyStrBuilder* b, size_t n) {

    if (b == NULL || b->arena == NULL) {
        return mymem_last_error();
    }
    if (!b->failed.success) {
        return b->failed;
    }
    // At least `n` bytes must land in committed room. On top of that end() has
    // to finish the string behind the builder's bytes, so the reservation also
    // covers the header, its alignment padding, and the NUL - and then the
    // header is laid down here, before any bytes, so end() has nothing to move.
    const size_t header = (size_t)sizeof(MyStr) + (size_t)MYMEM_ALIGNOF(MyStr);
    const MyResult r = mymem_arena_reserve(b->arena, n + 1 + header);
    if (!r.success) {
        b->failed = r;
        return r;
    }
    const int already_has_header = b->header != MYSTR_NO_RESERVED_HEADER;
    if (already_has_header || b->len != 0) {
        // The header can only go first while nothing has been added, and it
        // is laid down once: a second reserve would have to move the bytes.
        return r;
    }
    // Only the header is pushed here. The bytes follow it, and end() pushes
    // the NUL after them, so every byte finish() writes is a used byte.
    MyStr* const h = (MyStr*)mymem_arena_push(
        b->arena, sizeof(MyStr), 1, (u32)MYMEM_ALIGNOF(MyStr));
    if (h == NULL) {
        b->failed = mymem_last_error();
        return b->failed;
    }
    b->header = b->start;
    b->start = mymem_arena_get_used(b->arena); // the bytes begin after it
    // What is actually promised is the committed room from here to the arena's
    // committed top, which is at least the `n` asked for and may be more; the
    // header and NUL allowances are not part of it. Recording the room rather
    // than the request is what makes the unchecked append exact: it may spend
    // down to this ceiling and no further.
    b->reserved = mymem_arena_get_committed(b->arena) - b->start;
    return r;
}

// The append is the hottest call in the library and the compiler does not
// inline it on its own under LTO - the library has a call per append, which
// is most of its 3.6 ns against a 0.17 ns floor. always_inline moves the
// common path into the caller; the failure path stays out of line.
MYMEM_ALWAYS_INLINE static MyResult
builder_add_inline(MyStrBuilder* b, const void* data, size_t n) {

    if (b != NULL && b->arena != NULL && (b->failed.success != 0)) {
        // b->reserved is the committed room from the bytes' start, so an
        // append that fits inside it needs no bounds check and cannot fail.
        // The room is at least what reserve() was asked for, so a builder may
        // add more than it reserved and still take this path: the contract is
        // "at least n bytes", not "exactly n".
        if (b->header != MYSTR_NO_RESERVED_HEADER &&
            n <= (size_t)(b->reserved - b->len)) {
            if (n != 0) {
                mymem_arena_write_reserved(b->arena, data, n);
            }
            b->len += (u32)n;
            const MyResult good = {1, "", 0};
            return good;
        }
        if (n == 0 || mymem_arena_write_fast(b->arena, data, n)) {
            b->len += (u32)n;
            const MyResult good = {1, "", 0};
            return good;
        }
    }
    return builder_add_slow(b);
}

MyResult mystr_builder_add(MyStrBuilder* b, const void* data, size_t n) {

    return builder_add_inline(b, data, n);
}

MyResult mystr_builder_add_cstr(MyStrBuilder* b, const char* s) {

    return mystr_builder_add(b, s, strlen(s));
}

MyResult mystr_builder_add_str(MyStrBuilder* b, const MyStr* s) {

    return mystr_builder_add(b, s->bytes, s->len);
}

MyResult mystr_builder_add_slice(MyStrBuilder* b, const MySlice* s) {

    return mystr_builder_add(b, mymem_slice_data(s), mymem_slice_len(s));
}

MyResult mystr_builder_add_char(MyStrBuilder* b, char c) {

    return mystr_builder_add(b, &c, 1);
}

MyResult mystr_builder_add_fmt(MyStrBuilder* b, const char* fmt, ...) {

    if (b == NULL || b->arena == NULL) {
        return mymem_last_error();
    }
    if (!b->failed.success) {
        return b->failed;
    }
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt);
    // Fast path: one vsnprintf into a stack buffer, then append those bytes.
    // The common short case avoids the measure pass and the pop dance below.
    char stack_buf[MYSTR_FMT_STACK];
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list once;
    va_copy(once, args);
    const int short_len = vsnprintf(stack_buf, sizeof stack_buf, fmt, once);
    va_end(once);
    if (short_len >= 0 && (size_t)short_len < sizeof stack_buf) {
        va_end(args);
        return mystr_builder_add(b, stack_buf, (size_t)short_len);
    }
    if (short_len < 0) {
        va_end(args);
        b->failed.success = 0;
        return b->failed;
    }

    // Long path: measure, then format into the arena, then drop the NUL (the
    // builder's bytes are followed by whatever the next add writes, and end
    // terminates once). vsnprintf writes the NUL inside the space pushed, so
    // the push is len + 1 and the pop takes the last byte back.
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list measure;
    va_copy(measure, args);
    const int len = vsnprintf(NULL, 0, fmt, measure);
    va_end(measure);
    if (len < 0) {
        va_end(args);
        b->failed.success = 0;
        return b->failed;
    }
    const u32 mark = mymem_arena_get_used(b->arena);
    char* p = (char*)mymem_arena_push(b->arena, (size_t)len + 1, 1, 1);
    if (p == NULL) {
        va_end(args);
        b->failed = mymem_last_error();
        return b->failed;
    }
    vsnprintf(p, (size_t)len + 1, fmt, args);
    va_end(args);
    mymem_arena_pop_to(b->arena, mark + (u32)len);
    b->len += (u32)len;
    return b->failed;
}

MyStr* mystr_builder_end(MyStrBuilder* b) {

    if (b == NULL || b->arena == NULL) {
        assert(b != NULL && b->arena != NULL); /* a live builder */
        return NULL;
    }
    assert(b->start + b->len == mymem_arena_get_used(b->arena) &&
           "nothing else may be pushed inside a builder");
    if (!b->failed.success) {
        return NULL;
    }
    // The builder's bytes are at b->start; the string header goes before
    // them. A reserved builder laid the header down first, so the string is
    // already whole: finish it where it lies and move nothing.
    MyArena* arena = b->arena;
    const u32 used = mymem_arena_get_used(arena);
    if (used != b->start + b->len) {
        b->failed.success = 0;
        return NULL; // the bytes are no longer contiguous
    }
    if (b->header != MYSTR_NO_RESERVED_HEADER) {
        // reserve() laid the header down ahead of the bytes, so the string is
        // whole and needs no move. It pushed the header with MyStr's
        // alignment, so this is aligned; the cast cannot show that.
        const uintptr_t at = (uintptr_t)mymem_arena_get_data(arena) +
                             (uintptr_t)b->header;
        MyStr* out = (MyStr*)at;
        // A reservation is a hint, so b->len may exceed it: the adds past it
        // went through the checked write, which committed the room. The NUL
        // is pushed rather than assumed reserved, so that still holds.
        // The reservation left room for this NUL; pushing it makes it a used
        // byte right after the last appended one, so finish() stays inside
        // the arena.
        if (mymem_arena_push(arena, 1, 1, 1) == NULL) {
            b->failed = mymem_last_error();
            return NULL;
        }
        b->arena = NULL;
        return finish(arena, out, b->len);
    }
    char* copy = NULL;
    if (b->len != 0) {
        copy = (char*)malloc(b->len);
        if (copy == NULL) {
            b->failed.success = 0;
            return NULL;
        }
        memcpy(copy, mymem_arena_get_data(arena) + b->start, b->len);
    }
    mymem_arena_pop_to(arena, b->start);
    MyStr* out = alloc(arena, b->len);
    if (out != NULL) {
        if (b->len != 0) {
            memcpy(out->bytes, copy, b->len);
        }
        finish(arena, out, b->len);
    }
    free(copy);
    b->arena = NULL; // finished
    return out;
}
