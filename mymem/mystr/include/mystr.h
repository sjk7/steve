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
// Rules that are easy to get wrong (each is repeated where it applies):
//  - A MyStr* is never NULL. A call that cannot make its string (the arena
//    is full, the input is bad) returns the failed string: an empty string
//    that every function here reads, searches and compares like any other,
//    so a result needs no check before it is used. mystr_ok(s) is 0 for it
//    and 1 for any other; mymem_last_error says why. Never pass NULL.
//  - mystr_cmp, mystr_sort and mystr_cmp_qsort are alphabetical by bytes, as
//    strcmp is, and mystr_sort_desc is that order reversed. Only
//    mystr_cmp_len groups by length, and says so.
//  - A MyStrView (from mystr_view, mystr_sub, mystr_trim, mystr_split, ...)
//    points into its string and dies with it: when the arena is cleared,
//    popped or destroyed. Keep the bytes with mystr_from_view.
//  - Lengths and offsets are uint32_t, so a string is under 4 GiB (and under
//    the arena's own limit, MYMEM_MAX_SIZE). MYSTR_NPOS (0xFFFFFFFF) means
//    "not found" / "to the end".
//  - A search returns a MyPos and a start is a MyPos: ask with
//    mystr_pos_found, never `if (mystr_find(...))`. Interning returns a
//    MyInterned, compared with mystr_interned_eq, never `==` on two MyStr*.
//  - mystr_new_n stops at a NUL; the *_exact functions copy n bytes as given
//    and need n readable bytes. Use *_exact only for a length you know.
//  - A needle, separator or set is a C string, so it cannot hold a NUL byte.
//
// Speed: the small accessors (mystr_eq, a builder add) are calls. Built with
// link-time optimisation (-flto, or MSVC's /GL and /LTCG) against the static
// library, the linker inlines them into the caller's loops, as if they were
// in this header. mystr_len and mystr_cstr are macros that read the string's
// head in place, so they are never calls, with LTO or without.
#include "mymem.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MyStr MyStr;
typedef struct MyStrBuilder MyStrBuilder;

// --- Strings -----------------------------------------------------------------

// A copy of the first `n` bytes of `s` as a string. `s` need not be
// NUL-terminated; a NUL within the first `n` bytes ends it early, as
// strndup does. Returns the failed string, changing nothing (see mystr_ok
// and mymem_last_error), if it does not fit.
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
// The failed string (see mystr_ok) if it does not fit.
//   MyStr* id = mystr_from_i64(arena, -42);       // "-42"
MyStr* mystr_from_i64(MyArena* arena, int64_t v);
MyStr* mystr_from_u64(MyArena* arena, uint64_t v);
MyStr* mystr_from_float(MyArena* arena, double v);
// 32-bit forms: the same text, computed in 32-bit arithmetic.
MyStr* mystr_from_i32(MyArena* arena, int32_t v);
MyStr* mystr_from_u32(MyArena* arena, uint32_t v);

// len, hash and the arena id: the header before a string's bytes.
#define MYSTR_HEADER_BYTES 12u

// The head of a string: its length, first. Every MyStr begins with one, so
// MYSTR_HEAD reads any string's length with no call, and the bytes follow
// the 12-byte header above. Those two positions are part of the API; nothing
// else of a string's layout is.
//
// Why reading through it is defined: a MyStr's first member is its
// MyStrHead, a struct of its own (not a union, not a bare uint32_t). In C a
// pointer to a struct converts to a pointer to its first member (C11
// 6.7.2.1p15); in C++ a standard-layout object and its first member are
// pointer-interconvertible ([basic.compound]). Either way MYSTR_HEAD(s)
// points at a real MyStrHead, read through its own type.
typedef struct MyStrHead {
    uint32_t len;
} MyStrHead;

#define MYSTR_HEAD(s) ((const MyStrHead*)(const void*)(s))

// The failed string: what a make that did not succeed returns (see the rules
// above). It is empty, never NULL, and must not be written. mystr_ok is 1 for
// any other string, so `if (!mystr_ok(s))` is the check after a make that
// can fail; code that does not care can use the result as it is.
extern uint32_t mystr_failed_storage[4]; // private: use mystr_ok
static inline uint32_t mystr_ok(const MyStr* s) {

    return (const void*)s != (const void*)mystr_failed_storage;
}

// In a build without NDEBUG (debug, tests) mystr_len and mystr_cstr assert
// that the string is not NULL, so a stray NULL stops at the line that passed
// it. With NDEBUG they are one load and no test.
#ifdef NDEBUG
#define MYSTR_CHECKED(s) (s)
#else
#include <assert.h>
static inline const void* mystr_checked(const void* s) {

    assert(s != NULL && "mystr_len/mystr_cstr: NULL MyStr (a failed make?)");
    return s;
}
#define MYSTR_CHECKED(s) mystr_checked(s)
#endif

// The bytes of `s`, always followed by a NUL (s[len] == '\0'), so it can be
// passed to any function that takes a C string. The terminator is not part
// of the length and may not be written through this pointer.
// NOLINTNEXTLINE(readability-identifier-naming): a public mystr_ name
#define mystr_cstr(s) ((const char*)MYSTR_CHECKED(s) + MYSTR_HEADER_BYTES)

// Walking the strings of an arena, with no array of pointers to them. Every
// string is pushed as its header, bytes and NUL rounded up to 4 bytes, so
// strings made one after another lie back to back: in an arena that holds
// nothing but strings, mystr_first is the first one and mystr_next the one
// after `s`; both return NULL past the last. Each reads in place, as
// mystr_len does, so a loop over the strings reads memory in order.
//   for (const MyStr* s = mystr_first(arena); s != NULL;
//        s = mystr_next(arena, s)) {
//       total += mystr_len(s);
//   }
const MyStr* mystr_first(const MyArena* arena);
const MyStr* mystr_next(const MyArena* arena, const MyStr* s);

// The number of bytes before the NUL. A macro for the same reason.
// NOLINTNEXTLINE(readability-identifier-naming): a public mystr_ name
#define mystr_len(s) (MYSTR_HEAD(MYSTR_CHECKED(s))->len)

// A view of a string's bytes: the view's pointer and length, returned by
// value as std::string_view is. A view owns nothing; it points into an
// arena, so it is valid while the string it came from is.
typedef struct MyStrView {
    const uchar* data;
    uint32_t len;
} MyStrView;

// A view of `s`, without copying: two words by value, no arena push and so
// no failure, as cheap as std::string_view::substr. Valid while the arena
// holding `s` lives (or forever, if `s` is interned).
MyStrView mystr_view(const MyStr* s);

// The length of a view, read in place like mystr_len: a view is a borrowed
// range, a pointer and a uint32_t at offset sizeof(void*) in its 16-byte
// struct. A macro, not a call, so a loop over views (a split, a trim) stays
// vectorisable. mymem_slice_len gives the same number as a call.
// NOLINTNEXTLINE(readability-identifier-naming): a public mystr_ name
#define mystr_view_len(v)                                                      \
    (*(const uint32_t*)(const void*)((const char*)(const void*)(v) +           \
                                     sizeof(const void*)))

// 1 if the strings have the same length and bytes, else 0. Interning hands
// out one pointer per distinct string, so equal pointers are equal strings,
// and the length rules out most of the rest before any byte is read.
uint32_t mystr_eq(const MyStr* a, const MyStr* b);

// Alphabetical order, as strcmp and std::string::compare give it: the first
// differing byte (as unsigned) decides, and a prefix sorts before the longer
// string ("abc" < "abd" < "b"). Negative, 0 or positive as `a` sorts before,
// equal to, or after `b`; only the sign is meaningful. Bytes, not locale:
// "Z" sorts before "a". See mystr_cmp_nocase to ignore ASCII case, and
// mystr_cmp_qsort for the form qsort takes.
int mystr_cmp(const MyStr* a, const MyStr* b);

// NOT alphabetical: compares by length first, then bytes, so "b" sorts before
// "abc". Use it only when grouping by length is what you want; it is cheaper
// than mystr_cmp because most pairs differ in length. Never use it to order
// text for people. Same sign convention as mystr_cmp.
int mystr_cmp_len(const MyStr* a, const MyStr* b);

// mystr_cmp as qsort wants it: compares two `const MyStr*` taken from an
// array of pointers, so a MyStr* array sorts directly:
//   qsort(strs, n, sizeof strs[0], mystr_cmp_qsort);
int mystr_cmp_qsort(const void* a, const void* b);

// The reverse of mystr_cmp: the order mystr_sort_desc sorts into. Fits
// MyStrCmp, so mystr_sort_by takes it too.
int mystr_cmp_desc(const MyStr* a, const MyStr* b);

// A string order for mystr_sort_by: negative, 0 or positive as `a` sorts
// before, equal to, or after `b`. mystr_cmp, mystr_cmp_len, mystr_cmp_nocase,
// mystr_cmp_natural and mystr_cmp_desc are some.
typedef int (*MyStrCmp)(const MyStr* a, const MyStr* b);

// Sorts `n` strings in place into mystr_cmp order (alphabetical, as
// std::sort on std::strings sorts).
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

// The same sort into mystr_cmp order reversed: largest first ("b" < "abc" <
// "", with "Z" before "a"). Sorts to order; nothing is sorted and then
// reversed, so it costs what mystr_sort costs.
void mystr_sort_desc(MyStr** strs, size_t n);

// The string's hash, computed once and stored in it, so a repeat hash is a
// load.
uint64_t mystr_hash(const MyStr* s);

// Where `s` starts in `arena`: the offset to save if a position is needed
// later. An invalid MyOffset (mymem_offset_valid; see mymem_last_error) if
// `s` is not in `arena` (a pointer from another arena, or one that has been
// popped).
MyOffset mystr_offset_of(const MyArena* arena, const MyStr* s);

// The string at `offset` in `arena`, or NULL (see mymem_last_error) if no
// string starts there. Use this after mymem_arena_load, where the address
// has changed but the offsets have not.
const MyStr* mystr_at(const MyArena* arena, MyOffset offset);

// --- Comparing, more ways ----------------------------------------------------
//
// mystr_cmp is alphabetical by bytes. These are the other forms: equality
// with a C string, and ASCII case folded. The comparisons fit MyStrCmp, so
// mystr_sort_by takes them.

// 1 if `s` holds exactly the bytes of the C string `t`, else 0.
//   if (mystr_eq_cstr(cmd, "quit")) ...
uint32_t mystr_eq_cstr(const MyStr* s, const char* t);

// mystr_eq and mystr_cmp with ASCII letters folded to lower case, so
// "Hello" equals "hELLO". Bytes outside A-Z are compared as they are: no
// locale, no Unicode case folding.
uint32_t mystr_eq_nocase(const MyStr* a, const MyStr* b);
int mystr_cmp_nocase(const MyStr* a, const MyStr* b);

// --- Searching ---------------------------------------------------------------
//
// A search returns a MyPos: a byte offset into the string, or "not found"
// (std::string::npos). It is a struct of its own, not a bare uint32_t, so a
// search cannot be mistaken for a predicate: `if (mystr_find(s, "x"))` does
// not compile, where with a plain integer it compiled and was wrong both ways
// (not found is non-zero, and a match at byte 0 is zero). Ask the result:
//   MyPos at = mystr_find(path, "/");
//   if (mystr_pos_found(at)) { use(at.v); }
// Nothing here
// allocates or fails. `needle`, `prefix`, `suffix`, `sep` and `set` are
// NUL-terminated C strings; pass mystr_cstr(x) to search for a MyStr.
//
// A string that failed to make is the empty string everywhere below (see
// mystr_ok), so a search for the result of a failed call answers instead of
// crashing. `s` is never NULL. The predicate functions in
// this header return 1 or 0 as uint32_t, never a C `bool`: a caller that
// stores a truth value has a full word.

#define MYSTR_NPOS 0xFFFFFFFFu

// The `len` of mystr_sub and mystr_substr that means "to the end of the
// string". Its own name, because MYSTR_NPOS now means "not found" in a MyPos
// and `start` is a MyPos: the two cannot be swapped by accident.
#define MYSTR_TO_END 0xFFFFFFFFu

typedef struct MyPos {
    uint32_t v; // the byte offset; MYSTR_NPOS when not found
} MyPos;

// 1 if the search found something, else 0 (uint32_t, as every predicate here).
static inline uint32_t mystr_pos_found(MyPos p) { return p.v != MYSTR_NPOS; }

// A MyPos from a byte offset, and the "not found" value.
static inline MyPos mystr_pos(uint32_t v) {

    MyPos p;
    p.v = v;
    return p;
}

static inline MyPos mystr_pos_none(void) { return mystr_pos(MYSTR_NPOS); }

// Where `needle` first occurs, or not found. An empty needle is found at 0.
//   MyPos at = mystr_find(path, "/");
MyPos mystr_find(const MyStr* s, const char* needle);

// mystr_find starting at byte `from`, to find the next occurrence: pass the
// last position plus 1 (or plus the needle's length, to skip overlaps).
// not found if `from` is past the end.
MyPos mystr_find_from(const MyStr* s, MyPos from, const char* needle);

// Where `needle` last occurs, or not found. An empty needle is found at the
// end, mystr_len(s).
MyPos mystr_rfind(const MyStr* s, const char* needle);

// The first and the last `c`, or not found.
MyPos mystr_find_char(const MyStr* s, char c);
MyPos mystr_rfind_char(const MyStr* s, char c);

// The first byte that is any of the bytes of `set`, or not found: strpbrk,
// or std::string::find_first_of.
//   MyPos at = mystr_find_any(line, " \t,;");
MyPos mystr_find_any(const MyStr* s, const char* set);

// 1 if `needle` occurs in `s` / `s` begins with `prefix` / `s` ends with
// `suffix`, else 0. The empty string is in, and begins and ends, every string
// (a failed make, above, included).
uint32_t mystr_contains(const MyStr* s, const char* needle);
uint32_t mystr_starts_with(const MyStr* s, const char* prefix);
uint32_t mystr_ends_with(const MyStr* s, const char* suffix);
// The same with the suffix's length given, for a caller that knows it (a
// literal): mystr_ends_with measures it, and that strlen cannot be folded
// across the library boundary.
uint32_t mystr_ends_with_len(const MyStr* s, const char* suffix, size_t n);

// How many times `needle` occurs without overlapping, counted from the left:
// "aaaa" holds "aa" twice. 0 for an empty needle.
uint32_t mystr_count(const MyStr* s, const char* needle);

// --- Pieces: substrings, trimming and splitting ------------------------------
//
// The MyStrView results are views of the string's bytes, returned by value:
// they copy nothing, take nothing from any arena, cannot fail, and are valid
// while the string is. Turn one into a string with mystr_from_view when it
// must be kept, saved or interned. The functions that read a view take a
// `const MyStrView*`, so a field is passed as &fields[i], with no cast.

// A view of up to `len` bytes of `s` from `start`. `len` is cut to the end
// of the string, so MYSTR_TO_END means "to the end", as std::string::substr's
// npos does. The empty view at the end if `start` is past the end.
//   MyStrView ext = mystr_sub(name, mystr_pos(dot.v + 1), MYSTR_TO_END);
MyStrView mystr_sub(const MyStr* s, MyPos start, uint32_t len);

// The same piece as a new string: a copy, NUL-terminated, kept in `arena`.
MyStr* mystr_substr(MyArena* arena, const MyStr* s, MyPos start, uint32_t len);

// A copy of a view's bytes as a string (the interned form is in the
// interning section, below).
MyStr* mystr_from_view(MyArena* arena, const MyStrView* view);

// A view of `s` without its leading and trailing ASCII white space (space,
// \t, \n, \v, \f, \r): both ends, the front only, or the back only.
MyStrView mystr_trim(const MyStr* s);
MyStrView mystr_trim_left(const MyStr* s);
MyStrView mystr_trim_right(const MyStr* s);

// mystr_trim of a view, such as a field from mystr_split.
MyStrView mystr_view_trim(const MyStrView* view);

// mystr_sub of a view: up to `len` bytes from `start`, cut to the view's
// end, and the empty view at the end for a start past it. What
// std::string_view::substr does, with no exception. It reads only the view
// (its pointer and length), never the string's header: for a program that
// keeps many views and cuts them, the length is already in hand.
MyStrView mystr_view_sub(const MyStrView* view, MyPos start, uint32_t len);

// Where the `n` bytes at `needle` first occur in `view`: the same search as
// mystr_find (a word at a time), for bytes that are not a MyStr. An empty
// needle is found at 0.
MyPos mystr_view_find(const MyStrView* view, const void* needle, size_t n);

// Splits `s` at every `sep`, into views of the pieces between: "a,,b" at ","
// is "a", "" and "b". A string with no `sep` is one piece, itself, and the
// empty string is one empty piece. Returns an array of `*count` views by
// value, 16 bytes each in `arena` (one push, and one pass over `s` when the
// arena has the room), or NULL (see mymem_last_error) if `sep` is empty or
// they do not fit. Pass a field to the view functions as &fields[i].
//   uint32_t n = 0;
//   MyStrView* fields = mystr_split(arena, line, ",", &n);
MyStrView* mystr_split(MyArena* arena, const MyStr* s, const char* sep,
                       uint32_t* count);

// Where mystr_split_next is up to in a string. Opaque: make it with
// mystr_split_begin and pass it back unchanged.
typedef struct MySplit {
    uint32_t pos;
} MySplit;

static inline MySplit mystr_split_begin(void) {

    MySplit it;
    it.pos = 0;
    return it;
}

// The same pieces one at a time, with no allocation at all: each call gives
// the next piece's start and length, and returns 0 when there are no more.
// Start from a zeroed MySplit (mystr_split_begin()) and leave it alone
// between calls. Its three out-parameters have three different types, so the
// call cannot be written with them in the wrong order. Returns 0 at once (see
// mymem_last_error) if `sep` is empty.
//   MySplit it = mystr_split_begin();
//   MyPos start;
//   uint32_t len;
//   while (mystr_split_next(line, ",", &it, &start, &len)) {
//       printf("%.*s\n", (int)len, mystr_cstr(line) + start.v);
//   }
uint32_t mystr_split_next(const MyStr* s, const char* sep, MySplit* it,
                          MyPos* start, uint32_t* len);

// --- Making new strings from old ones ----------------------------------------

// The `n` strings of `parts` one after another, with `sep` between each two
// (NULL or "" for none): one string, sized once and copied once. The empty
// string for n == 0. The failed string (see mystr_ok) if it does not fit.
//   MyStr* csv = mystr_join(arena, fields, n, ",");
MyStr* mystr_join(MyArena* arena, MyStr* const* parts, size_t n,
                  const char* sep);

// One piece of a mystr_concat: `len` bytes at `data` (NUL bytes included as
// they are). `data` may be NULL when `len` is 0.
typedef struct MyStrPiece {
    const void* data;
    size_t len;
} MyStrPiece;

// The `n` pieces one after another, as one new string: the bytes are copied
// once, straight into place. The fastest way to make a string from pieces
// known at the call; a builder is for pieces that arrive one at a time. The
// empty string for n == 0. The failed string (see mystr_ok) if it does not fit.
//   const MyStrPiece parts[] = {{"item ", 5}, {name, name_len}, {";", 1}};
//   MyStr* s = mystr_concat(arena, parts, 3);
MyStr* mystr_concat(MyArena* arena, const MyStrPiece* parts, size_t n);

// A copy of `s` with ASCII letters made upper or lower case. Other bytes,
// including UTF-8 sequences, are copied as they are.
MyStr* mystr_to_upper(MyArena* arena, const MyStr* s);
MyStr* mystr_to_lower(MyArena* arena, const MyStr* s);

// --- Reading numbers ---------------------------------------------------------
//
// The reverse of mystr_from_i64 and friends. The whole string must be the
// number: no white space around it (trim first, with mystr_trim) and nothing
// after it. On success they store the value in `*out` and return 1; else
// they return 0, leave `*out` alone, and mymem_last_error says why: not a
// number, or out of the type's range.
//
// Integers are decimal: an optional sign ('-' only for the signed form, '+'
// for either), then digits. Doubles take what strtod takes ("1.5", "-2e-3",
// "inf", "0x1p4"), in the C locale's form unless the program has called
// setlocale; a value too large for a double fails, one too small becomes
// what strtod makes of it (0 or a denormal).
//   int64_t port = 0;
//   if (!mystr_to_i64(field, &port)) { puts(mymem_last_error()); }
uint32_t mystr_to_i64(const MyStr* s, int64_t* out);
uint32_t mystr_to_u64(const MyStr* s, uint64_t* out);
uint32_t mystr_to_double(const MyStr* s, double* out);

// The same, reading a view: a field from mystr_split or mystr_trim, with no
// copy to a string first.
uint32_t mystr_view_to_i64(const MyStrView* s, int64_t* out);
uint32_t mystr_view_to_u64(const MyStrView* s, uint64_t* out);
uint32_t mystr_view_to_double(const MyStrView* s, double* out);

// --- Interning ---------------------------------------------------------------
//
// An interned string is stored once per arena: interning an equal string
// again returns the existing one. Equality and hash checks still work on
// any string; interning makes them cheap to find. The table is part of the
// arena, so it saves and loads with it, and grows by pushing a bigger one.

// An interned string: one pointer, so a register by value like MyStr*. Its
// own type, not a MyStr*, so `==` is only written between interned strings
// (mystr_interned_eq), where it means equal text; two MyStr* from mystr_new
// compare unequal whatever their bytes. `.s` is the string for everything
// else, and is the failed string if interning failed (see mystr_ok and
// mymem_last_error).
typedef struct MyInterned {
    const MyStr* s;
} MyInterned;

// The one copy of this string in `arena`, making it if it is new.
MyInterned mystr_intern_n(MyArena* arena, const char* s, size_t n);
MyInterned mystr_intern(MyArena* arena, const char* s);

// mystr_intern_n for exactly `n` bytes, with no scan for a NUL inside them:
// the length is already the whole string (see mystr_new_exact).
MyInterned mystr_intern_exact(MyArena* arena, const char* s, size_t n);

// mystr_from_view as the interned string.
MyInterned mystr_intern_view(MyArena* arena, const MyStrView* view);

// 1 if `a` and `b` are the same interned string (the same arena and text),
// else 0. This is the pointer compare interning exists for; two equal texts
// interned in different arenas are not equal.
static inline uint32_t mystr_interned_eq(MyInterned a, MyInterned b) {

    return a.s == b.s;
}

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
// mymem_last_error() says why, as everywhere in mymem and mystr. A builder that
// fails stays failed: later adds return 0 without changing the message, and end
// returns the failed string. So it is enough to check end's result.

MyStrBuilder* mystr_builder_begin(MyArena* arena);

// Storage for a builder the caller owns, usually on the stack: 128 bytes,
// which hold the builder and the first bytes of its string (88 on a 64-bit
// machine). Its contents are private: pass it to mystr_builder_init and use
// the builder that returns. Aligned enough for the builder on any platform.
typedef struct MyStrBuilderStorage {
    uint64_t opaque[16];
} MyStrBuilderStorage;

// A builder in storage the caller owns, instead of in the arena. A short
// string is built in the storage itself, and end makes it in the arena in
// one step, costing its header, bytes and NUL and nothing else; one that
// outgrows the storage moves to the arena and carries on as a builder from
// begin does. Until it moves it takes nothing from the arena, so the arena
// can be used while it is open. Returns the builder, which lives in
// `storage`. Any failure (the arena out of room) shows at the add that
// needed the room, or at end.
//   MyStrBuilderStorage storage;
//   MyStrBuilder* b = mystr_builder_init(&storage, arena);
//   mystr_builder_add_cstr(b, "id=");
//   mystr_builder_add_int(b, n);
//   MyStr* s = mystr_builder_end(b);
MyStrBuilder* mystr_builder_init(MyStrBuilderStorage* storage, MyArena* arena);

uint32_t mystr_builder_add(MyStrBuilder* b, const void* data, size_t n);
uint32_t mystr_builder_add_cstr(MyStrBuilder* b, const char* s);
uint32_t mystr_builder_add_str(MyStrBuilder* b, const MyStr* s);
uint32_t mystr_builder_add_char(MyStrBuilder* b, char c);
uint32_t mystr_builder_add_view(MyStrBuilder* b, const MyStrView* s);

// A number's digits, as mystr_from_i64 / mystr_from_u64 write them.
uint32_t mystr_builder_add_int(MyStrBuilder* b, long long v);
uint32_t mystr_builder_add_uint(MyStrBuilder* b, uint64_t v);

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
uint32_t mystr_builder_reserve(MyStrBuilder* b, size_t n);
uint32_t mystr_builder_add_fmt(MyStrBuilder* b, const char* fmt, ...)
    MYMEM_PRINTF_LIKE(2, 3);

// The bytes added so far, as a string (NUL-terminated in place). The failed
// string, with mymem_last_error set, if the builder could not add something or
// the string does not fit. Either way, the builder is finished: do not use it
// again.
MyStr* mystr_builder_end(MyStrBuilder* b);

// --- Replacing, cutting and more searching ---------------------------------

// What a replace looks for and what it puts in its place, as types of their
// own so the two cannot be swapped: a call reads as it runs.
//   mystr_replace_all(arena, s, mystr_this("cat"), mystr_with("dog"));
//   mystr_replace_char(arena, s, mystr_this_char('-'), mystr_with_char('_'));
// One pointer or byte each: passed in a register, as the bare value was.
typedef struct MyThis {
    const char* text;
} MyThis;

typedef struct MyWith {
    const char* text;
} MyWith;

typedef struct MyThisChar {
    char c;
} MyThisChar;

typedef struct MyWithChar {
    char c;
} MyWithChar;

static inline MyThis mystr_this(const char* text) {

    MyThis t;
    t.text = text;
    return t;
}

static inline MyWith mystr_with(const char* text) {

    MyWith w;
    w.text = text;
    return w;
}

static inline MyThisChar mystr_this_char(char c) {

    MyThisChar t;
    t.c = c;
    return t;
}

static inline MyWithChar mystr_with_char(char c) {

    MyWithChar w;
    w.c = c;
    return w;
}

// A copy of `s` with every `what` (left to right, not overlapping) replaced
// by `with`, in `arena`. An empty `what` matches nothing: the copy is `s`.
// One pass when `with` is no longer than `what`, else a count then a pass.
// The failed string (see mystr_ok) if the result does not fit.
MyStr* mystr_replace_all(MyArena* arena, const MyStr* s, MyThis what,
                         MyWith with);

// The same, for the first `what` only.
MyStr* mystr_replace_first(MyArena* arena, const MyStr* s, MyThis what,
                           MyWith with);

// A copy of `s` with every byte `what` replaced by `with`.
MyStr* mystr_replace_char(MyArena* arena, const MyStr* s, MyThisChar what,
                          MyWithChar with);

// Cuts `s` around its first `sep`: `*before` is the text before it, `*after`
// the text after it, and it returns 1. With no `sep` it returns 0, `*before`
// is all of `s` and `*after` is empty. An empty `sep` cuts at the start.
//   MyCut kv;
//   if (mystr_cut(line, "=", &kv)) { use(kv.before, kv.after); }
// The two halves are fields of one struct, not two same-typed out-parameters
// that could be passed the wrong way round.
typedef struct MyCut {
    MyStrView before;
    MyStrView after;
} MyCut;

uint32_t mystr_cut(const MyStr* s, const char* sep, MyCut* out);

// The same around the last `sep`. An empty `sep` cuts at the end.
uint32_t mystr_rcut(const MyStr* s, const char* sep, MyCut* out);

// The words of `s`: the runs between ASCII whitespace (space, \t, \n, \v,
// \f, \r), with none empty. All whitespace gives no words: `*count` is 0
// and the result is a valid pointer. NULL (see mymem_last_error) if the
// views do not fit in `arena`.
MyStrView* mystr_fields(MyArena* arena, const MyStr* s, uint32_t* count);

// The lines of `s`, split at "\n", each with a "\r" at its end dropped. A final
// "\n" ends the last line rather than starting an empty one, and the empty
// string has no lines.
MyStrView* mystr_lines(MyArena* arena, const MyStr* s, uint32_t* count);

// `s` without `prefix` at its start (or without `suffix` at its end), or all
// of `s` if it is not there.
MyStrView mystr_trim_prefix(const MyStr* s, const char* prefix);
MyStrView mystr_trim_suffix(const MyStr* s, const char* suffix);

// `s` with every byte in `set` taken off both ends.
MyStrView mystr_trim_chars(const MyStr* s, const char* set);

// The index of the first byte of `s` not in `set`, of the last byte in
// `set`, and of the last byte not in `set`; MYSTR_NPOS if there is none.
MyPos mystr_find_not_any(const MyStr* s, const char* set);
MyPos mystr_rfind_any(const MyStr* s, const char* set);
MyPos mystr_rfind_not_any(const MyStr* s, const char* set);

// Searches with ASCII letters folded, so "Content-Type" matches
// "content-type". Bytes above 127 must match exactly. An empty needle is
// found at 0, and an empty prefix or suffix always matches.
MyPos mystr_find_nocase(const MyStr* s, const char* needle);
uint32_t mystr_starts_with_nocase(const MyStr* s, const char* prefix);
uint32_t mystr_ends_with_nocase(const MyStr* s, const char* suffix);

// For mystr_split_strs: intern each piece, so equal pieces are one string.
#define MYSTR_SPLIT_INTERN 1u

// The pieces mystr_split gives, each copied out as a string of its own in
// `arena` (interned with MYSTR_SPLIT_INTERN: equal pieces are then one
// string, so their pointers are equal), in an array of `*count` pointers.
// NULL (see mymem_last_error) if `sep` is empty or they do not fit.
MyStr** mystr_split_strs(MyArena* arena, const MyStr* s, const char* sep,
                         uint32_t* count, uint32_t flags);

// --- UTF-8, hex, JSON escapes, padding, natural order ---------------------

// 1 if `s` is well-formed UTF-8 (no overlong forms, surrogates, or code
// points past U+10FFFF), else 0. ASCII runs are checked 32 bytes a step.
uint32_t mystr_utf8_valid(const MyStr* s);

// The number of code points in `s`, if it is valid UTF-8: the bytes that
// are not continuation bytes.
uint32_t mystr_utf8_len(const MyStr* s);

// The code point at `*pos` into `*cp`, with `*pos` moved past it; returns 0
// at the end. A byte that does not start a well-formed sequence gives
// U+FFFD and moves one byte. Start `*pos` at mystr_pos(0). `pos` is a
// MyPos, so it and `cp` cannot be swapped.
//   MyPos pos = mystr_pos(0);
//   uint32_t cp = 0;
//   while (mystr_utf8_next(s, &pos, &cp)) { ... }
uint32_t mystr_utf8_next(const MyStr* s, MyPos* pos, uint32_t* cp);

// The bytes of `s` as lowercase hex, two digits each. mystr_from_hex reads
// it back (either case); The failed string (see mystr_ok) for an odd length or
// a byte that is not a hex digit.
MyStr* mystr_to_hex(MyArena* arena, const MyStr* s);
MyStr* mystr_from_hex(MyArena* arena, const MyStr* s);

// `s` as the text between the quotes of a JSON string: '"', '\\' and the
// bytes below 0x20 escaped (\b \f \n \r \t, else \u00XX). Other bytes,
// UTF-8 included, are copied as they are.
MyStr* mystr_escape_json(MyArena* arena, const MyStr* s);

// The text between a JSON string's quotes with its escapes undone, \uXXXX
// (and surrogate pairs) as UTF-8. The failed string (see mystr_ok) for a bad
// escape or a lone surrogate.
MyStr* mystr_unescape_json(MyArena* arena, const MyStr* s);

// A width in bytes, a type of its own so a pad's width and fill byte
// cannot be swapped (each would convert to the other as plain integers).
typedef struct MyWidth {
    uint32_t v;
} MyWidth;

static inline MyWidth mystr_width(uint32_t v) {

    MyWidth w;
    w.v = v;
    return w;
}

// `s` made `width` bytes long with `fill` before it (pad_left, so it is
// right-aligned) or after it (pad_right). A copy if it is already as long.
//   mystr_pad_left(arena, s, mystr_width(8), '0');
MyStr* mystr_pad_left(MyArena* arena, const MyStr* s, MyWidth width, char fill);
MyStr* mystr_pad_right(MyArena* arena, const MyStr* s, MyWidth width,
                       char fill);

// `s`, `times` times over.
MyStr* mystr_repeat(MyArena* arena, const MyStr* s, uint32_t times);

// Natural order: as mystr_cmp, but runs of digits compare as numbers, so
// "file9" sorts before "file10". Equal numbers with more leading zeros sort
// after ("a1" < "a01"), only when nothing else differs. -1, 0 or 1.
int mystr_cmp_natural(const MyStr* a, const MyStr* b);

// --- Base64, URL encoding, edit distance, wrapping, reversing --------------

// The bytes of `s` as standard base64 (A-Z a-z 0-9 + /, '=' padded).
// mystr_from_base64 reads padded base64 back; the failed string (see mystr_ok)
// for a length not a multiple of 4, a byte outside the alphabet, or bad
// padding.
MyStr* mystr_to_base64(MyArena* arena, const MyStr* s);
MyStr* mystr_from_base64(MyArena* arena, const MyStr* s);

// Percent-encoding (RFC 3986): every byte but A-Z a-z 0-9 - . _ ~ as %XX.
// mystr_url_decode turns each %XX back (either case) and leaves '+' as it
// is; the failed string for a '%' without two hex digits after it.
MyStr* mystr_url_encode(MyArena* arena, const MyStr* s);
MyStr* mystr_url_decode(MyArena* arena, const MyStr* s);

// The Levenshtein distance between `a` and `b`, in bytes: the fewest
// inserts, deletes and substitutions that make one the other. Bit-parallel
// (Myers) when the shorter, past their common prefix and suffix, is 64
// bytes or less; otherwise one row of the table is pushed in `arena` and
// given back. MYSTR_NPOS if that row does not fit.
uint32_t mystr_edit_distance(MyArena* arena, const MyStr* a, const MyStr* b);

// A copy of `s` wrapped at `width`: the space before each word that would
// take a line past `width` bytes becomes a '\n'. A longer word keeps a line
// of its own, and existing newlines are kept.
MyStr* mystr_wrap(MyArena* arena, const MyStr* s, uint32_t width);

// The bytes of `s` in reverse order (bytes: a UTF-8 character comes out
// with its bytes reversed too).
MyStr* mystr_reverse(MyArena* arena, const MyStr* s);

#ifdef __cplusplus
}
#endif

// C++17 and later: a string as a std::string_view, its length read from the
// head. std::string_view(mystr_cstr(s)) would scan the bytes for the NUL to
// find the same length; this is one load, whatever the length.
#if defined(__cplusplus) &&                                                    \
    (__cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L))
#include <string_view>
inline std::string_view mystr_sv(const MyStr* s) {

    return std::string_view(mystr_cstr(s), MYSTR_HEAD(s)->len);
}
#endif
