/* string_example.c - A tour of mystr's strings.
 *
 * A MyStr is immutable once made: a length, a hash, the arena it belongs
 * to, then its bytes and a NUL. Because it holds no pointers, an arena of
 * them saves to a file and loads back with the same offsets -- which is
 * how you find a string again after a load: by its offset, never by its
 * address.
 *
 * (Real code should check for NULL and for a 0 return, since an arena never
 * grows and a push can fail. The examples skip that to stay short.)
 */
#include "mystr.h"

#include <stdio.h>
#include <string.h>

#define FILE_NAME "string_example.bin"

/* --- 1. Making strings ---------------------------------------------------
 *
 * Every constructor takes the arena to put the string in. Nothing is
 * freed: the string lives until the arena is cleared or destroyed. */
static void make_strings(MyArena* arena) {

    MyStr* greeting = mystr_new(arena, "hello");
    MyStr* cut = mystr_new_n(arena, "abcdef", 3); /* "abc", like strndup */
    MyStr* made = mystr_fmt(arena, "%s, item %03d", mystr_cstr(greeting), 7);

    printf("    new:      \"%s\" (%u bytes)\n",
           mystr_cstr(greeting),
           mystr_len(greeting));
    printf("    new_n:    \"%s\"\n", mystr_cstr(cut));
    printf("    fmt:      \"%s\"\n", mystr_cstr(made));

    /* cstr is always NUL-terminated, so any C function takes it: */
    printf("    strlen(cstr) = %lu, same as mystr_len + 0\n",
           (unsigned long)strlen(mystr_cstr(made)));
}

/* --- 2. Comparing --------------------------------------------------------
 *
 * eq and cmp look at the bytes; hash is computed once and kept, so
 * repeated use (in a table, say) costs nothing. */
static void compare(MyArena* arena) {

    MyStr* a = mystr_new(arena, "apple");
    MyStr* b = mystr_new(arena, "apple");
    MyStr* c = mystr_new(arena, "apricot");

    printf("    \"%s\" == \"%s\": %s\n",
           mystr_cstr(a),
           mystr_cstr(b),
           mystr_eq(a, b) ? "yes" : "no");
    printf("    \"%s\" <  \"%s\": %s\n",
           mystr_cstr(a),
           mystr_cstr(c),
           mystr_cmp(a, c) < 0 ? "yes" : "no");
    printf("    hash equal for equal text: %s\n",
           mystr_hash(a) == mystr_hash(b) ? "yes" : "no");
}

/* --- 3. Borrowing the bytes ----------------------------------------------
 *
 * mystr_slice makes a MyStrView, a pointer-and-length view, without copying
 * the string. Use it to pass a string anywhere that takes bytes. */
static void borrow(MyArena* arena) {

    MyStr* s = mystr_new(arena, "borrowed");
    MyStrView view = mystr_slice(s);

    printf("    view of \"%.*s\": %u bytes\n",
           (int)view.len,
           (const char*)view.data,
           view.len);
}

/* --- 4. Interning --------------------------------------------------------
 *
 * An interned string is stored once per arena: asking again for the same
 * bytes returns the same MyInterned, so mystr_interned_eq is enough. Handy
 * for keys read many times (tokens, field names, tags). */
static void intern(MyArena* arena) {

    const MyInterned first = mystr_intern(arena, "content-type");
    const MyInterned again = mystr_intern(arena, "content-type"); //-V656
    const MyInterned other = mystr_intern(arena, "content-length");

    printf("    same bytes -> same pointer: %s\n",
           mystr_interned_eq(first, again) ? "yes" : "no");
    printf("    different text -> different pointer: %s\n",
           !mystr_interned_eq(first, other) ? "yes" : "no");
}

/* --- 5. Saving and loading -----------------------------------------------
 *
 * A string holds no pointers, so saving the arena is enough. After load,
 * the offsets are the same; the addresses are not. That is why a string is
 * found again with mystr_at, not with a saved MyStr*. */
static void save_and_load(MyArena* arena) {

    MyStr* s = mystr_new(arena, "persisted");
    const MyOffset offset = mystr_offset_of(arena, s);

    mymem_arena_save(arena, FILE_NAME);

    MyArena* loaded = mymem_arena_create(mymem_arena_get_capacity(arena));
    mymem_arena_load(loaded, FILE_NAME);
    const MyStr* back = mystr_at(loaded, offset);

    printf("    saved at offset %u; after load \"%s\" (%s)\n",
           offset.v,
           mystr_cstr(back),
           back == s ? "same address (unlikely)" : "a new address, same text");
    remove(FILE_NAME);
    mymem_arena_destroy(loaded);
}

int main(void) {

    MyArena* arena = mymem_arena_create(4096);

    if (arena == NULL) {
        return 1;
    }
    printf("\n1. Making strings\n");
    make_strings(arena);
    printf("\n2. Comparing\n");
    compare(arena);
    printf("\n3. Borrowing the bytes\n");
    borrow(arena);
    printf("\n4. Interning\n");
    intern(arena);
    printf("\n5. Saving and loading\n");
    save_and_load(arena);

    /* One arena, one free: every string goes at once. */
    mymem_arena_destroy(arena);
    return 0;
}
