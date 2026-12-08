#pragma once
// mystr.h - Strings in an arena, built on mymem.
//
// A MyStr is immutable once made: length-prefixed, NUL-terminated, and
// stored in an arena with no pointers inside, so an arena of strings saves
// and loads with mymem_arena_save and mymem_arena_load. A MyStrBuilder
// accumulates pieces and makes one string at the end.
//
// MyStr and MyStrBuilder are opaque, as MyArena is: their layouts are in the
// library's private header, so they can change without a change here, and a
// program can only use them through these functions. Strings are addressed
// by offset (a uint32_t) in anything that is saved; a MyStr* is only ever
// obtained from the arena being used.
//
// Speed: the small accessors (mystr_len, mystr_eq, a builder add) are calls.
// Built with link-time optimisation (-flto, or MSVC's /GL and /LTCG) against
// the static library, the linker inlines them into the caller's loops, as if
// they were in this header.
#include "mymem.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MyStr MyStr;
typedef struct MyStrBuilder MyStrBuilder;

// --- Strings -----------------------------------------------------------------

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
const char* mystr_cstr(const MyStr* s);

// The number of bytes before the NUL.
uint32_t mystr_len(const MyStr* s);

// A borrowed view of `s`, without copying. The view itself costs
// sizeof(MySlice) in `arena`; the bytes are `s`'s. Valid while `s` is.
MySlice* mystr_slice(MyArena* arena, const MyStr* s);

// 1 if the strings have the same length and bytes, else 0. Interning hands
// out one pointer per distinct string, so equal pointers are equal strings,
// and the length rules out most of the rest before any byte is read.
int mystr_eq(const MyStr* a, const MyStr* b);

// Compares by length first, then bytes: negative, 0 or positive as `a` sorts
// before, equal to, or after `b`. Only the sign is meaningful (the magnitude
// is whatever memcmp returned). See mystr_cmp_qsort for the form qsort takes.
//
// Length-first is not just an optimisation: a string set sorted this way
// groups by length, and for interned strings the pointer test answers equal
// strings without reading a byte.
int mystr_cmp(const MyStr* a, const MyStr* b);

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

// The string's hash, computed once and stored in it, so a repeat hash is a
// load.
uint64_t mystr_hash(const MyStr* s);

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

MyStrBuilder* mystr_builder_begin(MyArena* arena);

// Storage for a builder the caller owns, usually on the stack. Its contents
// are private: pass it to mystr_builder_init and use the builder that
// returns. Big enough, and aligned enough, for the builder on any platform.
typedef struct MyStrBuilderSpace {
    uint64_t opaque[8];
} MyStrBuilderSpace;

// A builder in storage the caller owns, instead of in the arena: the same as
// begin, but only the string is pushed, so a short string costs its header,
// bytes and NUL and nothing else. Returns the builder, which lives in
// `space`, or NULL (see mymem_last_error) if the arena cannot hold even the
// header.
//   MyStrBuilderSpace space;
//   MyStrBuilder* b = mystr_builder_init(&space, arena);
//   mystr_builder_add_cstr(b, "id=");
//   mystr_builder_add_int(b, n);
//   MyStr* s = mystr_builder_end(b);
MyStrBuilder* mystr_builder_init(MyStrBuilderSpace* space, MyArena* arena);

int mystr_builder_add(MyStrBuilder* b, const void* data, size_t n);
int mystr_builder_add_cstr(MyStrBuilder* b, const char* s);
int mystr_builder_add_str(MyStrBuilder* b, const MyStr* s);
int mystr_builder_add_char(MyStrBuilder* b, char c);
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
