/* sort_example.c - Sorting strings in the order you choose.
 *
 * mystr_sort_by sorts an array of MyStr* with a compare function you write:
 * the callback gets two strings and returns negative, 0 or positive as the
 * first sorts before, equal to, or after the second, just as qsort's does,
 * but typed, so no void* casts.
 *
 * mystr_sort, with no callback, uses mystr_cmp's order: shorter strings
 * first, then bytes. That is fast and right for grouping and lookup, but it
 * is not alphabetical ("fig" comes before "apple"). For the orders people
 * read, pass a callback, as below:
 *
 *   1. ascending,  case-sensitive    ("Apple" < "Banana" < "apple")
 *   2. descending, case-sensitive
 *   3. ascending,  case-insensitive  ("apple" next to "Apple")
 *   4. descending, case-insensitive
 *
 * The callbacks use only mystr_cstr and mystr_len: a MyStr is opaque, and
 * those are all a compare needs. This program checks every result, so it
 * fails (as a test) if an order is ever wrong.
 */
#include "mystr.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* --- The callbacks ------------------------------------------------------- */

/* Byte order, as strcmp gives it: the first differing byte decides, and a
 * string that is a prefix of the other comes first. In ASCII every capital
 * letter sorts before every small one, so "Zebra" < "apple". */
static int ascending(const MyStr* a, const MyStr* b) {

    const uint32_t la = mystr_len(a);
    const uint32_t lb = mystr_len(b);
    const int order = memcmp(mystr_cstr(a), mystr_cstr(b), la < lb ? la : lb);
    if (order != 0) {
        return order;
    }
    return (la > lb) - (la < lb);
}

/* The same order backwards: swap the arguments. */
static int descending(const MyStr* a, const MyStr* b) {

    return ascending(b, a);
}

/* Letters compared as if both were lower case, so "apple" and "Apple" sit
 * together. When two strings differ only in case they are equal by that
 * rule, and mystr_sort_by is not stable (equal strings may come out in
 * either order), so the case-sensitive order breaks the tie: the result is
 * then the same on every run. */
static int ascending_nocase(const MyStr* a, const MyStr* b) {

    const char* x = mystr_cstr(a);
    const char* y = mystr_cstr(b);
    const uint32_t la = mystr_len(a);
    const uint32_t lb = mystr_len(b);
    const uint32_t n = la < lb ? la : lb;
    for (uint32_t i = 0; i < n; ++i) {
        const int cx = tolower((unsigned char)x[i]);
        const int cy = tolower((unsigned char)y[i]);
        if (cx != cy) {
            return cx - cy;
        }
    }
    if (la != lb) {
        return la < lb ? -1 : 1;
    }
    return ascending(a, b); /* only case differs: capitals first */
}

static int descending_nocase(const MyStr* a, const MyStr* b) {

    return ascending_nocase(b, a);
}

/* --- Running and checking them ------------------------------------------- */

static const char* const words[] = {
    "banana", "Apple", "cherry", "apple", "Banana", "fig", "Cherry", "date"};
enum { WORD_COUNT = sizeof words / sizeof words[0] };

/* Sort a fresh copy of the words with `cmp`, print it, and compare it with
 * `want`. Returns 1 if the order is right. */
static int sort_and_check(MyArena* arena, const char* title, MyStrCmp cmp,
                          const char* const want[WORD_COUNT]) {

    MyStr* strs[WORD_COUNT];
    for (int i = 0; i < WORD_COUNT; ++i) {
        strs[i] = mystr_new(arena, words[i]);
    }
    mystr_sort_by(strs, WORD_COUNT, cmp);

    int ok = 1;
    printf("\n%s\n   ", title);
    for (int i = 0; i < WORD_COUNT; ++i) {
        printf(" %s", mystr_cstr(strs[i]));
        if (strcmp(mystr_cstr(strs[i]), want[i]) != 0) {
            ok = 0;
        }
    }
    printf("%s\n", ok ? "" : "   <-- WRONG ORDER");
    return ok;
}

int main(void) {

    MyArena* arena = mymem_arena_create(4096);
    if (arena == NULL) {
        return 1;
    }

    static const char* const up[WORD_COUNT] = {"Apple",
                                               "Banana",
                                               "Cherry",
                                               "apple",
                                               "banana",
                                               "cherry",
                                               "date",
                                               "fig"};
    static const char* const down[WORD_COUNT] = {"fig",
                                                 "date",
                                                 "cherry",
                                                 "banana",
                                                 "apple",
                                                 "Cherry",
                                                 "Banana",
                                                 "Apple"};
    static const char* const up_nocase[WORD_COUNT] = {"Apple",
                                                      "apple",
                                                      "Banana",
                                                      "banana",
                                                      "Cherry",
                                                      "cherry",
                                                      "date",
                                                      "fig"};
    static const char* const down_nocase[WORD_COUNT] = {"fig",
                                                        "date",
                                                        "cherry",
                                                        "Cherry",
                                                        "banana",
                                                        "Banana",
                                                        "apple",
                                                        "Apple"};

    int ok = 1;
    ok &= sort_and_check(arena, "1. Ascending, case-sensitive", ascending, up);
    ok &= sort_and_check(
        arena, "2. Descending, case-sensitive", descending, down);
    ok &= sort_and_check(
        arena, "3. Ascending, case-insensitive", ascending_nocase, up_nocase);
    ok &= sort_and_check(arena,
                         "4. Descending, case-insensitive",
                         descending_nocase,
                         down_nocase);

    /* For comparison: no callback, mystr_cmp's order, shortest first. */
    MyStr* strs[WORD_COUNT];
    for (int i = 0; i < WORD_COUNT; ++i) {
        strs[i] = mystr_new(arena, words[i]);
    }
    mystr_sort(strs, WORD_COUNT);
    printf("\n5. mystr_sort, no callback: by length, then bytes\n   ");
    for (int i = 0; i < WORD_COUNT; ++i) {
        printf(" %s", mystr_cstr(strs[i]));
    }
    printf("\n");

    mymem_arena_destroy(arena);
    return ok ? 0 : 1;
}
