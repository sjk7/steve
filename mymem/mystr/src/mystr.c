#include "mystr.h"
#include "mystr_private.h"
#include "mymem_private.h"
#include <errno.h>
#include <float.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The MYSTR_HOT functions below are `inline` only to carry always_inline;
// mystr.h declares each without inline, so the definition here is the external
// one and C99 6.7.4p3 (no internal-linkage names in an inline definition)
// does not apply. clang still reports -Wstatic-in-inline for every helper
// they use, under -pedantic-errors, so it is off for this file.
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wstatic-in-inline"
#endif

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
    const uint32_t used = mymem_arena_get_used(arena);
    if (s == NULL || at < base || at - base >= used) {
        return 0;
    }
    const uint32_t off = (uint32_t)(at - base);
    // Header, bytes and the NUL must all be used bytes of this arena.
    if (off + sizeof(MyStr) + 1 > used) {
        return 0;
    }
    // Address each byte through `at`, not through `s`: `s` names a MyStr but
    // may be misaligned, and even &s->head.len would be member access through
    // it.
    uint32_t len = 0;
    memcpy(&len, (const void*)at, sizeof len);
    if (len > used - off - (uint32_t)sizeof(MyStr) - 1) {
        return 0;
    }
    const uintptr_t nul_at = at + sizeof(MyStr) + len;
    char nul = 0;
    memcpy(&nul, (const void*)nul_at, 1);
    return nul == '\0';
}

// The longest string an arena can hold: its header, its bytes, its NUL and
// up to 3 bytes of rounding (see new_exact) must all fit in MYMEM_MAX_SIZE.
// Checked before any size arithmetic, which a longer `n` could wrap: a
// length near SIZE_MAX made new_exact's sum small, so it passed the room
// check and copied far past the arena.
#define MYSTR_MAX_LEN ((uint64_t)MYMEM_MAX_SIZE - sizeof(MyStr) - 1 - 3)

// Fails for a string longer than MYSTR_MAX_LEN, with a message in the
// arena's words for sizes over the limit.
static MYMEM_COLD MyStr* too_long(size_t n) {

    char text[32];
    snprintf(text, sizeof text, "%llu", (unsigned long long)n);
    (void)mymem_fail("cannot make a string of %s bytes: with its header it "
                     "is over 4294967295 bytes, the maximum size",
                     text);
    return NULL;
}

// The bytes one string of length n occupies: its header, its n bytes, the NUL
// and the rounding that keeps the next string 4-aligned. The rounding is not
// slack for its own sake: three lengths in four left the top misaligned and
// the next push paid a padded memset (case mapping at 8 bytes measured 9.7 ns
// against 6.3 at 7, for that alone).
MYSTR_HOT_HELPER size_t mystr_slot_bytes(size_t n) {

    return (sizeof(MyStr) + n + 1u + 3u) & ~(size_t)3;
}

// mymem_arena_push for space the caller writes itself: inline when the room
// is already committed, the real push (padding, commit, failure message)
// otherwise. A NULL always comes from the real push, so the message is set.
static inline void* push(MyArena* arena, size_t size, uint32_t align) {

    int fast = 0;
    return mymem_arena_push_fast(arena, size, align, &fast);
}

// The string a make that failed returns (see mystr_ok in mystr.h): empty,
// never NULL, never written. 16 bytes: the 12-byte header and a NUL.
uint32_t mystr_failed_storage[4] = {0, 0, 0, 0};

static inline const MyStr* or_failed_const(const MyStr* made) {

    return made != NULL ? made
                        : (const MyStr*)(const void*)mystr_failed_storage;
}

// A make's result, or the failed string where the make gave NULL.
static inline MyStr* or_failed(MyStr* made) {

    return made != NULL ? made : (MyStr*)(void*)mystr_failed_storage;
}

// Room for the header, `n` bytes, and the NUL, aligned for the header.
// Reserves a string of exactly `n` bytes. The caller fills the bytes and
// calls finish.
static MyStr* alloc(MyArena* arena, size_t n) {

    if ((uint64_t)n > MYSTR_MAX_LEN) {
        return too_long(n);
    }
    return (MyStr*)push(
        arena, mystr_slot_bytes(n), (uint32_t)MYMEM_ALIGNOF(MyStr));
}

// The one place a string's header is written: the length, a hash not yet
// computed, the arena that owns it, and the NUL after the bytes. Every make
// ends here, so there is one definition of what a valid string's header is.
static MyStr* finish(MyArena* arena, MyStr* s, uint32_t n) {

    s->head.len = n;
    s->hash = 0;
    s->arena = arena->id; // mymem_arena_id, without the call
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
    const char* const nul = (const char*)memchr(s, '\0', n); //-V522
    return nul != NULL ? (size_t)(nul - s) : n;
}

// The layout mystr.h's macros rely on: a string's length at its start, and
// its bytes after len, hash and the arena id. No packing anywhere; the
// header is three uint32_t, so the bytes start 12 bytes in.
MYMEM_STATIC_ASSERT(sizeof(MyStrHead) == sizeof(uint32_t),
                    "a string's head is its len");
MYMEM_STATIC_ASSERT(offsetof(struct MyStr, head) == 0,
                    "a string must begin with its head");
MYMEM_STATIC_ASSERT(offsetof(struct MyStr, head.len) == 0,
                    "a string's length must be its first field");
MYMEM_STATIC_ASSERT(offsetof(struct MyStr, bytes) == MYSTR_HEADER_BYTES,
                    "a string's bytes must follow its 12-byte header");
// mystr_view_len (a macro in mystr.h) reads a view's length at this offset.
MYMEM_STATIC_ASSERT(offsetof(MyStrView, len) == sizeof(const void*),
                    "a view's length must follow its data pointer");

// --- The small accessors -----------------------------------------------------
//
// mystr_len and mystr_cstr are macros in mystr.h that read the string's head
// in place, so they have no out-of-line form. The rest are out of line, so
// the layout stays private (see mystr_private.h); a program built with
// link-time optimisation gets them inlined into its loops.
//
// The layout those macros rely on: a string's length at its start, and its
// bytes after len, hash and the arena id. No packing; the header is three
// uint32_t, so the bytes start 12 bytes in.

MYSTR_HOT const MyStr* mystr_first(const MyArena* arena) {

    return arena->used_bytes != 0 ? (const MyStr*)(const void*)arena->data
                                  : NULL;
}

// The push every string makes is (header + len + NUL) rounded up to 4, the
// same sum new_exact, new_exact_other and alloc push.
MYSTR_HOT const MyStr* mystr_next(const MyArena* arena, const MyStr* s) {

    const uint32_t at = (uint32_t)((const uchar*)(const void*)s - arena->data) +
                        (uint32_t)mystr_slot_bytes(s->head.len);
    return at < arena->used_bytes
               ? (const MyStr*)(const void*)(arena->data + at)
               : NULL;
}

MYSTR_HOT uint32_t mystr_eq(const MyStr* a, const MyStr* b) {

    if (a == b) {
        return 1;
    }
    return a->head.len == b->head.len &&
           mystr_bytes_equal(a->bytes, b->bytes, a->head.len);
}

MYSTR_HOT int mystr_cmp_len(const MyStr* a, const MyStr* b) {

    if (a->head.len != b->head.len) {
        return a->head.len < b->head.len ? -1 : 1;
    }
    if (a == b) {
        return 0;
    }
    return mystr_bytes_order(a->bytes, b->bytes, a->head.len);
}

// Byte order, as strcmp and std::string::compare: the first differing byte
// (unsigned) decides, and a prefix sorts first. Defined here, before the sort
// that inlines it.
MYSTR_HOT int mystr_cmp(const MyStr* a, const MyStr* b) {

    if (a == b) {
        return 0;
    }
    const uint32_t n = a->head.len < b->head.len ? a->head.len : b->head.len;
    const int r = mystr_bytes_order(a->bytes, b->bytes, n);
    if (r != 0) {
        return r;
    }
    return (a->head.len > b->head.len) - (a->head.len < b->head.len);
}

MYSTR_HOT uint64_t mystr_hash(const MyStr* s) {

    if (s->hash != 0) {
        return s->hash;
    }
    MyStr* m = (MyStr*)s; // the hash is a cache: fill it in once
    m->hash = s->head.len <= 16 ? mystr_hash_short(s->bytes, s->head.len)
                                : mystr_hash_long(s->bytes, s->head.len);
    return m->hash;
}

// Under MSVC, MYSTR_HOT is __forceinline, which in C makes these functions
// inline-only: none of them would be emitted, and a program calling one
// would fail to link. Their addresses, taken here in a table the linker
// must keep, make MSVC emit the callable copy as well. /LTCG still inlines
// them into a program's loops, which is what __forceinline is for.
#if defined(_MSC_VER) && !defined(__clang__)
typedef struct MyStrHotFunctions {
    uint32_t (*eq)(const MyStr*, const MyStr*);
    int (*cmp_len)(const MyStr*, const MyStr*);
    uint64_t (*hash)(const MyStr*);
    uint32_t (*builder_add)(MyStrBuilder*, const void*, size_t);
    uint32_t (*builder_add_cstr)(MyStrBuilder*, const char*);
    uint32_t (*builder_add_str)(MyStrBuilder*, const MyStr*);
    uint32_t (*builder_add_char)(MyStrBuilder*, char);
    uint32_t (*eq_cstr)(const MyStr*, const char*);
    int (*cmp)(const MyStr*, const MyStr*);
    uint32_t (*starts_with)(const MyStr*, const char*);
    uint32_t (*ends_with)(const MyStr*, const char*);
    MyStrBuilder* (*builder_init)(MyStrBuilderStorage*, MyArena*);
    MyStr* (*builder_end)(MyStrBuilder*);
    MyStr* (*concat)(MyArena*, const MyStrPiece*, size_t);
    MyPos (*find)(const MyStr*, const char*);
    MyPos (*find_from)(const MyStr*, MyPos, const char*);
    uint32_t (*contains)(const MyStr*, const char*);
    MyPos (*rfind)(const MyStr*, const char*);
    MyPos (*find_char)(const MyStr*, char);
    MyPos (*find_any)(const MyStr*, const char*);
    const MyStr* (*first)(const MyArena*);
    const MyStr* (*next)(const MyArena*, const MyStr*);
    MyStr* (*to_upper)(MyArena*, const MyStr*);
    MyStr* (*to_lower)(MyArena*, const MyStr*);
    uint32_t (*cut)(const MyStr*, const char*, MyCut*);
    uint32_t (*rcut)(const MyStr*, const char*, MyCut*);
    MyStrView (*trim_prefix)(const MyStr*, const char*);
    MyStrView (*trim_suffix)(const MyStr*, const char*);
    MyStrView (*trim_chars)(const MyStr*, const char*);
    MyPos (*find_not_any)(const MyStr*, const char*);
    MyPos (*rfind_any)(const MyStr*, const char*);
    MyPos (*rfind_not_any)(const MyStr*, const char*);
    MyPos (*find_nocase)(const MyStr*, const char*);
    int (*cmp_natural)(const MyStr*, const MyStr*);
} MyStrHotFunctions;
#endif

// Every string new_exact does not make inline: longer than 16 bytes, an
// unaligned top, no committed room, or too long. Store `len` bytes that are
// known to contain no NUL, so nothing is scanned.
//
// On Apple this is the body behind two non-inlined wrappers below
// (new_exact_other, NULL on failure, and new_exact_other_or_failed, the
// failed string), so each slow path is one call. Elsewhere it is the one
// non-inlined function, as before.
#if defined(__APPLE__)
#define MYSTR_MAKE_FAST_OR_FAILED 1
MYSTR_HOT_HELPER MyStr* new_exact_other_body(MyArena* arena, const char* s,
                                             size_t len) {

#else
static MYSTR_NOINLINE MyStr* new_exact_other(MyArena* arena, const char* s,
                                             size_t len) {
#endif

    if ((uint64_t)len > MYSTR_MAX_LEN) {
        return too_long(len); // before the sum below, which it could wrap
    }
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
    const size_t need = mystr_slot_bytes(len);
    // The common case writes the string first and moves the arena's top
    // last. The bytes are stored as chars, which may alias anything, so a
    // top bumped *before* them had to be reloaded from memory on the next
    // call: a store-to-load round trip on every string made, inline in a
    // caller's loop. Bumped last, from the value already in a register,
    // nothing aliasing comes between the store and the next call's load.
    //
    // Fast only when the top is already 4-aligned (a builder's end leaves it
    // wherever its NUL fell) and the room is committed; otherwise the real
    // push pads and commits. `need <` room, not <=, keeps the exact fit, which
    // needs a commit for whatever follows, on the slow path too.
    const uint32_t at = arena->used_bytes;
    MyStr* out = NULL;
    const int fast = (at & 3u) == 0 &&
                     need < (size_t)(arena->committed_bytes - at);
    if (fast) {
        out = (MyStr*)(void*)(arena->data + at);
#ifdef MYMEM_ASAN
        ASAN_UNPOISON_MEMORY_REGION(out, need);
#endif
    } else {
        out = (MyStr*)mymem_arena_push(
            arena,
            need,
            mymem_count(1),
            mymem_align((uint32_t)MYMEM_ALIGNOF(MyStr)));
        if (out == NULL) {
            return NULL; // the push set the message
        }
    }
    // Bytes and NUL first, header last: the NUL is a char store, which may
    // alias anything, so a header written before it would have to be read
    // back from memory by a caller that hashes the new string straight away.
    // Written last, the 0 just stored in hash is still known.
    mystr_copy_short(out->bytes, s, len);
    finish(arena, out, (uint32_t)len);
    if (fast) {
        arena->used_bytes = at + (uint32_t)need;
    }
    return out;
}

#ifdef MYSTR_MAKE_FAST_OR_FAILED
static MYSTR_NOINLINE MyStr* new_exact_other(MyArena* arena, const char* s,
                                             size_t len) {

    return new_exact_other_body(arena, s, len);
}

static MYSTR_NOINLINE MyStr*
new_exact_other_or_failed(MyArena* arena, const char* s, size_t len) {

    return or_failed(new_exact_other_body(arena, s, len));
}
#endif

// Store `len` bytes that are known to contain no NUL, so nothing is scanned.
// This is the whole body of new_n; the scan that decides `len` lives in the
// callers. Measured at 8 bytes: scanning with memchr cost 2.05 ns of a 3.95 ns
// call, over half of it, because bounded_len has to look for a NUL the caller
// already knew about.
//
// Short strings, the most common, are made here with no call at all, so this
// needs no stack frame and link-time optimisation can inline it into a
// caller's loop. Everything else goes to new_exact_other. With both in one
// function, its calls (the push, memcpy) made every string, even 8 bytes,
// save and restore ten registers: a frame the short string never used.
MYSTR_HOT_HELPER MyStr* new_exact(MyArena* arena, const char* s, size_t len) {

    if (len <= 16) {
        // A string of at most 16 bytes: the 12-byte header, the bytes and
        // the NUL, rounded up to 4 so the next string starts aligned (see
        // new_exact_other). `need <` room keeps the exact fit, which needs a
        // commit for whatever follows, on the slow path.
        const uint32_t at = arena->used_bytes; //-V522
        const uint32_t need = (uint32_t)mystr_slot_bytes(len);
        if ((at & 3u) == 0 && need < arena->committed_bytes - at) {
            MyStr* out = (MyStr*)(void*)(arena->data + at);
#ifdef MYMEM_ASAN
            ASAN_UNPOISON_MEMORY_REGION(out, need);
#endif
            // Bytes and NUL first, header last, top moved last: see
            // new_exact_other for why that order.
            mystr_copy_short(out->bytes, s, len);
            arena->used_bytes = at + need;
            return finish(arena, out, (uint32_t)len);
        }
    }
    return new_exact_other(arena, s, len);
}

#ifdef MYSTR_MAKE_FAST_OR_FAILED
// new_exact for the public makers, Apple only: never NULL. or_failed around
// new_exact put a NULL test after the fast path too, which clang merged into
// the slow path's return; the maker then grew past what link-time
// optimisation inlines, and every short string paid a call (Mac clang, 8 B:
// new 2.0 to 2.7 ns, hash 2.7 to 3.2 ns). Here the test is in the slow path
// only. The fast path is new_exact's, line for line: keep the two the same.
MYSTR_HOT_HELPER MyStr* new_exact_or_failed(MyArena* arena, const char* s,
                                            size_t len) {

    if (len <= 16) {
        const uint32_t at = arena->used_bytes; //-V522
        const uint32_t need = (uint32_t)mystr_slot_bytes(len);
        if ((at & 3u) == 0 && need < arena->committed_bytes - at) {
            MyStr* out = (MyStr*)(void*)(arena->data + at);
#ifdef MYMEM_ASAN
            ASAN_UNPOISON_MEMORY_REGION(out, need);
#endif
            mystr_copy_short(out->bytes, s, len);
            arena->used_bytes = at + need;
            return finish(arena, out, (uint32_t)len);
        }
    }
    return new_exact_other_or_failed(arena, s, len);
}

MYSTR_GCC_HOT MyStr* mystr_new_n(MyArena* arena, const char* s, size_t n) {

    return new_exact_or_failed(arena, s, bounded_len(s, n));
}

MYSTR_GCC_HOT MyStr* mystr_new_exact(MyArena* arena, const char* s, size_t n) {

    return new_exact_or_failed(arena, s, n);
}

MYSTR_GCC_HOT MyStr* mystr_new(MyArena* arena, const char* s) {

    // strlen already found the length and the NUL, so skip new_n's rescan of
    // the same bytes and store straight away with the exact length.
    return new_exact_or_failed(arena, s, strlen(s)); //-V522
}
#else
MYSTR_HOT_HELPER MyStr* mystr_new_n_raw(MyArena* arena, const char* s,
                                        size_t n) {

    return new_exact(arena, s, bounded_len(s, n));
}

MyStr* mystr_new_n(MyArena* arena, const char* s, size_t n) {

    return or_failed(mystr_new_n_raw(arena, s, n));
}

MYSTR_HOT_HELPER MyStr* mystr_new_exact_raw(MyArena* arena, const char* s,
                                            size_t n) {

    return new_exact(arena, s, n);
}

MyStr* mystr_new_exact(MyArena* arena, const char* s, size_t n) {

    return or_failed(mystr_new_exact_raw(arena, s, n));
}

MYSTR_HOT_HELPER MyStr* mystr_new_raw(MyArena* arena, const char* s) {

    // strlen already found the length and the NUL, so skip new_n's rescan of
    // the same bytes and store straight away with the exact length.
    return new_exact(arena, s, strlen(s)); //-V522
}

MyStr* mystr_new(MyArena* arena, const char* s) {

    return or_failed(mystr_new_raw(arena, s));
}
#endif

// The printf conversions mystr formats itself: %d %i %u %x %X %s %c and %%,
// with the - and 0 flags, a width, and the h hh l ll z j t lengths. That is
// what string-building formats are made of, and vsnprintf spends most of a
// short call (~100 ns on the Windows CRTs) on machinery they never use:
// locale, the FILE-shaped output, float support. Anything else - a precision,
// *, +, space, #, floats, pointers, a NULL %s - returns -1 before the result
// is used, and the caller formats the whole string with vsnprintf instead,
// so output is always exactly printf's.
//
// Writes at most `cap` bytes and no NUL. Returns the length, or -1 for a
// format it leaves to vsnprintf or a result longer than `cap`.
enum {
    LEN_INT,
    LEN_CHAR,
    LEN_SHORT,
    LEN_LONG,
    LEN_LLONG,
    LEN_SIZE,
    LEN_MAX,
    LEN_PTRDIFF
};

static int fmt_fast(char* out, size_t cap, const char* f, va_list* ap) {

    size_t n = 0;
    for (;;) {
        // Literal text up to the next conversion, copied in one go.
        const char* lit = f;
        while (*f != '\0' && *f != '%') {
            ++f;
        }
        const size_t run = (size_t)(f - lit);
        if (run != 0) {
            if (run > cap - n) {
                return -1;
            }
            memcpy(out + n, lit, run);
            n += run;
        }
        if (*f == '\0') {
            return n > 0x7FFFFFFFu ? -1 : (int)n;
        }
        ++f; // the '%'
        int left = 0;
        int zero = 0;
        for (;; ++f) {
            if (*f == '-') {
                left = 1;
            } else if (*f == '0') {
                zero = 1;
            } else {
                break;
            }
        }
        size_t width = 0;
        while (*f >= '0' && *f <= '9') {
            width = width * 10 + (size_t)(*f++ - '0');
            if (width > cap) {
                return -1;
            }
        }
        int len = LEN_INT;
        switch (*f) {
        case 'h':
            ++f;
            len = LEN_SHORT;
            if (*f == 'h') {
                ++f;
                len = LEN_CHAR;
            }
            break;
        case 'l':
            ++f;
            len = LEN_LONG;
            if (*f == 'l') {
                ++f;
                len = LEN_LLONG;
            }
            break;
        case 'z':
            ++f;
            len = LEN_SIZE;
            break;
        case 'j':
            ++f;
            len = LEN_MAX;
            break;
        case 't':
            ++f;
            len = LEN_PTRDIFF;
            break;
        default:
            break;
        }
        const char conv = *f++;
        char digits[24];
        const char* body = NULL;
        size_t body_len = 0;
        char sign = 0;
        int numeric = 1;
        switch (conv) {
        case '%':
            if (left || zero || width != 0 || len != LEN_INT) {
                return -1;
            }
            if (n == cap) {
                return -1;
            }
            out[n++] = '%';
            continue;
        case 'd':
        case 'i': {
            long long v = 0;
            switch (len) {
            case LEN_CHAR:
                v = (signed char)va_arg(*ap, int);
                break;
            case LEN_SHORT:
                v = (short)va_arg(*ap, int);
                break;
            case LEN_LONG:
                v = va_arg(*ap, long); //-V1037
                break;
            case LEN_LLONG:
                v = va_arg(*ap, long long); //-V1037
                break;
            case LEN_SIZE: // z and t both take a ptrdiff_t-sized int
            case LEN_PTRDIFF:
                v = (long long)va_arg(*ap, ptrdiff_t); //-V1037
                break;
            case LEN_MAX:
                v = (long long)va_arg(*ap, intmax_t); //-V1037
                break;
            default:
                v = va_arg(*ap, int);
                break;
            }
            uint64_t mag = (unsigned long long)v;
            if (v < 0) {
                sign = '-';
                mag = 0ull - mag;
            }
            char* d = digits + sizeof digits;
            do {
                *--d = (char)('0' + (int)(mag % 10u));
                mag /= 10u;
            } while (mag != 0);
            body = d;
            body_len = (size_t)(digits + sizeof digits - d);
            break;
        }
        case 'u':
        case 'x':
        case 'X': {
            uint64_t v = 0;
            switch (len) {
            case LEN_CHAR:
                v = (uchar)va_arg(*ap, unsigned);
                break;
            case LEN_SHORT:
                v = (unsigned short)va_arg(*ap, unsigned);
                break;
            case LEN_LONG:
                v = va_arg(*ap, unsigned long); //-V1037
                break;
            case LEN_LLONG:
                v = va_arg(*ap, unsigned long long); //-V1037
                break;
            case LEN_SIZE: // z and t both take a size_t-sized int
            case LEN_PTRDIFF:
                v = va_arg(*ap, size_t); //-V1037
                break;
            case LEN_MAX:
                v = (unsigned long long)va_arg(*ap, uintmax_t); //-V1037
                break;
            default:
                v = va_arg(*ap, unsigned);
                break;
            }
            const uint32_t base = conv == 'u' ? 10u : 16u;
            const char* const set = conv == 'X' ? "0123456789ABCDEF"
                                                : "0123456789abcdef";
            char* d = digits + sizeof digits;
            do {
                *--d = set[v % base];
                v /= base;
            } while (v != 0);
            body = d;
            body_len = (size_t)(digits + sizeof digits - d);
            break;
        }
        case 's':
            if (len != LEN_INT || zero) {
                return -1; // %ls is wide; 0 with %s is undefined
            }
            body = va_arg(*ap, const char*);
            if (body == NULL) {
                return -1; // printf's "(null)" differs by CRT: let it say
            }
            body_len = strlen(body);
            numeric = 0;
            break;
        case 'c':
            if (len != LEN_INT || zero) {
                return -1;
            }
            digits[0] = (char)va_arg(*ap, int);
            body = digits;
            body_len = 1;
            numeric = 0;
            break;
        default:
            return -1; // precision, *, +, space, #, floats, %p, %n, ...
        }
        const size_t total = body_len + (sign != 0 ? 1u : 0u);
        const size_t pad = width > total ? width - total : 0;
        if (total + pad > cap - n) {
            return -1;
        }
        if (!left && !(zero && numeric)) {
            memset(out + n, ' ', pad);
            n += pad;
        }
        if (sign != 0) {
            out[n++] = sign;
        }
        if (!left && zero && numeric) {
            memset(out + n, '0', pad);
            n += pad;
        }
        memcpy(out + n, body, body_len);
        n += body_len;
        if (left) {
            memset(out + n, ' ', pad);
            n += pad;
        }
    }
}

// A formatted string first tries to fit here (on the stack), so the common
// short case needs one vsnprintf, not two. Output at least this long falls
// back to measuring, then formatting into the arena.
#define MYSTR_FMT_STACK 256

MyStr* mystr_fmt(MyArena* arena, const char* fmt, ...) {

    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt); //-V614

    // Fast path: one vsnprintf, straight into the arena. Reserve room for the
    // largest short result, format into it, then give back what was not used.
    // Formatting into a stack buffer and copying cost a second pass over the
    // bytes: 68 -> 61 ns per string for "item %ld;", and one buffer fewer.
    // Fastest: mystr formats it itself (see fmt_fast) into a stack buffer,
    // then one exact push. Reserving the quick room below and trimming it
    // cost more than the formatting once vsnprintf was out of the way.
    {
        char text[MYSTR_FMT_STACK];
        // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
        va_list own;
        va_copy(own, args); //-V614
        const int n = fmt_fast(text, sizeof text, fmt, &own);
        va_end(own);
        if (n >= 0) {
            va_end(args);
            return or_failed(new_exact(arena, text, (size_t)n));
        }
    }
    const uint32_t mark = mymem_arena_get_used(arena);
    MyStr* quick = alloc(arena, MYSTR_FMT_STACK);
    if (quick == NULL) {
        va_end(args);
        return or_failed(NULL); // the slow path set the message
    }
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list once;
    va_copy(once, args); //-V614
    // A conversion fmt_fast leaves to the CRT, or longer than the room.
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
        const uint32_t start = (uint32_t)((uintptr_t)quick -
                                          (uintptr_t)mymem_arena_get_data(
                                              arena));
        const uint32_t keep = (uint32_t)((sizeof(MyStr) + (size_t)short_len +
                                          1 + 3) &
                                         ~(size_t)3);
        mymem_arena_pop_to(arena, mymem_mark((uint32_t)((size_t)start + keep)));
        (void)mark;
        finish(arena, quick, (uint32_t)short_len);
        va_end(args);
        return quick;
    }
    if (short_len < 0) {
        va_end(args);
        (void)mymem_fail("cannot format a string: '%s' is not a valid format",
                         fmt);
        return or_failed(NULL);
    }

    // Long path: it did not fit, so measure with the original args and format
    // straight into the arena. (Rare: only for output >= MYSTR_FMT_STACK.)
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list measure;
    va_copy(measure, args); //-V614
    const int len = vsnprintf(NULL, 0, fmt, measure);
    va_end(measure);
    if (len < 0) {
        va_end(args);
        (void)mymem_fail("cannot format a string: '%s' is not a valid format",
                         fmt);
        return or_failed(NULL);
    }
    MyStr* out = alloc(arena, (size_t)len);
    if (out != NULL) {
        vsnprintf(out->bytes, (size_t)len + 1, fmt, args);
        finish(arena, out, (uint32_t)len);
    }
    va_end(args);
    return or_failed(out);
}

// Numbers to strings, as std::to_string does. The integers are written
// straight from their digits, with no format string to parse; the double
// uses "%f", which is what to_string is defined to produce.
//
// Two digits per divide, from a table of "00".."99": half the divides of one
// digit at a time, which is what std::to_char's implementations do too.
static const char two_digits[201] =
    "00010203040506070809101112131415161718192021222324252627282930313233343536"
    "37383940414243444546474849505152535455565758596061626364656667686970717273"
    "74757677787980818283848586878889909192939495969798"
    "99";

// Writes the digits ending just before `end` and returns where they start.
static char* digits_before(char* end, uint64_t mag, int neg) {

    char* d = end;
    while (mag >= 100u) {
        const uint32_t pair = (uint32_t)(mag % 100u) * 2u;
        mag /= 100u;
        d -= 2;
        d[0] = two_digits[pair];
        d[1] = two_digits[pair + 1];
    }
    if (mag >= 10u) {
        d -= 2;
        d[0] = two_digits[mag * 2u];
        d[1] = two_digits[mag * 2u + 1];
    } else {
        *--d = (char)('0' + (int)mag);
    }
    if (neg) {
        *--d = '-';
    }
    return d;
}

static MyStr* from_magnitude(MyArena* arena, uint64_t mag, int neg) {

    char digits[24];
    char* const end = digits + sizeof digits;
    char* d = digits_before(end, mag, neg);
    // A call, not new_exact inline: with it inlined beside the 64-bit digit
    // loop, MSVC's from_i64 went from 11.8 to 14.4 ns.
    return mystr_new_exact(arena, d, (size_t)(end - d)); //-V782
}

// The same, in 32-bit arithmetic: a 32-bit divide by a constant is a
// cheaper multiply than a 64-bit one on 32-bit targets, and no dearer on
// 64-bit ones.
static MyStr* from_magnitude32(MyArena* arena, uint32_t mag, int neg) {

    char digits[16];
    char* const end = digits + sizeof digits;
    char* d = end;
    while (mag >= 100u) {
        const uint32_t pair = (mag % 100u) * 2u;
        mag /= 100u;
        d -= 2;
        d[0] = two_digits[pair];
        d[1] = two_digits[pair + 1];
    }
    if (mag >= 10u) {
        d -= 2;
        d[0] = two_digits[mag * 2u];
        d[1] = two_digits[mag * 2u + 1];
    } else {
        *--d = (char)('0' + (int)mag);
    }
    if (neg) {
        *--d = '-';
    }
    return new_exact(arena, d, (size_t)(end - d)); //-V782
}

MYSTR_HOT_HELPER MyStr* mystr_from_i32_raw(MyArena* arena, int32_t v) {

    const uint32_t mag = (uint32_t)v;
    return v < 0 ? from_magnitude32(arena, 0u - mag, 1)
                 : from_magnitude32(arena, mag, 0);
}

MyStr* mystr_from_i32(MyArena* arena, int32_t v) {

    return or_failed(mystr_from_i32_raw(arena, v));
}

MYSTR_HOT_HELPER MyStr* mystr_from_u32_raw(MyArena* arena, uint32_t v) {

    return from_magnitude32(arena, (uint32_t)v, 0);
}

MyStr* mystr_from_u32(MyArena* arena, uint32_t v) {

    return or_failed(mystr_from_u32_raw(arena, v));
}

MYSTR_HOT_HELPER MyStr* mystr_from_i64_raw(MyArena* arena, int64_t v) {

    const uint64_t mag = (unsigned long long)v;
    return v < 0 ? from_magnitude(arena, 0ull - mag, 1)
                 : from_magnitude(arena, mag, 0);
}

MyStr* mystr_from_i64(MyArena* arena, int64_t v) {

    return or_failed(mystr_from_i64_raw(arena, v));
}

MYSTR_HOT_HELPER MyStr* mystr_from_u64_raw(MyArena* arena, uint64_t v) {

    return from_magnitude(arena, v, 0);
}

MyStr* mystr_from_u64(MyArena* arena, uint64_t v) {

    return or_failed(mystr_from_u64_raw(arena, v));
}

MYSTR_HOT_HELPER MyStr* mystr_from_float_raw(MyArena* arena, double v) {

    return mystr_fmt(arena, "%f", v);
}

MyStr* mystr_from_float(MyArena* arena, double v) {

    return or_failed(mystr_from_float_raw(arena, v));
}

int mystr_cmp_qsort(const void* a, const void* b) {

    return mystr_cmp(*(const MyStr* const*)a, *(const MyStr* const*)b);
}

int mystr_cmp_desc(const MyStr* a, const MyStr* b) {

    // Not -mystr_cmp: only its sign is meaningful, and INT_MIN cannot be
    // negated. `a` after `b` is one compare.
    const int c = mystr_cmp(a, b);
    if (c < 0) {
        return 1;
    }
    return c > 0 ? -1 : 0;
}

// --- mystr_sort and mystr_sort_by -----------------------------------------
//
// qsort reaches the compare through a function pointer on every step, which
// no compiler sees through; on MSVC that cost 1.15-1.21x against std::sort.
// mystr_sort has the fixed order inline. mystr_sort_by takes any order (case
// folding, a locale, a field) and pays one call per compare, as qsort does,
// but with typed strings and no casts.

enum { SORT_SHORT_RUN = 16 };

// Equal keys gathered in one pass (mystr_sort_impl.h), on every platform:
// first measured on Mac clang, then on CI (MSVC, GCC; Intel and AMD), where
// sort_by gained 10-25% and mystr_sort / sort_desc 5-15%.
#define MYSTR_SORT_EQUAL_RUNS 1

static void sort_swap(MyStr** a, size_t i, size_t j) {

    MyStr* const t = a[i];
    a[i] = a[j];
    a[j] = t;
}

static unsigned sort_depth(size_t n) {

    unsigned depth = 0;
    for (size_t m = n; m > 1; m >>= 1) {
        depth += 2; // 2 * log2(n), as introsort's bound
    }
    return depth;
}

#define SORT_FN(name) sort_fixed_##name
#define SORT_CMP(a, b) mystr_cmp((a), (b))
#include "mystr_sort_impl.h"
#undef SORT_FN
#undef SORT_CMP

#define SORT_FN(name) sort_by_##name
#define SORT_CMP(a, b) cmp((a), (b))
#include "mystr_sort_impl.h"
#undef SORT_FN
#undef SORT_CMP

#define SORT_FN(name) sort_desc_##name
#define SORT_CMP(a, b) mystr_cmp_desc((a), (b))
#include "mystr_sort_impl.h"
#undef SORT_FN
#undef SORT_CMP

void mystr_sort(MyStr** strs, size_t n) {

    if (strs == NULL || n < 2) {
        return;
    }
    sort_fixed_intro(strs, n, sort_depth(n), NULL SORT_LM(1));
}

void mystr_sort_by(MyStr** strs, size_t n, MyStrCmp cmp) {

    if (strs == NULL || n < 2 || cmp == NULL) {
        return;
    }
    sort_by_intro(strs, n, sort_depth(n), cmp SORT_LM(1));
}

void mystr_sort_desc(MyStr** strs, size_t n) {

    if (strs == NULL || n < 2) {
        return;
    }
    sort_desc_intro(strs, n, sort_depth(n), NULL SORT_LM(1));
}

// The wyhash construction: each 16 bytes folded by one 64x64->128 multiply
// (mum: the two halves of the product xored), with three independent lanes
// past 48 bytes so the multiplies overlap. Short strings take two reads that
// may overlap, never past the end.
//
// It replaced word-at-a-time FNV with a full finalizer per word, which was
// sound but serial: every word waited on the last one's multiply, 14 ns for
// 64 bytes against std::hash's 4, and interning at 64 bytes lost 1.6x on
// that alone. Each multiply here spreads every input bit over the whole
// 128-bit product, so it needs no separate finalizer.
//
// Hashes are not saved anywhere, so the change of function is free.
// The multiply, reads and fold live in mystr.h, with the short path, so
// mystr_hash can hash a short string inline; these are the same functions.
static uint64_t mum(uint64_t a, uint64_t b) { return mystr_mum(a, b); }
static uint64_t read64(const uchar* p) { return mystr_read64(p); }

static const uint64_t hash_k0 = MYSTR_HASH_K0;
static const uint64_t hash_k1 = MYSTR_HASH_K1;
static const uint64_t hash_k2 = MYSTR_HASH_K2;
static const uint64_t hash_k3 = MYSTR_HASH_K3;

static uint32_t hash_fold(uint64_t h) { return mystr_hash_fold(h); }

// 17 to 64 bytes: the first and last 16 (and past 32, the 16 after the
// first and before the last), reads that may overlap but never pass the
// end, each pair folded by its own multiply. The multiplies are all
// independent, so they overlap, and one more combines them: two multiplies
// deep, where the general loop below was three for 64 bytes and four for 48.
static uint32_t hash_mid(const uchar* p, uint32_t n) {

    const uint64_t seed = hash_k0 ^ n;
    uint64_t x = mum(read64(p) ^ hash_k1, read64(p + 8) ^ seed);
    uint64_t y = mum(read64(p + n - 16) ^ hash_k2, read64(p + n - 8) ^ seed);
    if (n > 32) {
        x ^= mum(read64(p + 16) ^ hash_k3, read64(p + 24) ^ seed);
        y ^= mum(read64(p + n - 32) ^ hash_k2 ^ hash_k3,
                 read64(p + n - 24) ^ hash_k1 ^ seed);
    }
    return hash_fold(mum(x ^ hash_k3, y ^ hash_k1 ^ n));
}

// More than 16 bytes (17 to 64 by hash_mid, longer by the loop): out of
// line, so the short path below stays small enough to inline where a string
// is made and hashed straight away.
static uint32_t hash_long(const uchar* p, uint32_t n) {

    if (n <= 64) {
        return hash_mid(p, n);
    }
    uint64_t seed = hash_k0;
    uint32_t i = n;
    // n > 64 here, so there is always a 48-byte block to take.
    {
        uint64_t s1 = seed;
        uint64_t s2 = seed;
        do {
            seed = mum(read64(p) ^ hash_k1, read64(p + 8) ^ seed);
            s1 = mum(read64(p + 16) ^ hash_k2, read64(p + 24) ^ s1);
            s2 = mum(read64(p + 32) ^ hash_k3, read64(p + 40) ^ s2);
            p += 48;
            i -= 48;
        } while (i > 48);
        seed ^= s1 ^ s2;
    }
    while (i > 16) {
        seed = mum(read64(p) ^ hash_k1, read64(p + 8) ^ seed);
        i -= 16;
        p += 16;
    }
    const uint64_t a = read64(p + i - 16);
    const uint64_t b = read64(p + i - 8);
    return hash_fold(mum(hash_k1 ^ n, mum(a ^ hash_k1, b ^ seed)));
}

static inline uint32_t hash_of(const char* text, uint32_t n) {

    if (n > 16) {
        return hash_long((const uchar*)text, n);
    }
    return mystr_hash_short(text, n);
}

uint32_t mystr_hash_long(const char* text, uint32_t n) {

    return hash_long((const uchar*)text, n);
}

uint64_t mystr_hash_compute(const MyStr* s) {

    // A MyStr is exposed as const, but its hash is a cache: fill it in once.
    MyStr* m = (MyStr*)s;
    m->hash = hash_of(m->bytes, m->head.len);
    return m->hash;
}

MyOffset mystr_offset_of(const MyArena* arena, const MyStr* s) {

    if (!in_arena(arena, s)) {
        // Pass a pointer that cannot be in the arena: the message says so.
        return mymem_arena_offset_of(arena, (const void*)(uintptr_t)1); //-V566
    }
    return mymem_arena_offset_of(arena, s);
}

const MyStr* mystr_at(const MyArena* arena, MyOffset offset) {

    const void* p = mymem_arena_at(arena, offset);
    if (p == NULL) {
        mymem_arena_offset_of(arena, (const void*)(uintptr_t)-1);
        return NULL;
    }
    const MyStr* s = (const MyStr*)p;
    if (!in_arena(arena, s)) {
        // Not where a string starts: make the message say so, instead of
        // mymem's (which would be about the offset).
        mymem_arena_offset_of(arena, (const void*)(uintptr_t)1); //-V566
        return NULL;
    }
    return s;
}

// --- Interning ---------------------------------------------------------------
//
// One copy of each string per arena. The index is an open-addressed table of
// {offset, hash} pairs in the arena itself (no pointers), so it saves and
// loads with the strings. A lookup compares the stored hash before it reads
// a string, so a probe that misses never touches string memory.
//
// New strings go into the table in place; when it passes 70% full a table of
// twice the slots is pushed and the old one is left behind (an arena has no
// free), which costs at most the final table's size again in total. The
// table's offset lives in a small state pushed once, and the state's offset
// in a per-thread list keyed by arena id.
//
// The state is only good while nothing it owns has been popped. The arena's
// low_water mark records the lowest point any pop, clear or temp end has
// taken it to; one compare against the end of the index's last push says
// whether the state survives. If it does not, interning starts over in
// whatever the arena now holds, so a cleared arena interns again correctly.

typedef struct MyStrSlot {
    uint32_t offset; // of a MyStr; 0 marks an empty slot (no string is at 0:
                     // the state is pushed before any interned string)
    uint32_t hash;   // that string's hash_of, never 0
} MyStrSlot;

// A C99 flexible array member is standard C; Visual Studio 2022's cl still
// reports it as C4200 under /permissive-, so that warning is off for it.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(disable : 4200)
#endif
typedef struct MyStrTable {
    uint32_t magic; // MYSTR_TABLE_MAGIC
    uint32_t slots; // a power of two
    uint32_t count;
    uint32_t reserved;
    MyStrSlot entries[];
} MyStrTable;
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

// "TSL2": the {offset, hash} layout. The offset-only tables before it used
// another value, so one loaded from an old save is not misread.
#define MYSTR_TABLE_MAGIC 0x324C5354u
#define MYSTR_TABLE_MIN 16u

// Where one arena's intern state is: one entry per arena that has interned.
// Kept in the library rather than the arena, because entries hold pointers
// and pointers cannot be saved. The list is per thread: each thread has its
// own, so two threads never touch the same entry and no lock is needed. A
// thread that interns in more than the fixed number of arenas gets another
// page of entries.
#define INTERN_PAGE 32u

typedef struct MyInternEntry {
    uint32_t arena_id;
    uint32_t offset; // where the state was pushed in that arena
} MyInternEntry;

typedef struct MyInternPage {
    MyInternEntry entries[INTERN_PAGE];
    uint32_t used;
    struct MyInternPage* next;
} MyInternPage;

static MYMEM_THREAD_LOCAL MyInternPage* intern_pages;

static MyInternEntry* find_entry(uint32_t id) {

    for (MyInternPage* p = intern_pages; p != NULL; p = p->next) {
        for (uint32_t i = 0; i < p->used; ++i) {
            if (p->entries[i].arena_id == id) {
                return &p->entries[i];
            }
        }
    }
    return NULL;
}

static MyInternEntry* new_entry(uint32_t id) {

    if (intern_pages == NULL || intern_pages->used == INTERN_PAGE) {
        MyInternPage* page = (MyInternPage*)malloc(sizeof(MyInternPage));
        if (page == NULL) {
            return NULL;
        }
        page->used = 0;
        page->next = intern_pages;
        intern_pages = page;
    }
    MyInternEntry* e = &intern_pages->entries[intern_pages->used++];
    e->arena_id = id;
    e->offset = 0;
    return e;
}

// The state at `offset`, if one is really there: inside the used bytes, with
// its magic, and naming its own offset. Checked in every build, not asserted:
// ids wrap after 65536 arenas a thread, so an entry can outlive its arena.
static MyInternState* state_at(MyArena* arena, uint32_t offset) {

    if ((uint64_t)offset + sizeof(MyInternState) > arena->used_bytes ||
        offset % (uint32_t)MYMEM_ALIGNOF(MyInternState) != 0) {
        return NULL;
    }
    MyInternState* state = (MyInternState*)(void*)(arena->data + offset);
    if (state->magic != MYSTR_INTERN_MAGIC || state->offset != offset) {
        return NULL;
    }
    return state;
}

// A table loaded from a file is trusted only after every slot is shown to
// name a whole string inside the arena. Run once, when a loaded state is
// adopted; tables this process built are right by construction.
static int table_holds(MyArena* arena, uint32_t table_offset) {

    const uint32_t used = arena->used_bytes;
    if (table_offset == 0) {
        return 1;
    }
    if ((uint64_t)table_offset + sizeof(MyStrTable) > used ||
        table_offset % (uint32_t)MYMEM_ALIGNOF(MyStrTable) != 0) {
        return 0;
    }
    const MyStrTable* t = (const MyStrTable*)(void*)(arena->data +
                                                     table_offset);
    if (t->magic != MYSTR_TABLE_MAGIC || t->slots < MYSTR_TABLE_MIN ||
        (t->slots & (t->slots - 1)) != 0 ||
        (uint64_t)table_offset + sizeof(MyStrTable) +
                (uint64_t)t->slots * sizeof(MyStrSlot) >
            used) {
        return 0;
    }
    for (uint32_t i = 0; i < t->slots; ++i) {
        const uint32_t off = t->entries[i].offset;
        if (off != 0 &&
            (off % (uint32_t)MYMEM_ALIGNOF(MyStr) != 0 ||
             !in_arena(arena, (const MyStr*)(void*)(arena->data + off)))) {
            return 0;
        }
    }
    return 1;
}

// An arena just loaded: mymem_arena_load gave it a new id and no entry of its
// own, but the bytes it now holds were written by the source arena and
// include that arena's state, at an offset some entry of this thread names.
// Find a state that holds together there, and a table it can trust.
static MyInternState* adopt_state(MyArena* arena) {

    for (MyInternPage* p = intern_pages; p != NULL; p = p->next) {
        for (uint32_t i = 0; i < p->used; ++i) {
            MyInternState* state = state_at(arena, p->entries[i].offset);
            if (state != NULL) {
                if (!table_holds(arena, state->table_offset)) {
                    state->table_offset = 0; // the strings stay; the index
                                             // starts over from here
                }
                return state;
            }
        }
    }
    return NULL;
}

// This arena's intern state, making it as needed. NULL if a push or the
// list's page cannot be had.
//
// The arena itself says where the state is (intern_offset) and how far the
// index reached (intern_high); its low_water says whether anything below
// that has been popped since. So the common call is two compares and the
// state's own check, with no list walk.
static MyInternState* intern_state(MyArena* arena) {

    MyInternState* state = NULL;
    if (arena->intern_high != 0) {
        // Nothing the index pushed has been popped: the state is as left.
        if (arena->low_water >= arena->intern_high) {
            state = state_at(arena, arena->intern_offset);
        }
    } else {
        // First intern in this arena object: a loaded arena may already hold
        // a state, at an offset this thread has recorded for some arena.
        state = adopt_state(arena);
    }
    if (state == NULL) {
        state = (MyInternState*)mymem_arena_push_zero(
            arena,
            sizeof(MyInternState),
            mymem_count(1),
            mymem_align((uint32_t)MYMEM_ALIGNOF(MyInternState)));
        if (state == NULL) {
            arena->intern_high = 0; // nothing to trust: start over next time
            return NULL;
        }
        state->magic = MYSTR_INTERN_MAGIC;
        state->offset = (uint32_t)((uchar*)state - arena->data);
    }
    if (state->arena != arena->id || arena->intern_high == 0 ||
        arena->intern_offset != state->offset) {
        // New to this arena: record it in the thread's list too, which is
        // what lets a copy of these bytes, loaded later, find it.
        MyInternEntry* entry = find_entry(arena->id);
        if (entry == NULL) {
            entry = new_entry(arena->id);
        }
        if (entry == NULL) {
            return NULL;
        }
        entry->offset = state->offset;
        state->arena = arena->id;
    }
    arena->intern_offset = state->offset;
    arena->intern_high = arena->used_bytes;
    // From here the mark only needs to catch pops after this call.
    arena->low_water = 0xFFFFFFFFu;
    return state;
}

static MyStrTable* new_str_table(MyArena* arena, uint32_t slots) {

    MyStrTable* t = (MyStrTable*)mymem_arena_push_zero(
        arena,
        sizeof(MyStrTable) + (size_t)slots * sizeof(MyStrSlot),
        mymem_count(1),
        mymem_align((uint32_t)MYMEM_ALIGNOF(MyStrTable)));
    if (t != NULL) {
        t->magic = MYSTR_TABLE_MAGIC;
        t->slots = slots;
    }
    return t;
}

static void table_put(MyStrTable* t, uint32_t offset, uint32_t hash) {

    const uint32_t mask = t->slots - 1;
    uint32_t i = hash & mask;
    while (t->entries[i].offset != 0) {
        i = (i + 1) & mask;
    }
    t->entries[i].offset = offset;
    t->entries[i].hash = hash;
    ++t->count;
}

// The compare after a hash match, which is usually equal: an intern hit.
// 17 to 64 bytes inline, the chunks mystr_copy_small moves (the first and
// last 16, and past 32 the 16 after the first and before the last), all
// differences ORed and tested once; mystr_bytes_equal called memcmp for
// every equal string over 16 bytes. Only here: in mystr_bytes_equal itself,
// where most strings compared differ in the first word, the extra code made
// eq and rfind slower.
static int intern_bytes_equal(const char* a, const char* b, size_t n) {

#ifdef MYSTR_WORD_PATHS
    if (n > 16 && n <= 64) {
        MyStrChunk16 a0, b0, a1, b1;
        memcpy(&a0, a, 16);
        memcpy(&b0, b, 16);
        memcpy(&a1, a + n - 16, 16);
        memcpy(&b1, b + n - 16, 16);
        uint64_t diff = (a0.lo ^ b0.lo) | (a0.hi ^ b0.hi) | (a1.lo ^ b1.lo) |
                        (a1.hi ^ b1.hi);
        if (n > 32) {
            MyStrChunk16 a2, b2, a3, b3;
            memcpy(&a2, a + 16, 16);
            memcpy(&b2, b + 16, 16);
            memcpy(&a3, a + n - 32, 16);
            memcpy(&b3, b + n - 32, 16);
            diff |= (a2.lo ^ b2.lo) | (a2.hi ^ b2.hi) | (a3.lo ^ b3.lo) |
                    (a3.hi ^ b3.hi);
        }
        return diff == 0;
    }
#endif
    return mystr_bytes_equal(a, b, n);
}

static MyStr* intern_in(MyArena* arena, const char* s, size_t len) {

    if ((uint64_t)len > (uint64_t)MYMEM_MAX_SIZE) {
        return mystr_new_exact(arena, s, len); // fails with its message
    }
    MyInternState* state = intern_state(arena);
    if (state == NULL) {
        return NULL;
    }
    const uint32_t h = hash_of(s, (uint32_t)len);
    MyStrTable* t = state->table_offset != 0
                        ? (MyStrTable*)(void*)(arena->data +
                                               state->table_offset)
                        : NULL;
    if (t != NULL) {
        const uint32_t mask = t->slots - 1;
        for (uint32_t i = h & mask; t->entries[i].offset != 0;
             i = (i + 1) & mask) {
            if (t->entries[i].hash == h) {
                MyStr* there = (MyStr*)(void*)(arena->data +
                                               t->entries[i].offset);
                if (there->head.len == (uint32_t)len &&
                    intern_bytes_equal(there->bytes, s, len)) {
                    return there;
                }
            }
        }
    }
    // Out of line on purpose: most interns are found above and never get
    // here, and new_exact's fast path inlined into this function slowed the
    // lookups, 8-byte interning going from 15 to 34 ns with clang.
    MyStr* made = new_exact_other(arena, s, len);
    if (made == NULL) {
        return NULL;
    }
    made->hash = h; // the same hash mystr_hash would compute
    if (t == NULL || (t->count + 1) * 10 >= t->slots * 7) {
        MyStrTable* grown = new_str_table(
            arena, t == NULL ? MYSTR_TABLE_MIN : t->slots * 2);
        if (grown == NULL) {
            arena->intern_high = arena->used_bytes;
            return NULL;
        }
        if (t != NULL) {
            for (uint32_t i = 0; i < t->slots; ++i) {
                if (t->entries[i].offset != 0) {
                    table_put(grown, t->entries[i].offset, t->entries[i].hash);
                }
            }
        }
        t = grown;
        state->table_offset = (uint32_t)((uchar*)grown - arena->data);
    }
    table_put(t, (uint32_t)((uchar*)made - arena->data), h);
    arena->intern_high = arena->used_bytes;
    return made;
}

MyInterned mystr_intern_n(MyArena* arena, const char* s, size_t n) {

    MyInterned in = {or_failed_const(intern_in(arena, s, bounded_len(s, n)))};
    return in;
}

MyInterned mystr_intern(MyArena* arena, const char* s) {

    MyInterned in = {or_failed_const(intern_in(arena, s, strlen(s)))};
    return in;
}

MyInterned mystr_intern_exact(MyArena* arena, const char* s, size_t n) {

    MyInterned in = {or_failed_const(intern_in(arena, s, n))};
    return in;
}

// --- Builders ----------------------------------------------------------------
//
// A builder owns the top of its arena while it is open. begin() lays down the
// builder, the string's header and a first room in one push, so the bytes are
// always where the string will be and end() never moves them. The room is
// claimed as used bytes (so ASan lets the inline add write it), the inline add
// in mystr.h fills it, and the slow path below claims more, doubling, when it
// runs out. end() writes the NUL and gives the unused room back.

// The first room: enough for most strings, and grown by doubling after that.
#define BUILDER_FIRST_ROOM 256u

// Offset of `p` in the arena: every pointer here is inside it.
static uint32_t offset_in(MyArena* arena, const char* p) {

    return (uint32_t)((const uchar*)p - arena->data); // a field read, no call
}

// Mark `b` failed, after the failure's message is set: from now on every add
// takes the slow path (cur and end are NULL) and returns 0, and end() returns
// NULL. Returns 0, for `return builder_fail(b)`.
static uint32_t builder_fail(MyStrBuilder* b) {

    b->failed = 1;
    b->cur = NULL;
    b->end = NULL;
    return 0;
}

// Give back the room after `cur`, if the builder is still at the top of its
// arena. Returns 0 if something else was pushed while the builder was open.
static uint32_t give_back_room(MyStrBuilder* b) {

    const uint32_t end = offset_in(b->arena, b->end);
    if (b->arena->used_bytes != end) {
        return 0;
    }
    // The builder owns the top, so the mark is known good: give it back
    // directly rather than through pop_to's checks and messages.
    mymem_arena_discard_to(b->arena, offset_in(b->arena, b->cur));
    b->end = b->cur;
    return 1;
}

// Something else was pushed after the builder's room (a nested builder, say),
// so the room cannot grow in place: lay down a new header and room at the top
// of the arena and move the bytes so far there. The old copy stays behind as
// unused space. Rare, so it is a copy and not a smarter scheme.
static uint32_t move_to_top(MyStrBuilder* b, size_t want, size_t need) {

    const size_t have = (size_t)(b->cur - b->str->bytes);
    const uint32_t align = (uint32_t)MYMEM_ALIGNOF(MyStr);
    uchar* p = (uchar*)mymem_arena_push(b->arena,
                                        sizeof(MyStr) + have + want,
                                        mymem_count(1),
                                        mymem_align(align));
    if (p == NULL && want > need) {
        want = need;
        p = (uchar*)mymem_arena_push(b->arena,
                                     sizeof(MyStr) + have + want,
                                     mymem_count(1),
                                     mymem_align(align));
    }
    if (p == NULL) {
        return builder_fail(b); // the push set the message
    }
    MyStr* moved = (MyStr*)(void*)p;
    if (have != 0) {
        memcpy(moved->bytes, b->str->bytes, have);
    }
    b->str = moved;
    b->cur = moved->bytes + have;
    b->end = b->cur + want;
    return 1;
}

// Make room for at least `need` more bytes after cur. `data` is what the
// caller wants to write (NULL for add_fmt and reserve): if even `need` bytes
// cannot be had, the failure message is the one mymem_arena_write gives for
// it, so a builder's add fails with the same words as an arena's write.
// A builder in a MyStrBuilderStorage starts in place: its bytes go into the
// storage, after the builder itself, and str stays NULL until they outgrow
// it. Then spill moves them into the arena and the builder carries on as one
// from begin. A short string is so made with no arena work until end, which
// makes it in one mystr_new_exact.
//
// Why: building at the arena's top, as begin's builders do, means claiming
// room at init and giving the unused part back at end, and a run of short
// builders paid about 8 ns a string for that against 2.3 ns for the whole
// mystr_new_exact of the same bytes. Three short pieces took 11 ns, where
// rapidstring, which builds short strings inside its own struct, took 3.7.
#define IN_PLACE_ROOM (sizeof(MyStrBuilderStorage) - sizeof(MyStrBuilder))

static char* in_place_bytes(MyStrBuilder* b) {

    return (char*)(void*)b + sizeof(MyStrBuilder);
}

// Moves an in-place builder's bytes into the arena, with room for at least
// `need` more: the same header-then-room layout begin makes, at the top.
static uint32_t spill(MyStrBuilder* b, size_t need) {

    if ((uint64_t)need > MYSTR_MAX_LEN) {
        (void)too_long(need);
        return builder_fail(b);
    }
    const char* from = in_place_bytes(b);
    const size_t have = (size_t)(b->cur - from);
    size_t want = have > BUILDER_FIRST_ROOM ? have : BUILDER_FIRST_ROOM;
    if (want < need) {
        want = need;
    }
    const uint32_t align = (uint32_t)MYMEM_ALIGNOF(MyStr);
    uchar* p = (uchar*)mymem_arena_push(b->arena,
                                        sizeof(MyStr) + have + want,
                                        mymem_count(1),
                                        mymem_align(align));
    if (p == NULL && want > need) {
        want = need; // the first room did not fit; the request alone may
        p = (uchar*)mymem_arena_push(b->arena,
                                     sizeof(MyStr) + have + want,
                                     mymem_count(1),
                                     mymem_align(align));
    }
    if (p == NULL) {
        return builder_fail(b); // the push set the message
    }
    MyStr* str = (MyStr*)(void*)p;
    if (have != 0) {
        memcpy(str->bytes, from, have);
    }
    b->str = str;
    b->cur = str->bytes + have;
    b->end = b->cur + want;
    return 1;
}

static uint32_t grow(MyStrBuilder* b, size_t need, const void* data) {

    if (b->str == NULL) {
        return spill(b, need); // in place, and outgrown
    }
    // Double: the room so far is at least the bytes so far, so growth is
    // logarithmic and the slow path is rare.
    const size_t have = (size_t)(b->cur - b->str->bytes);
    size_t want = have > BUILDER_FIRST_ROOM ? have : BUILDER_FIRST_ROOM;
    if (want < need) {
        want = need;
    }
    if (!give_back_room(b)) {
        return move_to_top(b, want, need);
    }
    char* room = (char*)push(b->arena, want, 1);
    if (room == NULL && want > need) {
        want = need; // the doubling did not fit; the request alone may
        room = (char*)push(b->arena, want, 1);
    }
    if (room == NULL) {
        if (data != NULL) {
            // Fails exactly as the push did, with the write's wording; the
            // arena is unchanged either way.
            if (mymem_arena_write(b->arena, data, need)) {
                // The commit that failed above worked this time.
                b->cur += need;
                b->end = b->cur;
                return 1;
            }
            return builder_fail(b); // with the write's message
        }
        return builder_fail(b); // the push set the message
    }
    assert(room == b->cur); // align 1 at the top: lands right after the bytes
    b->end = room + want;
    return 1;
}

MyStrBuilder* mystr_builder_begin(MyArena* arena) {

    // One push for the builder, the string header and the first room. The
    // builder's size is a multiple of its alignment, which is at least
    // MyStr's, so the header after it is aligned too.
    const size_t head = sizeof(MyStrBuilder) + sizeof(MyStr);
    const uint32_t align = (uint32_t)MYMEM_ALIGNOF(MyStrBuilder);
    const size_t want = head + BUILDER_FIRST_ROOM;
    // Claimed inline when the room is committed. The top is rarely aligned
    // here (the last end left it wherever its NUL fell), so pad to `align`
    // (8: at most 7 bytes), zeroing the padding with one 8-byte store rather
    // than a memset: the room behind it is ours and is written anyway.
    // Measured: the general inline push, with its memset, was 9% slower than
    // the out-of-line push with LTO; requiring an aligned top found it
    // misaligned almost every time and gained nothing.
    const uint32_t at = arena->used_bytes;
    const uint32_t misalign = (uint32_t)(((uintptr_t)arena->data + at) &
                                         (uintptr_t)(align - 1));
    const uint32_t pad = (align - misalign) & (align - 1);
    uchar* p = NULL;
    if (pad + want < (size_t)(arena->committed_bytes - at)) {
#ifdef MYMEM_ASAN
        ASAN_UNPOISON_MEMORY_REGION(arena->data + at, pad + want);
#endif
        const uint64_t zero = 0;
        memcpy(arena->data + at, &zero, sizeof zero);
        p = arena->data + at + pad;
        arena->used_bytes = at + pad + (uint32_t)want;
    } else {
        p = (uchar*)mymem_arena_push(
            arena, want, mymem_count(1), mymem_align(align));
    }
    if (p == NULL) {
        // Not even the first room: try with none, so a nearly full arena
        // can still build a short string through the slow path.
        p = (uchar*)mymem_arena_push(arena,
                                     head,
                                     mymem_count(1),
                                     mymem_align(MYMEM_ALIGNOF(MyStrBuilder)));
        if (p == NULL) {
            return NULL;
        }
    }
    MyStrBuilder* b = (MyStrBuilder*)(void*)p;
    b->str = (MyStr*)(void*)(p + sizeof(MyStrBuilder));
    b->arena = arena;
    b->cur = b->str->bytes;
    b->end = (char*)mymem_arena_get_data(arena) + mymem_arena_get_used(arena);
    b->failed = 0;
    return b;
}

// The caller's storage must hold a builder and at least 64 bytes of string in
// place. A negative array size fails the compile if a member is ever added
// that does not leave that.
typedef char MyStrBuilderStorageFits
    [sizeof(MyStrBuilder) + 64 <= sizeof(MyStrBuilderStorage) &&
             MYMEM_ALIGNOF(MyStrBuilder) <= MYMEM_ALIGNOF(MyStrBuilderStorage)
         ? 1
         : -1];

MYSTR_HOT MyStrBuilder* mystr_builder_init(MyStrBuilderStorage* storage,
                                           MyArena* arena) {

    // In place: nothing is pushed until the bytes outgrow the storage (see
    // in_place_bytes), so init is a few stores and cannot fail.
    MyStrBuilder* b = (MyStrBuilder*)(void*)storage;
    char* const room = in_place_bytes(b);
    b->cur = room;
    b->end = room + IN_PLACE_ROOM;
    b->arena = arena;
    b->str = NULL;
    b->failed = 0;
    return b;
}

uint32_t mystr_builder_add_slow(MyStrBuilder* b, const void* data, size_t n) {

    if (b == NULL || b->arena == NULL) {
        return 0;
    }
    if (b->failed) {
        return 0; // a failed builder stays failed
    }
    if (n <= (size_t)(b->end - b->cur)) { // fits after all (an empty add)
        if (n != 0) {
            memcpy(b->cur, data, n);
            b->cur += n;
        }
        return 1;
    }
    if (!grow(b, n, data) || b->end == b->cur) {
        // Failed, or the write fallback already wrote the bytes.
        return 0;
    }
    memcpy(b->cur, data, n);
    b->cur += n;
    return 1;
}

MYSTR_HOT uint32_t mystr_builder_add(MyStrBuilder* b, const void* data,
                                     size_t n) {

    if (b != NULL && b->end != NULL && n <= (size_t)(b->end - b->cur)) {
#if defined(MYSTR_WORD_PATHS) && defined(__GNUC__) && !defined(__clang__)
        // GCC: the new end stored first, from a register. After the copy's
        // stores, which may alias the builder, it was loaded back.
        char* const at = b->cur;
        b->cur = at + n;
        mystr_copy_small(at, data, n);
        return 1u;
#elif defined(MYSTR_WORD_PATHS)
        mystr_copy_small(b->cur, data, n);
#else
        if (n != 0) {
            // One call when nothing inlines: MYSTR_MEMCPY, not memcpy, which
            // an unoptimised build makes two (see mystr_private.h).
            MYSTR_MEMCPY(b->cur, data, n);
        }
#endif
        b->cur += n;
        return 1u;
    }
    return mystr_builder_add_slow(b, data, n);
}

MYSTR_HOT uint32_t mystr_builder_add_cstr(MyStrBuilder* b, const char* s) {

    return mystr_builder_add(b, s, strlen(s));
}

MYSTR_HOT uint32_t mystr_builder_add_str(MyStrBuilder* b, const MyStr* s) {

    return mystr_builder_add(b, s->bytes, s->head.len);
}

MYSTR_HOT uint32_t mystr_builder_add_char(MyStrBuilder* b, char c) {

    if (b != NULL && b->cur != b->end) {
        *b->cur++ = c;
        return 1u;
    }
    return mystr_builder_add_slow(b, &c, 1);
}

uint32_t mystr_builder_add_int(MyStrBuilder* b, long long v) {

    char digits[24];
    char* const end = digits + sizeof digits;
    const uint64_t mag = (unsigned long long)v;
    const char* d = v < 0 ? digits_before(end, 0ull - mag, 1)
                          : digits_before(end, mag, 0);
    return mystr_builder_add(b, d, (size_t)(end - d)); //-V782
}

uint32_t mystr_builder_add_uint(MyStrBuilder* b, uint64_t v) {

    char digits[24];
    char* const end = digits + sizeof digits;
    const char* d = digits_before(end, v, 0);
    return mystr_builder_add(b, d, (size_t)(end - d)); //-V782
}

uint32_t mystr_builder_add_view(MyStrBuilder* b, const MyStrView* s) {

    return mystr_builder_add(b, s->data, s->len);
}

uint32_t mystr_builder_reserve(MyStrBuilder* b, size_t n) {

    if (b == NULL || b->arena == NULL) {
        return 0;
    }
    if (b->failed) {
        return 0; // a failed builder stays failed
    }
    // Room for the n bytes and the NUL end() writes after them.
    if ((uint64_t)n >= (uint64_t)MYMEM_MAX_SIZE) {
        char text[32];
        snprintf(text, sizeof text, "%llu", (unsigned long long)n);
        (void)mymem_fail("cannot reserve %s bytes in a string builder: uint32 "
                         "max is the maximum size: 4294967295 bytes",
                         text);
        (void)builder_fail(b);
        return 0;
    }
    if (n + 1 <= (size_t)(b->end - b->cur)) {
        return 1;
    }
    return grow(b, n + 1, NULL);
}

uint32_t mystr_builder_add_fmt(MyStrBuilder* b, const char* fmt, ...) {

    if (b == NULL || b->arena == NULL) {
        return 0;
    }
    if (b->failed) {
        return 0; // a failed builder stays failed
    }
    // Format straight into the room. vsnprintf writes a NUL after the text,
    // inside the room, which the next add or end() overwrites.
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt); //-V614
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list once;
    va_copy(once, args); //-V614
    const size_t room = (size_t)(b->end - b->cur);
    const int quick = fmt_fast(b->cur, room, fmt, &once);
    va_end(once);
    if (quick >= 0) {
        va_end(args);
        b->cur += quick;
        return 1;
    }
    va_copy(once, args); //-V614
    const int len = vsnprintf(b->cur, room, fmt, once);
    va_end(once);
    if (len < 0) {
        va_end(args);
        (void)mymem_fail("cannot add to a string builder: '%s' is not a valid "
                         "format",
                         fmt);
        (void)builder_fail(b);
        return 0;
    }
    if ((size_t)len < room) {
        va_end(args);
        b->cur += len;
        return 1;
    }
    // Too long for the room: grow to fit the text and its NUL, then format
    // again into the new room.
    if (!grow(b, (size_t)len + 1, NULL)) {
        va_end(args);
        return 0;
    }
    vsnprintf(b->cur, (size_t)len + 1, fmt, args);
    va_end(args);
    b->cur += len;
    return 1;
}

static MYSTR_NOINLINE MyStr* builder_end_other(MyStrBuilder* b) {

    if (b == NULL || b->arena == NULL) {
        assert(b != NULL && b->arena != NULL); /* a live builder */
        return NULL;
    }
    if (b->failed) {
        b->arena = NULL;
        return NULL;
    }
    if (b->str == NULL) {
        // Still in place: the whole string, made at once.
        MyArena* const arena = b->arena;
        const char* from = in_place_bytes(b);
        const size_t len = (size_t)(b->cur - from);
        b->arena = NULL; // finished
        return mystr_new_exact(arena, from, len);
    }
    // Room for the NUL.
    if (b->cur == b->end && !grow(b, 1, NULL)) {
        b->arena = NULL;
        return NULL;
    }
    MyArena* arena = b->arena;
    MyStr* out = b->str;
    const uint32_t len = (uint32_t)(b->cur - out->bytes);
    finish(arena, out, len); // writes the NUL at bytes[len]
    // Give back the room after the NUL, if nothing was pushed on top of it,
    // keeping up to 3 bytes of it so the top stays 4-aligned and the next
    // string made takes new_exact's fast path.
    b->cur += 1;
    const size_t pad = (size_t)(0u - (uintptr_t)b->cur) & 3u;
    if (pad <= (size_t)(b->end - b->cur)) {
        b->cur += pad;
    }
    if (!give_back_room(b)) {
        // Something else sits after the room: the string is whole where it
        // is, and the rest of its room just stays unused.
    }
    b->arena = NULL; // finished
    b->cur = NULL;
    b->end = NULL;
    return out;
}

// A short string still in place is the common end: made here, inline in the
// caller's loop, with new_exact's fast path. Everything else (a failed or
// spilled builder, a longer string) is builder_end_other.
MYSTR_HOT_HELPER MyStr* mystr_builder_end_raw(MyStrBuilder* b) {

    if (b != NULL && b->str == NULL && b->arena != NULL && !b->failed) {
        MyArena* const arena = b->arena;
        const char* from = in_place_bytes(b);
        const size_t len = (size_t)(b->cur - from);
        b->arena = NULL; // finished
        return new_exact(arena, from, len);
    }
    return builder_end_other(b);
}

MYSTR_HOT MyStr* mystr_builder_end(MyStrBuilder* b) {

    return or_failed(mystr_builder_end_raw(b));
}

#if defined(_MSC_VER) && !defined(__clang__)
// See MyStrHotFunctions: external, so the linker cannot prove it unused.
const MyStrHotFunctions mystr_hot_functions = {mystr_eq,
                                               mystr_cmp_len,
                                               mystr_hash,
                                               mystr_builder_add,
                                               mystr_builder_add_cstr,
                                               mystr_builder_add_str,
                                               mystr_builder_add_char,
                                               mystr_eq_cstr,
                                               mystr_cmp,
                                               mystr_starts_with,
                                               mystr_ends_with,
                                               mystr_builder_init,
                                               mystr_builder_end,
                                               mystr_concat,
                                               mystr_find,
                                               mystr_find_from,
                                               mystr_contains,
                                               mystr_rfind,
                                               mystr_find_char,
                                               mystr_find_any,
                                               mystr_first,
                                               mystr_next,
                                               mystr_to_upper,
                                               mystr_to_lower,
                                               mystr_cut,
                                               mystr_rcut,
                                               mystr_trim_prefix,
                                               mystr_trim_suffix,
                                               mystr_trim_chars,
                                               mystr_find_not_any,
                                               mystr_rfind_any,
                                               mystr_rfind_not_any,
                                               mystr_find_nocase,
                                               mystr_cmp_natural};
#endif

// --- Comparing, more ways ----------------------------------------------------

// ASCII lower case: A-Z only, every other byte as it is.
static inline uchar fold_ascii(uchar c) {

    return (uchar)(c - 'A') < 26u ? (uchar)(c + ('a' - 'A')) : c;
}

uint32_t mystr_eq_nocase(const MyStr* a, const MyStr* b) {

    if (a == b) {
        return 1;
    }
    if (a->head.len != b->head.len) {
        return 0;
    }
    const uchar* x = (const uchar*)a->bytes;
    const uchar* y = (const uchar*)b->bytes;
    for (uint32_t i = 0; i < a->head.len; ++i) {
        if (x[i] != y[i] && fold_ascii(x[i]) != fold_ascii(y[i])) {
            return 0;
        }
    }
    return 1;
}

int mystr_cmp_nocase(const MyStr* a, const MyStr* b) {

    const uint32_t n = a->head.len < b->head.len ? a->head.len : b->head.len;
    const uchar* x = (const uchar*)a->bytes;
    const uchar* y = (const uchar*)b->bytes;
    for (uint32_t i = 0; i < n; ++i) {
        const uchar cx = fold_ascii(x[i]);
        const uchar cy = fold_ascii(y[i]);
        if (cx != cy) {
            return (int)cx - (int)cy;
        }
    }
    return (a->head.len > b->head.len) - (a->head.len < b->head.len);
}

// --- Searching ---------------------------------------------------------------
//
// Eight bytes at a time where the compiler makes single loads (see
// MYSTR_WORD_PATHS) on a little-endian machine with a bit scan: each step
// tests eight positions at once, for a byte or for a needle's first and last
// bytes together, so a byte that starts many false candidates (the 'x' of
// "xxy" in "xxxxxxxx") costs nothing extra. Elsewhere a byte loop, and
// memchr for long runs.
#if defined(MYSTR_WORD_PATHS) && defined(MYSTR_LITTLE_ENDIAN) &&               \
    (defined(__GNUC__) || defined(__clang__) || defined(_M_X64) ||             \
     defined(_M_ARM64))
#define MYSTR_SWAR 1
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#pragma intrinsic(_BitScanForward64, _BitScanReverse64)
static inline unsigned low_bit(uint64_t m) {

    unsigned long i = 0;
    _BitScanForward64(&i, m);
    return (unsigned)i;
}

static inline unsigned high_bit(uint64_t m) {

    unsigned long i = 0;
    _BitScanReverse64(&i, m);
    return (unsigned)i;
}
#else
static inline unsigned low_bit(uint64_t m) {

    return (unsigned)__builtin_ctzll(m);
}

static inline unsigned high_bit(uint64_t m) {

    return 63u - (unsigned)__builtin_clzll(m);
}
#endif

#define BYTES_01 0x0101010101010101ull
#define BYTES_7F 0x7F7F7F7F7F7F7F7Full

// The high bit of each byte of `v` that is zero, and of no other: exact, with
// none of the false positives the shorter (v - 0x01..) & ~v & 0x80.. trick
// gives above a real zero, so the highest bit can be trusted too.
static inline uint64_t zero_bytes(uint64_t v) {

    return ~(((v & BYTES_7F) + BYTES_7F) | v | BYTES_7F);
}

// Bit i*8+7 set for each of the eight bytes at `p` that equals the byte
// whose copies fill `c8`.
static inline uint64_t byte_matches(const char* p, uint64_t c8) {

    return zero_bytes(mystr_read64((const uchar*)p) ^ c8);
}
#endif

// One pass instead of strlen and then a compare: each word of `t` is tested
// for a NUL and against the string's word together, so strings that differ
// early (most unequal ones) stop there, without reading the rest of `t`. A
// word of `t` is read only when it cannot cross into the next page, which a
// NUL earlier in it does not own; at a page edge, and under ASan (which
// rightly reports reading past a C string's NUL), strlen as before.
MYSTR_HOT uint32_t mystr_eq_cstr(const MyStr* s, const char* t) {

#if defined(MYSTR_SWAR) && !defined(MYMEM_ASAN)
    const uint32_t len = s->head.len;
    if (len >= 7) {
        const uchar* a = (const uchar*)s->bytes;
        const uchar* b = (const uchar*)t;
        for (uint32_t i = 0; ((uintptr_t)(b + i) & 4095u) <= 4088u; i += 8) {
            const uint64_t tw = mystr_read64(b + i);
            if (len - i < 8) { //-V658
                // The last 0-7 bytes and the NUL: the string's are the word
                // ending at its NUL, shifted down to start at i.
                const unsigned r = len - i;
                const uint64_t sw = mystr_read64(a + len - 7) >>
                                    (8u * (7u - r));
                const uint64_t keep = r == 7
                                          ? ~(uint64_t)0
                                          : ((uint64_t)1 << (8u * (r + 1u))) -
                                                1u;
                return (((tw ^ sw) & keep) | (zero_bytes(tw) & (keep >> 8))) ==
                       0;
            }
            if (((tw ^ mystr_read64(a + i)) | zero_bytes(tw)) != 0) {
                return 0; // a byte differs, or t ends before the string does
            }
        }
    }
#endif
    const size_t n = strlen(t);
    return n == s->head.len && mystr_bytes_equal(s->bytes, t, n);
}

// Sixteen bytes at a time where every CPU of the kind has the instructions
// (NEON on 64-bit ARM, SSE2 on x86-64): the work libc's memchr does, inline,
// so a short or medium search pays no call. v16_matches gives a mask with
// MYSTR_V16_BITS bits per byte, set where the byte equals the splatted byte.
#if defined(MYSTR_SWAR) && (defined(__aarch64__) || defined(_M_ARM64))
#include <arm_neon.h>
#define MYSTR_V16 1
#define MYSTR_V16_BITS 4u
typedef uint8x16_t MyStrV16;
static inline MyStrV16 v16_splat(char c) { return vdupq_n_u8((uint8_t)c); }
static inline uint64_t v16_matches(const char* p, MyStrV16 c16) {

    const uint8x16_t eq = vceqq_u8(vld1q_u8((const uint8_t*)p), c16);
    return vget_lane_u64(
        vreinterpret_u64_u8(vshrn_n_u16(vreinterpretq_u16_u8(eq), 4)), 0);
}
#elif defined(MYSTR_SWAR) && (defined(__SSE2__) || defined(_M_X64))
#include <emmintrin.h>
#define MYSTR_V16 1
#define MYSTR_V16_BITS 1u
typedef __m128i MyStrV16;
static inline MyStrV16 v16_splat(char c) { return _mm_set1_epi8(c); }
static inline uint64_t v16_matches(const char* p, MyStrV16 c16) {

    return (uint64_t)(uint32_t)_mm_movemask_epi8(
        _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i*)(const void*)p), c16));
}
#endif

// The first `c` in [from, len) of `p`, or MYSTR_NPOS.
MYSTR_GCC_HOT_HELPER uint32_t find_byte(const char* p, uint32_t len,
                                        uint32_t from, char c) {

    uint32_t i = from;
#ifdef MYSTR_V16
    if (len - i >= 16) {
        const MyStrV16 c16 = v16_splat(c);
        if (len - i >= 256) {
            // Long runs to memchr, after one vector, so a byte near the start
            // never pays its call.
            const uint64_t m = v16_matches(p + i, c16);
            if (m != 0) {
                return i + low_bit(m) / MYSTR_V16_BITS;
            }
            const char* at = (const char*)memchr(p + i + 16, c, len - i - 16);
            return at != NULL ? (uint32_t)(at - p) : MYSTR_NPOS;
        }
        for (; len - i >= 16; i += 16) {
            const uint64_t m = v16_matches(p + i, c16);
            if (m != 0) {
                return i + low_bit(m) / MYSTR_V16_BITS;
            }
        }
        if (i == len) {
            return MYSTR_NPOS;
        }
        // The last 1 to 15 bytes: the vector that ends the string, without
        // the bytes before i that it overlaps.
        const unsigned skip = 16u - (len - i);
        const uint64_t m = v16_matches(p + len - 16, c16) >>
                           (skip * MYSTR_V16_BITS);
        return m != 0 ? i + low_bit(m) / MYSTR_V16_BITS : MYSTR_NPOS;
    }
#elif !defined(MYSTR_SWAR)
    if (len - i >= 64) {
        const char* at = (const char*)memchr(p + i, c, len - i);
        return at != NULL ? (uint32_t)(at - p) : MYSTR_NPOS;
    }
#endif
#ifdef MYSTR_SWAR
    const uint64_t c8 = BYTES_01 * (uchar)c;
    for (; len - i >= 8; i += 8) { //-V658
        const uint64_t m = byte_matches(p + i, c8);
        if (m != 0) {
            return i + (low_bit(m) >> 3);
        }
    }
    if (i < len && len >= 8) {
        // The last 1 to 7 bytes: the word that ends the string, without the
        // bytes before i that it overlaps.
        const unsigned skip = 8u - (len - i);
        const uint64_t m = byte_matches(p + len - 8, c8) >> (skip * 8u);
        return m != 0 ? i + (low_bit(m) >> 3) : MYSTR_NPOS;
    }
#endif
    for (; i < len; ++i) {
        if (p[i] == c) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

// The last `c` in [0, len) of `p`, or MYSTR_NPOS. Forced inline on GCC, as
// find_byte is: GCC kept it a call in mystr_rcut, where at 8 bytes the call
// was most of the time.
MYSTR_GCC_HOT_HELPER uint32_t rfind_byte(const char* p, uint32_t len, char c) {

    uint32_t i = len;
#if defined(MYSTR_V16) && MYSTR_V16_BITS == 1u
    // x86 (SSE2) only: 16 bytes a step from the end. The newer MSVC STL's
    // rfind(char) is vectorised, and the 8-byte words below lost to it
    // 0.54-0.71x at 64 bytes on CI. ARM keeps the words, measured there.
    if (i >= 16) {
        const MyStrV16 c16 = v16_splat(c);
        for (; i >= 16; i -= 16) {
            const uint64_t m = v16_matches(p + i - 16, c16);
            if (m != 0) {
                return i - 16 + high_bit(m);
            }
        }
        if (i == 0) {
            return MYSTR_NPOS;
        }
        // The first 1 to 15 bytes: the vector that starts the string, only
        // its bits below i.
        const uint64_t m = v16_matches(p, c16) & ((1ull << i) - 1u);
        return m != 0 ? high_bit(m) : MYSTR_NPOS;
    }
#endif
#ifdef MYSTR_SWAR
    const uint64_t c8 = BYTES_01 * (uchar)c;
    for (; i >= 8; i -= 8) {
        const uint64_t m = byte_matches(p + i - 8, c8);
        if (m != 0) {
            return i - 8 + (high_bit(m) >> 3);
        }
    }
#endif
    while (i-- > 0) {
        if (p[i] == c) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

// Do the needle's middle bytes (all but its first and last, which the caller
// has matched) agree at `p`? Forced inline on GCC, which kept it a call
// even for a 2-byte needle, where it is the constant 1.
MYSTR_GCC_HOT_HELPER int middle_matches(const char* p, const char* needle,
                                        size_t n) {

    return n <= 2 || mystr_bytes_equal(p + 1, needle + 1, n - 2);
}

// Fewer than 8 bytes left: in a string of 8 bytes or more find_bytes's
// one-word step has already taken it, so this is a string too short for any
// word read. Each start's first and last byte are checked, and the middle of
// a hit by memcmp. Reading the pair at i + 1 is safe: i + n <= hay_len, so
// i + 1 < hay_len too.
static uint32_t find_tail_bytes(const char* hay, uint32_t hay_len,
                                uint32_t from, const char* needle, size_t n) {

    const uint32_t stop = hay_len - (uint32_t)n + 1;
    for (uint32_t i = from; i < stop; ++i) {
        if (hay[i] == needle[0] && hay[i + n - 1] == needle[n - 1] &&
            mystr_bytes_equal(hay + i + 1, needle + 1, n - 2)) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

// find_bytes for every haystack the one-word step below does not cover.
static MYSTR_NOINLINE uint32_t find_bytes_long(const char* hay,
                                               uint32_t hay_len, uint32_t from,
                                               const char* needle, size_t n) {

    if (from > hay_len) {
        return MYSTR_NPOS;
    }
    if (n == 0) {
        return from;
    }
    if (n > (size_t)(hay_len - from)) {
        return MYSTR_NPOS;
    }
    if (n == 1) {
        return find_byte(hay, hay_len, from, needle[0]);
    }
    const char first = needle[0];
    const char last = needle[n - 1];
    const uint32_t stop = hay_len - (uint32_t)n + 1; // starts are < stop
    uint32_t i = from;
    if (hay_len - from < 8) {
        return find_tail_bytes(hay, hay_len, from, needle, n);
    }
#ifdef MYSTR_SWAR
    // Positions i..i+7, reading up to hay[i + 7 + n - 1] < hay_len.
    const uint64_t first8 = BYTES_01 * (uchar)first;
    const uint64_t last8 = BYTES_01 * (uchar)last;
    for (; stop - i >= 8; i += 8) {
        uint64_t m = byte_matches(hay + i, first8) &
                     byte_matches(hay + i + n - 1, last8);
        while (m != 0) {
            const uint32_t at = i + (low_bit(m) >> 3);
            if (middle_matches(hay + at, needle, n)) {
                return at;
            }
            m &= m - 1;
        }
    }
    if (i < stop && hay_len - i >= 8) {
        // The last 1 to 7 starts, r of them, in one step: their first bytes
        // are the low r bytes of the word at i, and their last bytes the
        // high r bytes of the word that ends the string.
        const unsigned r = stop - i;
        uint64_t m = byte_matches(hay + i, first8) &
                     (byte_matches(hay + hay_len - 8, last8) >>
                      (8u * (8u - r))) &
                     (((uint64_t)1 << (8u * r)) - 1u);
        while (m != 0) {
            const uint32_t at = i + (low_bit(m) >> 3);
            if (middle_matches(hay + at, needle, n)) {
                return at;
            }
            m &= m - 1;
        }
        return MYSTR_NPOS;
    }
#endif
    for (; i < stop; ++i) {
        if (hay[i] == first && hay[i + n - 1] == last &&
            middle_matches(hay + i, needle, n)) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

// Where the `n` bytes of `needle` first occur in `hay` at or after `from`.
//
// A short search (a string of 8 bytes or more, with at most 8 places left
// where the needle could start) is one step, done here so it inlines into
// the caller: the first bytes of every start come from one word, the word at
// `from` or, nearer the end, the word that ends the string shifted into
// line; their last bytes from the word that ends the string, shifted the
// same way. Only a start where both agree has its middle compared. The
// general search is out of line, so its frame and saved registers are paid
// only on a longer haystack. Forced inline: as a plain `static inline` the
// compiler kept it a call in mystr_find, 5.6 ns against 2.3 inlined.
MYSTR_HOT_HELPER uint32_t find_bytes(const char* hay, uint32_t hay_len,
                                     uint32_t from, const char* needle,
                                     size_t n) {

#ifdef MYSTR_SWAR
    if (n >= 2 && hay_len >= 8 && from <= hay_len &&
        n <= (size_t)(hay_len - from) && (size_t)(hay_len - from) <= n + 7) {
        // r starts, from .. from + r - 1, with 1 <= r <= 8.
        const unsigned r = (unsigned)(hay_len - from - n + 1);
        const uint32_t base = hay_len - from >= 8 ? from : hay_len - 8;
        const uint64_t firsts = byte_matches(hay + base,
                                             BYTES_01 * (uchar)needle[0]) >>
                                (8u * (from - base));
        const uint64_t lasts = byte_matches(hay + hay_len - 8,
                                            BYTES_01 * (uchar)needle[n - 1]) >>
                               (8u * (8u - r));
        uint64_t m = firsts & lasts & (~(uint64_t)0 >> (8u * (8u - r)));
        while (m != 0) {
            const uint32_t at = from + (low_bit(m) >> 3);
            if (middle_matches(hay + at, needle, n)) {
                return at;
            }
            m &= m - 1;
        }
        return MYSTR_NPOS;
    }
    if (n >= 2 && n < 8 && from <= hay_len &&
        (size_t)(hay_len - from) >= n + 8) {
        // Longer: the first eight starts here too, so a hit near the start
        // (most hits: a key's separator, a field's marker) never pays the
        // general search's frame; a miss there goes on from start 8.
        uint64_t m = byte_matches(hay + from, BYTES_01 * (uchar)needle[0]) &
                     byte_matches(hay + from + n - 1,
                                  BYTES_01 * (uchar)needle[n - 1]);
        while (m != 0) {
            const uint32_t at = from + (low_bit(m) >> 3);
            if (middle_matches(hay + at, needle, n)) {
                return at;
            }
            m &= m - 1;
        }
        return find_bytes_long(hay, hay_len, from + 8, needle, n);
    }
#endif
    return find_bytes_long(hay, hay_len, from, needle, n);
}

static MYSTR_HOT uint32_t pos_find(const MyStr* s, const char* needle) {

    const size_t n = strlen(needle);
    return find_bytes(s->bytes, s->head.len, 0, needle, n);
}

MYSTR_HOT MyPos mystr_find(const MyStr* s, const char* needle) {

    return mystr_pos(pos_find(s, needle));
}

static MYSTR_HOT uint32_t pos_find_from(const MyStr* s, uint32_t from,
                                        const char* needle) {

    const size_t n = strlen(needle);
    return find_bytes(s->bytes, s->head.len, from, needle, n);
}

MYSTR_HOT MyPos mystr_find_from(const MyStr* s, MyPos from,
                                const char* needle) {

    return mystr_pos(pos_find_from(s, from.v, needle));
}

// mystr_rfind for every string the one-word step below does not cover.
static MYSTR_NOINLINE uint32_t rfind_bytes_long(const char* hay,
                                                uint32_t hay_len,
                                                const char* needle, size_t n) {

    if (n > hay_len) {
        return MYSTR_NPOS;
    }
    if (n == 0) {
        return hay_len;
    }
    if (n == 1) {
        return rfind_byte(hay, hay_len, needle[0]);
    }
    const char first = needle[0];
    const char last = needle[n - 1];
    uint32_t i = hay_len - (uint32_t)n + 1; // starts are < i, searched down
#ifdef MYSTR_SWAR
    const uint64_t first8 = BYTES_01 * (uchar)first;
    const uint64_t last8 = BYTES_01 * (uchar)last;
    for (; i >= 8; i -= 8) {
        uint64_t m = byte_matches(hay + i - 8, first8) &
                     byte_matches(hay + i - 8 + n - 1, last8);
        while (m != 0) {
            const unsigned bit = high_bit(m);
            const uint32_t at = i - 8 + (bit >> 3);
            if (middle_matches(hay + at, needle, n)) {
                return at;
            }
            m &= ~((uint64_t)1 << bit);
        }
    }
#endif
    while (i-- > 0) {
        if (hay[i] == first && hay[i + n - 1] == last &&
            middle_matches(hay + i, needle, n)) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

// A string of 8 bytes or more with at most 8 places the needle could start
// is one step, inlined into the caller as find_bytes's is: the first bytes of
// every start are the string's first word, their last bytes the word that
// ends it, shifted into line, and the highest start where both agree (and
// the middle matches) is the answer. A one-byte needle is the same step.
static MYSTR_HOT uint32_t pos_rfind(const MyStr* s, const char* needle) {

    const size_t n = strlen(needle);
#ifdef MYSTR_SWAR
    const uint32_t len = s->head.len;
    if (n >= 1 && len >= 8 && n <= len && len - n + 1 <= 8) {
        const char* hay = s->bytes;
        const unsigned r = (unsigned)(len - n + 1); // starts 0 .. r - 1
        const unsigned skip = 8u * (8u - r);
        uint64_t m = byte_matches(hay, BYTES_01 * (uchar)needle[0]) &
                     (byte_matches(hay + len - 8,
                                   BYTES_01 * (uchar)needle[n - 1]) >>
                      skip) &
                     (~(uint64_t)0 >> skip);
        while (m != 0) {
            const unsigned bit = high_bit(m);
            if (middle_matches(hay + (bit >> 3), needle, n)) {
                return bit >> 3;
            }
            m &= ~((uint64_t)1 << bit);
        }
        return MYSTR_NPOS;
    }
#endif
    return rfind_bytes_long(s->bytes, s->head.len, needle, n);
}

MYSTR_HOT MyPos mystr_rfind(const MyStr* s, const char* needle) {

    return mystr_pos(pos_rfind(s, needle));
}

static MYSTR_HOT uint32_t pos_find_char(const MyStr* s, char c) {

    return find_byte(s->bytes, s->head.len, 0, c);
}

MYSTR_HOT MyPos mystr_find_char(const MyStr* s, char c) {

    return mystr_pos(pos_find_char(s, c));
}

MYSTR_GCC_HOT_HELPER uint32_t pos_rfind_char(const MyStr* s, char c) {

    return rfind_byte(s->bytes, s->head.len, c);
}

MyPos mystr_rfind_char(const MyStr* s, char c) {

    return mystr_pos(pos_rfind_char(s, c));
}

#ifdef MYSTR_SWAR
// Two or three bytes to look for: each word is tested for all of them at
// once, and the last word is the one ending the string, which may overlap
// bytes already tested (they matched nothing, so it needs no mask).
MYSTR_HOT_HELPER uint32_t find_any_few(const char* bytes, uint32_t len,
                                       const char* set) {

    const uchar a = (uchar)set[0];
    const uchar b = (uchar)set[1];
    const uchar c = (uchar)(set[2] != '\0' ? set[2] : set[1]);
    if (len < 8) {
        for (uint32_t i = 0; i < len; ++i) {
            const uchar x = (uchar)bytes[i];
            if (x == a || x == b || x == c) {
                return i;
            }
        }
        return MYSTR_NPOS;
    }
    const uint64_t a8 = BYTES_01 * a;
    const uint64_t b8 = BYTES_01 * b;
    const uint64_t c8 = BYTES_01 * c;
    uint32_t i = 0;
    for (; len - i > 8; i += 8) { //-V658
        const char* w = bytes + i;
        const uint64_t m = byte_matches(w, a8) | byte_matches(w, b8) |
                           byte_matches(w, c8);
        if (m != 0) {
            return i + (low_bit(m) >> 3);
        }
    }
    const char* w = bytes + len - 8;
    const uint64_t m = byte_matches(w, a8) | byte_matches(w, b8) |
                       byte_matches(w, c8);
    return m != 0 ? len - 8 + (low_bit(m) >> 3) : MYSTR_NPOS;
}
#endif

// Any number of bytes: a bitmap of the set, 32 bytes to clear, not a
// 256-byte table.
static MYSTR_NOINLINE uint32_t find_any_table(const char* bytes, uint32_t len,
                                              const char* set) {

    uint32_t in_set[8] = {0};
    for (const uchar* c = (const uchar*)set; *c != '\0'; ++c) {
        in_set[*c >> 5] |= 1u << (*c & 31u);
    }
    const uchar* p = (const uchar*)bytes;
    for (uint32_t i = 0; i < len; ++i) {
        if (in_set[p[i] >> 5] & (1u << (p[i] & 31u))) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

static MYSTR_HOT uint32_t pos_find_any(const MyStr* s, const char* set) {

    if (set[0] == '\0') {
        return MYSTR_NPOS;
    }
    if (set[1] == '\0') {
        return find_byte(s->bytes, s->head.len, 0, set[0]);
    }
#ifdef MYSTR_SWAR
    if (set[2] == '\0' || set[3] == '\0') {
        return find_any_few(s->bytes, s->head.len, set);
    }
#endif
    return find_any_table(s->bytes, s->head.len, set);
}

MyPos mystr_view_find(const MyStrView* view, const void* needle, size_t n) {

    return mystr_pos(find_bytes((const char*)(const void*)view->data,
                                view->len,
                                0,
                                (const char*)needle,
                                n));
}

MYSTR_HOT MyPos mystr_find_any(const MyStr* s, const char* set) {

    return mystr_pos(pos_find_any(s, set));
}

MYSTR_HOT uint32_t mystr_contains(const MyStr* s, const char* needle) {

    return mystr_find(s, needle).v != MYSTR_NPOS;
}

MYSTR_HOT uint32_t mystr_starts_with(const MyStr* s, const char* prefix) {

    const size_t n = strlen(prefix);
    return n <= s->head.len && memcmp(s->bytes, prefix, n) == 0;
}

MYSTR_HOT uint32_t mystr_ends_with(const MyStr* s, const char* suffix) {

    return mystr_ends_with_len(s, suffix, strlen(suffix));
}

// The length is the suffix's, given by a caller that knows it. A literal
// passed to mystr_ends_with has its strlen measured inside the library,
// where the compiler cannot fold it: that call, not the compare, is most of
// the 8-byte row's cost.
// The compare for a string known not to be NULL.
MYSTR_HOT_HELPER uint32_t ends_with_body(const MyStr* s, const char* suffix,
                                         size_t n) {

#if defined(__GNUC__) && !defined(__clang__)
    // GCC only: a suffix of 1 to 8 bytes with no branch on the length. The
    // 12-byte header comes just before the bytes, so for a string shorter
    // than the suffix the load is still inside the MyStr (from its header),
    // and `len >= n` makes the answer 0. Measured with GCC 16 at 8 bytes:
    // the branch and its constant were 0.7 ns against std's 0.6.
    if (n - 1 < 8) {
        const uint32_t len = s->head.len;
        const char* tail = (const char*)s + offsetof(MyStr, bytes) + len - n;
        uint32_t eq = 0;
        if (n >= 4) {
            uint32_t a0 = 0;
            uint32_t a1 = 0;
            uint32_t b0 = 0;
            uint32_t b1 = 0;
            memcpy(&a0, tail, 4);
            memcpy(&a1, tail + n - 4, 4);
            memcpy(&b0, suffix, 4);
            memcpy(&b1, suffix + n - 4, 4);
            eq = ((a0 ^ b0) | (a1 ^ b1)) == 0;
        } else if (n >= 2) {
            uint16_t a0 = 0;
            uint16_t a1 = 0;
            uint16_t b0 = 0;
            uint16_t b1 = 0;
            memcpy(&a0, tail, 2);
            memcpy(&a1, tail + n - 2, 2);
            memcpy(&b0, suffix, 2);
            memcpy(&b1, suffix + n - 2, 2);
            eq = ((a0 ^ b0) | (a1 ^ b1)) == 0;
        } else {
            eq = *tail == *suffix;
        }
        return eq & (uint32_t)(len >= n);
    }
#endif
    if (n > s->head.len) {
        return 0;
    }
    if (n == 0) {
        return 1; // every string ends with the empty string
    }
    const uint32_t len = s->head.len;
    const char* tail = s->bytes + (len - (uint32_t)n);
    // memcmp is a call for a 2-byte compare. A suffix of 1 to 8 bytes is
    // loaded as one to two integers per side, each exactly inside the
    // suffix, so nothing is read past either text; with n a constant that is
    // two loads and a compare.
    if (n <= 8) {
        if (n >= 4) {
            uint32_t a0 = 0;
            uint32_t a1 = 0;
            uint32_t b0 = 0;
            uint32_t b1 = 0;
            memcpy(&a0, tail, 4);
            memcpy(&a1, tail + n - 4, 4);
            memcpy(&b0, suffix, 4);
            memcpy(&b1, suffix + n - 4, 4);
            return ((a0 ^ b0) | (a1 ^ b1)) == 0;
        }
        if (n >= 2) {
            uint16_t a0 = 0;
            uint16_t a1 = 0;
            uint16_t b0 = 0;
            uint16_t b1 = 0;
            memcpy(&a0, tail, 2);
            memcpy(&a1, tail + n - 2, 2);
            memcpy(&b0, suffix, 2);
            memcpy(&b1, suffix + n - 2, 2);
            return ((a0 ^ b0) | (a1 ^ b1)) == 0;
        }
        return *tail == *suffix;
    }
    return memcmp(tail, suffix, n) == 0;
}

MYSTR_HOT uint32_t mystr_ends_with_len(const MyStr* s, const char* suffix,
                                       size_t n) {

    assert(s != NULL && "mystr_ends_with_len: NULL MyStr");
    return ends_with_body(s, suffix, n);
}

// How many times `c` occurs in the `len` bytes at `p`.
MYSTR_GCC_HOT_HELPER uint32_t count_byte(const char* p, uint32_t len, char c) {

    uint32_t count = 0;
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    const uint64_t c8 = BYTES_01 * (uchar)c;
    for (; len - i >= 8; i += 8) { //-V658
        for (uint64_t m = byte_matches(p + i, c8); m != 0; m &= m - 1) {
            ++count;
        }
    }
#endif
    for (; i < len; ++i) {
        count += p[i] == c;
    }
    return count;
}

uint32_t mystr_count(const MyStr* s, const char* needle) {

    const size_t n = strlen(needle);
    if (n == 0) {
        return 0;
    }
    if (n == 1) {
        return count_byte(s->bytes, s->head.len, needle[0]);
    }
    uint32_t count = 0;
    uint32_t at = find_bytes(s->bytes, s->head.len, 0, needle, n);
    while (at != MYSTR_NPOS) {
        ++count;
        at = find_bytes(s->bytes, s->head.len, at + (uint32_t)n, needle, n);
    }
    return count;
}

// --- Pieces ------------------------------------------------------------------

static MYMEM_COLD MySlice* past_end(uint32_t start, uint32_t len) {

    (void)mymem_fail("cannot take a piece from byte %lu of a %lu-byte "
                     "string: that is past its end",
                     (unsigned long)start,
                     (unsigned long)len);
    return NULL;
}

// A view of bytes inside a string: two words by value, nothing pushed. A
// start past the end is the empty view at the end, not a failure.
static inline MyStrView view(const char* data, uint32_t len) {

    MyStrView v;
    v.data = (const uchar*)data;
    v.len = len;
    return v;
}

MyStrView mystr_view(const MyStr* s) { return view(s->bytes, s->head.len); }

MyStrView mystr_sub(const MyStr* s, MyPos at, uint32_t len) {

    uint32_t start = at.v;
    if (start > s->head.len) {
        start = s->head.len;
    }
    const uint32_t room = s->head.len - start;
    return view(s->bytes + start, len < room ? len : room);
}

MYSTR_HOT_HELPER MyStr* mystr_substr_raw(MyArena* arena, const MyStr* s,
                                         MyPos at, uint32_t len) {

    const uint32_t start = at.v;
    if (start > s->head.len) {
        (void)past_end(start, s->head.len);
        return NULL;
    }
    const uint32_t room = s->head.len - start;
    return mystr_new_exact(arena, s->bytes + start, len < room ? len : room);
}

MyStr* mystr_substr(MyArena* arena, const MyStr* s, MyPos at, uint32_t len) {

    return or_failed(mystr_substr_raw(arena, s, at, len));
}

MYSTR_HOT_HELPER MyStr* mystr_from_view_raw(MyArena* arena,
                                            const MyStrView* view) {

    return mystr_new_exact(arena, (const char*)view->data, view->len);
}

MyStr* mystr_from_view(MyArena* arena, const MyStrView* view) {

    return or_failed(mystr_from_view_raw(arena, view));
}

MyInterned mystr_intern_view(MyArena* arena, const MyStrView* view) {

    return mystr_intern_exact(arena, (const char*)view->data, view->len);
}

static inline int is_space_ascii(uchar c) {

    return c == ' ' || (c >= '\t' && c <= '\r'); // \t \n \v \f \r
}

// Moves *start forward past white space (if `left`) and *end back (if
// `right`), within [*start, *end).
static void trim_range(const uchar* p, uint32_t* start, uint32_t* end, int left,
                       int right) {

    if (left) {
        while (*start < *end && is_space_ascii(p[*start])) {
            ++*start;
        }
    }
    if (right) {
        while (*end > *start && is_space_ascii(p[*end - 1])) {
            --*end;
        }
    }
}

static MyStrView trim_view(const char* data, uint32_t len, int left,
                           int right) {

    uint32_t start = 0;
    uint32_t end = len;
    trim_range((const uchar*)data, &start, &end, left, right);
    return view(data + start, end - start);
}

MyStrView mystr_trim(const MyStr* s) {

    return trim_view(s->bytes, s->head.len, 1, 1);
}

MyStrView mystr_trim_left(const MyStr* s) {

    return trim_view(s->bytes, s->head.len, 1, 0);
}

MyStrView mystr_trim_right(const MyStr* s) {

    return trim_view(s->bytes, s->head.len, 0, 1);
}

MyStrView mystr_view_trim(const MyStrView* view) {

    return trim_view((const char*)view->data, view->len, 1, 1);
}

MyStrView mystr_view_sub(const MyStrView* v, MyPos at, uint32_t len) {

    const uint32_t n = v->len;
    const uint32_t start = at.v < n ? at.v : n;
    const uint32_t room = n - start;
    return view((const char*)v->data + start, len < room ? len : room);
}

static MYMEM_COLD uint32_t empty_separator(void) {

    return mymem_fail("cannot split at an empty separator");
}

MYSTR_GCC_HOT uint32_t mystr_split_next(const MyStr* s, const char* sep,
                                        MySplit* it, MyPos* start,
                                        uint32_t* len) {

    const size_t n = strlen(sep);
    if (n == 0) {
        return empty_separator();
    }
    // it->pos is s->len + 1 once the last piece is given (MYSTR_MAX_LEN
    // keeps that from wrapping).
    if (it->pos > s->head.len) {
        return 0;
    }
    const uint32_t at = n == 1
                            ? find_byte(s->bytes, s->head.len, it->pos, sep[0])
                            : find_bytes(
                                  s->bytes, s->head.len, it->pos, sep, n);
    start->v = it->pos;
    if (at == MYSTR_NPOS) {
        *len = s->head.len - it->pos;
        it->pos = s->head.len + 1;
    } else {
        *len = at - it->pos;
        it->pos = at + (uint32_t)n;
    }
    return 1;
}

// The pieces of `s` between each `sep` (`n` bytes long), into `views`,
// which has room for all of them; returns how many there are.
MYSTR_HOT_HELPER uint32_t split_into(MyStrView* views, const MyStr* s,
                                     const char* sep, size_t n) {

    const char* bytes = s->bytes;
    const uint32_t len = s->head.len;
    uint32_t pos = 0;
    uint32_t k = 0;
#ifdef MYSTR_SWAR
    if (n == 1 && len >= 8) {
        // A one-byte separator, nearly every call: one word compare finds
        // every separator among eight bytes, and each set bit ends a piece,
        // so there is no search call per piece. The last 1 to 7 bytes are
        // the word that ends the string, shifted past the bytes already seen.
        const uint64_t c8 = BYTES_01 * (uchar)sep[0];
        uint32_t i = 0;
        for (; len - i >= 8; i += 8) { //-V658
            uint64_t m = byte_matches(bytes + i, c8);
            while (m != 0) {
                const uint32_t at = i + (low_bit(m) >> 3);
                views[k].data = (const uchar*)bytes + pos;
                views[k].len = at - pos;
                ++k;
                pos = at + 1;
                m &= m - 1;
            }
        }
        if (i < len) {
            const unsigned skip = 8u - (len - i);
            uint64_t m = byte_matches(bytes + len - 8, c8) >> (skip * 8u);
            while (m != 0) {
                const uint32_t at = i + (low_bit(m) >> 3);
                views[k].data = (const uchar*)bytes + pos;
                views[k].len = at - pos;
                ++k;
                pos = at + 1;
                m &= m - 1;
            }
        }
        views[k].data = (const uchar*)bytes + pos;
        views[k].len = len - pos;
        return k + 1;
    }
#endif
    for (;;) {
        // A one-byte separator, nearly every call, needs no find_bytes:
        // find_byte says where each piece ends.
        const uint32_t at = n == 1 ? find_byte(bytes, len, pos, sep[0])
                                   : find_bytes(bytes, len, pos, sep, n);
        if (at == MYSTR_NPOS) {
            views[k].data = (const uchar*)bytes + pos;
            views[k].len = len - pos;
            return k + 1;
        }
        views[k].data = (const uchar*)bytes + pos;
        views[k].len = at - pos;
        ++k;
        pos = at + (uint32_t)n;
    }
}

// One pass when it can: a string of len bytes has at most len / n + 1
// pieces, and when the arena has that much room committed the views are
// written straight into it and the room not used is given back, as a
// builder gives back its spare room. Only a string whose worst case does not
// fit counts its separators first, to push exactly what it needs.
MYSTR_GCC_HOT MyStrView* mystr_split(MyArena* arena, const MyStr* s,
                                     const char* sep, uint32_t* count) {

    const size_t n = strlen(sep);
    if (n == 0) {
        (void)empty_separator();
        return NULL;
    }
    const uint32_t align = (uint32_t)MYMEM_ALIGNOF(MyStrView);
    const uint64_t most = (uint64_t)(s->head.len / n) + 1;
    MyStrView* views = NULL;
    uint32_t pieces = 0;
    if (most * sizeof(MyStrView) + align <
        (uint64_t)(arena->committed_bytes - arena->used_bytes)) {
        int fast = 0;
        views = (MyStrView*)mymem_arena_push_fast(
            arena, (size_t)most * sizeof(MyStrView), align, &fast);
        pieces = split_into(views, s, sep, n);
        mymem_arena_discard_to(
            arena, (uint32_t)((const uchar*)(views + pieces) - arena->data));
    } else {
        pieces = mystr_count(s, sep) + 1;
        const size_t each = sizeof(MyStrView);
        views = (uint64_t)pieces * each <= MYMEM_MAX_SIZE
                    ? (MyStrView*)push(arena, each * pieces, align)
                    : (MyStrView*)mymem_arena_push(
                          arena, each, mymem_count(pieces), mymem_align(align));
        if (views == NULL) {
            return NULL;
        }
        (void)split_into(views, s, sep, n);
    }
    *count = pieces;
    return views;
}

// --- Making new strings from old ones ----------------------------------------

MYSTR_HOT_HELPER MyStr* mystr_join_raw(MyArena* arena, MyStr* const* parts,
                                       size_t n, const char* sep) {

    const size_t sep_len = sep != NULL ? strlen(sep) : 0;
    uint64_t total = 0;
    for (size_t i = 0; i < n; ++i) {
        total += parts[i]->head.len + (i != 0 ? (uint64_t)sep_len : 0);
        if (total > MYSTR_MAX_LEN) {
            return too_long((size_t)total);
        }
    }
    MyStr* out = alloc(arena, (size_t)total);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    for (size_t i = 0; i < n; ++i) {
        if (i != 0 && sep_len != 0) {
            mystr_copy_short(d, sep, sep_len);
            d += sep_len;
        }
        mystr_copy_short(d, parts[i]->bytes, parts[i]->head.len);
        d += parts[i]->head.len;
    }
    return finish(arena, out, (uint32_t)total);
}

MyStr* mystr_join(MyArena* arena, MyStr* const* parts, size_t n,
                  const char* sep) {

    return or_failed(mystr_join_raw(arena, parts, n, sep));
}

// Every concat the inline path does not make: over CONCAT_INLINE_MAX bytes,
// an unaligned top, no committed room, or too long.
static MYSTR_NOINLINE MyStr* concat_other(MyArena* arena,
                                          const MyStrPiece* parts, size_t n) {

    uint64_t total = 0;
    for (size_t i = 0; i < n; ++i) {
        total += (uint64_t)parts[i].len;
        if (total > MYSTR_MAX_LEN) {
            return too_long((size_t)total);
        }
    }
    MyStr* out = alloc(arena, (size_t)total);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    for (size_t i = 0; i < n; ++i) {
        if (parts[i].len != 0) {
            memcpy(d, parts[i].data, parts[i].len);
            d += parts[i].len;
        }
    }
    return finish(arena, out, (uint32_t)total);
}

// Made inline, as new_exact makes a short string: the pieces are copied
// straight to the arena's top and the top is moved once. Inlined with a
// constant `n`, the loop unrolls; that needs mystr_copy_short, whose body is
// small enough (mystr_copy_small's left it a loop, and three short pieces
// took 4.7 ns against 2.6). Pieces over 16 bytes are a memcpy call either
// way. `widest` is every length ORed together, so one compare rules out a
// piece long enough to make the sum wrap; past CONCAT_INLINE_MAX the copy is
// the cost, and concat_other's general push is no loss.
#define CONCAT_INLINE_MAX 65536u

MYSTR_HOT_HELPER MyStr* mystr_concat_raw(MyArena* arena,
                                         const MyStrPiece* parts, size_t n) {

    uint64_t total = 0;
    size_t widest = 0;
    for (size_t i = 0; i < n; ++i) {
        total += parts[i].len;
        widest |= parts[i].len;
    }
    if (total <= CONCAT_INLINE_MAX && widest <= CONCAT_INLINE_MAX) {
        const uint32_t at = arena->used_bytes;
        const uint32_t need = ((uint32_t)sizeof(MyStr) + (uint32_t)total + 4u) &
                              ~(uint32_t)3;
        if ((at & 3u) == 0 && need < arena->committed_bytes - at) {
            MyStr* out = (MyStr*)(void*)(arena->data + at);
#ifdef MYMEM_ASAN
            ASAN_UNPOISON_MEMORY_REGION(out, need);
#endif
            char* d = out->bytes;
            for (size_t i = 0; i < n; ++i) {
                mystr_copy_short(d, parts[i].data, parts[i].len);
                d += parts[i].len;
            }
            *d = '\0';
            out->head.len = (uint32_t)total;
            out->hash = 0;
            out->arena = arena->id;
            arena->used_bytes = at + need;
            return out;
        }
    }
    return concat_other(arena, parts, n);
}

MYSTR_HOT MyStr* mystr_concat(MyArena* arena, const MyStrPiece* parts,
                              size_t n) {

    return or_failed(mystr_concat_raw(arena, parts, n));
}

// A letter's case is its 0x20 bit. Eight bytes at a time: the high bit of
// each byte is set where the byte is in [lo, hi], from two additions that
// cannot carry into the next byte (each byte's low seven bits plus at most
// 0x7F), and bytes of 0x80 and up are left out; that bit, moved down to 0x20,
// flips the case.
static inline uint64_t case_flips(uint64_t v, uchar lo, uchar hi) {

    const uint64_t low7 = v & 0x7F7F7F7F7F7F7F7Full;
    const uint64_t at_least_lo = low7 +
                                 0x0101010101010101ull * (uchar)(0x80 - lo);
    const uint64_t above_hi = low7 +
                              0x0101010101010101ull * (uchar)(0x80 - hi - 1);
    return (at_least_lo & ~above_hi & ~v & 0x8080808080808080ull) >> 2;
}

static MYSTR_NOINLINE MyStr* map_case(MyArena* arena, const MyStr* s,
                                      int upper) {

    MyStr* out = alloc(arena, s->head.len);
    if (out == NULL) {
        return NULL;
    }
    const uchar lo = upper ? (uchar)'a' : (uchar)'A';
    const char* src = s->bytes;
    char* dst = out->bytes;
    const uint32_t n = s->head.len;
#ifdef MYSTR_WORD_PATHS
    // Every word is mapped, letters or not: mapping a word costs what testing
    // it for a letter does, so a test first only adds a pass. The last word
    // overlaps the one before it and is read from the source, so the bytes
    // mapped twice come out the same, and no byte loop is left over.
    const uchar hi = (uchar)(lo + 25);
    if (n >= 8) {
        uint32_t i = 0;
        for (; n - i > 8; i += 8) { //-V658
            uint64_t v = 0;
            memcpy(&v, src + i, 8);
            v ^= case_flips(v, lo, hi);
            memcpy(dst + i, &v, 8);
        }
        uint64_t v = 0;
        memcpy(&v, src + n - 8, 8);
        v ^= case_flips(v, lo, hi);
        memcpy(dst + n - 8, &v, 8);
        return finish(arena, out, n);
    }
    if (n >= 4) {
        // Two four-byte words, overlapping, as one eight-byte value.
        uint32_t a4 = 0;
        uint32_t b4 = 0;
        memcpy(&a4, src, 4);
        memcpy(&b4, src + n - 4, 4);
        uint64_t v = (uint64_t)a4 | ((uint64_t)b4 << 32);
        v ^= case_flips(v, lo, hi);
        a4 = (uint32_t)v;
        b4 = (uint32_t)(v >> 32);
        memcpy(dst + n - 4, &b4, 4);
        memcpy(dst, &a4, 4);
        return finish(arena, out, n);
    }
#endif
    for (uint32_t i = 0; i < n; ++i) {
        const uchar c = (uchar)src[i];
        dst[i] = (char)(c ^ ((uchar)((uchar)(c - lo) < 26u) << 5));
    }
    return finish(arena, out, n);
}

// 4 to 16 bytes, inline in the caller: one or two words, the second
// overlapping the first, so the call and its saved registers (the cost left
// once the push was aligned) are paid only by other lengths.
MYSTR_HOT_HELPER MyStr* map_case_short(MyArena* arena, const MyStr* s,
                                       int upper) {

#ifdef MYSTR_WORD_PATHS
    const uint32_t n = s->head.len;
    if (n >= 4 && n <= 16) {
        MyStr* out = alloc(arena, n);
        if (out == NULL) {
            return NULL;
        }
        const uchar lo = upper ? (uchar)'a' : (uchar)'A';
        const uchar hi = (uchar)(lo + 25);
        const char* src = s->bytes;
        char* dst = out->bytes;
        uint64_t a = 0;
        uint64_t b = 0;
        if (n >= 8) {
            memcpy(&a, src, 8);
            memcpy(&b, src + n - 8, 8);
            a ^= case_flips(a, lo, hi);
            b ^= case_flips(b, lo, hi);
            memcpy(dst + n - 8, &b, 8);
            memcpy(dst, &a, 8);
        } else {
            uint32_t a4 = 0;
            uint32_t b4 = 0;
            memcpy(&a4, src, 4);
            memcpy(&b4, src + n - 4, 4);
            a = (uint64_t)a4 | ((uint64_t)b4 << 32);
            a ^= case_flips(a, lo, hi);
            a4 = (uint32_t)a;
            b4 = (uint32_t)(a >> 32);
            memcpy(dst + n - 4, &b4, 4);
            memcpy(dst, &a4, 4);
        }
        return finish(arena, out, n);
    }
#endif
    return map_case(arena, s, upper);
}

MYSTR_HOT_HELPER MyStr* mystr_to_upper_raw(MyArena* arena, const MyStr* s) {

    return map_case_short(arena, s, 1);
}

MYSTR_HOT MyStr* mystr_to_upper(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_to_upper_raw(arena, s));
}

MYSTR_HOT_HELPER MyStr* mystr_to_lower_raw(MyArena* arena, const MyStr* s) {

    return map_case_short(arena, s, 0);
}

MYSTR_HOT MyStr* mystr_to_lower(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_to_lower_raw(arena, s));
}

// --- Reading numbers ---------------------------------------------------------

// How much of the text a failure message quotes.
#define QUOTE_MAX 40

static MYMEM_COLD uint32_t not_a_number(const char* what, const char* p,
                                        size_t n) {

    return mymem_fail("\"%.*s%s\" is not %s",
                      (int)(n < QUOTE_MAX ? n : QUOTE_MAX),
                      p,
                      n > QUOTE_MAX ? "..." : "",
                      what);
}

static MYMEM_COLD uint32_t out_of_range(const char* what, const char* p,
                                        size_t n) {

    return mymem_fail("\"%.*s%s\" is out of range for %s",
                      (int)(n < QUOTE_MAX ? n : QUOTE_MAX),
                      p,
                      n > QUOTE_MAX ? "..." : "",
                      what);
}

// GCC kept parse_digits19 out of line (a split .part call) and to_i64 and
// to_u64 out of their public wrappers: two calls a number where std's
// from_chars has none. Forced inline for GCC only.
#if defined(__GNUC__) && !defined(__clang__)
#define MYSTR_PARSE_INLINE MYSTR_HOT_HELPER
#define MYSTR_PARSE_PUBLIC MYSTR_HOT // and the public parsers into callers
#else
#define MYSTR_PARSE_INLINE static
#define MYSTR_PARSE_PUBLIC
#endif

// The value of eight digit bytes (each 0 to 9, the first in the lowest byte):
// pairs, then fours, then the eight, in three multiplies instead of eight
// dependent multiply-adds.
static inline uint64_t eight_digits(uint64_t d) {

    d = (d * 10 + (d >> 8)) & 0x00ff00ff00ff00ffull;
    d = (d * 100 + (d >> 16)) & 0x0000ffff0000ffffull;
    return (d * 10000 + (d >> 32)) & 0xffffffffull;
}

// The digits [p, p+n) as a value no larger than `max`: 1 if they are,
// 0 if a byte is not a digit or there are none, -1 if the value is over max.
// For n of 19 or fewer, which is most numbers read from text: every digit
// passes in one loop, then one sum, so no digit pays for a divide.
MYSTR_PARSE_INLINE int parse_digits19(const char* p, size_t n, uint64_t max,
                                      uint64_t* out) {

    if (n == 0) {
        return 0;
    }
    // One pass: the digit test rides along with the multiply. At 19 digits
    // or fewer v * 10 + 9 cannot pass UINT64_MAX, so nothing can overflow
    // before the limit is checked. Validating in a pass of its own cost
    // about a third of the row against MSVC's from_chars.
    //
    // Eight bytes a step where there are that many: the digits are checked
    // as a word (each byte - '0' must be 9 or less), then the eight values
    // are shifted out of the word and accumulated, which is the same multiply
    // and add as below without a load and a compare per byte. Only words that
    // end inside the text are read, so nothing is read past the caller's last
    // byte. A word with any byte that is not a digit is refused here: the
    // byte loop below cannot be handed a partly-checked word.
    uint64_t v = 0;
    size_t i = 0;
    for (; n - i >= 8; i += 8) { //-V658
        uint64_t w = 0;
        memcpy(&w, p + i, 8);
        const uint64_t d = w - 0x3030303030303030ull;
        // A digit's byte of d is 0 to 9, so its high nibble is zero: any
        // byte of d with a high nibble set is not a digit. (An add of
        // 0x76 per byte cannot test this: a space gives d 0xf0, and
        // 0xf0 + 0x76 loses its carry out of the byte and looks like a
        // digit. Testing the nibbles has no carry to lose.)
        if ((d & 0xf0f0f0f0f0f0f0f0ull) != 0) {
            return 0;
        }
        v = v * 100000000u + eight_digits(d);
    }
    for (; i < n; ++i) {
        const unsigned d = (unsigned)(uchar)p[i] - '0';
        if (d > 9) {
            return 0;
        }
        v = v * 10 + d;
    }
    if (v > max) {
        return -1;
    }
    *out = v;
    return 1;
}

static int parse_digits_long(const char* p, size_t n, uint64_t max,
                             uint64_t* out) {

    uint64_t v = 0;
    int over = 0;
    for (size_t i = 0; i < n; ++i) {
        const unsigned d = (unsigned)(uchar)p[i] - '0';
        if (d > 9) {
            return 0;
        }
        if (v > (max - d) / 10) {
            over = 1; // keep scanning: "99999999999999999999x" is not a number
        } else {
            v = v * 10 + d;
        }
    }
    if (over) {
        return -1;
    }
    *out = v;
    return 1;
}

// clang-cl and GCC: a number that starts with a digit takes a branch (see
// to_i64). GCC made selects of the branch-free sign as clang-cl did.
#if (defined(_MSC_VER) && defined(__clang__)) ||                               \
    (defined(__GNUC__) && !defined(__clang__))
#define MYSTR_TO_INT_DIGIT_FIRST 1
#endif

MYSTR_PARSE_INLINE uint32_t to_i64(const char* p, size_t n, int64_t* out) {

    static const char what[] = "a 64-bit integer";
#ifdef MYSTR_TO_INT_DIGIT_FIRST
    // clang-cl turns the sign test below into selects, so where the first
    // digit is read waits on the first byte. A number that starts with a
    // digit (most do) takes a branch instead, which the CPU can guess and run
    // ahead of.
    if (n != 0 && n - 1 < 19 && (unsigned)((uchar)p[0] - '0') <= 9) {
        uint64_t v = 0;
        const int r = parse_digits19(p, n, (uint64_t)INT64_MAX, &v);
        if (r == 0) {
            return not_a_number(what, p, n);
        }
        if (r < 0) {
            return out_of_range(what, p, n);
        }
        *out = (int64_t)v;
        return 1;
    }
    // The same for a '-' and then a digit: the magnitude may be 2^63, which
    // negated wraps to INT64_MIN.
    if (n >= 2 && n - 2 < 19 && p[0] == '-' &&
        (unsigned)((uchar)p[1] - '0') <= 9) {
        uint64_t v = 0;
        const int r = parse_digits19(
            p + 1, n - 1, (uint64_t)INT64_MAX + 1u, &v);
        if (r == 0) {
            return not_a_number(what, p, n);
        }
        if (r < 0) {
            return out_of_range(what, p, n);
        }
        *out = (int64_t)(0 - v);
        return 1;
    }
#endif
    // A leading '-' or '+' is skipped, and its sign folded in without a
    // branch: the magnitude is parsed against the unsigned 64-bit limit, so
    // the parse is the same for both signs; a negative is in range when its
    // magnitude is at most 2^63. Only the single value 2^63 (whose
    // magnitude, negated, is INT64_MIN) is in range on one side only.
    const unsigned sign = n != 0 && p[0] == '-';
    const size_t skip = n != 0 && (p[0] == '-' || p[0] == '+') ? 1 : 0;
    uint64_t mag = 0;
    const int r = n <= 19 + skip // skip is 0 or 1, and at most n
                      ? parse_digits19(p + skip, n - skip, UINT64_MAX, &mag)
                      : parse_digits_long(p + skip, n - skip, UINT64_MAX, &mag);
    if (r == 0) {
        return not_a_number(what, p, n);
    }
    if (r < 0 || mag > (uint64_t)INT64_MAX + 1u ||
        (sign == 0 && mag == (uint64_t)INT64_MAX + 1u)) {
        return out_of_range(what, p, n);
    }
    // -(mag - 1) - 1, not -(int64_t)mag: INT64_MIN's magnitude is not an
    // int64_t. For a positive, sign is 0 and this is (int64_t)mag.
    *out = sign != 0 && mag != 0 ? -(int64_t)(mag - 1) - 1 : (int64_t)mag;
    return 1;
}

MYSTR_PARSE_INLINE uint32_t to_u64(const char* p, size_t n, uint64_t* out) {

    static const char what[] = "an unsigned 64-bit integer";
#ifdef MYSTR_TO_INT_DIGIT_FIRST
    // A number that starts with a digit takes a branch, as in to_i64.
    if (n != 0 && n - 1 < 19 && (unsigned)((uchar)p[0] - '0') <= 9) {
        uint64_t v = 0;
        const int r = parse_digits19(p, n, UINT64_MAX, &v);
        if (r == 0) {
            return not_a_number(what, p, n);
        }
        if (r < 0) {
            return out_of_range(what, p, n);
        }
        *out = v;
        return 1;
    }
#endif
    const size_t skip = n != 0 && p[0] == '+' ? 1 : 0;
    uint64_t v = 0;
    const int r = n <= 19 + skip // skip is 0 or 1, and at most n
                      ? parse_digits19(p + skip, n - skip, UINT64_MAX, &v)
                      : parse_digits_long(p + skip, n - skip, UINT64_MAX, &v);
    if (r == 0) {
        return not_a_number(what, p, n);
    }
    if (r < 0) {
        return out_of_range(what, p, n);
    }
    *out = v;
    return 1;
}

// Most numbers in text are short decimals ("19.99", "-0.25", "3e8"), and
// for those strtod's general machinery is most of the cost. Clinger's fast
// path reads them exactly: with at most 19 significant digits the mantissa
// is an exact integer, and when that is at most 2^53 and the power of ten at
// most 10^22, both are exact doubles, so the one multiply or divide that
// combines them is correctly rounded: the same double strtod returns. Only
// where doubles are evaluated as doubles (FLT_EVAL_METHOD 0), since x87's
// wider intermediates would round twice. Returns 1 with *out set, or 0 to
// leave the text to strtod (anything longer, hex, inf, nan, or not a number).
static uint32_t to_double_fast(const char* p, size_t n, double* out) {

#if defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0
    static const double pow10[23] = {
        1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
    size_t i = 0;
    int neg = 0;
    if (i < n && (p[i] == '-' || p[i] == '+')) {
        neg = p[i] == '-';
        ++i;
    }
    uint64_t w = 0;
    int frac = 0;
#if defined(__GNUC__) && !defined(__clang__)
    // GCC only: leading zeros skipped once, then each loop only accumulates;
    // the significant digits are counted from positions afterwards. More
    // than 19 can wrap `w`, but then it is never used. GCC 16, to_double vs
    // from_chars: 0.99x to 1.13x. Measured on GCC only; others unchanged.
    const size_t int_at = i;
    while (i < n && p[i] == '0') {
        ++i;
    }
    size_t sig_at = i;
    for (; i < n && (unsigned)(uchar)p[i] - '0' <= 9; ++i) {
        w = w * 10 + ((unsigned)(uchar)p[i] - '0');
    }
    size_t digits = i - sig_at; // significant: leading zeros do not count
    int any = i != int_at;
    if (i < n && p[i] == '.') {
        const size_t frac_at = ++i;
        if (w == 0) {
            while (i < n && p[i] == '0') {
                ++i;
            }
        }
        sig_at = i;
        for (; i < n && (unsigned)(uchar)p[i] - '0' <= 9; ++i) {
            w = w * 10 + ((unsigned)(uchar)p[i] - '0');
        }
        digits += i - sig_at;
        frac = (int)(i - frac_at);
        any |= i != frac_at;
    }
    if (!any || digits > 19) {
        return 0;
    }
#else
    int digits = 0; // significant: leading zeros do not count
    int any = 0;
    for (; i < n && (unsigned)(uchar)p[i] - '0' <= 9; ++i) {
        if ((w != 0 || p[i] != '0') && ++digits > 19) {
            return 0;
        }
        w = w * 10 + ((unsigned)(uchar)p[i] - '0');
        any = 1;
    }
    if (i < n && p[i] == '.') {
        for (++i; i < n && (unsigned)(uchar)p[i] - '0' <= 9; ++i) {
            if ((w != 0 || p[i] != '0') && ++digits > 19) {
                return 0;
            }
            w = w * 10 + ((unsigned)(uchar)p[i] - '0');
            ++frac;
            any = 1;
        }
    }
    if (!any) {
        return 0;
    }
#endif
    int e = 0;
    if (i < n && (p[i] == 'e' || p[i] == 'E')) {
        ++i;
        int e_neg = 0;
        if (i < n && (p[i] == '-' || p[i] == '+')) {
            e_neg = p[i] == '-';
            ++i;
        }
        int e_any = 0;
        for (; i < n && (unsigned)(uchar)p[i] - '0' <= 9; ++i) {
            if (e < 10000) {
                e = e * 10 + (int)((unsigned)(uchar)p[i] - '0');
            }
            e_any = 1;
        }
        if (!e_any) {
            return 0;
        }
        e = e_neg ? -e : e;
    }
    if (i != n || w > ((uint64_t)1 << 53)) {
        return 0;
    }
    const int e10 = e - frac;
    double v = (double)w;
    if (w != 0) {
        if (e10 >= 0 && e10 <= 22) {
            v *= pow10[e10];
        } else if (e10 < 0 && e10 >= -22) {
            v /= pow10[-e10];
        } else {
            return 0;
        }
    }
    *out = neg ? -v : v;
    return 1;
#else
    (void)p;
    (void)n;
    (void)out;
    return 0;
#endif
}

// strtod on `n` bytes at `p`, which must be NUL-terminated at p[n]: the slow
// path, for text to_double_fast has already refused (every caller tries it
// first). Out of line on GCC, so the callers' fast path does not set up its
// frame: GCC, 64 B, to_double was 0.89x where view_to_double, already split
// so, was 1.00x.
MYSTR_GCC_COLD uint32_t to_double_terminated(const char* p, size_t n,
                                             const char* quote, double* out) {

    static const char what[] = "a number";
    // strtod skips leading white space, which the whole-string rule refuses.
    if (n == 0 || is_space_ascii((uchar)p[0])) {
        return not_a_number(what, quote, n);
    }
    char* end = NULL;
    errno = 0;
    const double v = strtod(p, &end);
    if (end != p + n) {
        return not_a_number(what, quote, n);
    }
    if (errno == ERANGE && (v == HUGE_VAL || v == -HUGE_VAL)) { //-V550
        return out_of_range("a double", quote, n);
    }
    *out = v;
    return 1;
}

// strtod needs a terminator, which a slice's bytes do not have: copy them,
// to the stack when short (as numbers are), or to the heap when not.
// to_double's slow path: the text copied, NUL-terminated, for strtod.
MYSTR_GCC_COLD uint32_t to_double_copied(const char* p, size_t n, double* out) {

    char local[128];
    if (n < sizeof local) {
        if (n != 0) {
            memcpy(local, p, n);
        }
        local[n] = '\0';
        return to_double_terminated(local, n, p, out); //-V614
    }
    char* heap = (char*)malloc(n + 1);
    if (heap == NULL) {
        return mymem_fail("cannot read a %lu-byte number: out of memory",
                          (unsigned long)n);
    }
    memcpy(heap, p, n);
    heap[n] = '\0';
    const uint32_t ok = to_double_terminated(heap, n, p, out);
    free(heap);
    return ok;
}

// GCC 16 built to_double's 128-byte buffer into the fast path too:
// view_to_double 14.6 ns against to_double's 10.2.
static uint32_t to_double(const char* p, size_t n, double* out) {

    if (to_double_fast(p, n, out)) {
        return 1; // read in place: no copy needed
    }
    return to_double_copied(p, n, out);
}

MYSTR_PARSE_PUBLIC uint32_t mystr_to_i64(const MyStr* s, int64_t* out) {

    return to_i64(s->bytes, s->head.len, out);
}

MYSTR_PARSE_PUBLIC uint32_t mystr_to_u64(const MyStr* s, uint64_t* out) {

    return to_u64(s->bytes, s->head.len, out);
}

uint32_t mystr_to_double(const MyStr* s, double* out) {

    if (to_double_fast(s->bytes, s->head.len, out)) {
        return 1;
    }
    // Already NUL-terminated: no copy. A NUL inside stops strtod short, which
    // the end check then refuses.
    return to_double_terminated(s->bytes, s->head.len, s->bytes, out);
}

MYSTR_PARSE_PUBLIC uint32_t mystr_view_to_i64(const MyStrView* s,
                                              int64_t* out) {

    return to_i64((const char*)s->data, s->len, out);
}

MYSTR_PARSE_PUBLIC uint32_t mystr_view_to_u64(const MyStrView* s,
                                              uint64_t* out) {

    return to_u64((const char*)s->data, s->len, out);
}

uint32_t mystr_view_to_double(const MyStrView* s, double* out) {

    return to_double((const char*)s->data, s->len, out);
}

// --- Replacing ---------------------------------------------------------------

// `n` bytes from `src` to `dst`: inline moves up to 64 bytes, memcpy past.
static inline void copy_run(char* dst, const char* src, size_t n) {

    if (n <= 64) {
        mystr_copy_small(dst, src, n);
    } else {
        memcpy(dst, src, n);
    }
}

// `s`, just pushed by alloc and still the arena's top, made `n` bytes long
// (n no more than it was made for), with the room past them given back.
static MyStr* finish_shorter(MyArena* arena, MyStr* s, uint32_t n) {

    (void)finish(arena, s, n);
    const uint32_t end = (uint32_t)((const uchar*)s - arena->data) +
                         (((uint32_t)sizeof(MyStr) + n + 4u) & ~(uint32_t)3);
    if (end < arena->used_bytes) {
        mymem_arena_discard_to(arena, end);
    }
    return s;
}

// strlen for the short strings the API takes (a separator, a replacement): one
// compare a byte, no call, and strlen only past eight.
static inline size_t small_len(const char* p) {

    for (size_t n = 0; n < 8; ++n) {
        if (p[n] == '\0') { //-V522
            return n;
        }
    }
    return strlen(p);
}

static inline uint32_t find_in(const char* bytes, uint32_t len, uint32_t from,
                               const char* needle, size_t n) {

    return n == 1 ? find_byte(bytes, len, from, needle[0])
                  : find_bytes(bytes, len, from, needle, n);
}

#if defined(_MSC_VER) && defined(__clang__)
// A short string and a replacement of another length (clang-cl): one pass,
// each match found by comparing in place and the result written as it goes,
// with no search call per match and no counting pass. The string is made at
// its largest (every match replaced) and the room it did not need given
// back. Its own function, so replace_in's body for longer strings compiles
// as it did.
static MYSTR_NOINLINE MyStr* replace_short(MyArena* arena, const char* src,
                                           uint32_t len, const char* from,
                                           size_t fn, const char* to, size_t tn,
                                           uint32_t most) {

    const uint32_t room = tn > fn
                              ? len + (len / (uint32_t)fn) * (uint32_t)(tn - fn)
                              : len;
    MyStr* out = alloc(arena, room);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    uint32_t i = 0;
    uint32_t done = 0;
    while (i < len) {
        if (done < most && len - i >= fn && src[i] == from[0]) {
            size_t k = 1;
            while (k < fn && src[i + k] == from[k]) {
                ++k;
            }
            if (k == fn) {
                for (size_t j = 0; j < tn; ++j) {
                    *d++ = to[j];
                }
                i += (uint32_t)fn;
                ++done;
                continue;
            }
        }
        *d++ = src[i++];
    }
    return finish(arena, out, (uint32_t)(d - out->bytes));
}
#endif

// One pass when the result is no longer than `s` (`to` no longer than
// `from`): the string is made at its largest and the room it did not need
// given back. A longer `to` counts the occurrences first, to push exactly.
static MyStr* replace_in(MyArena* arena, const MyStr* s, const char* from,
                         const char* to, uint32_t most) {

    const char* src = s->bytes;
    const uint32_t len = s->head.len;
    const size_t fn = small_len(from);
    const size_t tn = small_len(to);
#if defined(_MSC_VER) && defined(__clang__)
    if (len <= 32 && fn >= 1 && fn <= 8 && tn <= 8 && tn != fn) {
        return replace_short(arena, src, len, from, fn, to, tn, most);
    }
#endif
    if (most == 1 && fn == 1 && tn == 1) {
        // One byte for one byte, once: find it, copy, store. No loop.
        const uint32_t hit = find_byte(src, len, 0, from[0]);
        MyStr* copy = new_exact(arena, src, len);
        if (copy != NULL && hit != MYSTR_NPOS) {
            copy->bytes[hit] = to[0];
        }
        return copy;
    }
    uint32_t at = fn == 0 || fn > len ? MYSTR_NPOS
                                      : find_in(src, len, 0, from, fn);
    if (at == MYSTR_NPOS) {
        return new_exact(arena, src, len); // nothing to replace: a copy
    }
    if (tn == fn) {
        // The same length: a copy of `s`, with `to` written over each
        // match, which is what the result is. No runs to stitch.
        MyStr* out = new_exact(arena, src, len);
        if (out == NULL) {
            return NULL;
        }
        uint32_t done = 0;
        while (at != MYSTR_NPOS) {
            copy_run(out->bytes + at, to, tn);
            at = ++done < most ? find_in(src, len, at + (uint32_t)fn, from, fn)
                               : MYSTR_NPOS;
        }
        return out;
    }
    uint64_t out_len = len;
    if (tn > fn) {
        uint64_t k = 0;
        for (uint32_t p = at; p != MYSTR_NPOS && k < most;
             p = find_in(src, len, p + (uint32_t)fn, from, fn)) {
            ++k;
        }
        out_len = len + k * (uint64_t)(tn - fn);
        if (out_len > MYSTR_MAX_LEN) {
            return too_long((size_t)out_len);
        }
    }
    MyStr* out = alloc(arena, (size_t)out_len);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    uint32_t pos = 0;
    uint32_t done = 0;
#ifdef MYSTR_SWAR
    // Only when a word step fits after the first match: a shorter string
    // keeps that match, where entering found it again, a second find call
    // per string (at 8 bytes most of the row).
    if (most > 1 && fn >= 2 && fn <= 8 && at + 7 <= len - (uint32_t)fn) {
        // Many matches close together: candidates where the first and last
        // bytes of `from` both match, eight starts a word, each checked in
        // place, so there is no search call per match.
        const uint64_t f8 = BYTES_01 * (uchar)from[0];
        const uint64_t l8 = BYTES_01 * (uchar)from[fn - 1];
        const uint32_t last = len - (uint32_t)fn;
        uint32_t i = at; // the first match, already found
        while (i + 7 <= last) {
            uint64_t m = byte_matches(src + i, f8) &
                         byte_matches(src + i + fn - 1, l8);
            uint32_t next = i + 8;
            while (m != 0) {
                const uint32_t c = i + (low_bit(m) >> 3);
                m &= m - 1;
                // First and last already match: only the bytes between.
                if (c < pos ||
                    (fn > 2 && memcmp(src + c + 1, from + 1, fn - 2) != 0)) {
                    continue; // inside the last match, or not a match
                }
                copy_run(d, src + pos, c - pos);
                d += c - pos;
                copy_run(d, to, tn);
                d += tn;
                pos = c + (uint32_t)fn;
            }
            i = next > pos ? next : pos;
        }
        at = i <= last ? find_in(src, len, i, from, fn) : MYSTR_NPOS;
    }
#endif
    while (at != MYSTR_NPOS) {
        copy_run(d, src + pos, at - pos);
        d += at - pos;
        copy_run(d, to, tn);
        d += tn;
        pos = at + (uint32_t)fn;
        at = ++done < most ? find_in(src, len, pos, from, fn) : MYSTR_NPOS;
    }
    copy_run(d, src + pos, len - pos);
    d += len - pos;
    const uint32_t n = (uint32_t)(d - out->bytes);
    return tn <= fn ? finish_shorter(arena, out, n) : finish(arena, out, n);
}

MYSTR_HOT_HELPER MyStr* mystr_replace_all_raw(MyArena* arena, const MyStr* s,
                                              const char* from,
                                              const char* to) {

    return replace_in(arena, s, from, to, 0xFFFFFFFFu);
}

MyStr* mystr_replace_all(MyArena* arena, const MyStr* s, const char* from,
                         const char* to) {

    return or_failed(mystr_replace_all_raw(arena, s, from, to));
}

MYSTR_HOT_HELPER MyStr* mystr_replace_first_raw(MyArena* arena, const MyStr* s,
                                                const char* from,
                                                const char* to) {

    return replace_in(arena, s, from, to, 1);
}

MyStr* mystr_replace_first(MyArena* arena, const MyStr* s, const char* from,
                           const char* to) {

    return or_failed(mystr_replace_first_raw(arena, s, from, to));
}

// A plain select per byte, which compilers vectorise: 16 or 32 bytes a step.
MYSTR_HOT_HELPER MyStr* mystr_replace_char_raw(MyArena* arena, const MyStr* s,
                                               char from, char to) {

    const uint32_t len = s->head.len;
    MyStr* out = alloc(arena, len);
    if (out == NULL) {
        return NULL;
    }
    const uchar* p = (const uchar*)s->bytes;
    uchar* d = (uchar*)out->bytes;
    const uchar f = (uchar)from;
    const uchar t = (uchar)to;
    for (uint32_t i = 0; i < len; ++i) {
        d[i] = p[i] == f ? t : p[i];
    }
    return finish(arena, out, len);
}

MyStr* mystr_replace_char(MyArena* arena, const MyStr* s, char from, char to) {

    return or_failed(mystr_replace_char_raw(arena, s, from, to));
}

// --- Cutting at one separator ------------------------------------------------

MYSTR_HOT_HELPER uint32_t cut_at(const char* b, uint32_t len, uint32_t at,
                                 size_t n, MyStrView* before,
                                 MyStrView* after) {

    if (at == MYSTR_NPOS) {
        *before = view(b, len);
        *after = view(b + len, 0);
        return 0;
    }
    *before = view(b, at);
    *after = view(b + at + n, len - at - (uint32_t)n);
    return 1;
}

MYSTR_HOT uint32_t mystr_cut(const MyStr* s, const char* sep, MyCut* out) {

    MyStrView* const before = &out->before;
    MyStrView* const after = &out->after;
    const char* b = s->bytes;
    const uint32_t len = s->head.len;
    // A one-byte separator is the common case, and find_in's dispatch for it
    // was an out-of-line call (the compiler left find_in a call, not inline):
    // at 8 bytes that call was most of the row's time. Take the byte path
    // directly, and read sep[1] rather than call strlen for the length.
    if (sep[0] != '\0' && sep[1] == '\0') {
        return cut_at(b, len, find_byte(b, len, 0, sep[0]), 1, before, after);
    }
    const size_t n = strlen(sep);
    const uint32_t at = n == 0 ? 0 : find_in(b, len, 0, sep, n);
    return cut_at(b, len, at, n, before, after);
}

MYSTR_HOT uint32_t mystr_rcut(const MyStr* s, const char* sep, MyCut* out) {

    MyStrView* const before = &out->before;
    MyStrView* const after = &out->after;
    const char* b = s->bytes;
    const uint32_t len = s->head.len;
    const size_t n = strlen(sep);
    uint32_t at = MYSTR_NPOS;
    if (n == 0) {
        at = len;
    } else if (n == 1) {
        at = rfind_byte(b, len, sep[0]);
    } else {
        at = mystr_rfind(s, sep).v;
    }
    return cut_at(b, len, at, n, before, after);
}

// --- Fields and lines --------------------------------------------------------

#ifdef MYSTR_SWAR
#define BYTES_80 0x8080808080808080ull
// The high bit of each byte of `x` that is ASCII white space: ' ', or \t \n
// \v \f \r (9 to 13). For a byte below 128, x + (128 - k) has its high bit
// clear exactly when x < k, and no byte carries into the next.
static inline uint64_t space_bytes(uint64_t x) {

    const uint64_t x7 = x & BYTES_7F;
    const uint64_t below14 = ~(x7 + BYTES_01 * (128u - 14u));
    const uint64_t below9 = ~(x7 + BYTES_01 * (128u - 9u));
    const uint64_t control = below14 & ~below9 & ~x;
    return (control | zero_bytes(x ^ (BYTES_01 * (uchar)' '))) & BYTES_80;
}
#endif

// The fields of `p` (runs of bytes that are not white space) into `views`,
// or only counted when `views` is NULL; returns how many. Eight bytes a
// step: a field starts at a byte that is not space after one that is, and
// ends at a space after one that is not, so two masks give every start and
// end in the word at once.
MYSTR_HOT_HELPER uint32_t fields_into(MyStrView* views, const char* p,
                                      uint32_t len) {

    uint32_t k = 0;
    uint32_t i = 0;
    uint32_t start = 0;
    int in_field = 0;
#ifdef MYSTR_SWAR
    for (; len - i >= 8; i += 8) { //-V658
        const uint64_t sp = space_bytes(mystr_read64((const uchar*)p + i));
        const uint64_t word = ~sp & BYTES_80;
        // The byte before each, as space or word: the last of the previous
        // word for the first byte.
        const uint64_t prev_sp = (sp << 8) | (in_field ? 0u : 0x80u);
        const uint64_t prev_word = (word << 8) | (in_field ? 0x80u : 0u);
        // Starts and ends as two masks, paired in order: a field open from
        // the word before takes the first end, then each start the end
        // after it, and a start with none is left open. One step per field,
        // not one per edge with a flag to flip.
        uint64_t starts = word & prev_sp;
        uint64_t ends = sp & prev_word;
        if (in_field) {
            if (ends == 0) {
                continue; // the whole word is inside the open field
            }
            const uint32_t at = i + (low_bit(ends) >> 3);
            if (views != NULL) {
                views[k].data = (const uchar*)p + start;
                views[k].len = at - start;
            }
            ++k;
            ends &= ends - 1;
            in_field = 0;
        }
        while (starts != 0) {
            start = i + (low_bit(starts) >> 3);
            starts &= starts - 1;
            if (ends == 0) {
                in_field = 1;
                break;
            }
            const uint32_t at = i + (low_bit(ends) >> 3);
            ends &= ends - 1;
            if (views != NULL) {
                views[k].data = (const uchar*)p + start;
                views[k].len = at - start;
            }
            ++k;
        }
    }
#endif
    for (; i < len; ++i) {
        const int space = is_space_ascii((uchar)p[i]);
        if (!in_field && !space) {
            start = i;
            in_field = 1;
        } else if (in_field && space) {
            if (views != NULL) {
                views[k].data = (const uchar*)p + start;
                views[k].len = i - start;
            }
            ++k;
            in_field = 0;
        }
    }
    if (in_field) {
        if (views != NULL) {
            views[k].data = (const uchar*)p + start;
            views[k].len = len - start;
        }
        ++k;
    }
    return k;
}

// mystr_fields when the room for every possible field is not committed:
// counted first, then pushed exactly. Out of line, so the common path's
// function keeps one copy of fields_into and saves only the registers that
// copy needs (MSVC saves, in the prologue, every register a function uses
// anywhere).
static MYSTR_NOINLINE MyStrView* fields_counted(MyArena* arena, const char* p,
                                                uint32_t len, uint32_t* count) {

    const uint32_t k = fields_into(NULL, p, len);
    MyStrView* views = (MyStrView*)mymem_arena_push(
        arena,
        sizeof(MyStrView),
        mymem_count(k != 0 ? k : 1),
        mymem_align((uint32_t)MYMEM_ALIGNOF(MyStrView)));
    if (views == NULL) {
        return NULL;
    }
    (void)fields_into(views, p, len);
    *count = k;
    return views;
}

MYSTR_GCC_HOT MyStrView* mystr_fields(MyArena* arena, const MyStr* s,
                                      uint32_t* count) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    const uint32_t align = (uint32_t)MYMEM_ALIGNOF(MyStrView);
    const uint64_t most = (uint64_t)len / 2 + 1; // fields need a space between
    MyStrView* views = NULL;
    uint32_t k = 0;
    if (most * sizeof(MyStrView) + align <
        (uint64_t)(arena->committed_bytes - arena->used_bytes)) {
        // As mystr_split: at the largest, then the room not used given back.
        int fast = 0;
        views = (MyStrView*)mymem_arena_push_fast(
            arena, (size_t)most * sizeof(MyStrView), align, &fast);
        k = fields_into(views, p, len);
        mymem_arena_discard_to(
            arena, (uint32_t)((const uchar*)(views + k) - arena->data));
    } else {
        return fields_counted(arena, p, len, count);
    }
    *count = k;
    return views;
}

// One line, from `pos` to the '\n' at `at` (or the end), without a '\r'
// before it.
static inline MyStrView line_view(const char* p, uint32_t pos, uint32_t at) {

    const uint32_t end = at > pos && p[at - 1] == '\r' ? at - 1 : at;
    return view(p + pos, end - pos);
}

// The lines of `p` into `views` (room for one per '\n', plus one); returns
// how many. As split_into: one word compare finds every '\n' among eight
// bytes, and the '\r' test is made as each view is written, so no view is
// read back.
MYSTR_HOT_HELPER uint32_t lines_into(MyStrView* views, const char* p,
                                     uint32_t len) {

    uint32_t pos = 0;
    uint32_t k = 0;
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    const uint64_t nl8 = BYTES_01 * (uchar)'\n';
    for (; len - i >= 8; i += 8) { //-V658
        uint64_t m = byte_matches(p + i, nl8);
        while (m != 0) {
            const uint32_t at = i + (low_bit(m) >> 3);
            views[k++] = line_view(p, pos, at);
            pos = at + 1;
            m &= m - 1;
        }
    }
    if (i < len && len >= 8) {
        const unsigned skip = 8u - (len - i);
        uint64_t m = byte_matches(p + len - 8, nl8) >> (skip * 8u);
        while (m != 0) {
            const uint32_t at = i + (low_bit(m) >> 3);
            views[k++] = line_view(p, pos, at);
            pos = at + 1;
            m &= m - 1;
        }
        i = len;
    }
#endif
    for (; i < len; ++i) {
        if (p[i] == '\n') {
            views[k++] = line_view(p, pos, i);
            pos = i + 1;
        }
    }
    // A last line with no '\n' after it; none after a final '\n'.
    if (pos < len) {
        views[k++] = line_view(p, pos, len);
    }
    return k;
}

MYSTR_GCC_HOT MyStrView* mystr_lines(MyArena* arena, const MyStr* s,
                                     uint32_t* count) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    const uint32_t align = (uint32_t)MYMEM_ALIGNOF(MyStrView);
    const uint64_t most = (uint64_t)len + 1;
    MyStrView* views = NULL;
    uint32_t k = 0;
    if (most * sizeof(MyStrView) + align <
        (uint64_t)(arena->committed_bytes - arena->used_bytes)) {
        // As mystr_split: at the largest, then the room not used given back.
        int fast = 0;
        views = (MyStrView*)mymem_arena_push_fast(
            arena, (size_t)most * sizeof(MyStrView), align, &fast);
        k = lines_into(views, p, len);
        mymem_arena_discard_to(
            arena, (uint32_t)((const uchar*)(views + k) - arena->data));
    } else {
        const uint32_t room = count_byte(p, len, '\n') + 1;
        views = (MyStrView*)mymem_arena_push(
            arena, sizeof(MyStrView), mymem_count(room), mymem_align(align));
        if (views == NULL) {
            return NULL;
        }
        k = lines_into(views, p, len);
    }
    *count = k;
    return views;
}

// --- Prefixes, suffixes and byte sets ----------------------------------------

MYSTR_HOT MyStrView mystr_trim_prefix(const MyStr* s, const char* prefix) {

    const char* b = s->bytes;
    const uint32_t len = s->head.len;
    const size_t n = strlen(prefix);
    if (n <= len && memcmp(b, prefix, n) == 0) {
        return view(b + n, len - (uint32_t)n);
    }
    return view(b, len);
}

MYSTR_HOT MyStrView mystr_trim_suffix(const MyStr* s, const char* suffix) {

    const char* b = s->bytes;
    const uint32_t len = s->head.len;
    const size_t n = strlen(suffix);
    if (n <= len && memcmp(b + len - n, suffix, n) == 0) {
        return view(b, len - (uint32_t)n);
    }
    return view(b, len);
}

// A set of bytes as 256 bits in four words, built and tested in registers
// once inlined: no array to clear, and no store read straight back.
typedef struct MyStrByteSet {
    uint64_t w0, w1, w2, w3;
} MyStrByteSet;

MYSTR_HOT_HELPER MyStrByteSet byte_set(const char* chars) {

    MyStrByteSet set = {0, 0, 0, 0};
    for (const uchar* c = (const uchar*)chars; *c != '\0'; ++c) {
        const uint64_t bit = 1ull << (*c & 63u);
        const unsigned q = *c >> 6;
        set.w0 |= q == 0 ? bit : 0;
        set.w1 |= q == 1 ? bit : 0;
        set.w2 |= q == 2 ? bit : 0;
        set.w3 |= q == 3 ? bit : 0;
    }
    return set;
}

// The same for `n` bytes that need not end in a NUL (and may hold one).
MYSTR_HOT_HELPER MyStrByteSet byte_set_n(const char* chars, uint32_t n) {

    MyStrByteSet set = {0, 0, 0, 0};
    for (uint32_t i = 0; i < n; ++i) {
        const uchar c = (uchar)chars[i];
        const uint64_t bit = 1ull << (c & 63u);
        const unsigned q = c >> 6;
        set.w0 |= q == 0 ? bit : 0;
        set.w1 |= q == 1 ? bit : 0;
        set.w2 |= q == 2 ? bit : 0;
        set.w3 |= q == 3 ? bit : 0;
    }
    return set;
}

MYSTR_HOT_HELPER uint32_t in_byte_set(MyStrByteSet set, uchar c) {

#ifdef _MSC_VER
    // MSVC does not turn the select chain below into branchless code, so
    // index the four words (adjacent in the struct) instead.
    const uint64_t* const words = &set.w0;
    return (uint32_t)(words[c >> 6] >> (c & 63u)) & 1u;
#else
    const unsigned q = c >> 6;
    const uint64_t w = q == 0   ? set.w0
                       : q == 1 ? set.w1
                       : q == 2 ? set.w2
                                : set.w3;
    return (uint32_t)(w >> (c & 63u)) & 1u;
#endif
}

#ifdef MYSTR_SWAR
// The high bit of each of the eight bytes at `p` that is one of the set's
// first one to three bytes (`set` has 1 to 3).
MYSTR_HOT_HELPER uint64_t few_matches(const char* p, const char* set) {

    const uint64_t x = mystr_read64((const uchar*)p);
    uint64_t m = zero_bytes(x ^ (BYTES_01 * (uchar)set[0]));
    if (set[1] != '\0') {
        m |= zero_bytes(x ^ (BYTES_01 * (uchar)set[1]));
        if (set[2] != '\0') {
            m |= zero_bytes(x ^ (BYTES_01 * (uchar)set[2]));
        }
    }
    return m;
}

// 1 if `set` has 1 to 3 bytes.
MYSTR_HOT_HELPER int is_few(const char* set) {

    return set[0] != '\0' &&
           (set[1] == '\0' || set[2] == '\0' || set[3] == '\0');
}
#endif

MYSTR_HOT MyStrView mystr_trim_chars(const MyStr* s, const char* set) {

    const uchar* b = (const uchar*)s->bytes;
    uint32_t end = s->head.len;
    const MyStrByteSet in = byte_set(set);
    uint32_t start = 0;
    while (start < end && in_byte_set(in, b[start])) {
        ++start;
    }
    while (end > start && in_byte_set(in, b[end - 1])) {
        --end;
    }
    return view((const char*)b + start, end - start);
}

#if defined(MYSTR_V16) && MYSTR_V16_BITS == 1u && defined(__GNUC__) &&         \
    !defined(__clang__)
#define MYSTR_SET16 1
// GCC on x86 (SSE2) only: a set of 4 to 16 bytes as one splat vector per
// byte, so 16 bytes of the string are tested a step. CI A/B, 64 B
// find_not_any / rfind_not_any (miss): 1.6-3.2x to 3.0-8.0x on three
// runners. MSVC made the splats slowly (0.69x to 0.43x), so it keeps its
// byte table; clang is unmeasured, so unchanged.
typedef struct MyStrSet16 {
    MyStrV16 v[16];
    uint32_t n;
} MyStrSet16;

// Bit i set for each of the 16 bytes at `p` that is in `set`, splatting
// each set byte as it goes, so a search that ends in its first 16 bytes
// (trim's ends two bytes in) makes no array of splats. `*n` gets the set's
// size, or 0 if it has more than 16. CI, GCC, 64 B trim (same
// find_first_not_of loop): 10.4 ns before set16, 17.5 ns with the array
// made up front.
MYSTR_HOT_HELPER uint32_t set16_first(const char* set, const char* p,
                                      uint32_t* n) {

    const __m128i x = _mm_loadu_si128((const __m128i*)(const void*)p);
    __m128i m = _mm_setzero_si128();
    uint32_t k = 0;
    for (; k < 16 && set[k] != '\0'; ++k) {
        m = _mm_or_si128(m, _mm_cmpeq_epi8(x, v16_splat(set[k])));
    }
    *n = set[k] == '\0' ? k : 0;
    return (uint32_t)_mm_movemask_epi8(m);
}

// The splats of the set's `n` bytes (4 to 16), for the rest of a search.
MYSTR_HOT_HELPER void set16_make(MyStrSet16* s, const char* set, uint32_t n) {

    for (uint32_t k = 0; k < n; ++k) {
        s->v[k] = v16_splat(set[k]);
    }
    s->n = n;
}

// Bit i set for each of the 16 bytes at `p` that is in the set.
MYSTR_HOT_HELPER uint32_t set16_matches(const MyStrSet16* s, const char* p) {

    const __m128i x = _mm_loadu_si128((const __m128i*)(const void*)p);
    __m128i m = _mm_cmpeq_epi8(x, s->v[0]);
    for (uint32_t k = 1; k < s->n; ++k) {
        m = _mm_or_si128(m, _mm_cmpeq_epi8(x, s->v[k]));
    }
    return (uint32_t)_mm_movemask_epi8(m);
}

// What find_set16 and rfind_set16 give for a set they do not take (under 4
// or over 16 bytes): no position is this large.
#define MYSTR_SET16_NONE (MYSTR_NPOS - 1u)

// find_set's search of `len` >= 16 bytes, out of line: inlined into each
// caller, it made a short search (8 B trim, 12 bytes, which never gets here)
// about 10% slower. The first position whose membership is `want`, or
// MYSTR_NPOS.
static __attribute__((__noinline__)) uint32_t find_set16(const char* p,
                                                         uint32_t len,
                                                         const char* set,
                                                         uint32_t want) {

    const uint32_t flip = want ? 0 : 0xFFFFu;
    uint32_t n16;
    const uint32_t m0 = set16_first(set, p, &n16) ^ flip;
    if (n16 < 4) {
        return MYSTR_SET16_NONE;
    }
    if (m0 != 0 || len == 16) {
        return m0 != 0 ? low_bit(m0) : MYSTR_NPOS;
    }
    MyStrSet16 s16;
    set16_make(&s16, set, n16);
    uint32_t i = 16;
    for (; len - i > 16; i += 16) {
        const uint32_t m = set16_matches(&s16, p + i) ^ flip;
        if (m != 0) {
            return i + low_bit(m);
        }
    }
    // The last 1 to 16 bytes: the vector that ends the string, without the
    // bytes before i that it overlaps.
    const uint32_t m = (set16_matches(&s16, p + len - 16) ^ flip) >>
                       (16u - (len - i));
    return m != 0 ? i + low_bit(m) : MYSTR_NPOS;
}

// The same backward, for rfind_set: the last such position.
static __attribute__((__noinline__)) uint32_t rfind_set16(const char* p,
                                                          uint32_t len,
                                                          const char* set,
                                                          uint32_t want) {

    const uint32_t flip = want ? 0 : 0xFFFFu;
    uint32_t n16;
    const uint32_t m0 = set16_first(set, p + len - 16, &n16) ^ flip;
    if (n16 < 4) {
        return MYSTR_SET16_NONE;
    }
    if (m0 != 0 || len == 16) {
        return m0 != 0 ? len - 16 + high_bit(m0) : MYSTR_NPOS;
    }
    MyStrSet16 s16;
    set16_make(&s16, set, n16);
    uint32_t i = len - 16;
    for (; i > 16; i -= 16) {
        const uint32_t m = set16_matches(&s16, p + i - 16) ^ flip;
        if (m != 0) {
            return i - 16 + high_bit(m);
        }
    }
    // The first 1 to 16 bytes: the vector that starts the string, only its
    // bits below i.
    const uint32_t m = (set16_matches(&s16, p) ^ flip) & ((1u << i) - 1u);
    return m != 0 ? high_bit(m) : MYSTR_NPOS;
}
#endif

#if defined(_MSC_VER) && !defined(__clang__) && defined(_M_X64)
#include <intrin.h>
#include <nmmintrin.h>
#define MYSTR_ESTR 1
// MSVC on x64: a set of 1 to 16 bytes matched 16 string bytes an
// instruction by SSE4.2's pcmpestri, as the MSVC STL's find_first_not_of
// does, on a CPU that has it (asked once). MSVC compiles the intrinsic
// without /arch; the byte table below stays for other CPUs. clang-cl and
// GCC are unchanged.
static int sse42_state; // 0: not asked yet, 1: no SSE4.2, 2: SSE4.2

static __declspec(noinline) int sse42_ask(void) {

    int info[4];
    __cpuid(info, 1);
    sse42_state = ((info[2] >> 20) & 1) != 0 ? 2 : 1;
    return sse42_state == 2;
}

static __forceinline int has_sse42(void) {

    const int s = sse42_state;
    return s != 0 ? s == 2 : sse42_ask();
}

// The set's size if it has 1 to 16 bytes, else 0.
static __forceinline uint32_t estr_size(const char* set) {

    uint32_t n = 0;
    while (n <= 16 && set[n] != '\0') {
        ++n;
    }
    return n <= 16 ? n : 0;
}

// The set in a vector, its bytes past n zero (pcmpestri ignores them).
static __forceinline __m128i estr_set(const char* set, uint32_t n) {

    char buf[16] = {0};
    memcpy(buf, set, n);
    return _mm_loadu_si128((const __m128i*)(const void*)buf);
}

#define MYSTR_ESTR_LOAD(q) _mm_loadu_si128((const __m128i*)(const void*)(q))

// Forward: the first of the `len` (>= 16) bytes at `p` that is in the set
// (mode: any) or not (negative polarity). The last vector overlaps bytes
// already found not to match, so its first match is at or past i.
#define MYSTR_ESTR_FIND(mode)                                                  \
    {                                                                          \
        uint32_t i = 0;                                                        \
        for (; len - i > 16; i += 16) {                                        \
            const int r = _mm_cmpestri(                                        \
                sv, (int)ns, MYSTR_ESTR_LOAD(p + i), 16, mode);                \
            if (r < 16) {                                                      \
                return i + (uint32_t)r;                                        \
            }                                                                  \
        }                                                                      \
        const int r = _mm_cmpestri(                                            \
            sv, (int)ns, MYSTR_ESTR_LOAD(p + len - 16), 16, mode);             \
        return r < 16 ? len - 16 + (uint32_t)r : MYSTR_NPOS;                   \
    }

// Backward, the same: the last such byte. The first vector overlaps bytes
// already found not to match, so its last match is below i.
#define MYSTR_ESTR_RFIND(mode)                                                 \
    {                                                                          \
        uint32_t i = len;                                                      \
        for (; i > 16; i -= 16) {                                              \
            const int r = _mm_cmpestri(                                        \
                sv, (int)ns, MYSTR_ESTR_LOAD(p + i - 16), 16, mode);           \
            if (r < 16) {                                                      \
                return i - 16 + (uint32_t)r;                                   \
            }                                                                  \
        }                                                                      \
        const int r = _mm_cmpestri(sv, (int)ns, MYSTR_ESTR_LOAD(p), 16, mode); \
        return r < 16 ? (uint32_t)r : MYSTR_NPOS;                              \
    }

// What find_estr and rfind_estr give when they do not search (no SSE4.2,
// or a set of more than 16 bytes): no position is this large.
#define MYSTR_ESTR_NONE (MYSTR_NPOS - 1u)

// find_set's search of `len` >= 16 bytes, out of line: MSVC saves every
// register a function uses in its prologue, so inlined into each caller it
// made the short searches (8 B, never here) slower too.
static __declspec(noinline) uint32_t find_estr(const char* p, uint32_t len,
                                               const char* set, uint32_t want) {

    const uint32_t ns = has_sse42() ? estr_size(set) : 0;
    if (ns == 0) {
        return MYSTR_ESTR_NONE;
    }
    const __m128i sv = estr_set(set, ns);
    if (want) {
        MYSTR_ESTR_FIND(_SIDD_UBYTE_OPS | _SIDD_CMP_EQUAL_ANY |
                        _SIDD_LEAST_SIGNIFICANT)
    }
    MYSTR_ESTR_FIND(_SIDD_UBYTE_OPS | _SIDD_CMP_EQUAL_ANY |
                    _SIDD_NEGATIVE_POLARITY | _SIDD_LEAST_SIGNIFICANT)
}

// The same backward, for rfind_set.
static __declspec(noinline) uint32_t rfind_estr(const char* p, uint32_t len,
                                                const char* set,
                                                uint32_t want) {

    const uint32_t ns = has_sse42() ? estr_size(set) : 0;
    if (ns == 0) {
        return MYSTR_ESTR_NONE;
    }
    const __m128i sv = estr_set(set, ns);
    if (want) {
        MYSTR_ESTR_RFIND(_SIDD_UBYTE_OPS | _SIDD_CMP_EQUAL_ANY |
                         _SIDD_MOST_SIGNIFICANT)
    }
    MYSTR_ESTR_RFIND(_SIDD_UBYTE_OPS | _SIDD_CMP_EQUAL_ANY |
                     _SIDD_NEGATIVE_POLARITY | _SIDD_MOST_SIGNIFICANT)
}
#endif

// The four any-set searches share a shape: a set of one to three bytes is
// matched eight bytes a word (the last word overlapping, or the first one
// for a backward search), any other set a byte at a time from a bitmap.
// `want` is 1 to find a byte in the set, 0 for one not in it.

MYSTR_HOT_HELPER uint32_t find_set(const char* p, uint32_t len, const char* set,
                                   uint32_t want) {

#ifdef MYSTR_SWAR
    if (len >= 8 && is_few(set)) {
        const uint64_t flip = want ? 0 : BYTES_80;
        uint32_t i = 0;
#if defined(__GNUC__) && !defined(__clang__)
        // GCC only: the first word first, from `p` alone, so its load need
        // not wait for `len` as the overlapping last word's does; at 8 bytes
        // it is the only word. GCC 16, find_not_any (hit): 8 B 0.71x to
        // 0.96x, 64 B 0.77x to 1.04x. Measured on GCC only; others unchanged.
        const uint64_t m0 = few_matches(p, set) ^ flip;
        if (m0 != 0) {
            return low_bit(m0) >> 3;
        }
        if (len == 8) {
            return MYSTR_NPOS;
        }
        i = 8;
#endif
        for (; len - i > 8; i += 8) { //-V658
            const uint64_t m = few_matches(p + i, set) ^ flip;
            if (m != 0) {
                return i + (low_bit(m) >> 3);
            }
        }
        const uint64_t m = few_matches(p + len - 8, set) ^ flip;
        return m != 0 ? len - 8 + (low_bit(m) >> 3) : MYSTR_NPOS;
    }
#endif
#ifdef MYSTR_SET16
    if (len >= 16) {
        const uint32_t r = find_set16(p, len, set, want);
        if (r != MYSTR_SET16_NONE) {
            return r;
        }
    }
#endif
#ifdef MYSTR_ESTR
    if (len >= 16) {
        const uint32_t r = find_estr(p, len, set, want);
        if (r != MYSTR_ESTR_NONE) {
            return r;
        }
    }
#endif
#ifdef _MSC_VER
    // One byte per value, 1 for a byte that ends the search: MSVC builds and
    // tests this faster than the bitmap, and four bytes share one branch.
    uchar table[256];
    memset(table, want ? 0 : 1, sizeof table);
    for (const uchar* c = (const uchar*)set; *c != '\0'; ++c) {
        table[*c] = (uchar)want;
    }
    uint32_t i = 0;
    for (; i + 4 <= len; i += 4) {
        if ((table[(uchar)p[i]] | table[(uchar)p[i + 1]] |
             table[(uchar)p[i + 2]] | table[(uchar)p[i + 3]]) != 0) {
            break;
        }
    }
    for (; i < len; ++i) {
        if (table[(uchar)p[i]] != 0) {
            return i;
        }
    }
    return MYSTR_NPOS;
#else
    const MyStrByteSet in = byte_set(set);
    for (uint32_t i = 0; i < len; ++i) {
        if (in_byte_set(in, (uchar)p[i]) == want) {
            return i;
        }
    }
    return MYSTR_NPOS;
#endif
}

MYSTR_HOT_HELPER uint32_t rfind_set(const char* p, uint32_t len,
                                    const char* set, uint32_t want) {

#ifdef MYSTR_SWAR
    if (len >= 8 && is_few(set)) {
        const uint64_t flip = want ? 0 : BYTES_80;
        uint32_t i = len;
        for (; i > 8; i -= 8) {
            const uint64_t m = few_matches(p + i - 8, set) ^ flip;
            if (m != 0) {
                return i - 8 + (high_bit(m) >> 3);
            }
        }
        const uint64_t m = few_matches(p, set) ^ flip;
        return m != 0 ? high_bit(m) >> 3 : MYSTR_NPOS;
    }
#endif
#ifdef MYSTR_SET16
    if (len >= 16) {
        const uint32_t r = rfind_set16(p, len, set, want);
        if (r != MYSTR_SET16_NONE) {
            return r;
        }
    }
#endif
#ifdef MYSTR_ESTR
    if (len >= 16) {
        const uint32_t r = rfind_estr(p, len, set, want);
        if (r != MYSTR_ESTR_NONE) {
            return r;
        }
    }
#endif
#ifdef _MSC_VER
    // One byte per value, 1 for a byte that ends the search: MSVC builds and
    // tests this faster than the bitmap, and four bytes share one branch.
    uchar table[256];
    memset(table, want ? 0 : 1, sizeof table);
    for (const uchar* c = (const uchar*)set; *c != '\0'; ++c) {
        table[*c] = (uchar)want;
    }
    uint32_t i = len;
    for (; i >= 4; i -= 4) {
        if ((table[(uchar)p[i - 1]] | table[(uchar)p[i - 2]] |
             table[(uchar)p[i - 3]] | table[(uchar)p[i - 4]]) != 0) {
            break;
        }
    }
    while (i-- > 0) {
        if (table[(uchar)p[i]] != 0) {
            return i;
        }
    }
    return MYSTR_NPOS;
#else
    const MyStrByteSet in = byte_set(set);
    for (uint32_t i = len; i-- > 0;) {
        if (in_byte_set(in, (uchar)p[i]) == want) {
            return i;
        }
    }
    return MYSTR_NPOS;
#endif
}

static MYSTR_HOT uint32_t pos_find_not_any(const MyStr* s, const char* set) {

    return find_set(s->bytes, s->head.len, set, 0);
}

MYSTR_HOT MyPos mystr_find_not_any(const MyStr* s, const char* set) {

    return mystr_pos(pos_find_not_any(s, set));
}

static MYSTR_HOT uint32_t pos_rfind_any(const MyStr* s, const char* set) {

    return set[0] == '\0' ? MYSTR_NPOS
                          : rfind_set(s->bytes, s->head.len, set, 1);
}

MYSTR_HOT MyPos mystr_rfind_any(const MyStr* s, const char* set) {

    return mystr_pos(pos_rfind_any(s, set));
}

static MYSTR_HOT uint32_t pos_rfind_not_any(const MyStr* s, const char* set) {

    return rfind_set(s->bytes, s->head.len, set, 0);
}

MYSTR_HOT MyPos mystr_rfind_not_any(const MyStr* s, const char* set) {

    return mystr_pos(pos_rfind_not_any(s, set));
}

// --- Without case ------------------------------------------------------------

#ifdef MYSTR_SWAR
// Eight bytes with ASCII A-Z made a-z: the bytes from 'A' to 'Z' (below 128)
// found as in space_bytes, and 0x20 added to each by its high bit >> 2.
static inline uint64_t fold_word(uint64_t x) {

    const uint64_t x7 = x & BYTES_7F;
    const uint64_t from_a = x7 + BYTES_01 * (128u - 'A');
    const uint64_t past_z = x7 + BYTES_01 * (128u - 'Z' - 1u);
    const uint64_t upper = from_a & ~past_z & ~x & BYTES_80;
    return x | (upper >> 2);
}
#endif

// 1 if the `n` bytes at `a` and `b` are equal with ASCII case folded.
MYSTR_HOT_HELPER uint32_t equal_nocase(const char* a, const char* b, size_t n) {

    size_t i = 0;
#ifdef MYSTR_SWAR
#if defined(_MSC_VER) && !defined(__clang__)
    // MSVC does not unroll the byte loop below for a short n: the second
    // byte of a suffix cost 1.5 ns. A short prefix or suffix, as most are,
    // is answered by one word from each side with the bytes past n masked
    // out. gcc and clang fold the strlen to a constant and unroll the loop,
    // where this costs more than it saves (0.4 ns on an M1), so it is
    // MSVC's alone.
    if (n >= 2 && n <= 8 && ((uintptr_t)a & 4095u) <= 4088u &&
        ((uintptr_t)b & 4095u) <= 4088u) {
        const uint64_t keep = n == 8 ? ~(uint64_t)0
                                     : ((uint64_t)1 << (8u * n)) - 1u;
        const uint64_t x = mystr_read64((const uchar*)a) & keep;
        const uint64_t y = mystr_read64((const uchar*)b) & keep;
        return fold_word(x) == fold_word(y);
    }
#endif
    for (; n - i >= 8; i += 8) { //-V658
        if (fold_word(mystr_read64((const uchar*)a + i)) !=
            fold_word(mystr_read64((const uchar*)b + i))) {
            return 0;
        }
    }
    if (i < n && n >= 8) {
        // The last 1 to 7 bytes: the word ending at n, overlapping bytes
        // already found equal.
        return fold_word(mystr_read64((const uchar*)a + n - 8)) ==
               fold_word(mystr_read64((const uchar*)b + n - 8));
    }
#endif
    for (; i < n; ++i) {
        if (fold_ascii((uchar)a[i]) != fold_ascii((uchar)b[i])) {
            return 0;
        }
    }
    return 1;
}

#if defined(_MSC_VER)
// The `n` bytes at `a` against the `n` at `q` with ASCII case folded, in
// the shape of std::equal (a forward pointer loop), which MSVC unrolls for
// a constant n. Each byte of `q` is folded once: a letter matches exactly
// when `*a | 0x20` is it, anything else only itself. With `q` a constant,
// as a prefix or suffix written in the source is, which test applies is
// settled at compile time, and each byte of the string costs an or and a
// compare.
MYSTR_HOT_HELPER uint32_t equal_nocase_msvc(const uchar* a, const uchar* q,
                                            size_t n) {

    for (const uchar* const end = q + n; q != end; ++q, ++a) {
        const uchar f = fold_ascii(*q);
        const uchar c = (uchar)(f - 'a') < 26u ? (uchar)(*a | 0x20u) : *a;
        if (c != f) {
            return 0;
        }
    }
    return 1;
}
#endif

MYSTR_HOT_HELPER uint32_t starts_with_nocase_body(const MyStr* s,
                                                  const char* prefix) {

    const size_t n = strlen(prefix);
    const uint32_t len = s->head.len;
#if defined(_MSC_VER)
    if (n <= 8) { // a short prefix, as most are: see equal_nocase_msvc
        return n == 0 || (n <= len && equal_nocase_msvc((const uchar*)s->bytes,
                                                        (const uchar*)prefix,
                                                        n));
    }
#endif
    return n <= len && (n == 0 || equal_nocase(s->bytes, prefix, n)); //-V560
}

MYSTR_HOT_HELPER uint32_t ends_with_nocase_body(const MyStr* s,
                                                const char* suffix) {

    const size_t n = strlen(suffix);
    const uint32_t len = s->head.len;
#if defined(_MSC_VER)
    // equal_nocase_msvc: unrolled for a constant n, the suffix folded at
    // compile time. A word from each side measured 0.46x against
    // std::equal here, and a backward index loop 0.60x (not unrolled: the
    // suffix reloaded and folded on every pass).
    return n == 0 ||
           (n <= len && equal_nocase_msvc((const uchar*)s->bytes + len - n,
                                          (const uchar*)suffix,
                                          n));
#else
    return n <= len && (n == 0 || equal_nocase(s->bytes + len - n, suffix, n));
#endif
}

// MSVC does not inline a function whose address is taken for
// mystr_hot_functions, and that table is what made these two lose to
// std::equal (2.6 ns against 1.4). So on MSVC they are ordinary small
// functions over an always-inlined body, which /LTCG can inline; they are
// then left out of the table. gcc and clang inline the public function
// itself, as every other hot function does.
#if defined(_MSC_VER) && !defined(__clang__)
uint32_t mystr_starts_with_nocase(const MyStr* s, const char* prefix) {

    return starts_with_nocase_body(s, prefix);
}

uint32_t mystr_ends_with_nocase(const MyStr* s, const char* suffix) {

    return ends_with_nocase_body(s, suffix);
}
#else
MYSTR_HOT uint32_t mystr_starts_with_nocase(const MyStr* s,
                                            const char* prefix) {

    return starts_with_nocase_body(s, prefix);
}

MYSTR_HOT uint32_t mystr_ends_with_nocase(const MyStr* s, const char* suffix) {

    return ends_with_nocase_body(s, suffix);
}
#endif

// Candidates are the bytes equal to the needle's first byte in either case,
// eight at a time; each is checked with equal_nocase.
static MYSTR_HOT uint32_t pos_find_nocase(const MyStr* s, const char* needle) {

    const size_t n = strlen(needle);
    const uint32_t len = s->head.len;
    if (n == 0) {
        return 0;
    }
    if (n > len) {
        return MYSTR_NPOS;
    }
    const char* p = s->bytes;
    const uchar lo = fold_ascii((uchar)needle[0]);
    const uchar up = (uchar)(lo - 'a') < 26u ? (uchar)(lo - ('a' - 'A')) : lo;
    const uint32_t last = len - (uint32_t)n; // the last start
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    // A candidate start has the needle's first byte there and its last byte
    // n - 1 on, either case: two tests, so a needle whose first byte fills
    // the text (as "xxy" in "xxxx") still finds few candidates.
    const uchar zlo = fold_ascii((uchar)needle[n - 1]);
    const uchar zup = (uchar)(zlo - 'a') < 26u ? (uchar)(zlo - ('a' - 'A'))
                                               : zlo;
    const uint64_t lo8 = BYTES_01 * lo;
    const uint64_t up8 = BYTES_01 * up;
    const uint64_t zlo8 = BYTES_01 * zlo;
    const uint64_t zup8 = BYTES_01 * zup;
    for (; i + 7 <= last; i += 8) { // all eight starts are starts
        const char* z = p + i + n - 1;
        uint64_t m = (byte_matches(p + i, lo8) | byte_matches(p + i, up8)) &
                     (byte_matches(z, zlo8) | byte_matches(z, zup8));
        while (m != 0) {
            const uint32_t at = i + (low_bit(m) >> 3);
            if (equal_nocase(p + at + 1, needle + 1, n - 1)) {
                return at;
            }
            m &= m - 1;
        }
    }
#endif
    // The second byte folded once: most candidates fail there, and a needle
    // of one or two bytes is then answered without calling equal_nocase.
    const uchar second = n >= 2 ? fold_ascii((uchar)needle[1]) : 0;
    for (; i <= last; ++i) {
        const uchar c = (uchar)p[i];
        if ((c == lo || c == up) &&
            (n == 1 ||
             (fold_ascii((uchar)p[i + 1]) == second &&
              (n == 2 || equal_nocase(p + i + 2, needle + 2, n - 2))))) {
            return i;
        }
    }
    return MYSTR_NPOS;
}

MYSTR_HOT MyPos mystr_find_nocase(const MyStr* s, const char* needle) {

    return mystr_pos(pos_find_nocase(s, needle));
}

// --- Splitting into strings --------------------------------------------------

// One piece written as a string at `d` (room enough, 4-aligned): header,
// bytes, NUL. Returns where the next string goes, rounded up to 4 as alloc
// rounds every string.
MYSTR_HOT_HELPER uchar* piece_at(uchar* d, uint32_t id, const char* src,
                                 uint32_t n) {

    MyStr* m = (MyStr*)(void*)d;
    m->head.len = n;
    m->hash = 0;
    m->arena = id;
    copy_run(m->bytes, src, n);
    m->bytes[n] = '\0';
    return d + ((sizeof(MyStr) + n + 4u) & ~(size_t)3);
}

#ifdef MYSTR_SWAR
// split_strs for a one-byte separator, nearly every call: the pieces' strings
// are written back to back into one push of the most they can need (16 bytes
// a piece beyond their bytes), every separator in a word found by one
// compare as split_into finds them, and the room not used given back.
// Returns NULL, changing nothing, if that room is not already committed
// (the caller then makes the pieces one at a time).
MYSTR_GCC_HOT_HELPER MyStr** split_strs_one(MyArena* arena, const char* p,
                                            uint32_t len, uchar c,
                                            uint32_t pieces) {

    const uint64_t room = (uint64_t)pieces * (sizeof(MyStr*) + 16u) + len + 16u;
    if (room >= (uint64_t)(arena->committed_bytes - arena->used_bytes)) {
        return NULL;
    }
    MyStr** out = (MyStr**)push(arena,
                                (size_t)pieces * sizeof(MyStr*),
                                (uint32_t)MYMEM_ALIGNOF(MyStr*));
    uchar* d = (uchar*)push(
        arena, (size_t)pieces * 16u + len, (uint32_t)MYMEM_ALIGNOF(MyStr));
    const uint32_t id = arena->id;
    uint32_t k = 0;
    uint32_t pos = 0;
    uint32_t i = 0;
    const uint64_t c8 = BYTES_01 * c;
    for (; len - i >= 8; i += 8) { //-V658
        uint64_t m = byte_matches(p + i, c8);
        while (m != 0) {
            const uint32_t at = i + (low_bit(m) >> 3);
            out[k++] = (MyStr*)(void*)d;
            d = piece_at(d, id, p + pos, at - pos);
            pos = at + 1;
            m &= m - 1;
        }
    }
    for (; i < len; ++i) {
        if ((uchar)p[i] == c) {
            out[k++] = (MyStr*)(void*)d;
            d = piece_at(d, id, p + pos, i - pos);
            pos = i + 1;
        }
    }
    out[k] = (MyStr*)(void*)d; // the last piece, after the last separator
    d = piece_at(d, id, p + pos, len - pos);
    mymem_arena_discard_to(arena, (uint32_t)(d - arena->data));
    return out;
}
#endif

MYSTR_GCC_HOT MyStr** mystr_split_strs(MyArena* arena, const MyStr* s,
                                       const char* sep, uint32_t* count,
                                       uint32_t flags) {

    const size_t n = strlen(sep);
    if (n == 0) {
        (void)empty_separator();
        return NULL;
    }
    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    const uint32_t pieces = (n == 1 ? count_byte(p, len, sep[0])
                                    : mystr_count(s, sep)) +
                            1;
#ifdef MYSTR_SWAR
    if (n == 1 && (flags & MYSTR_SPLIT_INTERN) == 0) {
        MyStr** fast = split_strs_one(arena, p, len, (uchar)sep[0], pieces);
        if (fast != NULL) {
            *count = pieces;
            return fast;
        }
    }
#endif
    MyStr** out = (MyStr**)mymem_arena_push(
        arena,
        sizeof(MyStr*),
        mymem_count(pieces),
        mymem_align((uint32_t)MYMEM_ALIGNOF(MyStr*)));
    if (out == NULL) {
        return NULL;
    }
    uint32_t pos = 0;
    for (uint32_t k = 0; k < pieces; ++k) {
        uint32_t at = k + 1 < pieces ? find_in(p, len, pos, sep, n) : len;
        if (at == MYSTR_NPOS) {
            at = len;
        }
        out[k] = (flags & MYSTR_SPLIT_INTERN) != 0
                     ? intern_in(arena, p + pos, at - pos)
                     : new_exact(arena, p + pos, at - pos);
        if (out[k] == NULL) {
            return NULL;
        }
        pos = at + (uint32_t)n;
    }
    *count = pieces;
    return out;
}

// --- UTF-8 -------------------------------------------------------------------

// The code point of the sequence at `p` (`avail` bytes there), into `*cp`;
// returns its length, or 0 if it is not well formed: an overlong form, a
// surrogate, past U+10FFFF, or cut short (the Unicode table 3-7 rules).
static inline uint32_t utf8_decode(const uchar* p, uint32_t avail,
                                   uint32_t* cp) {

    const uchar c = p[0];
    if (c < 0x80) {
        *cp = c;
        return 1;
    }
    if (c < 0xC2 || c > 0xF4) {
        return 0; // a continuation byte, an overlong lead, or past U+10FFFF
    }
    if (c < 0xE0) {
        if (avail < 2 || (p[1] & 0xC0) != 0x80) {
            return 0;
        }
        *cp = ((uint32_t)(c & 0x1F) << 6) | (p[1] & 0x3Fu);
        return 2;
    }
    if (c < 0xF0) {
        // E0 needs A0-BF (no overlongs), ED needs 80-9F (no surrogates).
        const uchar lo = c == 0xE0 ? 0xA0 : 0x80;
        const uchar hi = c == 0xED ? 0x9F : 0xBF;
        if (avail < 3 || p[1] < lo || p[1] > hi || (p[2] & 0xC0) != 0x80) {
            return 0;
        }
        *cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) |
              (p[2] & 0x3Fu);
        return 3;
    }
    // F0 needs 90-BF (no overlongs), F4 needs 80-8F (to U+10FFFF).
    const uchar lo = c == 0xF0 ? 0x90 : 0x80;
    const uchar hi = c == 0xF4 ? 0x8F : 0xBF;
    if (avail < 4 || p[1] < lo || p[1] > hi || (p[2] & 0xC0) != 0x80 ||
        (p[3] & 0xC0) != 0x80) {
        return 0;
    }
    *cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
          ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3Fu);
    return 4;
}

// ASCII runs 32 bytes a step (four words or'd, one test of their high
// bits), and each other sequence decoded and checked.
uint32_t mystr_utf8_valid(const MyStr* s) {

    const uchar* p = (const uchar*)s->bytes;
    const uint32_t len = s->head.len;
    uint32_t i = 0;
    while (i < len) {
#ifdef MYSTR_SWAR
        while (len - i >= 32 &&
               ((mystr_read64(p + i) | mystr_read64(p + i + 8) |
                 mystr_read64(p + i + 16) | mystr_read64(p + i + 24)) &
                BYTES_80) == 0) {
            i += 32;
        }
        while (len - i >= 8 && (mystr_read64(p + i) & BYTES_80) == 0) {
            i += 8;
        }
        if (i == len) {
            break;
        }
#endif
        if (p[i] < 0x80) {
            ++i;
            continue;
        }
        uint32_t cp = 0;
        const uint32_t n = utf8_decode(p + i, len - i, &cp);
        if (n == 0) {
            return 0;
        }
        i += n;
    }
    return 1;
}

// Code points are the bytes that are not continuations (10xxxxxx). A plain
// count, which compilers vectorise.
uint32_t mystr_utf8_len(const MyStr* s) {

    const uchar* p = (const uchar*)s->bytes;
    const uint32_t len = s->head.len;
    uint32_t n = 0;
    for (uint32_t i = 0; i < len; ++i) {
        n += (p[i] & 0xC0u) != 0x80u;
    }
    return n;
}

uint32_t mystr_utf8_next(const MyStr* s, uint32_t* pos, uint32_t* cp) {

    const uint32_t len = s->head.len;
    const uint32_t i = *pos;
    if (i >= len) {
        return 0;
    }
    const uchar* p = (const uchar*)s->bytes + i;
    if (*p < 0x80) { // ASCII: no decode
        *cp = *p;
        *pos = i + 1;
        return 1;
    }
    const uint32_t n = utf8_decode(p, len - i, cp);
    if (n == 0) {
        *cp = 0xFFFD; // the replacement character, one byte at a time
        *pos = i + 1;
        return 1;
    }
    *pos = i + n;
    return 1;
}

// --- Hex ---------------------------------------------------------------------

#ifdef MYSTR_SWAR
// The eight hex digits of the four bytes in `x` (lowest byte first), as
// eight ASCII bytes: each byte's nibbles spread into a 16-bit lane, high
// nibble first, then 0-9 to '0'-'9' and 10-15 to 'a'-'f' with no table.
static inline uint64_t hex8(uint32_t x) {

    uint64_t t = x;
    t = (t | (t << 16)) & 0x0000FFFF0000FFFFull;
    t = (t | (t << 8)) & 0x00FF00FF00FF00FFull;
    const uint64_t nib = ((t >> 4) & 0x000F000F000F000Full) |
                         ((t & 0x000F000F000F000Full) << 8);
    // A nibble of 10 or more has bit 7 set after adding 0x76.
    const uint64_t letter = ((nib + BYTES_01 * 0x76u) & BYTES_80) >> 7;
    return nib + BYTES_01 * (uchar)'0' + letter * ('a' - '0' - 10);
}
#endif

MYSTR_HOT_HELPER MyStr* mystr_to_hex_raw(MyArena* arena, const MyStr* s) {

    const uint32_t len = s->head.len;
    MyStr* out = alloc(arena, (size_t)len * 2);
    if (out == NULL) {
        return NULL;
    }
    const uchar* p = (const uchar*)s->bytes;
    char* d = out->bytes;
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    for (; len - i >= 4; i += 4) {
        const uint64_t w = hex8((uint32_t)mystr_read32(p + i));
        memcpy(d + (size_t)i * 2, &w, 8);
    }
#endif
    const char digits[] = "0123456789abcdef";
    for (; i < len; ++i) {
        d[(size_t)i * 2] = digits[p[i] >> 4];
        d[(size_t)i * 2 + 1] = digits[p[i] & 15u];
    }
    return finish(arena, out, len * 2);
}

MyStr* mystr_to_hex(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_to_hex_raw(arena, s));
}

static MYMEM_COLD MyStr* bad_hex(void) {

    (void)mymem_fail("cannot read hex: an odd length or a byte that is not "
                     "a hex digit");
    return NULL;
}

// One hex digit's value, or 16 if `c` is not one.
static inline uint32_t hex_value(uchar c) {

    if ((uint32_t)(c - '0') < 10u) {
        return (uint32_t)(c - '0');
    }
    const uint32_t l = (uint32_t)(c | 0x20u) - 'a';
    return l < 6u ? l + 10u : 16u;
}

MYSTR_HOT_HELPER MyStr* mystr_from_hex_raw(MyArena* arena, const MyStr* s) {

    const uint32_t len = s->head.len;
    if ((len & 1u) != 0) {
        return bad_hex();
    }
    MyStr* out = alloc(arena, len / 2);
    if (out == NULL) {
        return NULL;
    }
    const uchar* p = (const uchar*)s->bytes;
    uchar* d = (uchar*)out->bytes;
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    // Eight digits a step: each byte checked as 0-9 or a-f/A-F (as
    // space_bytes tests ranges), turned into its value, and the pairs packed.
    for (; len - i >= 8; i += 8) { //-V658
        const uint64_t x = mystr_read64(p + i);
        const uint64_t l = x | BYTES_01 * 0x20u;
        const uint64_t ge0 = x + BYTES_01 * (128u - '0');
        const uint64_t gt9 = x + BYTES_01 * (128u - '9' - 1u);
        const uint64_t gea = l + BYTES_01 * (128u - 'a');
        const uint64_t gtf = l + BYTES_01 * (128u - 'f' - 1u);
        const uint64_t digit = ge0 & ~gt9;
        const uint64_t letter = gea & ~gtf;
        if ((((digit | letter) & ~x) & BYTES_80) != BYTES_80) {
            mymem_arena_discard_to(arena,
                                   (uint32_t)((const uchar*)out - arena->data));
            return bad_hex();
        }
        const uint64_t v = (x & BYTES_01 * 0x0Fu) +
                           ((letter & BYTES_80) >> 7) * 9u;
        uint64_t t = ((v << 4) | (v >> 8)) & 0x00FF00FF00FF00FFull;
        t = (t | (t >> 8)) & 0x0000FFFF0000FFFFull;
        t = (t | (t >> 16)) & 0xFFFFFFFFull;
        const uint32_t four = (uint32_t)t;
        memcpy(d + i / 2, &four, 4);
    }
#endif
    for (; i < len; i += 2) {
        const uint32_t hi = hex_value(p[i]);
        const uint32_t lo = hex_value(p[i + 1]);
        if ((hi | lo) > 15u) {
            mymem_arena_discard_to(arena,
                                   (uint32_t)((const uchar*)out - arena->data));
            return bad_hex();
        }
        d[i / 2] = (uchar)((hi << 4) | lo);
    }
    return finish(arena, out, len / 2);
}

MyStr* mystr_from_hex(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_from_hex_raw(arena, s));
}

// --- JSON string escapes -----------------------------------------------------

// The bytes a JSON string must escape: '"', '\\' and below 0x20.
static inline uint32_t json_special(uchar c) {

    return c < 0x20u || c == '"' || c == '\\';
}

#ifdef MYSTR_SWAR
// The high bit of each of the eight bytes at `p` that JSON escapes.
static inline uint64_t json_specials(const char* p) {

    const uint64_t x = mystr_read64((const uchar*)p);
    const uint64_t below20 = ~((x & BYTES_7F) + BYTES_01 * (128u - 0x20u)) & ~x;
    return (below20 & BYTES_80) | zero_bytes(x ^ (BYTES_01 * (uchar)'"')) |
           zero_bytes(x ^ (BYTES_01 * (uchar)'\\'));
}
#endif

// The index of the first byte of `p` at or after `i` that JSON escapes, or
// `len`.
static inline uint32_t next_json_special(const char* p, uint32_t len,
                                         uint32_t i) {

#ifdef MYSTR_SWAR
    for (; len - i >= 8; i += 8) { //-V658
        const uint64_t m = json_specials(p + i);
        if (m != 0) {
            return i + (low_bit(m) >> 3);
        }
    }
#endif
    while (i < len && !json_special((uchar)p[i])) {
        ++i;
    }
    return i;
}

// The escape of one special byte into `d` (room for 6); returns its length.
static inline uint32_t json_escape_byte(char* d, uchar c) {

    const char digits[] = "0123456789abcdef";
    char e = 0;
    switch (c) {
    case '"':
        e = '"';
        break;
    case '\\':
        e = '\\';
        break;
    case '\b':
        e = 'b';
        break;
    case '\f':
        e = 'f';
        break;
    case '\n':
        e = 'n';
        break;
    case '\r':
        e = 'r';
        break;
    case '\t':
        e = 't';
        break;
    default:
        memcpy(d, "\\u00", 4);
        d[4] = digits[c >> 4];
        d[5] = digits[c & 15u];
        return 6;
    }
    d[0] = '\\';
    d[1] = e;
    return 2;
}

// The text between the quotes of a JSON string: a copy when nothing needs
// escaping (found eight bytes a step); else the exact length counted from
// the first special byte on, then one pass that copies the runs between.
MYSTR_HOT_HELPER MyStr* mystr_escape_json_raw(MyArena* arena, const MyStr* s) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    const uint32_t first = next_json_special(p, len, 0);
    if (first == len) {
        return new_exact(arena, p, len);
    }
    uint64_t out_len = len;
    for (uint32_t i = first; i < len; i = next_json_special(p, len, i + 1)) {
        const uchar c = (uchar)p[i];
        out_len += c == '"' || c == '\\' || c == '\b' || c == '\f' ||
                           c == '\n' || c == '\r' || c == '\t'
                       ? 1u
                       : 5u;
    }
    if (out_len > MYSTR_MAX_LEN) {
        return too_long((size_t)out_len);
    }
    MyStr* out = alloc(arena, (size_t)out_len);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    uint32_t pos = 0;
    for (uint32_t i = first; i < len; i = next_json_special(p, len, i + 1)) {
        copy_run(d, p + pos, i - pos);
        d += i - pos;
        d += json_escape_byte(d, (uchar)p[i]);
        pos = i + 1;
    }
    copy_run(d, p + pos, len - pos);
    return finish(arena, out, (uint32_t)out_len);
}

MyStr* mystr_escape_json(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_escape_json_raw(arena, s));
}

static MYMEM_COLD MyStr* bad_json(MyArena* arena, MyStr* out) {

    mymem_arena_discard_to(arena, (uint32_t)((const uchar*)out - arena->data));
    (void)mymem_fail("cannot unescape JSON: a bad escape sequence");
    return NULL;
}

// Four hex digits at `p` as a number, or 0x10000 if they are not.
static inline uint32_t hex4(const char* p) {

    const uint32_t v = (hex_value((uchar)p[0]) << 12) |
                       (hex_value((uchar)p[1]) << 8) |
                       (hex_value((uchar)p[2]) << 4) | hex_value((uchar)p[3]);
    const uint32_t bad = hex_value((uchar)p[0]) | hex_value((uchar)p[1]) |
                         hex_value((uchar)p[2]) | hex_value((uchar)p[3]);
    return bad > 15u ? 0x10000u : v;
}

// `cp` as UTF-8 into `d`; returns its length.
static inline uint32_t utf8_encode(char* d, uint32_t cp) {

    if (cp < 0x80) {
        d[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        d[0] = (char)(0xC0 | (cp >> 6));
        d[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        d[0] = (char)(0xE0 | (cp >> 12));
        d[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        d[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    d[0] = (char)(0xF0 | (cp >> 18));
    d[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    d[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    d[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

// The result is never longer than `s` (every escape is at least as long as
// what it stands for), so it is made at that length and the room not used
// given back. The runs between backslashes are found and copied whole.
MYSTR_HOT_HELPER MyStr* mystr_unescape_json_raw(MyArena* arena,
                                                const MyStr* s) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    uint32_t at = find_byte(p, len, 0, '\\');
    if (at == MYSTR_NPOS) {
        return new_exact(arena, p, len);
    }
    MyStr* out = alloc(arena, len);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    uint32_t pos = 0;
    while (at != MYSTR_NPOS) {
        copy_run(d, p + pos, at - pos);
        d += at - pos;
        if (len - at < 2) {
            return bad_json(arena, out);
        }
        const char e = p[at + 1];
        pos = at + 2;
        switch (e) {
        case '"':
            *d++ = '"';
            break;
        case '\\':
            *d++ = '\\';
            break;
        case '/':
            *d++ = '/';
            break;
        case 'b':
            *d++ = '\b';
            break;
        case 'f':
            *d++ = '\f';
            break;
        case 'n':
            *d++ = '\n';
            break;
        case 'r':
            *d++ = '\r';
            break;
        case 't':
            *d++ = '\t';
            break;
        case 'u': {
            if (len - at < 6) {
                return bad_json(arena, out);
            }
            uint32_t cp = hex4(p + at + 2);
            pos = at + 6;
            if (cp > 0xFFFF || (cp >= 0xDC00 && cp <= 0xDFFF)) {
                return bad_json(arena, out); // not hex, or a lone low half
            }
            if (cp >= 0xD800 && cp <= 0xDBFF) {
                // A high surrogate: its low half must follow as \uDC00-DFFF.
                if (len - pos < 6 || p[pos] != '\\' || p[pos + 1] != 'u') {
                    return bad_json(arena, out);
                }
                const uint32_t low = hex4(p + pos + 2);
                if (low < 0xDC00 || low > 0xDFFF) {
                    return bad_json(arena, out);
                }
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                pos += 6;
            }
            d += utf8_encode(d, cp);
            break;
        }
        default:
            return bad_json(arena, out);
        }
        at = find_byte(p, len, pos, '\\');
    }
    copy_run(d, p + pos, len - pos);
    d += len - pos;
    return finish_shorter(arena, out, (uint32_t)(d - out->bytes));
}

MyStr* mystr_unescape_json(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_unescape_json_raw(arena, s));
}

// --- Padding and repeating ---------------------------------------------------

static MyStr* pad(MyArena* arena, const MyStr* s, uint32_t width, char fill,
                  int left) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    if (len >= width) {
        return new_exact(arena, p, len);
    }
    MyStr* out = alloc(arena, width);
    if (out == NULL) {
        return NULL;
    }
    const uint32_t gap = width - len;
    char* d = out->bytes;
    memset(left ? d : d + len, (uchar)fill, gap);
    copy_run(left ? d + gap : d, p, len);
    return finish(arena, out, width);
}

MYSTR_HOT_HELPER MyStr* mystr_pad_left_raw(MyArena* arena, const MyStr* s,
                                           uint32_t width, char fill) {

    return pad(arena, s, width, fill, 1);
}

MyStr* mystr_pad_left(MyArena* arena, const MyStr* s, uint32_t width,
                      char fill) {

    return or_failed(mystr_pad_left_raw(arena, s, width, fill));
}

MYSTR_HOT_HELPER MyStr* mystr_pad_right_raw(MyArena* arena, const MyStr* s,
                                            uint32_t width, char fill) {

    return pad(arena, s, width, fill, 0);
}

MyStr* mystr_pad_right(MyArena* arena, const MyStr* s, uint32_t width,
                       char fill) {

    return or_failed(mystr_pad_right_raw(arena, s, width, fill));
}

// One copy of `s`, then the bytes made so far copied after themselves, so
// the copies double: log2(times) memcpy calls, not `times`.
MYSTR_HOT_HELPER MyStr* mystr_repeat_raw(MyArena* arena, const MyStr* s,
                                         uint32_t times) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    const uint64_t total = (uint64_t)len * times;
    if (total > MYSTR_MAX_LEN) {
        return too_long((size_t)total);
    }
    MyStr* out = alloc(arena, (size_t)total);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    if (total != 0) {
        if (len == 1) {
            memset(d, (uchar)p[0], (size_t)total);
        } else {
            copy_run(d, p, len);
            uint64_t done = len;
            while (done < total) {
                const uint64_t n = done < total - done ? done : total - done;
                memcpy(d + done, d, (size_t)n);
                done += n;
            }
        }
    }
    return finish(arena, out, (uint32_t)total);
}

MyStr* mystr_repeat(MyArena* arena, const MyStr* s, uint32_t times) {

    return or_failed(mystr_repeat_raw(arena, s, times));
}

// --- Natural order -----------------------------------------------------------

MYSTR_HOT_HELPER uint32_t is_digit(uchar c) {

    return (uint32_t)(c - '0') < 10u;
}

// Natural order from `i` in `a` and `j` in `b`: runs of digits compare as
// numbers (fewer significant digits first, then digit by digit), the rest
// byte by byte. Equal numbers with more leading zeros sort after, but only
// if nothing else differs.
static MYSTR_NOINLINE int natural_from(const uchar* a, uint32_t an,
                                       const uchar* b, uint32_t bn, uint32_t i,
                                       uint32_t j) {

    int zeros = 0; // the first difference in leading zeros, as a tie-break
    while (i < an && j < bn) {
        if (is_digit(a[i]) && is_digit(b[j])) {
            uint32_t ia = i;
            uint32_t jb = j;
            while (ia < an && a[ia] == '0') {
                ++ia;
            }
            while (jb < bn && b[jb] == '0') {
                ++jb;
            }
            if (zeros == 0 && ia - i != jb - j) {
                zeros = ia - i < jb - j ? -1 : 1;
            }
            // Both runs in one pass: the first differing digit decides,
            // unless one run is longer, which decides first.
            int first = 0;
            for (;;) {
                const uint32_t da = ia < an && is_digit(a[ia]);
                const uint32_t db = jb < bn && is_digit(b[jb]);
                if (da != db) {
                    return da ? 1 : -1;
                }
                if (!da) {
                    break;
                }
                if (first == 0 && a[ia] != b[jb]) {
                    first = a[ia] < b[jb] ? -1 : 1;
                }
                ++ia;
                ++jb;
            }
            if (first != 0) {
                return first;
            }
            i = ia;
            j = jb;
            continue;
        }
        if (a[i] != b[j]) {
            return a[i] < b[j] ? -1 : 1;
        }
        ++i;
        ++j;
    }
    if (i < an || j < bn) {
        return i < an ? 1 : -1; // a prefix sorts first
    }
    return zeros;
}

#if defined(MYSTR_SWAR) && !defined(MYMEM_ASAN)
static inline uint64_t bswap64(uint64_t x) {

#if defined(_MSC_VER) && !defined(__clang__)
    return _byteswap_uint64(x);
#else
    return __builtin_bswap64(x);
#endif
}

// The high bit of each byte of `x` that is an ASCII digit.
static inline uint64_t digit_bytes(uint64_t x) {

    const uint64_t x7 = x & BYTES_7F;
    const uint64_t ge0 = x7 + BYTES_01 * (128u - '0');
    const uint64_t gt9 = x7 + BYTES_01 * (128u - '9' - 1u);
    return ge0 & ~gt9 & ~x & BYTES_80;
}

// The numbers starting at `a` and `b` (each a digit, 8 bytes readable),
// compared: -1 or 1, or 2 if a word does not decide (a leading zero, a run
// of 8 digits or more, or equal values, where what follows matters). A
// leading zero is left to natural_from: skipping its arithmetic here keeps
// GCC from spilling registers when this is inlined into a loop.
static inline int natural_word(const uchar* a, const uchar* b) {

    if (*a == '0' || *b == '0') {
        return 2;
    }
    const uint64_t xa = mystr_read64(a);
    const uint64_t xb = mystr_read64(b);
    const uint64_t end_a = ~digit_bytes(xa) & BYTES_80; // past each run
    const uint64_t end_b = ~digit_bytes(xb) & BYTES_80;
    if (end_a == 0 || end_b == 0) {
        return 2;
    }
    const uint32_t run_a = low_bit(end_a) >> 3; // 1 to 7: a[0] is a digit
    const uint32_t run_b = low_bit(end_b) >> 3;
    if (run_a != run_b) {
        return run_a < run_b ? -1 : 1;
    }
    // The digits, first digit lowest, masked to their length: byte-swapped,
    // the first digit is the most significant.
    const uint64_t keep = ~0ull >> (64u - 8u * run_a);
    const uint64_t va = bswap64(xa & keep);
    const uint64_t vb = bswap64(xb & keep);
    if (va != vb) {
        return va < vb ? -1 : 1;
    }
    return 2;
}
#endif

// The common prefix is skipped eight bytes a step, back to the start of
// the digit run it ends in (a number is compared whole); only from there is
// the text read run by run.
MYSTR_HOT int mystr_cmp_natural(const MyStr* a, const MyStr* b) {

    const uchar* ap = (const uchar*)a->bytes;
    const uchar* bp = (const uchar*)b->bytes;
    const uint32_t an = a->head.len;
    const uint32_t bn = b->head.len;
    const uint32_t n = an < bn ? an : bn;
    uint32_t k = 0;
#ifdef MYSTR_SWAR
    for (; n - k >= 8; k += 8) {
        const uint64_t x = mystr_read64(ap + k) ^ mystr_read64(bp + k);
        if (x != 0) {
            k += low_bit(x) >> 3;
            break;
        }
    }
#endif
    while (k < n && ap[k] == bp[k]) {
        ++k;
    }
    if (k == n) {
        // One is a prefix of the other (or they are equal): a longer digit
        // run, or any longer text, sorts after.
        if (an == bn) {
            return 0;
        }
        if (k == 0 || !is_digit(ap[k - 1])) {
            return an < bn ? -1 : 1;
        }
    } else if (!is_digit(ap[k]) && !is_digit(bp[k]) &&
               (k == 0 || !is_digit(ap[k - 1]))) {
        // The first difference is not in a number: it decides.
        return ap[k] < bp[k] ? -1 : 1;
    }
    while (k > 0 && is_digit(ap[k - 1])) {
        --k;
    }
#if defined(MYSTR_SWAR) && !defined(MYMEM_ASAN)
    // Both at a number of at most seven digits (most are): compared from
    // one word each, with no branch on where the digits differ. A string's
    // NUL ends its run, and a word is read only when it cannot cross into
    // the next page (as mystr_eq_cstr reads).
    if (is_digit(ap[k]) && is_digit(bp[k]) &&
        ((uintptr_t)(ap + k) & 4095u) <= 4088u &&
        ((uintptr_t)(bp + k) & 4095u) <= 4088u) {
        const int c = natural_word(ap + k, bp + k);
        if (c != 2) {
            return c;
        }
    }
#endif
    return natural_from(ap, an, bp, bn, k, k);
}

// --- Base64 ------------------------------------------------------------------

#ifdef MYSTR_SWAR
// Eight 6-bit values (one a byte, below 64) as their base64 characters,
// with no table: 'A' + v, then a further offset for each range v has
// passed (26: 'a', 52: '0', 62: '+', 63: '/'), the ranges found as
// space_bytes finds them.
static inline uint64_t base64_chars(uint64_t v) {

    const uint64_t ge26 = ((v + BYTES_01 * (128u - 26u)) & BYTES_80) >> 7;
    const uint64_t ge52 = ((v + BYTES_01 * (128u - 52u)) & BYTES_80) >> 7;
    const uint64_t ge62 = ((v + BYTES_01 * (128u - 62u)) & BYTES_80) >> 7;
    const uint64_t ge63 = ((v + BYTES_01 * (128u - 63u)) & BYTES_80) >> 7;
    // Each byte's offset (mod 256): 65 below 26, 71 to 51, -4 to 61, -19
    // for 62, -16 for 63, chosen by xor so no byte carries into the next.
    const uint64_t off = BYTES_01 * 65u ^ ge26 * (65u ^ 71u) ^
                         ge52 * (71u ^ 252u) ^ ge62 * (252u ^ 237u) ^
                         ge63 * (237u ^ 240u);
    // v + off per byte, mod 256: the low seven bits added, the top bit by
    // xor, so no carry crosses a byte.
    return ((v & BYTES_7F) + (off & BYTES_7F)) ^ ((v ^ off) & BYTES_80);
}

// The four 6-bit values of the three bytes at `p`, one a byte, first lowest.
static inline uint64_t base64_split(const uchar* p) {

    const uint32_t n = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
    return (uint64_t)(n >> 18) | ((uint64_t)((n >> 12) & 63u) << 8) |
           ((uint64_t)((n >> 6) & 63u) << 16) | ((uint64_t)(n & 63u) << 24);
}
#endif

MYSTR_HOT_HELPER MyStr* mystr_to_base64_raw(MyArena* arena, const MyStr* s) {

    const uint32_t len = s->head.len;
    const uint64_t out_len = ((uint64_t)len + 2) / 3 * 4;
    if (out_len > MYSTR_MAX_LEN) {
        return too_long((size_t)out_len);
    }
    MyStr* out = alloc(arena, (size_t)out_len);
    if (out == NULL) {
        return NULL;
    }
    const uchar* p = (const uchar*)s->bytes;
    char* d = out->bytes;
    const char chars[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    // Six bytes to eight characters a step.
    for (; len - i >= 6; i += 6) {
        const uint64_t v = base64_split(p + i) |
                           (base64_split(p + i + 3) << 32);
        const uint64_t w = base64_chars(v);
        memcpy(d, &w, 8);
        d += 8;
    }
#endif
    for (; len - i >= 3; i += 3) {
        const uint32_t n = ((uint32_t)p[i] << 16) | ((uint32_t)p[i + 1] << 8) |
                           p[i + 2];
        d[0] = chars[n >> 18];
        d[1] = chars[(n >> 12) & 63u];
        d[2] = chars[(n >> 6) & 63u];
        d[3] = chars[n & 63u];
        d += 4;
    }
    if (len - i == 1) {
        d[0] = chars[p[i] >> 2];
        d[1] = chars[(p[i] & 3u) << 4];
        d[2] = '=';
        d[3] = '=';
    } else if (len - i == 2) {
        const uint32_t n = ((uint32_t)p[i] << 8) | p[i + 1];
        d[0] = chars[n >> 10];
        d[1] = chars[(n >> 4) & 63u];
        d[2] = chars[(n << 2) & 63u];
        d[3] = '=';
    }
    return finish(arena, out, (uint32_t)out_len);
}

MyStr* mystr_to_base64(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_to_base64_raw(arena, s));
}

// One base64 character's value, or 64 if it is not one.
static inline uint32_t base64_value(uchar c) {

    if ((uint32_t)(c - 'A') < 26u) {
        return (uint32_t)(c - 'A');
    }
    if ((uint32_t)(c - 'a') < 26u) {
        return (uint32_t)(c - 'a') + 26u;
    }
    if ((uint32_t)(c - '0') < 10u) {
        return (uint32_t)(c - '0') + 52u;
    }
    return c == '+' ? 62u : c == '/' ? 63u : 64u;
}

static MYMEM_COLD MyStr* bad_base64(MyArena* arena, MyStr* out) {

    if (out != NULL) {
        mymem_arena_discard_to(arena,
                               (uint32_t)((const uchar*)out - arena->data));
    }
    (void)mymem_fail("cannot read base64: a length that is not a multiple "
                     "of 4, a byte outside the alphabet, or bad padding");
    return NULL;
}

// Padded base64 only (the length a multiple of 4, '=' only at the end, and
// the bits past the data zero), so each text has one reading.
MYSTR_HOT_HELPER MyStr* mystr_from_base64_raw(MyArena* arena, const MyStr* s) {

    const uint32_t len = s->head.len;
    if (len % 4 != 0) {
        return bad_base64(arena, NULL);
    }
    const uchar* p = (const uchar*)s->bytes;
    const uint32_t pad = len == 0 ? 0u
                                  : (uint32_t)((p[len - 1] == '=') +
                                               (p[len - 2] == '='));
    if (pad == 1 && p[len - 2] == '=') {
        return bad_base64(arena, NULL);
    }
    const uint32_t out_len = len / 4 * 3 - pad;
    MyStr* out = alloc(arena, out_len);
    if (out == NULL) {
        return NULL;
    }
    uchar* d = (uchar*)out->bytes;
    const uint32_t full = pad != 0 ? len - 4 : len; // groups with no '='
    uint32_t i = 0;
    for (; i < full; i += 4) {
        const uint32_t a = base64_value(p[i]);
        const uint32_t b = base64_value(p[i + 1]);
        const uint32_t c = base64_value(p[i + 2]);
        const uint32_t e = base64_value(p[i + 3]);
        if ((a | b | c | e) > 63u) {
            return bad_base64(arena, out);
        }
        const uint32_t n = (a << 18) | (b << 12) | (c << 6) | e;
        d[0] = (uchar)(n >> 16);
        d[1] = (uchar)(n >> 8);
        d[2] = (uchar)n;
        d += 3;
    }
    if (pad != 0) {
        const uint32_t a = base64_value(p[i]);
        const uint32_t b = base64_value(p[i + 1]);
        const uint32_t c = pad == 1 ? base64_value(p[i + 2]) : 0;
        if ((a | b | c) > 63u || (pad == 2 && (b & 15u) != 0) ||
            (pad == 1 && (c & 3u) != 0)) {
            return bad_base64(arena, out);
        }
        const uint32_t n = (a << 18) | (b << 12) | (c << 6);
        d[0] = (uchar)(n >> 16);
        if (pad == 1) {
            d[1] = (uchar)(n >> 8);
        }
    }
    return finish(arena, out, out_len);
}

MyStr* mystr_from_base64(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_from_base64_raw(arena, s));
}

// --- URL (percent) encoding --------------------------------------------------

// RFC 3986's unreserved bytes, kept as they are: A-Z a-z 0-9 - . _ ~
static inline uint32_t url_plain(uchar c) {

    return (uint32_t)((c | 0x20u) - 'a') < 26u || (uint32_t)(c - '0') < 10u ||
           c == '-' || c == '.' || c == '_' || c == '~';
}

#ifdef MYSTR_SWAR
// The high bit of each of the eight bytes at `p` that is not unreserved.
static inline uint64_t url_specials(const char* p) {

    const uint64_t x = mystr_read64((const uchar*)p);
    const uint64_t x7 = x & BYTES_7F;
    const uint64_t l = x7 | BYTES_01 * 0x20u;
    const uint64_t alpha = (l + BYTES_01 * (128u - 'a')) &
                           ~(l + BYTES_01 * (128u - 'z' - 1u));
    const uint64_t digit = (x7 + BYTES_01 * (128u - '0')) &
                           ~(x7 + BYTES_01 * (128u - '9' - 1u));
    const uint64_t mark = zero_bytes(x ^ (BYTES_01 * (uchar)'-')) |
                          zero_bytes(x ^ (BYTES_01 * (uchar)'.')) |
                          zero_bytes(x ^ (BYTES_01 * (uchar)'_')) |
                          zero_bytes(x ^ (BYTES_01 * (uchar)'~'));
    const uint64_t plain = ((alpha | digit) & ~x & BYTES_80) | mark;
    return ~plain & BYTES_80;
}
#endif

static inline uint32_t next_url_special(const char* p, uint32_t len,
                                        uint32_t i) {

#ifdef MYSTR_SWAR
    for (; len - i >= 8; i += 8) { //-V658
        const uint64_t m = url_specials(p + i);
        if (m != 0) {
            return i + (low_bit(m) >> 3);
        }
    }
#endif
    while (i < len && url_plain((uchar)p[i])) {
        ++i;
    }
    return i;
}

// Every byte but the unreserved ones as %XX (upper case hex): a copy when
// there are none (found eight bytes a step), else counted, then the runs
// between copied whole.
MYSTR_HOT_HELPER MyStr* mystr_url_encode_raw(MyArena* arena, const MyStr* s) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    const uint32_t first = next_url_special(p, len, 0);
    if (first == len) {
        return new_exact(arena, p, len);
    }
    uint64_t out_len = len;
    for (uint32_t i = first; i < len; i = next_url_special(p, len, i + 1)) {
        out_len += 2;
    }
    if (out_len > MYSTR_MAX_LEN) {
        return too_long((size_t)out_len);
    }
    MyStr* out = alloc(arena, (size_t)out_len);
    if (out == NULL) {
        return NULL;
    }
    const char digits[] = "0123456789ABCDEF";
    char* d = out->bytes;
    uint32_t pos = 0;
    for (uint32_t i = first; i < len; i = next_url_special(p, len, i + 1)) {
        copy_run(d, p + pos, i - pos);
        d += i - pos;
        d[0] = '%';
        d[1] = digits[(uchar)p[i] >> 4];
        d[2] = digits[(uchar)p[i] & 15u];
        d += 3;
        pos = i + 1;
    }
    copy_run(d, p + pos, len - pos);
    return finish(arena, out, (uint32_t)out_len);
}

MyStr* mystr_url_encode(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_url_encode_raw(arena, s));
}

// %XX to its byte; every other byte as it is ('+' too: form decoding's
// '+' for space is the caller's choice). NULL for a '%' without two hex
// digits after it.
MYSTR_HOT_HELPER MyStr* mystr_url_decode_raw(MyArena* arena, const MyStr* s) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    uint32_t at = find_byte(p, len, 0, '%');
    if (at == MYSTR_NPOS) {
        return new_exact(arena, p, len);
    }
    MyStr* out = alloc(arena, len);
    if (out == NULL) {
        return NULL;
    }
    char* d = out->bytes;
    uint32_t pos = 0;
    while (at != MYSTR_NPOS) {
        copy_run(d, p + pos, at - pos);
        d += at - pos;
        const uint32_t hi = len - at >= 3 ? hex_value((uchar)p[at + 1]) : 16u;
        const uint32_t lo = len - at >= 3 ? hex_value((uchar)p[at + 2]) : 16u;
        if ((hi | lo) > 15u) {
            mymem_arena_discard_to(arena,
                                   (uint32_t)((const uchar*)out - arena->data));
            (void)mymem_fail("cannot URL-decode: a '%%' without two hex "
                             "digits after it");
            return NULL;
        }
        *d++ = (char)((hi << 4) | lo);
        pos = at + 3;
        at = find_byte(p, len, pos, '%');
    }
    copy_run(d, p + pos, len - pos);
    d += len - pos;
    return finish_shorter(arena, out, (uint32_t)(d - out->bytes));
}

MyStr* mystr_url_decode(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_url_decode_raw(arena, s));
}

// --- Edit distance -----------------------------------------------------------

// Myers' bit-parallel edit distance (in Hyyro's form) for a pattern of at
// most 64 bytes: one column of the table is a word of vertical +1/-1
// deltas, and each byte of the text updates it in a dozen word operations,
// whatever the pattern's length. The pattern's bytes are found by a
// 256-bit set and their masks kept in a 256-word table, of which only the
// pattern's own entries are written (and read).
static uint32_t edit_bits(const uchar* pat, uint32_t m, const uchar* txt,
                          uint32_t n) {

    uint64_t peq[256];
    const MyStrByteSet in = byte_set_n((const char*)pat, m);
    for (uint32_t i = 0; i < m; ++i) {
        peq[pat[i]] = 0;
    }
    for (uint32_t i = 0; i < m; ++i) {
        peq[pat[i]] |= 1ull << i;
    }
    uint64_t pv = m == 64 ? ~0ull : (1ull << m) - 1;
    uint64_t mv = 0;
    const uint64_t last = 1ull << (m - 1);
    uint32_t score = m;
    for (uint32_t j = 0; j < n; ++j) {
        const uint64_t eq = in_byte_set(in, txt[j]) ? peq[txt[j]] : 0;
        const uint64_t xv = eq | mv;
        const uint64_t xh = (((eq & pv) + pv) ^ pv) | eq;
        uint64_t ph = mv | ~(xh | pv);
        uint64_t mh = pv & xh;
        score += (ph & last) != 0;
        score -= (mh & last) != 0;
        ph = (ph << 1) | 1u;
        mh <<= 1;
        pv = mh | ~(xv | ph);
        mv = ph & xv;
    }
    return score;
}

// The classic table, one row at a time, for two strings both past 64
// bytes: a row of `m + 1` counts pushed in the arena and given back.
static uint32_t edit_rows(MyArena* arena, const uchar* a, uint32_t m,
                          const uchar* b, uint32_t n) {

    const uint32_t mark = arena->used_bytes;
    uint32_t* row = (uint32_t*)mymem_arena_push(
        arena,
        sizeof(uint32_t),
        mymem_count((size_t)m + 1),
        mymem_align((uint32_t)sizeof(uint32_t)));
    if (row == NULL) {
        return MYSTR_NPOS;
    }
    for (uint32_t i = 0; i <= m; ++i) {
        row[i] = i;
    }
    for (uint32_t j = 1; j <= n; ++j) {
        uint32_t diag = row[0];
        row[0] = j;
        for (uint32_t i = 1; i <= m; ++i) {
            const uint32_t up = row[i];
            const uint32_t sub = diag + (a[i - 1] != b[j - 1]);
            const uint32_t ins = row[i - 1] + 1;
            const uint32_t del = up + 1;
            uint32_t best = sub < ins ? sub : ins;
            best = best < del ? best : del;
            row[i] = best;
            diag = up;
        }
    }
    const uint32_t d = row[m];
    mymem_arena_discard_to(arena, mark);
    return d;
}

// The common prefix and suffix cost nothing and are dropped first (eight
// bytes a step); then Myers' bits when the shorter rest fits a word.
uint32_t mystr_edit_distance(MyArena* arena, const MyStr* a, const MyStr* b) {

    const uchar* ap = (const uchar*)a->bytes;
    const uchar* bp = (const uchar*)b->bytes;
    uint32_t an = a->head.len;
    uint32_t bn = b->head.len;
    uint32_t k = 0;
    const uint32_t n = an < bn ? an : bn;
#ifdef MYSTR_SWAR
    for (; n - k >= 8; k += 8) {
        const uint64_t x = mystr_read64(ap + k) ^ mystr_read64(bp + k);
        if (x != 0) {
            k += low_bit(x) >> 3;
            goto prefix_done;
        }
    }
#endif
    while (k < n && ap[k] == bp[k]) {
        ++k;
    }
#ifdef MYSTR_SWAR
prefix_done:
#endif
    ap += k;
    bp += k;
    an -= k;
    bn -= k;
    while (an != 0 && bn != 0 && ap[an - 1] == bp[bn - 1]) {
        --an;
        --bn;
    }
    if (an == 0 || bn == 0) {
        return an + bn;
    }
    if (an <= 64 || bn <= 64) {
        return an <= bn ? edit_bits(ap, an, bp, bn) : edit_bits(bp, bn, ap, an);
    }
    return an <= bn ? edit_rows(arena, ap, an, bp, bn)
                    : edit_rows(arena, bp, bn, ap, an);
}

// --- Wrapping and reversing --------------------------------------------------

// Greedy wrapping: a copy of `s` with the space before each word that would
// take a line past `width` bytes made a '\n'. A word longer than `width`
// keeps a line of its own; lines already ended by '\n' start again there.
// The spaces and newlines are found eight bytes a step.
MYSTR_HOT_HELPER MyStr* mystr_wrap_raw(MyArena* arena, const MyStr* s,
                                       uint32_t width) {

    const char* p = s->bytes;
    const uint32_t len = s->head.len;
    MyStr* out = new_exact(arena, p, len);
    if (out == NULL || len <= width) {
        return out;
    }
    char* d = out->bytes;
    uint32_t line = 0;           // where the current line starts
    uint32_t space = MYSTR_NPOS; // the last space on it, if any
    uint32_t i = 0;
    for (;;) {
        // The next ' ' or '\n' at or after i, or len.
        uint32_t at = len;
#ifdef MYSTR_SWAR
        uint32_t k = i;
        for (; len - k >= 8; k += 8) {
            const uint64_t x = mystr_read64((const uchar*)p + k);
            const uint64_t m = zero_bytes(x ^ (BYTES_01 * (uchar)' ')) |
                               zero_bytes(x ^ (BYTES_01 * (uchar)'\n'));
            if (m != 0) {
                at = k + (low_bit(m) >> 3);
                break;
            }
        }
        if (at == len) {
            while (k < len && p[k] != ' ' && p[k] != '\n') {
                ++k;
            }
            at = k;
        }
#else
        at = i;
        while (at < len && p[at] != ' ' && p[at] != '\n') {
            ++at;
        }
#endif
        // The word ending at `at` overflows the line: break at the space
        // before it, if the line has one.
        if (at - line > width && space != MYSTR_NPOS) {
            d[space] = '\n';
            line = space + 1;
        }
        if (at == len) {
            break;
        }
        if (p[at] == '\n') {
            line = at + 1;
            space = MYSTR_NPOS;
        } else {
            space = at;
        }
        i = at + 1;
    }
    return out;
}

MyStr* mystr_wrap(MyArena* arena, const MyStr* s, uint32_t width) {

    return or_failed(mystr_wrap_raw(arena, s, width));
}

#ifdef MYSTR_SWAR
static inline uint64_t reverse_word(uint64_t x) { //-V524

#if defined(_MSC_VER) && !defined(__clang__)
    return _byteswap_uint64(x);
#else
    return __builtin_bswap64(x);
#endif
}
#endif

// The bytes of `s` in reverse order (bytes, not UTF-8 characters): eight
// at a time from the end, each word byte-swapped.
MYSTR_HOT_HELPER MyStr* mystr_reverse_raw(MyArena* arena, const MyStr* s) {

    const uint32_t len = s->head.len;
    MyStr* out = alloc(arena, len);
    if (out == NULL) {
        return NULL;
    }
    const uchar* p = (const uchar*)s->bytes;
    uchar* d = (uchar*)out->bytes;
    uint32_t i = 0;
#ifdef MYSTR_SWAR
    for (; len - i >= 8; i += 8) { //-V658
        const uint64_t w = reverse_word(mystr_read64(p + len - i - 8));
        memcpy(d + i, &w, 8);
    }
#endif
    for (; i < len; ++i) {
        d[i] = p[len - 1 - i];
    }
    return finish(arena, out, len);
}

MyStr* mystr_reverse(MyArena* arena, const MyStr* s) {

    return or_failed(mystr_reverse_raw(arena, s));
}
