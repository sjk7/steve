/* split_example.c - Splitting strings in plain C with mystr.
 *
 * Two ways to cut a string at a separator:
 *
 *   mystr_split       every piece at once, as an array of views in an arena
 *   mystr_split_next  one piece at a time, with no allocation at all
 *
 * A view (MyStrView) is a pointer and a length into the string it came from:
 * nothing is copied, and it is not NUL-terminated, so print it with %.*s.
 * It lives as long as the string does. To keep a piece on its own, make a
 * string from it with mystr_from_slice.
 *
 * Every result is checked, so this also runs as a test.
 */
#include "mystr.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

/* Does view `v` hold exactly the text `want`? */
static int view_is(MyStrView v, const char* want) {

    return v.len == strlen(want) && memcmp(v.data, want, v.len) == 0;
}

/* --- 1. Every field at once ---------------------------------------------- */
static void split_all(MyArena* arena) {

    printf("1. mystr_split: every field at once\n");
    const MyStr* line = mystr_new(arena, "alice,30,London");

    uint32_t n = 0;
    MyStrView* fields = mystr_split(arena, line, ",", &n);
    CHECK(fields != NULL && n == 3);
    for (uint32_t i = 0; i < n; ++i) {
        printf("    field %u: \"%.*s\"\n",
               i,
               (int)fields[i].len,
               (const char*)fields[i].data);
    }
    CHECK(view_is(fields[0], "alice"));
    CHECK(view_is(fields[1], "30"));
    CHECK(view_is(fields[2], "London"));
}

/* --- 2. Empty fields, and the cases at the edges -------------------------- */
static void edges(MyArena* arena) {

    printf("2. empty fields are kept\n");
    uint32_t n = 0;

    /* Two separators in a row make an empty field between them. */
    MyStrView* f = mystr_split(arena, mystr_new(arena, "a,,b"), ",", &n);
    CHECK(f != NULL && n == 3 && f[1].len == 0);
    printf("    \"a,,b\"  -> %u fields, the middle one empty\n", n);

    /* A trailing separator makes an empty last field. */
    f = mystr_split(arena, mystr_new(arena, "a,b,"), ",", &n);
    CHECK(f != NULL && n == 3 && f[2].len == 0);
    printf("    \"a,b,\"  -> %u fields, the last one empty\n", n);

    /* No separator: one field, the whole string. */
    f = mystr_split(arena, mystr_new(arena, "abc"), ",", &n);
    CHECK(f != NULL && n == 1 && view_is(f[0], "abc"));
    printf("    \"abc\"   -> %u field\n", n);

    /* The empty string is one empty field. */
    f = mystr_split(arena, mystr_new(arena, ""), ",", &n);
    CHECK(f != NULL && n == 1 && f[0].len == 0);
    printf("    \"\"      -> %u empty field\n", n);

    /* An empty separator is an error: NULL, and the reason. */
    f = mystr_split(arena, mystr_new(arena, "abc"), "", &n);
    CHECK(f == NULL);
    printf("    sep \"\"  -> NULL: %s\n", mymem_last_error());
}

/* --- 3. A separator longer than one byte --------------------------------- */
static void long_separator(MyArena* arena) {

    printf("3. a separator of more than one byte\n");
    uint32_t n = 0;
    MyStrView* parts = mystr_split(
        arena, mystr_new(arena, "std::chrono::seconds"), "::", &n);
    CHECK(parts != NULL && n == 3);
    CHECK(view_is(parts[0], "std") && view_is(parts[2], "seconds"));
    printf(
        "    \"std::chrono::seconds\" at \"::\" -> %u parts, last \"%.*s\"\n",
        n,
        (int)parts[2].len,
        (const char*)parts[2].data);
}

/* --- 4. Using the fields: trim, read a number, keep one ------------------ *
 *
 * The slice functions take a MySlice; pass a field as
 * (const MySlice*)&fields[i]. */
static void use_fields(MyArena* arena) {

    printf("4. trimming, parsing and keeping fields\n");
    const MyStr* row = mystr_new(arena, " Bob , 42 , 3.5 ");
    uint32_t n = 0;
    MyStrView* f = mystr_split(arena, row, ",", &n);
    CHECK(f != NULL && n == 3);

    /* Trim: another view, still copying nothing. */
    const MyStrView name = mystr_slice_trim((const MySlice*)&f[0]);
    CHECK(view_is(name, "Bob"));

    /* A number: trim first, as the parsers read every byte they are given. */
    const MyStrView age_text = mystr_slice_trim((const MySlice*)&f[1]);
    int64_t age = 0;
    CHECK(mystr_slice_to_i64((const MySlice*)&age_text, &age) && age == 42);

    const MyStrView score_text = mystr_slice_trim((const MySlice*)&f[2]);
    double score = 0;
    CHECK(mystr_slice_to_double((const MySlice*)&score_text, &score) &&
          score == 3.5);

    /* Keep the name as a string of its own, NUL-terminated. */
    const MyStr* kept = mystr_from_slice(arena, (const MySlice*)&name);
    CHECK(kept != NULL && strcmp(mystr_cstr(kept), "Bob") == 0);

    printf("    name \"%s\", age %lld, score %g\n",
           mystr_cstr(kept),
           (long long)age,
           score);
}

/* --- 5. One field at a time, with no allocation --------------------------- *
 *
 * mystr_split_next gives each piece's start and length in turn. Nothing is
 * pushed into an arena, so it suits a loop over many lines. */
static void split_one_at_a_time(MyArena* arena) {

    printf("5. mystr_split_next: one field at a time\n");
    const MyStr* path = mystr_new(arena, "/usr/local/bin");
    const uint32_t used_before = mymem_arena_get_used(arena);

    uint32_t pos = 0; /* 0 before the first call; leave it alone after */
    uint32_t start = 0;
    uint32_t len = 0;
    uint32_t count = 0;
    while (mystr_split_next(path, "/", &pos, &start, &len)) {
        printf("    piece %u: \"%.*s\"\n",
               count,
               (int)len,
               mystr_cstr(path) + start);
        ++count;
    }
    /* "/usr/local/bin" starts with the separator: an empty first piece. */
    CHECK(count == 4);
    CHECK(mymem_arena_get_used(arena) == used_before); /* nothing pushed */
}

/* --- 6. Lines, then fields: a small CSV ---------------------------------- */
static void csv(MyArena* arena) {

    printf("6. a CSV block: lines, then fields\n");
    const MyStr* text = mystr_new(arena,
                                  "name,qty\n"
                                  "apple,3\n"
                                  "pear,12");
    uint32_t nlines = 0;
    MyStrView* lines = mystr_split(arena, text, "\n", &nlines);
    CHECK(lines != NULL && nlines == 3);

    int64_t total = 0;
    for (uint32_t i = 1; i < nlines; ++i) { /* line 0 is the header */
        /* A line is a view; make it a string to split it in turn. */
        const MyStr* line = mystr_from_slice(arena, (const MySlice*)&lines[i]);
        uint32_t nf = 0;
        MyStrView* f = mystr_split(arena, line, ",", &nf);
        CHECK(f != NULL && nf == 2);
        int64_t qty = 0;
        CHECK(mystr_slice_to_i64((const MySlice*)&f[1], &qty));
        printf("    %.*s: %lld\n",
               (int)f[0].len,
               (const char*)f[0].data,
               (long long)qty);
        total += qty;
    }
    CHECK(total == 15);
    printf("    total: %lld\n", (long long)total);
}

int main(void) {

    MyArena* arena = mymem_arena_create(1 << 16);
    if (arena == NULL) {
        fprintf(stderr, "split_example: %s\n", mymem_last_error());
        return 1;
    }
    split_all(arena);
    edges(arena);
    long_separator(arena);
    use_fields(arena);
    split_one_at_a_time(arena);
    csv(arena);
    mymem_arena_destroy(arena); /* every string and view, in one call */

    if (failures != 0) {
        fprintf(stderr, "split_example: %d check(s) failed\n", failures);
        return 1;
    }
    printf("split_example: all checks passed\n");
    return 0;
}
