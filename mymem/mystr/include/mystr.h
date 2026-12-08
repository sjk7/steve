#pragma once
// mystr.h - Strings in an arena, built on mymem.
//
// A MyStr is immutable once made: length-prefixed, NUL-terminated, and
// stored in an arena with no pointers inside, so an arena of strings saves
// and loads with mymem_arena_save and mymem_arena_load. A MyStrBuilder
// accumulates pieces and makes one string at the end.
//
// All types are opaque. Strings are addressed by offset (a uint32_t) in
// anything that is saved; a MyStr* is only ever obtained from the arena being
// used.
#include "mymem.h"
#include <stdlib.h> /* _byteswap_* on MSVC */
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MyStr MyStr;
typedef struct MyStrBuilder MyStrBuilder;

// The MyStr layout is published so mystr_len and mystr_cstr can inline: they
// are read in every loop that walks a string, and as out-of-line calls they
// cost ~1.5 ns each, which is more than the loops they sit in. The members
// after len are private - write them only through this API, never directly,
// and do not depend on their order (it is the save/load format). Reading
// len and bytes is stable and is what the inline accessors use.
// The flexible array member is C99, but this header is also included from
// C++, where it is a compiler extension: MSVC warns C4200 at /W4, and GCC and
// Clang warn about a C99 extension under -Wpedantic. The declaration is
// correct C99 and every supported C++ compiler accepts it as the same
// trailing array, so the warning is turned off for exactly this struct.
#if defined(_MSC_VER) && defined(__cplusplus)
#pragma warning(push)
#pragma warning(disable : 4200) /* nonstandard extension: zero-sized array */
#elif defined(__cplusplus) && defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wc99-extensions"
#elif defined(__cplusplus) && defined(__GNUC__)
// GCC has no -Wc99-extensions; flexible array members are what -Wpedantic
// reports them under.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
struct MyStr {
    uint32_t len;
    uint32_t hash;  // 0 until computed; a real hash is never 0
    uint32_t arena; // mymem_arena_id of the arena holding it
    char bytes[];   // len bytes, then a NUL
};
#if defined(_MSC_VER) && defined(__cplusplus)
#pragma warning(pop)
#elif defined(__cplusplus) && (defined(__GNUC__) || defined(__clang__))
#pragma GCC diagnostic pop
#endif

// --- Strings -----------------------------------------------------------------

// Copy `n` bytes with fixed-size moves where it can: 4 to 64 bytes as
// overlapping loads and stores, which compilers inline, instead of a memcpy
// call whose size is only known at run time. Short strings are most of the
// strings made, and at 8 bytes the call cost more than the copy. Reads and
// writes exactly the bytes [0, n) of each side. Internal: used by the
// inline builder adds and by the library.
// The word-at-a-time paths below pay only when the compiler turns their
// fixed-size memcpys into single loads and stores. Unoptimised, each one is
// a call, so a 16-byte copy became four calls instead of one and a debug
// builder lost to += by 2.5x on MSVC. Without optimisation they defer to the
// one plain library call. (gcc and clang say so with __OPTIMIZE__; MSVC has
// no such macro, and its debug configurations define _DEBUG.)
#if defined(__OPTIMIZE__) || (defined(_MSC_VER) && !defined(_DEBUG))
#define MYSTR_WORD_PATHS 1
#endif

// Up to 16 bytes inline and anything longer by memcpy: the copy for code
// that must itself stay small enough to inline, such as making a string,
// where the wider copy below pushed the whole function over the inliner's
// limit and made every string a call.
static inline void mystr_copy_short(void* dst, const void* src, size_t n) {

#ifndef MYSTR_WORD_PATHS
    if (n != 0) {
        memcpy(dst, src, n);
    }
#else
    uchar* d = (uchar*)dst;
    const uchar* s = (const uchar*)src;
    if (n >= 8 && n <= 16) {
        uint64_t a = 0;
        uint64_t b = 0;
        memcpy(&a, s, 8);
        memcpy(&b, s + n - 8, 8);
        memcpy(d, &a, 8);
        memcpy(d + n - 8, &b, 8);
    } else if (n >= 4 && n < 8) {
        uint32_t a = 0;
        uint32_t b = 0;
        memcpy(&a, s, 4);
        memcpy(&b, s + n - 4, 4);
        memcpy(d, &a, 4);
        memcpy(d + n - 4, &b, 4);
    } else if (n > 16) {
        memcpy(d, s, n);
    } else {
        for (size_t i = 0; i < n; ++i) {
            d[i] = s[i];
        }
    }
#endif
}

static inline void mystr_copy_small(void* dst, const void* src, size_t n) {

#ifndef MYSTR_WORD_PATHS
    if (n != 0) {
        memcpy(dst, src, n);
    }
#else
    uchar* d = (uchar*)dst;
    const uchar* s = (const uchar*)src;
    if (n >= 8 && n <= 16) {
        uint64_t a = 0;
        uint64_t b = 0;
        memcpy(&a, s, 8);
        memcpy(&b, s + n - 8, 8);
        memcpy(d, &a, 8);
        memcpy(d + n - 8, &b, 8);
    } else if (n >= 4 && n < 8) {
        uint32_t a = 0;
        uint32_t b = 0;
        memcpy(&a, s, 4);
        memcpy(&b, s + n - 4, 4);
        memcpy(d, &a, 4);
        memcpy(d + n - 4, &b, 4);
    } else if (n > 16 && n <= 64) {
        // 17 to 64 bytes: 16-byte chunks from the front and the back, which
        // overlap in the middle, so every byte is copied with no loop and
        // no call. 64 bytes is a typical identifier or path segment.
        uint64_t w[8];
        memcpy(w, s, 16);
        memcpy(w + 2, s + n - 16, 16);
        if (n > 32) {
            memcpy(w + 4, s + 16, 16);
            memcpy(w + 6, s + n - 32, 16);
            memcpy(d + 16, w + 4, 16);
            memcpy(d + n - 32, w + 6, 16);
        }
        memcpy(d, w, 16);
        memcpy(d + n - 16, w + 2, 16);
    } else if (n > 64) {
        memcpy(d, s, n);
    } else {
        for (size_t i = 0; i < n; ++i) {
            d[i] = s[i];
        }
    }
#endif
}

// A copy of the first `n` bytes of `s` as a string. `s` need not be
// NUL-terminated; a NUL within the first `n` bytes ends it early, as
// strndup does. Returns NULL, changing nothing (see mymem_last_error), if
// it does not fit.
MyStr* mystr_new_n(MyArena* arena, const char* s, size_t n);

// A copy of exactly `n` bytes of `s`, with no check for a NUL inside them.
// Use this when the length is already the whole string - a std::string's
// size(), a slice just measured, a length you counted - and the bytes carry
// no terminator before `n`. It skips the scan mystr_new_n must make, which at
// 8 bytes is 2.05 ns of a 3.95 ns call. `s` must have `n` readable bytes.
MyStr* mystr_new_exact(MyArena* arena, const char* s, size_t n);

// A copy of the NUL-terminated string `s`.
MyStr* mystr_new(MyArena* arena, const char* s);

// printf-style formatting straight into a string.
//   MyStr* name = mystr_fmt(arena, "item_%03d.bin", i);
MyStr* mystr_fmt(MyArena* arena, const char* fmt, ...) MYMEM_PRINTF_LIKE(2, 3);

// A number as a string, the same text std::to_string makes: decimal digits
// with a leading '-' if negative; the double as "%f" (six decimals).
// NULL (see mymem_last_error) if it does not fit.
//   MyStr* id = mystr_from_i64(arena, -42);       // "-42"
MyStr* mystr_from_i64(MyArena* arena, int64_t v);
MyStr* mystr_from_u64(MyArena* arena, uint64_t v);
MyStr* mystr_from_float(MyArena* arena, double v);
// 32-bit forms: the same text, computed in 32-bit arithmetic.
MyStr* mystr_from_i32(MyArena* arena, int32_t v);
MyStr* mystr_from_u32(MyArena* arena, uint32_t v);

// The bytes of `s`, always followed by a NUL (s[len] == '\0'), so it can be
// passed to any function that takes a C string. The terminator is not part
// of the length and may not be written through this pointer.
//
// A field read, so it is inline: as an out-of-line call it cost ~1.5 ns, more
// than the loops that read a length or a pointer usually do. It needs the
// published MyStr layout above.
static inline const char* mystr_cstr(const MyStr* s) { return s->bytes; }

// The number of bytes before the NUL. Inline, as mystr_cstr is.
static inline uint32_t mystr_len(const MyStr* s) { return s->len; }

// A borrowed view of `s`, without copying. The view itself costs
// sizeof(MySlice) in `arena`; the bytes are `s`'s. Valid while `s` is.
MySlice* mystr_slice(MyArena* arena, const MyStr* s);

// Byte comparisons for short strings, done as word compares the compiler
// inlines, instead of a memcmp call whose length is only known at run time.
// 4 to 16 bytes are two overlapping loads per side; ordering byte-swaps the
// words so an unsigned compare is memcmp's byte order. Longer strings go to
// memcmp, whose call is then a small part of the work. Internal.
#if defined(_MSC_VER) && !defined(__clang__)
#define MYSTR_BSWAP64(x) _byteswap_uint64(x)
#define MYSTR_BSWAP32(x) ((uint32_t)_byteswap_ulong(x))
#define MYSTR_LITTLE_ENDIAN 1
#elif defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define MYSTR_BSWAP64(x) __builtin_bswap64(x)
#define MYSTR_BSWAP32(x) __builtin_bswap32(x)
#define MYSTR_LITTLE_ENDIAN 1
#endif

static inline int mystr_bytes_equal(const char* a, const char* b, size_t n) {

#ifndef MYSTR_WORD_PATHS
    return n == 0 || memcmp(a, b, n) == 0;
#else
    if (n >= 8 && n <= 16) {
        uint64_t a0 = 0, b0 = 0, a1 = 0, b1 = 0;
        memcpy(&a0, a, 8);
        memcpy(&b0, b, 8);
        memcpy(&a1, a + n - 8, 8);
        memcpy(&b1, b + n - 8, 8);
        return ((a0 ^ b0) | (a1 ^ b1)) == 0;
    }
    if (n >= 4 && n < 8) {
        uint32_t a0 = 0, b0 = 0, a1 = 0, b1 = 0;
        memcpy(&a0, a, 4);
        memcpy(&b0, b, 4);
        memcpy(&a1, a + n - 4, 4);
        memcpy(&b1, b + n - 4, 4);
        return ((a0 ^ b0) | (a1 ^ b1)) == 0;
    }
    if (n > 16) {
        // Unequal strings mostly differ early: settle those on the first
        // word, and call memcmp only for the ones that may be equal.
        uint64_t a0 = 0, b0 = 0;
        memcpy(&a0, a, 8);
        memcpy(&b0, b, 8);
        return a0 == b0 && memcmp(a + 8, b + 8, n - 8) == 0;
    }
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
#endif
}

// Negative, 0 or positive, as memcmp orders the n bytes.
static inline int mystr_bytes_order(const char* a, const char* b, size_t n) {

#ifndef MYSTR_WORD_PATHS
    return n == 0 ? 0 : memcmp(a, b, n);
#else
#ifdef MYSTR_LITTLE_ENDIAN
    if (n >= 8 && n <= 16) {
        uint64_t x = 0, y = 0;
        memcpy(&x, a, 8);
        memcpy(&y, b, 8);
        if (x == y) {
            // The first 8 agree, so the overlapping last 8 decide it.
            memcpy(&x, a + n - 8, 8);
            memcpy(&y, b + n - 8, 8);
        }
        x = MYSTR_BSWAP64(x);
        y = MYSTR_BSWAP64(y);
        return (x > y) - (x < y);
    }
    if (n >= 4 && n < 8) {
        uint32_t x = 0, y = 0;
        memcpy(&x, a, 4);
        memcpy(&y, b, 4);
        if (x == y) {
            memcpy(&x, a + n - 4, 4);
            memcpy(&y, b + n - 4, 4);
        }
        x = MYSTR_BSWAP32(x);
        y = MYSTR_BSWAP32(y);
        return (x > y) - (x < y);
    }
    if (n > 16) {
        uint64_t x = 0, y = 0;
        memcpy(&x, a, 8);
        memcpy(&y, b, 8);
        if (x != y) { // decided in the first word, as most are
            x = MYSTR_BSWAP64(x);
            y = MYSTR_BSWAP64(y);
            return (x > y) - (x < y);
        }
        return memcmp(a + 8, b + 8, n - 8);
    }
#endif
    if (n < 4) {
        for (size_t i = 0; i < n; ++i) {
            if (a[i] != b[i]) {
                return (int)(uchar)a[i] - (int)(uchar)b[i];
            }
        }
        return 0;
    }
    return memcmp(a, b, n);
#endif
}

// 1 if the strings have the same length and bytes, else 0.
//
// Inline, as std::string's == is: as an out-of-line call it lost to == by
// 1.3-1.5x on MSVC, where the call was most of the cost. Interning hands out
// one pointer per distinct string, so equal pointers are equal strings, and
// the length rules out most of the rest before any byte is read.
static inline int mystr_eq(const MyStr* a, const MyStr* b) {

    if (a == b) {
        return 1;
    }
    return a->len == b->len && mystr_bytes_equal(a->bytes, b->bytes, a->len);
}

// Compares by length first, then bytes: negative, 0 or positive as `a` sorts
// before, equal to, or after `b`. Only the sign is meaningful (the magnitude
// is whatever memcmp returned), which is exactly what qsort wants, so this is
// a valid qsort comparator's inner step. See mystr_cmp_qsort for the form
// qsort takes directly.
//
// Length-first is not just an optimisation: a string set sorted this way
// groups by length, and for interned strings the pointer test answers equal
// strings without reading a byte.
//
// Inline for the same reason as mystr_eq. Only the sign is promised, so
// memcmp's value goes straight out instead of being folded to -1/1.
static inline int mystr_cmp(const MyStr* a, const MyStr* b) {

    if (a->len != b->len) {
        return a->len < b->len ? -1 : 1;
    }
    if (a == b) {
        return 0;
    }
    return mystr_bytes_order(a->bytes, b->bytes, a->len);
}

// mystr_cmp as qsort wants it: compares two `const MyStr*` taken from an
// array of pointers, so a MyStr* array sorts directly:
//   qsort(strs, n, sizeof strs[0], mystr_cmp_qsort);
int mystr_cmp_qsort(const void* a, const void* b);

// A string order for mystr_sort_by: negative, 0 or positive as `a` sorts
// before, equal to, or after `b`. mystr_cmp is one.
typedef int (*MyStrCmp)(const MyStr* a, const MyStr* b);

// Sorts `n` strings in place into mystr_cmp order (length first, then bytes).
// The same order as qsort with mystr_cmp_qsort, but faster: the compare is
// inlined into an introsort instead of called through a pointer each time.
// O(n log n) worst case, not stable, no allocation. Does nothing for a NULL
// `strs` or n < 2.
void mystr_sort(MyStr** strs, size_t n);

// The same sort in any order the caller chooses: case-insensitive, by a
// locale, by a field inside the string. Each compare is a call through
// `cmp`, as with qsort, but typed, so no void* casts. Does nothing if `cmp`
// is NULL.
//   static int by_nocase(const MyStr* a, const MyStr* b) { ... }
//   mystr_sort_by(strs, n, by_nocase);
void mystr_sort_by(MyStr** strs, size_t n, MyStrCmp cmp);

// --- The hash's short path, inline -------------------------------------------
//
// The wyhash construction (see mystr.c): one 64x64->128 multiply, folded.
// Strings of up to 16 bytes, most of those made and hashed, are hashed here,
// inline; longer ones call mystr_hash_long. Internal: call mystr_hash.
#if defined(_MSC_VER) && !defined(__clang__) &&                                \
    (defined(_M_X64) || defined(_M_ARM64))
#include <intrin.h>
#endif

#define MYSTR_HASH_K0 0xa0761d6478bd642full
#define MYSTR_HASH_K1 0xe7037ed1a0b428dbull
#define MYSTR_HASH_K2 0x8ebc6af09c88c6e3ull
#define MYSTR_HASH_K3 0x589965cc75374cc3ull

static inline uint64_t mystr_mum(uint64_t a, uint64_t b) {

#if defined(__SIZEOF_INT128__)
    const unsigned __int128 r = (unsigned __int128)a * b;
    return (uint64_t)r ^ (uint64_t)(r >> 64);
#elif defined(_MSC_VER) && defined(_M_X64)
    uint64_t hi = 0;
    const uint64_t lo = _umul128(a, b, &hi);
    return lo ^ hi;
#elif defined(_MSC_VER) && defined(_M_ARM64)
    return (a * b) ^ __umulh(a, b);
#else
    // 32x32 pieces, for compilers with no 128-bit product.
    const uint64_t al = a & 0xFFFFFFFFu, ah = a >> 32;
    const uint64_t bl = b & 0xFFFFFFFFu, bh = b >> 32;
    const uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
    const uint64_t mid = (ll >> 32) + (lh & 0xFFFFFFFFu) + (hl & 0xFFFFFFFFu);
    const uint64_t lo = (ll & 0xFFFFFFFFu) | (mid << 32);
    const uint64_t hi = hh + (lh >> 32) + (hl >> 32) + (mid >> 32);
    return lo ^ hi;
#endif
}

static inline uint64_t mystr_read64(const uchar* p) {

    uint64_t v = 0;
    memcpy(&v, p, 8); // alignment-safe; one load
    return v;
}

static inline uint64_t mystr_read32(const uchar* p) {

    uint32_t v = 0;
    memcpy(&v, p, 4);
    return v;
}

// 0 means "not computed yet", so a real 0 becomes 1. Only that one value
// moves: forcing bit 0 on every hash (h | 1) made every intern bucket odd,
// half the table unreachable as a home slot, and probes twice as long.
static inline uint32_t mystr_hash_fold(uint64_t h) {

    const uint32_t folded = (uint32_t)(h ^ (h >> 32));
    return folded != 0 ? folded : 1u;
}

// Up to 16 bytes: the first and last 8 (or 4, or the end bytes),
// overlapping when shorter, then a single multiply with the length folded
// in. One mum, not wyhash's two: the second only re-mixed what this one had
// already spread.
static inline uint32_t mystr_hash_short(const char* text, uint32_t n) {

    const uchar* p = (const uchar*)text;
    uint64_t a = 0;
    uint64_t b = 0;
    if (n >= 8) {
        a = mystr_read64(p);
        b = mystr_read64(p + n - 8);
    } else if (n >= 4) {
        a = mystr_read32(p);
        b = mystr_read32(p + n - 4);
    } else if (n > 0) {
        a = ((uint64_t)p[0] << 16) | ((uint64_t)p[n >> 1] << 8) | p[n - 1];
    }
    return mystr_hash_fold(mystr_mum(a ^ MYSTR_HASH_K1 ^ ((uint64_t)n << 56),
                                     b ^ MYSTR_HASH_K2 ^ MYSTR_HASH_K0));
}

// More than 16 bytes. Internal: call mystr_hash.
uint32_t mystr_hash_long(const char* text, uint32_t n);

// Computes and stores the hash. Call mystr_hash, not this.
uint64_t mystr_hash_compute(const MyStr* s);

// The string's hash, computed once and stored in it. The stored case is a
// load, inline, so a repeat hash is not a call.
static inline uint64_t mystr_hash(const MyStr* s) {

    if (s->hash != 0) {
        return s->hash;
    }
    MyStr* m = (MyStr*)s; // the hash is a cache: fill it in once
    m->hash = s->len <= 16 ? mystr_hash_short(s->bytes, s->len)
                           : mystr_hash_long(s->bytes, s->len);
    return m->hash;
}

// Where `s` starts in `arena`: the uint32_t to save if a position is needed
// later. Fails, with a message, if `s` is not in `arena` (a pointer from
// another arena, or one that has been popped).
MyResult mystr_offset_of(const MyArena* arena, const MyStr* s);

// The string at `offset` in `arena`, or NULL (see mymem_last_error) if no
// string starts there. Use this after mymem_arena_load, where the address
// has changed but the offsets have not.
const MyStr* mystr_at(const MyArena* arena, uint32_t offset);

// --- Interning ---------------------------------------------------------------
//
// An interned string is stored once per arena: interning an equal string
// again returns the existing one. Equality and hash checks still work on
// any string; interning makes them cheap to find. The table is part of the
// arena, so it saves and loads with it, and grows by pushing a bigger one.

// The one copy of this string in `arena`, making it if it is new. NULL (see
// mymem_last_error) if it does not fit.
MyStr* mystr_intern_n(MyArena* arena, const char* s, size_t n);
MyStr* mystr_intern(MyArena* arena, const char* s);

// mystr_intern_n for exactly `n` bytes, with no scan for a NUL inside them:
// the length is already the whole string (see mystr_new_exact).
MyStr* mystr_intern_exact(MyArena* arena, const char* s, size_t n);

// --- Builders ----------------------------------------------------------------
//
// A builder writes pieces straight into `arena` and makes one string at the
// end. If nothing else is pushed between begin and end, no data is copied
// twice: the pieces are already where the string will be.
//
//   MyStrBuilder* b = mystr_builder_begin(arena);
//   mystr_builder_add_cstr(b, "id=");
//   mystr_builder_add_fmt(b, "%d", n);
//   MyStr* s = mystr_builder_end(b);
//
// Builders nest: each starts at the arena's used size when it begins.
//
// Every add, and reserve, returns 1 on success and 0 on failure, when
// mymem_last_error() says why. A plain int rather than a MyResult, because
// adds are called in tight loops and an unoptimised build copies a returned
// struct on every call. A builder that fails stays failed: later adds return
// 0 without changing the message, and end returns NULL. So it is enough to
// check end's result.

// The builder's layout is published so the adds can inline: an add that fits
// the room is a bounds check, a memcpy and a pointer bump, with no call. Read
// or write the members only through this API. A failed or finished builder
// has cur and end NULL, so every add goes to the slow path, which reports it.
struct MyStrBuilder {
    char* cur;       // where the next byte goes
    char* end;       // end of the room claimed in the arena
    MyArena* arena;  // NULL once finished
    MyStr* str;      // the string being built; its bytes start the room
    MyResult failed; // success until an add fails, then that failure
};

MyStrBuilder* mystr_builder_begin(MyArena* arena);

// A builder in storage the caller owns, usually the stack, instead of in the
// arena: the same as begin, but only the string is pushed, so a short string
// costs its header, bytes and NUL and nothing else. Returns `b`, or NULL (see
// mymem_last_error) if the arena cannot hold even the header.
//   MyStrBuilder sb;
//   mystr_builder_init(&sb, arena);
//   mystr_builder_add_cstr(&sb, "id=");
//   mystr_builder_add_int(&sb, n);
//   MyStr* s = mystr_builder_end(&sb);
MyStrBuilder* mystr_builder_init(MyStrBuilder* b, MyArena* arena);

// The out-of-line part of every add: growing the room, and the failures.
int mystr_builder_add_slow(MyStrBuilder* b, const void* data, size_t n);

static inline int mystr_builder_add(MyStrBuilder* b, const void* data,
                                    size_t n) {

    if (b != NULL && b->end != NULL && n <= (size_t)(b->end - b->cur)) {
#ifdef MYSTR_WORD_PATHS
        mystr_copy_small(b->cur, data, n);
#else
        if (n != 0) {
            memcpy(b->cur, data, n); // one call fewer when nothing inlines
        }
#endif
        b->cur += n;
        return 1;
    }
    return mystr_builder_add_slow(b, data, n);
}

static inline int mystr_builder_add_cstr(MyStrBuilder* b, const char* s) {

    return mystr_builder_add(b, s, strlen(s));
}

static inline int mystr_builder_add_str(MyStrBuilder* b, const MyStr* s) {

    return mystr_builder_add(b, s->bytes, s->len);
}

static inline int mystr_builder_add_char(MyStrBuilder* b, char c) {

    if (b != NULL && b->cur != b->end) {
        *b->cur++ = c;
        return 1;
    }
    return mystr_builder_add_slow(b, &c, 1);
}

int mystr_builder_add_slice(MyStrBuilder* b, const MySlice* s);

// A number's digits, as mystr_from_i64 / mystr_from_u64 write them.
int mystr_builder_add_int(MyStrBuilder* b, long long v);
int mystr_builder_add_uint(MyStrBuilder* b, uint64_t v);

// Say that at least `n` more bytes will be added, so the arena commits the
// room once instead of in steps as the bytes arrive. Concatenating a known set
// of pieces has a known total, and a builder that has reserved it copies each
// piece straight in with no commit check. Optional: adds still work without
// it, they just commit as they go.
//
// `n` is a floor, not a limit: adding more than that is allowed and still
// works, it just falls back to the checked write once the committed room is
// spent. So an over-estimate costs nothing but the commit it asks for, and
// reserving slightly too little is not an error.
//
// Returns 0 (see mymem_last_error) if the room cannot be committed.
int mystr_builder_reserve(MyStrBuilder* b, size_t n);
int mystr_builder_add_fmt(MyStrBuilder* b, const char* fmt, ...)
    MYMEM_PRINTF_LIKE(2, 3);

// The bytes added so far, as a string (NUL-terminated in place). NULL, with
// mymem_last_error set, if the builder could not add something or the
// string does not fit. Either way, the builder is finished: do not use it
// again.
MyStr* mystr_builder_end(MyStrBuilder* b);

#ifdef __cplusplus
}
#endif
