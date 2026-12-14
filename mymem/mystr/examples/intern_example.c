/* intern_example.c - What interned strings are, and how to use them well.
 *
 * mystr_new always makes a new string, even if an equal one already exists.
 * mystr_intern makes one only if the arena has no equal string yet; if it
 * has, it returns that one. So within one arena:
 *
 *   - each distinct text is stored once, however often it is interned, and
 *   - two interned strings are equal exactly when their pointers are equal.
 *
 * The second point is the useful one: comparing two interned strings is one
 * pointer compare, whatever their length. Interning pays where the same few
 * texts come up again and again (words, tags, keywords, field names, file
 * extensions), and you then compare, count or look them up.
 *
 * The rules that make it work:
 *   - Compare by pointer only when BOTH strings were interned, in the SAME
 *     arena. A string from mystr_new, or from another arena, is a different
 *     pointer even with the same text: use mystr_eq for those.
 *   - Interning each distinct string costs a hash and a slot in the arena's
 *     table. Text that is mostly unique (ids, log lines, user input) gains
 *     nothing and pays that; use mystr_new for it.
 *   - The table lives in the arena, so it is saved and loaded with it.
 *
 * This program checks each claim it prints, so it fails (as a test) if one
 * ever stops being true.
 */
#include "mystr.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

/* --- 1. One copy, one pointer -------------------------------------------- */
static void one_copy(MyArena* arena) {

    const MyInterned a = mystr_intern(arena, "content-type");
    const MyInterned b = mystr_intern(arena, "content-type"); //-V656
    MyStr* c = mystr_new(arena, "content-type");

    printf("    intern twice: %s pointer\n",
           mystr_interned_eq(a, b) ? "same" : "different");
    printf("    mystr_new:    %s pointer, but mystr_eq says %s\n",
           a.s == c ? "same" : "different",
           mystr_eq(a.s, c) ? "equal" : "not equal");
    check(mystr_interned_eq(a, b) != 0,
          "interning equal text twice gives one string");
    check(a.s != c && mystr_eq(a.s, c), "mystr_new makes its own copy");
}

/* --- 2. Repeated text is stored once ---------------------------------------
 *
 * The same sentence 200 times: 2,600 words, but only 7 distinct ones. */
static const char sentence[] =
    "the cat sat on the mat and the dog sat on the cat ";

/* Split `text` at spaces and copy each word with `copy`. Returns the number
 * of words. */
static int add_words(MyArena* arena, const char* text,
                     MyStr* (*copy)(MyArena*, const char*, size_t)) {

    int count = 0;
    const char* p = text;
    while (*p != '\0') {
        const char* space = strchr(p, ' ');
        const size_t n = space != NULL ? (size_t)(space - p) : strlen(p);
        if (n > 0) {
            copy(arena, p, n);
            ++count;
        }
        p += n + (space != NULL ? 1 : 0);
    }
    return count;
}

/* The same for interning, whose result is a MyInterned. */
static int add_interned(MyArena* arena, const char* text) {

    int count = 0;
    const char* p = text;
    while (*p != '\0') {
        const char* space = strchr(p, ' ');
        const size_t n = space != NULL ? (size_t)(space - p) : strlen(p);
        if (n > 0) {
            mystr_intern_exact(arena, p, n);
            ++count;
        }
        p += n + (space != NULL ? 1 : 0);
    }
    return count;
}

static void stored_once(void) {

    MyArena* copies = mymem_arena_create(MYMEM_MIB);
    MyArena* interned = mymem_arena_create(MYMEM_MIB);
    int words = 0;
    for (int i = 0; i < 200; ++i) {
        words += add_words(copies, sentence, mystr_new_exact);
        add_interned(interned, sentence);
    }
    const uint32_t copy_bytes = mymem_arena_get_used(copies);
    const uint32_t intern_bytes = mymem_arena_get_used(interned);
    printf("    %d words, mystr_new:    %6u bytes\n", words, copy_bytes);
    printf("    %d words, mystr_intern: %6u bytes (7 strings + the table)\n",
           words,
           intern_bytes);
    check(intern_bytes * 10 < copy_bytes, "interning repeats saves space");
    mymem_arena_destroy(copies);
    mymem_arena_destroy(interned);
}

/* --- 3. Keywords compared by pointer ---------------------------------------
 *
 * Intern the keywords once, up front. Then intern each token as it is read,
 * and "is this token `while`?" is `token == kw_while`: no length check, no
 * byte compare, the same cost for a 2-letter word as for a 40-letter one. */
static void keywords(MyArena* arena) {

    const MyInterned kw_if = mystr_intern(arena, "if");
    const MyInterned kw_while = mystr_intern(arena, "while");
    const MyInterned kw_return = mystr_intern(arena, "return");

    static const char* const source[] = {"while",
                                         "x",
                                         "if",
                                         "y",
                                         "return",
                                         "z",
                                         "while",
                                         "if",
                                         "return",
                                         "result",
                                         "iffy",
                                         "whiled"};
    int ifs = 0, whiles = 0, returns = 0, names = 0;
    for (size_t i = 0; i < sizeof source / sizeof source[0]; ++i) {
        const MyInterned token = mystr_intern(arena, source[i]);
        if (mystr_interned_eq(token, kw_if)) {
            ++ifs;
        } else if (mystr_interned_eq(token, kw_while)) {
            ++whiles;
        } else if (mystr_interned_eq(token, kw_return)) {
            ++returns;
        } else {
            ++names;
        }
    }
    printf("    if %d, while %d, return %d, other names %d\n",
           ifs,
           whiles,
           returns,
           names);
    check(ifs == 2 && whiles == 2 && returns == 2 && names == 6,
          "keywords found by pointer");
}

/* --- 4. Where pointer equality does not hold -------------------------------
 *
 * Each arena has its own table, so the same text interned in two arenas is
 * two strings. Compare across arenas, or with strings from mystr_new, with
 * mystr_eq. (It still checks the pointer first, so equal interned strings
 * cost it nothing extra.) */
static void two_arenas(MyArena* arena) {

    MyArena* other = mymem_arena_create(4096);
    const MyInterned here = mystr_intern(arena, "shared");
    const MyInterned there = mystr_intern(other, "shared");
    printf("    same text, two arenas: %s pointer, mystr_eq says %s\n",
           mystr_interned_eq(here, there) ? "same" : "different",
           mystr_eq(here.s, there.s) ? "equal" : "not equal");
    check(!mystr_interned_eq(here, there) && mystr_eq(here.s, there.s),
          "each arena interns separately");
    mymem_arena_destroy(other);
}

/* --- 5. When not to intern -------------------------------------------------
 *
 * 1,000 different ids: nothing repeats, so interning stores every one just
 * as mystr_new does, and adds the table on top. */
static void all_unique(void) {

    MyArena* copies = mymem_arena_create(MYMEM_MIB);
    MyArena* interned = mymem_arena_create(MYMEM_MIB);
    for (int i = 0; i < 1000; ++i) {
        char id[16];
        const int n = snprintf(id, sizeof id, "id-%d", i);
        mystr_new_exact(copies, id, (size_t)n);
        mystr_intern_exact(interned, id, (size_t)n);
    }
    const uint32_t copy_bytes = mymem_arena_get_used(copies);
    const uint32_t intern_bytes = mymem_arena_get_used(interned);
    printf("    1000 unique ids, mystr_new:    %6u bytes\n", copy_bytes);
    printf("    1000 unique ids, mystr_intern: %6u bytes (the table is "
           "pure cost)\n",
           intern_bytes);
    check(intern_bytes > copy_bytes, "interning unique text costs more");
    mymem_arena_destroy(copies);
    mymem_arena_destroy(interned);
}

/* --- 6. Saved and loaded with the arena ------------------------------------
 *
 * The table is in the arena, so after a load the arena still knows its
 * interned strings: interning the same text again returns the loaded copy
 * rather than making a new one. Pointers change on load; save offsets. */
static void save_and_load(void) {

    const char* file = "intern_example.bin";
    MyArena* saved = mymem_arena_create(64u * MYMEM_KIB);
    const MyStr* before = mystr_intern(saved, "content-type").s;
    const MyOffset offset = mystr_offset_of(saved, before);
    check(mymem_arena_save(saved, file) != 0, "save");

    MyArena* loaded = mymem_arena_create(64u * MYMEM_KIB);
    check(mymem_arena_load(loaded, file) != 0, "load");
    const MyStr* at = mystr_at(loaded, offset);
    const MyInterned again = mystr_intern(loaded, "content-type");
    printf("    after load, interning \"content-type\" returns the %s\n",
           again.s == at ? "loaded string" : "a new string");
    check(again.s == at, "the intern table survives save and load");

    remove(file);
    mymem_arena_destroy(saved);
    mymem_arena_destroy(loaded);
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        return 1;
    }
    printf("\n1. One copy, one pointer\n");
    one_copy(arena);
    printf("\n2. Repeated text is stored once\n");
    stored_once();
    printf("\n3. Keywords compared by pointer\n");
    keywords(arena);
    printf("\n4. Each arena interns separately\n");
    two_arenas(arena);
    printf("\n5. When not to intern: text that never repeats\n");
    all_unique();
    printf("\n6. Saved and loaded with the arena\n");
    save_and_load();

    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
