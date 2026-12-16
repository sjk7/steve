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

// C only: the library's own layouts (MyStr ends in a flexible array
// member, which C++ does not have). C++ code includes mystr.h, where MyStr
// is incomplete and its length is read through MYSTR_HEAD.
#ifdef __cplusplus
#error "mystr_private.h is C only: include mystr.h from C++"
#endif

#include "mystr.h"
#include <stdlib.h> /* _byteswap_* on MSVC */
#include <string.h>

// memcpy for a copy whose size is not known until run time, where the call is
// wanted. With _FORTIFY_SOURCE, which macOS turns on by default, memcpy is a
// macro for the checked __memcpy_chk, and an unoptimised build calls that,
// which checks and then calls memcpy: two calls per copy. The builtin is not
// the macro, so it is one call. The check it skips is for buffers whose size
// the compiler knows, which these are not.
#if defined(__GNUC__) || defined(__clang__)
#define MYSTR_MEMCPY __builtin_memcpy
#else
#define MYSTR_MEMCPY memcpy
#endif

// --- The layouts -------------------------------------------------------------
//
// Private, so they can change without a change to mystr.h: a program holds
// only MyStr* and MyStrBuilder*, and reaches the members through the
// functions there. With link-time optimisation those small functions still
// inline into the program's loops.
//
// A MyStr is a MyStrHead (mystr.h, the part a program may read) and then
// the private fields. The head is a real first member, so a pointer to the
// string is a pointer to its head in C (C11 6.7.2.1p15) and in C++ (a
// standard-layout object and its first member are pointer-interconvertible,
// [basic.compound]): MYSTR_HEAD(s)->len is defined in both. The library
// writes it as s->head.len.
// A C99 flexible array member is standard C; Visual Studio 2022's cl still
// reports it as C4200 under /permissive-, so that warning is off for it.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
struct MyStr {
    MyStrHead head; // the public base: its len, which mystr_len reads
    uint32_t hash;  // 0 until computed; a real hash is never 0
    uint32_t arena; // mymem_arena_id of the arena holding it
    char bytes[];   // len bytes, then a NUL
};
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

// A builder: begin pushes one into the arena; init places one in the
// caller's MyStrBuilderStorage. A failed or finished builder has cur and end
// NULL, so every add goes to the slow path, which reports it.
//
// may_alias: a builder may live in a MyStrBuilderStorage, storage declared as
// another type. Without it gcc and clang may assume the two never overlap,
// which with link-time optimisation could reorder the program's use of the
// storage past the library's writes to the builder. MSVC does no type-based
// alias analysis.
#if defined(__GNUC__) || defined(__clang__)
#define MYSTR_MAY_ALIAS __attribute__((__may_alias__))
#else
#define MYSTR_MAY_ALIAS
#endif
struct MYSTR_MAY_ALIAS MyStrBuilder {
    char* cur;      // where the next byte goes
    char* end;      // end of the room claimed in the arena
    MyArena* arena; // NULL once finished
    MyStr* str;     // the string being built; its bytes start the room
    int failed;     // 1 once an add has failed (the message is set then)
};

// The small public functions a program calls in its loops (mystr_len,
// mystr_eq, a builder add, ...). They are ordinary functions so the layouts
// stay private, and marked for forced inlining so that a program linked with
// link-time optimisation gets them inlined however big the linker judges
// them: a builder add carries a 64-byte copy, which LTO's default limit left
// as a call. Without LTO they are ordinary calls.
// MSVC's __forceinline alone makes a C function inline-only, so no callable
// copy is emitted and a program calling one fails to link; mystr.c takes
// their addresses (mystr_hot_functions) so that the copy exists.
#if defined(_MSC_VER) && defined(__clang__)
// clang-cl gives C `inline` MSVC's meaning, so an inline definition emits no
// callable copy; the attribute alone forces inlining and keeps the copy.
#define MYSTR_HOT __attribute__((__always_inline__))
#elif defined(__GNUC__) || defined(__clang__)
// `inline` too, as gcc wants with always_inline. These stay ordinary
// external functions: mystr.h declares them without inline, and in C99 that
// makes these the external definitions.
#define MYSTR_HOT inline __attribute__((__always_inline__))
#elif defined(_MSC_VER)
#define MYSTR_HOT __forceinline
#else
#define MYSTR_HOT
#endif

// The out-of-line part of every add: growing the room, and the failures.
uint32_t mystr_builder_add_slow(MyStrBuilder* b, const void* data, size_t n);

// mystr_bytes_equal is inside mystr_eq, and mystr_copy_small inside a
// builder add, so they must inline too, or an inlined mystr_eq or add still
// calls out for the part that does the work. Under link-time optimisation
// every compiler declined to on its own: mystr_eq went from 1.3 to 2.4 ns
// with gcc, and 1.4 to 2.6 with MSVC. Only these two are forced: forcing
// every helper bloated mystr_sort's loops on MSVC, and it lost 16%.
#if defined(_MSC_VER) && !defined(__clang__)
#define MYSTR_HOT_HELPER static __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define MYSTR_HOT_HELPER static inline __attribute__((__always_inline__))
#else
#define MYSTR_HOT_HELPER static inline
#endif

// Functions that clang's LTO inlines into a caller's loop on its own but
// GCC's does not (each one measured): forced for GCC only, so every other
// compiler builds them as before. MYSTR_GCC_HOT for a public function,
// MYSTR_GCC_HOT_HELPER for a static one. MYSTR_GCC_COLD is the other way
// round: a slow path that GCC builds into its caller's fast path (a stack
// buffer's frame) and so is kept out of line for GCC only.
// MYSTR_HOT_NOT_MSVC: forced inline on gcc, clang and clang-cl; a plain
// function on MSVC, where MYSTR_HOT needs an entry in mystr_hot_functions
// to be callable at all, and that entry stops MSVC inlining it.
#if defined(_MSC_VER) && !defined(__clang__)
#define MYSTR_HOT_NOT_MSVC
#else
#define MYSTR_HOT_NOT_MSVC MYSTR_HOT
#endif

#if defined(__GNUC__) && !defined(__clang__)
#define MYSTR_GCC_HOT MYSTR_HOT
#define MYSTR_GCC_HOT_HELPER MYSTR_HOT_HELPER
#define MYSTR_GCC_COLD static MYSTR_NOINLINE
#else
#define MYSTR_GCC_HOT
#define MYSTR_GCC_HOT_HELPER static inline
#define MYSTR_GCC_COLD static inline
#endif

// Kept out of line, so the hot function that calls it stays small.
#if defined(_MSC_VER) && !defined(__clang__)
#define MYSTR_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define MYSTR_NOINLINE __attribute__((noinline))
#else
#define MYSTR_NOINLINE
#endif

// --- Byte helpers, for the library's own hot paths ---------------------------
//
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
MYSTR_GCC_HOT_HELPER void mystr_copy_short(void* dst, const void* src,
                                           size_t n) {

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
    } else if (n != 0) {
        // 1 to 3 bytes: first, middle and last, which between them cover
        // every byte. A loop here was unrolled and vectorised into more code
        // than the rest of the function.
        d[0] = s[0];
        d[n / 2] = s[n / 2];
        d[n - 1] = s[n - 1];
    }
#endif
}

// Sixteen bytes held in registers while they are copied (two words: the
// compiler makes it one vector register where it has them).
typedef struct MyStrChunk16 {
    uint64_t lo;
    uint64_t hi;
} MyStrChunk16;

MYSTR_HOT_HELPER void mystr_copy_small(void* dst, const void* src, size_t n) {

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
        // no call. 64 bytes is a typical identifier or path segment. Each
        // path loads all its chunks, then stores them, with no chunk live
        // across a branch: held across one (or in an array) they were kept
        // on the stack, a store and a load more per chunk.
        if (n > 32) {
            MyStrChunk16 c0;
            MyStrChunk16 c1;
            MyStrChunk16 c2;
            MyStrChunk16 c3;
            memcpy(&c0, s, 16);
            memcpy(&c1, s + 16, 16);
            memcpy(&c2, s + n - 32, 16);
            memcpy(&c3, s + n - 16, 16);
            memcpy(d, &c0, 16);
            memcpy(d + 16, &c1, 16);
            memcpy(d + n - 32, &c2, 16);
            memcpy(d + n - 16, &c3, 16);
        } else {
            MyStrChunk16 c0;
            MyStrChunk16 c1;
            memcpy(&c0, s, 16);
            memcpy(&c1, s + n - 16, 16);
            memcpy(d, &c0, 16);
            memcpy(d + n - 16, &c1, 16);
        }
    } else if (n > 64) {
        memcpy(d, s, n);
    } else if (n != 0) {
        d[0] = s[0]; // 1 to 3 bytes, as in mystr_copy_short
        d[n / 2] = s[n / 2];
        d[n - 1] = s[n - 1];
    }
#endif
}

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

MYSTR_HOT_HELPER int mystr_bytes_equal(const char* a, const char* b, size_t n) {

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
    // Every length of 4 and up was taken above, so n < 4 here.
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            return (int)(uchar)a[i] - (int)(uchar)b[i];
        }
    }
    return 0;
#else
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
#endif
}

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
    // __extension__: ISO C has no __int128, and -pedantic-errors says so.
    __extension__ typedef unsigned __int128 MyU128;
    const MyU128 r = (MyU128)a * b;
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

// The hash of bytes that are not a MyStr (a MyStrView): the same value
// mystr_hash would give a string holding them, with nothing stored.
static inline uint32_t mystr_hash_bytes(const char* text, uint32_t n) {

    if (n > 16) {
        return mystr_hash_long(text, n);
    }
    return mystr_hash_short(text, n);
}

// Computes and stores the hash. Call mystr_hash, not this.
uint64_t mystr_hash_compute(const MyStr* s);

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
    uint32_t magic;        // MYSTR_INTERN_MAGIC
    uint32_t arena;        // mymem_arena_id of the arena it was made in
    uint32_t offset;       // its own offset in the arena
    uint32_t table_offset; // 0 until the first table is pushed
} MyInternState;
