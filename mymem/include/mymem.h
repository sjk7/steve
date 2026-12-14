#pragma once
// mymem.h - A small library for memory
#include "mytypes.h"
#include <stddef.h> /* size_t */

// C++ code can include this header: the library is C, so its functions keep
// their C names.
#ifdef __cplusplus
extern "C" {
#endif

// Opaque: the fields are private to the library. Use the functions below.
typedef struct MyArena MyArena;
typedef struct MySlice MySlice;

// Rules that are easy to get wrong (each is repeated where it applies):
//  - A failing call returns 0, NULL or an invalid MyOffset; read
//    mymem_last_error straight after it (see below).
//  - Pointers into an arena stay valid until a clear, destroy or a pop past
//    them. Store MyOffset, not a pointer, in anything saved.
//  - The numbers in a call are types of their own where a swap would
//    compile: MyOffset for a position, MyMark for a point to pop to,
//    MyCount and MyAlign for a push's count and alignment. Build them with
//    mymem_mark, mymem_count and mymem_align; `if (mystr_find(...))` and a
//    swapped (size, align, count) do not compile.

// Sizes for an arena's capacity, so no call spells one as a bare number:
// MYMEM_KIB is 1024 bytes, MYMEM_MIB 1048576 (1 MiB) and MYMEM_GIB
// 1073741824 (1 GiB). So 64u * MYMEM_KIB is 64 KiB and 4u * MYMEM_MIB is
// 4 MiB; an arena holds at most 4 GiB - 1. These are macros: a capacity is
// always a constant, so test it with sizeof or a comparison, never #ifdef.
#define MYMEM_KIB 1024u
#define MYMEM_MIB (1024u * MYMEM_KIB)
#define MYMEM_GIB (1024u * MYMEM_MIB)

// Create an empty arena with room for `size` bytes.
// Returns NULL if the memory could not be obtained, or if `size` is over the
// limit; mymem_last_error() says which.
//
// The capacity is fixed: an arena never grows or moves, so pointers into it
// stay valid until mymem_arena_clear or mymem_arena_destroy. Anything that
// does not fit in the free space fails (returning 0 or NULL) instead.
//
// Only the used bytes (the first mymem_arena_get_used) are yours to touch,
// and only write/append add to them. The space after them is not:
//  - debug builds overwrite discarded data (after clear, or when load
//    replaces it) with 0xDD bytes, so stale pointers read DD DD DD DD;
//  - ASan builds poison all unused space, so any access to it through a
//    raw pointer is reported at the line that did it.
//
// Memory: create only reserves address space for `size` bytes, which costs
// almost nothing. Memory is committed in 64 KiB steps as pushes, writes and
// file loads reach it, so a large arena that is mostly empty uses little
// memory, on Windows as on macOS and Linux. Clear and pop keep committed
// memory for reuse; destroy releases it all.
//
// Size limit: arena sizes are uint32_t, so an arena holds at most 4 GiB - 1
// byte (0xFFFFFFFF), on 32- and 64-bit builds alike. This applies to every size
// below. Sizes are taken as size_t, so a larger value is never cut short: it
// fails with the message "...: uint32 max is the maximum size: 4294967295
// bytes". Offsets are MyOffset (a uint32_t), so they cannot be larger. Saved
// files can describe more (their length field is 64-bit), and load and
// append_file fail on them the same way.
MyArena* mymem_arena_create(size_t size);

// Failing, everywhere in mymem and mystr: a function that does something
// returns 1 if it worked and 0 if not; one that returns a pointer returns
// NULL; one that returns an offset returns an invalid MyOffset
// (mymem_offset_valid). Either way this says why the most recent failure on
// this thread happened:
//   double* xs = MYMEM_PUSH_ARRAY(arena, double, n);
//   if (xs == NULL) {
//       puts(mymem_last_error());
//   }
//   if (!mymem_arena_save(arena, "data.bin")) {
//       puts(mymem_last_error());
//   }
// Only failures set it, so read it straight after the failure: the thread's
// next failure overwrites it. Each thread has its own; success never touches
// it, so that costs nothing. "" before any failure on this thread. Owned by
// the library: copy it to keep it, or to hand it to another thread.
const char* mymem_last_error(void);

// A position in an arena, counted in bytes from its start (or, for
// mymem_slice_sub, from the start of a slice): the form to save
// in a file or a table, because a pointer does not survive a load. It is a
// struct of its own, not a bare uint32_t, so an offset cannot be mixed up with
// a length, a count or a pointer, or passed where a size is wanted. It costs
// nothing: the same 4 bytes, in a register, as the integer.
//   MyOffset at = mymem_arena_offset_of(arena, p);
//   if (!mymem_offset_valid(at)) { ... }     // not inside the arena
//   const void* again = mymem_arena_at(arena, at);
// To store one, store `at.v`; to rebuild one after a load, mymem_offset(v).
// Every function that takes or gives a position in an arena uses it.
typedef struct MyOffset {
    uint32_t v;
} MyOffset;

// The offset functions return this when there is no offset to give. Never a
// real offset: an arena holds at most 0xFFFFFFFF bytes, so the last byte's
// offset is one less. Test with mymem_offset_valid, not by comparing.
static inline uint32_t mymem_offset_valid(MyOffset o) {

    return o.v != 0xFFFFFFFFu;
}

// An offset from its saved number (see MyOffset).
static inline MyOffset mymem_offset(uint32_t v) {

    MyOffset o;
    o.v = v;
    return o;
}

// The "no offset" value the offset functions return.
static inline MyOffset mymem_offset_none(void) {

    return mymem_offset(0xFFFFFFFFu);
}

// 'blow away' the arena, and free the memory. `arena` may be NULL.
void mymem_arena_destroy(MyArena* arena);

// 'blow away' the arena, but don't free the memory. The old data is
// overwritten in debug builds (see mymem_arena_create).
// This is useful for arenas that are reused.
void mymem_arena_clear(MyArena* arena);

uint32_t mymem_arena_get_capacity(const MyArena* arena);
uint32_t mymem_arena_get_used(const MyArena* arena);
uchar* mymem_arena_get_data(const MyArena* arena);

// Bytes of memory committed so far (see mymem_arena_create): at least the
// used bytes, at most the capacity.
uint32_t mymem_arena_get_committed(const MyArena* arena);

// This arena's identity: a counter that is never reused while it is in
// range (unlike the arena's address, which another arena can get after it is
// destroyed). A string or object that records it can tell that a pointer or
// a mark came from a different arena. 0 is never an id; after 4 billion
// arenas it wraps to 1, so the check is best-effort at that scale, not a
// guarantee.
uint32_t mymem_arena_id(const MyArena* arena);

// The offset of `p` from the arena's start, if `p` points inside the used
// bytes; otherwise an invalid MyOffset (see mymem_last_error). This is how to
// store a position that outlives the arena's address (save, load, another
// process): save the offset, not the pointer.
//   MyOffset offset = mymem_arena_offset_of(arena, p);
//   if (!mymem_offset_valid(offset)) { ... }
MyOffset mymem_arena_offset_of(const MyArena* arena, const void* p);

// The address of `offset` used bytes into the arena, or NULL (see
// mymem_last_error) if `offset` is past the used bytes. Rebuilds a pointer
// from an offset, in this arena.
const void* mymem_arena_at(const MyArena* arena, MyOffset offset);

// --- Rolling back ------------------------------------------------------------
//
// Arenas free in bulk: everything pushed after a point goes at once. The
// discarded bytes are treated as clear treats them (0xDD in debug builds,
// poisoned under ASan), and pointers into them must not be used again.

// Drop the last `size` used bytes. To undo pushes exactly (alignment
// padding included), prefer a mark or a temp scope.
int mymem_arena_pop(MyArena* arena, size_t size);

// A point in an arena's used bytes, to roll back to. A struct of its own, so
// "pop to this point" and "pop this many bytes" cannot be mixed up: both used
// to take a size_t, and `pop_to(arena, 100)` and `pop(arena, 100)` differ by
// one word. The same 4 bytes as the integer, in a register.
typedef struct MyMark {
    uint32_t v;
} MyMark;

// A mark from its number (for a mark computed rather than taken).
static inline MyMark mymem_mark(uint32_t v) {

    MyMark m;
    m.v = v;
    return m;
}

// The arena's current end, to pass to mymem_arena_pop_to later.
MyMark mymem_arena_mark(const MyArena* arena);

// Roll back to `mark`, a value mymem_arena_mark returned earlier.
//   MyMark mark = mymem_arena_mark(arena);
//   ... pushes ...
//   mymem_arena_pop_to(arena, mark);
// Both pops fail, changing nothing, if the size or mark is past the used
// bytes.
int mymem_arena_pop_to(MyArena* arena, MyMark mark);

// A scope of temporary memory: everything pushed between begin and end is
// dropped at end. Scopes nest; end them in reverse order of beginning.
//   MyArenaTemp t = mymem_arena_temp_begin(arena);
//   char* line = mymem_arena_push_fmt(arena, "%d items", n);
//   ...
//   mymem_arena_temp_end(t);
typedef struct MyArenaTemp {
    MyArena* arena;
    uint32_t mark;
    uint32_t id;
} MyArenaTemp;

MyArenaTemp mymem_arena_temp_begin(MyArena* arena);
void mymem_arena_temp_end(MyArenaTemp temp);

// --- Scratch arenas ----------------------------------------------------------
//
// Every thread gets two scratch arenas, created on first use, for memory
// needed only until the end of a function. Begin returns a temp scope on
// one of them; end rolls it back.
//
// `conflicts` lists arenas the caller is already using (count of them; NULL
// and 0 for none): the scratch arena returned is never one of them. This
// matters when a function both returns its result in an arena it was given
// and uses scratch space: pass the result arena as a conflict, or scratch
// rollback would free the result.
//   MyArenaTemp s = mymem_scratch_begin(&out, 1);
//   int* tmp = MYMEM_PUSH_ARRAY(s.arena, int, n);
//   ...
//   mymem_scratch_end(s);
//
// s.arena is NULL if no scratch arena could be created, or if both are in
// `conflicts`. Each holds 64 MiB (MYMEM_SCRATCH_CAPACITY), reserved, not
// committed, until used. A thread's scratch arenas live until it calls
// mymem_scratch_release (before it exits, to give the memory back).
MyArenaTemp mymem_scratch_begin(MyArena* const* conflicts, int count);
void mymem_scratch_end(MyArenaTemp temp);
void mymem_scratch_release(void);

// Append `size` bytes from `data`. Fails, writing nothing, if the arena
// does not have `size` bytes free.
int mymem_arena_write(MyArena* arena, const void* data, size_t size);

// Commit room for `size` bytes above the current top, without using them: the
// space stays free for writes that follow. Committing is the expensive part of
// growing an arena (one system call per MYMEM_COMMIT_STEP), so a caller that
// knows how much it is about to write can pay for it once here instead of in
// steps as the bytes arrive. Fails, changing nothing, if it does not fit.
int mymem_arena_reserve(MyArena* arena, size_t size);

// Pointer to `size` used bytes starting at `offset`, or NULL (see
// mymem_last_error) if that range is not inside the used part of the arena.
// Read the bytes as bytes; to get a typed value out, use MYMEM_GET, not a cast
// of this pointer.
uchar* mymem_arena_read(const MyArena* arena, MyOffset offset, size_t size);

// Copy `size` used bytes starting at `offset` into `dst`. Fails, leaving
// `dst` unchanged, if that range is not inside the used part of the arena.
// Usually called through MYMEM_GET.
int mymem_arena_get(const MyArena* arena, MyOffset offset, void* dst,
                    size_t size);

// Read a value of x's type from `offset` into the variable `x` (which may be
// a struct or an array); evaluates to 1, or 0 if the range is not used bytes.
// Works at any offset, aligned or not.
//   MyHeader h;
//   if (!MYMEM_GET(arena, off, h)) { ... }
//
// This is the arena's version of PUN (mypun.h): the bytes are copied into a
// real object of the type, never read through a cast pointer, so it is
// always defined behaviour. A cast such as *(MyHeader*)mymem_arena_read(...)
// is not: the address may be misaligned, and bytes that came from
// mymem_arena_write or a file need not be a MyHeader as far as C's
// type rules (C11 6.5p6-7) are concerned.
#define MYMEM_GET(arena, offset, x)                                            \
    mymem_arena_get((arena), (offset), &(x), sizeof(x))

// --- Slices ------------------------------------------------------------------
//
// A slice is a borrowed view of bytes: it copies nothing and never changes
// what it points at. The bytes may be arena bytes or anything else that
// outlives the slice.
//
// Creating a slice takes sizeof(MySlice) bytes from the arena for the view
// itself. The view points at bytes owned elsewhere; for arena bytes that
// means until mymem_arena_clear, mymem_arena_destroy, or a pop past them.
//
// A slice is a view, not data: NEVER save one, and never store one in an
// arena that is saved. A saved pointer would still hold the old address
// after mymem_arena_load, and reading it would be undefined. Instead:
//   - to keep the bytes, copy them: mymem_arena_push_copy (or push_str);
//   - to keep their position, save the offset and length (u32s), using
//     mymem_arena_offset_of, and rebuild the view after load with
//     mymem_slice_at.
// Each slice function takes sizeof(MySlice) of the arena for the view
// itself, so a view costs 16 bytes (a pointer and a uint32_t, padded) wherever
// it is made.

// A view of `len` bytes at `data`. Nothing is copied and the bytes cannot be
// changed through the slice. Returns NULL, changing nothing (see
// mymem_last_error), if `len` is over the size limit or the view does not
// fit in the arena.
MySlice* mymem_slice_view(MyArena* arena, const void* data, size_t len);

// A view of `len` used bytes of `arena`, starting at `offset`. Returns NULL,
// changing nothing, if that range is not inside the used bytes; see
// mymem_last_error.
MySlice* mymem_slice_at(MyArena* arena, MyOffset offset, size_t len);

// A view of the NUL-terminated string `s`, without its NUL. The string must
// outlive the slice.
MySlice* mymem_slice_str(MyArena* arena, const char* s);

// A view of `len` bytes of `slice`, starting at `start`. Returns NULL,
// changing nothing, if that range is not inside `slice`.
MySlice* mymem_slice_sub(MyArena* arena, const MySlice* slice, MyOffset start,
                         size_t len);

// The bytes and their length. `data` is never NULL for a valid slice, and
// the bytes are not NUL-terminated.
const uchar* mymem_slice_data(const MySlice* slice);
uint32_t mymem_slice_len(const MySlice* slice);

// 1 if the slices have the same length and bytes, else 0.
int mymem_slice_eq(const MySlice* a, const MySlice* b);

// Negative, 0 or positive as `a` sorts before, equal to, or after `b`:
// byte-wise, and the shorter first when one is a prefix of the other.
int mymem_slice_cmp(const MySlice* a, const MySlice* b);

// --- Arrays --------------------------------------------------------------
//
// Reserve room for `count` elements of `size` bytes each, starting at an
// address that is a multiple of `align` (a power of two), and return a
// pointer to it. Returns NULL, changing nothing, if it does not fit (the
// arena never grows), including when size * count is over the size limit:
// sizes are size_t so that nothing is cut short on the way in.
// mymem_last_error() says why.
//
// The pointer stays valid until mymem_arena_clear or mymem_arena_destroy.
// Bytes skipped to reach the alignment are zeroed and count as used.
// Usually called through the macros below, which work these numbers out
// from a type.
//
// Use the memory through the pointer type it was pushed as (the macros give
// you that type), and it is well-defined C: arena memory has no declared
// type, like malloc's, so it takes the type of what you store. Things that
// are still undefined, as with malloc:
//   - reading an element before writing it (debug builds make that show up
//     as CD bytes; for a value with no valid all-CD pattern it is invalid);
//   - keeping a pointer into the arena after clear or destroy;
//   - storing pointers in the arena and following them after save and load:
//     the arena is at a different address. Store offsets instead.

// The memory is not initialised: debug builds fill it with 0xCD, so a field
// you forget to set reads CD CD CD CD instead of a harmless-looking 0.
// `align` must be a power of two; any other value fails with a message
// (NULL from the push, mymem_last_error says why), in every build.
// `count` and `align` are types of their own (MyCount, MyAlign), so the
// three numbers after `arena` cannot be written in the wrong order: the
// compiler refuses (size, align, count) where it used to accept it. Build them
// with mymem_count(n) and mymem_align(a). They hold a size_t, so a value too
// large for an arena is still seen and refused with a message. The typed
// macros MYMEM_PUSH_ARRAY, MYMEM_PUSH_ARRAY_ZERO and MYMEM_PUSH_COPY below
// take a type and a count and fill in size and alignment themselves: prefer
// them.
typedef struct MyCount {
    size_t v;
} MyCount;

typedef struct MyAlign {
    size_t v;
} MyAlign;

static inline MyCount mymem_count(size_t n) {

    MyCount c;
    c.v = n;
    return c;
}

static inline MyAlign mymem_align(size_t a) {

    MyAlign r;
    r.v = a;
    return r;
}

void* mymem_arena_push(MyArena* arena, size_t size, MyCount count,
                       MyAlign align);

// As mymem_arena_push, but the memory is zeroed, in every build.
void* mymem_arena_push_zero(MyArena* arena, size_t size, MyCount count,
                            MyAlign align);

// As mymem_arena_push, then copies size * count bytes from `src` into it.
void* mymem_arena_push_copy(MyArena* arena, const void* src, size_t size,
                            MyCount count, MyAlign align);

// Alignment of a type: C11 _Alignof where available, else the compiler's
// own spelling (MSVC only defines __STDC_VERSION__ with /std:c11 or later).
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define MYMEM_ALIGNOF(T) _Alignof(T)
#elif defined(_MSC_VER)
#define MYMEM_ALIGNOF(T) __alignof(T)
#else
#define MYMEM_ALIGNOF(T) __alignof__(T)
#endif
//-V:MYMEM_ALIGNOF:1031 // _Alignof is C11; PVS does not know it
//-V:MYMEM_PUSH_ARRAY:1031 //-V:MYMEM_PUSH_ARRAY_ZERO:1031
//-V:MYMEM_PUSH_COPY:1031

// `restrict` (C99) is `__restrict` on MSVC. Use it only where the two
// pointers provably cannot alias: an arena's own bytes and arena data DO
// alias legitimately (a builder can append a string that is already in the
// same arena), so the write paths are not restricted.
#if defined(_MSC_VER)
#define MYMEM_RESTRICT __restrict
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
#define MYMEM_RESTRICT restrict
#else
#define MYMEM_RESTRICT __restrict__
#endif

// Push an array of `n` elements of type T; evaluates to a T* (NULL if it
// does not fit). T must be a type name that can be followed by `*`: for an
// array or function-pointer type, use a typedef.
//   double* xs = MYMEM_PUSH_ARRAY(arena, double, 100);
#define MYMEM_PUSH_ARRAY(arena, T, n)                                          \
    ((T*)mymem_arena_push((arena),                                             \
                          sizeof(T),                                           \
                          mymem_count((size_t)(n)),                            \
                          mymem_align((size_t)MYMEM_ALIGNOF(T))))

// The same, zeroed.
#define MYMEM_PUSH_ARRAY_ZERO(arena, T, n)                                     \
    ((T*)mymem_arena_push_zero((arena),                                        \
                               sizeof(T),                                      \
                               mymem_count((size_t)(n)),                       \
                               mymem_align((size_t)MYMEM_ALIGNOF(T))))

// Push a copy of `n` elements of type T from `src`; evaluates to a T*.
// The type is named, not taken from `src`, so the alignment is exactly T's
// on every compiler (_Alignof and MSVC's __alignof take only a type). The
// build fails if src's elements are not the size of T.
//   int* saved = MYMEM_PUSH_COPY(arena, int, scores, MYMEM_COUNTOF(scores));
#define MYMEM_PUSH_COPY(arena, T, src, n)                                      \
    ((void)sizeof(char[sizeof(*(src)) == sizeof(T) ? 1 : -1]),                 \
     (T*)mymem_arena_push_copy((arena),                                        \
                               (src),                                          \
                               sizeof(T),                                      \
                               mymem_count((size_t)(n)),                       \
                               mymem_align((size_t)MYMEM_ALIGNOF(T))))

// --- Strings -----------------------------------------------------------------
//
// Each returns a NUL-terminated copy in the arena, or NULL (changing
// nothing, see mymem_last_error) if it does not fit.

// A copy of the string `s`.
char* mymem_arena_push_str(MyArena* arena, const char* s);

// A copy of at most `n` chars of `s`, stopping early at a NUL, like strndup.
char* mymem_arena_push_strn(MyArena* arena, const char* s, size_t n);

// printf-style formatting straight into the arena.
//   char* name = mymem_arena_push_fmt(arena, "item_%03d.bin", i);
#if defined(__GNUC__) || defined(__clang__)
#define MYMEM_PRINTF_LIKE(f, a) __attribute__((format(printf, f, a)))
#else
#define MYMEM_PRINTF_LIKE(f, a)
#endif
char* mymem_arena_push_fmt(MyArena* arena, const char* fmt, ...)
    MYMEM_PRINTF_LIKE(2, 3);

// Number of elements in a real array (not a pointer: on a pointer this
// silently gives the wrong answer, so use it where the array is declared).
#define MYMEM_COUNTOF(arr) (sizeof(arr) / sizeof((arr)[0]))

// Write the arena's used bytes to `filename`, after a header identifying the
// file and giving the data length. The format is the same on every machine
// (little-endian, fixed-width fields), so a file loads anywhere.
int mymem_arena_save(const MyArena* arena, const char* filename);

// Replace the arena's contents with a file written by mymem_arena_save.
// Fails, leaving the arena unchanged, if the data is larger than the
// arena's capacity. On other failures the arena is left empty.
int mymem_arena_load(MyArena* arena, const char* filename);

// The two append functions add a file's bytes after the arena's used bytes,
// keeping what is already there. They fail if the file does not fit in the
// free space (the arena never grows). On success, if `offset` is not NULL,
// *offset is where the appended bytes start. On failure the arena is
// unchanged.

// Append the data from a file written by mymem_arena_save. The file's header
// is checked as mymem_arena_load does.
int mymem_arena_append_file(MyArena* arena, const char* filename,
                            MyOffset* offset);

// Append the raw bytes of any file, such as an image or a text file. No
// header is expected or checked. Reads in committed chunks as the bytes
// arrive, for a file of unknown or unbounded size; mymem_arena_read_file
// sizes the file first and reads it in one call, and is the one to prefer
// when the whole file is wanted at once.
int mymem_arena_append_raw_file(MyArena* arena, const char* filename,
                                MyOffset* offset);

// Read the whole of any file into the arena, raw, at its current top (no
// header); *offset, if given, is where the bytes start. Use this and
// mymem_arena_write_file to move file contents in and out without a header:
//   MyOffset at;
//   if (!mymem_arena_read_file(arena, "image.png", &at)) ...
//   const uchar* bytes = mymem_arena_at(arena, at);
// Fails, changing nothing, if the file does not fit in the free space.
int mymem_arena_read_file(MyArena* arena, const char* filename,
                          MyOffset* offset);

// Write the arena's used bytes to `filename` exactly as they are: no header,
// the complement of mymem_arena_read_file. (mymem_arena_save is the framed
// form that mymem_arena_load reads back; this raw form is for handing bytes to
// something that expects just the bytes.)
int mymem_arena_write_file(const MyArena* arena, const char* filename);

#ifdef __cplusplus
}
#endif
