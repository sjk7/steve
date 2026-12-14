/* string_functions_example.c - Searching, cutting up, changing and parsing
 * strings: one short use of each function, with what it gives.
 *
 * Every result is also checked, so this runs as a test (CHECK below) and
 * exits non-zero if a function stops doing what its line here says.
 *
 * The views (MyStrView) copy nothing: they point into the string they came
 * from. Make a string from one (mystr_from_slice) to keep it.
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

/* A view is not NUL-terminated: print it with %.*s. */
static void show(const char* what, MyStrView v) {

    printf("    %-22s \"%.*s\"\n", what, (int)v.len, (const char*)v.data);
}

static int view_is(MyStrView v, const char* want) {

    return v.len == strlen(want) && memcmp(v.data, want, strlen(want)) == 0;
}

/* --- 1. Comparing ---------------------------------------------------------
 *
 * mystr_cmp is byte order, as strcmp gives ("abc" before "b"). mystr_cmp_len
 * is length first (fast, groups by length: "b" before "abc"). The nocase
 * forms fold A-Z. */
static void comparing(MyArena* arena) {

    MyStr* cmd = mystr_new(arena, "quit");
    MyStr* b = mystr_new(arena, "b");
    MyStr* abc = mystr_new(arena, "abc");
    MyStr* shout = mystr_new(arena, "QUIT");

    printf("  comparing\n");
    printf("    eq_cstr(cmd, \"quit\")   %u\n", mystr_eq_cstr(cmd, "quit"));
    printf("    cmp(b, abc)            %s\n",
           mystr_cmp(b, abc) < 0 ? "b first" : "abc first (a < b)");
    printf("    cmp_len(b, abc)        %s\n",
           mystr_cmp_len(b, abc) < 0 ? "b first (shorter)" : "abc first");
    printf("    eq_nocase(quit, QUIT)  %u\n", mystr_eq_nocase(cmd, shout));
    CHECK(mystr_eq_cstr(cmd, "quit"));
    CHECK(mystr_cmp(b, abc) > 0);
    CHECK(mystr_cmp_len(b, abc) < 0);
    CHECK(mystr_eq_nocase(cmd, shout));
    CHECK(mystr_cmp_nocase(shout, abc) > 0);

    /* All four fit mystr_sort_by. */
    MyStr* fruit[] = {mystr_new(arena, "pear"),
                      mystr_new(arena, "Apple"),
                      mystr_new(arena, "fig")};
    mystr_sort_by(fruit, 3, mystr_cmp_nocase);
    printf("    sort_by(cmp_nocase)    %s %s %s\n",
           mystr_cstr(fruit[0]),
           mystr_cstr(fruit[1]),
           mystr_cstr(fruit[2]));
    CHECK(mystr_eq_cstr(fruit[0], "Apple") && mystr_eq_cstr(fruit[1], "fig"));
}

/* --- 2. Searching ---------------------------------------------------------
 *
 * Positions are byte offsets; MYSTR_NPOS means not found. */
static void searching(MyArena* arena) {

    MyStr* path = mystr_new(arena, "/usr/local/lib/libmystr.a");

    printf("  searching \"%s\"\n", mystr_cstr(path));
    printf("    find(\"lib\")            %u\n", mystr_find(path, "lib").v);
    printf("    find_from(12, \"lib\")   %u\n",
           mystr_find_from(path, mystr_pos(12), "lib").v);
    printf("    rfind(\"lib\")           %u\n", mystr_rfind(path, "lib").v);
    printf("    find_char('/')         %u\n", mystr_find_char(path, '/').v);
    printf("    rfind_char('/')        %u\n", mystr_rfind_char(path, '/').v);
    printf("    find_any(\"._\")         %u\n", mystr_find_any(path, "._").v);
    printf("    contains(\"local\")      %u\n", mystr_contains(path, "local"));
    printf("    starts_with(\"/usr\")    %u\n",
           mystr_starts_with(path, "/usr"));
    printf("    ends_with(\".a\")        %u\n", mystr_ends_with(path, ".a"));
    printf("    count(\"l\")             %u\n", mystr_count(path, "l"));
    printf("    find(\"bin\") == NPOS    %d\n",
           mystr_find(path, "bin").v == MYSTR_NPOS);
    CHECK(mystr_find(path, "lib").v == 11);
    CHECK(mystr_find_from(path, mystr_pos(12), "lib").v == 15);
    CHECK(mystr_rfind(path, "lib").v == 15);
    CHECK(mystr_find_char(path, '/').v == 0);
    CHECK(mystr_rfind_char(path, '/').v == 14);
    CHECK(mystr_find_any(path, "._").v == 23);
    CHECK(mystr_contains(path, "local"));
    CHECK(mystr_starts_with(path, "/usr"));
    CHECK(mystr_ends_with(path, ".a"));
    CHECK(mystr_count(path, "l") == 4);
    CHECK(mystr_find(path, "bin").v == MYSTR_NPOS);
}

/* --- 3. Pieces: substrings, trimming, splitting --------------------------- */
static void pieces(MyArena* arena) {

    MyStr* file = mystr_new(arena, "report.final.pdf");
    const uint32_t dot = mystr_rfind_char(file, '.').v;

    printf("  pieces\n");
    /* A view to the end (MYSTR_NPOS), and a copy that is a string. */
    MyStrView ext = mystr_sub(file, mystr_pos(dot + 1), MYSTR_TO_END);
    MyStr* stem = mystr_substr(arena, file, mystr_pos(0), dot);
    show("sub(dot+1, NPOS)", ext);
    printf("    %-22s \"%s\"\n", "substr(0, dot)", mystr_cstr(stem));
    CHECK(view_is(ext, "pdf"));
    CHECK(mystr_eq_cstr(stem, "report.final"));
    CHECK(mystr_sub(file, mystr_pos(99), 1).len ==
          0); /* past the end is empty */

    /* A view kept as a string, or as the one interned copy. */
    MyStr* kept = mystr_new_exact(arena, (const char*)ext.data, ext.len);
    const MyInterned interned = mystr_intern_exact(
        arena, (const char*)ext.data, ext.len);
    CHECK(mystr_eq_cstr(kept, "pdf"));
    CHECK(interned.s == mystr_intern(arena, "pdf").s);

    MyStr* line = mystr_new(arena, "   name = value \n");
    show("trim", mystr_trim(line));
    show("trim_left", mystr_trim_left(line));
    show("trim_right", mystr_trim_right(line));
    CHECK(view_is(mystr_trim(line), "name = value"));
    CHECK(view_is(mystr_trim_left(line), "name = value \n"));
    CHECK(view_is(mystr_trim_right(line), "   name = value"));

    /* split gives every field at once; slice_trim tidies one. */
    MyStr* csv = mystr_new(arena, "alice, 30 ,,London");
    uint32_t n = 0;
    MyStrView* fields = mystr_split(arena, csv, ",", &n);
    printf("    split(\",\") gives %u fields\n", n);
    for (uint32_t i = 0; i < n; ++i) {
        show("  field, trimmed", mystr_slice_trim(&fields[i]));
    }
    CHECK(n == 4);
    CHECK(view_is(mystr_slice_trim(&fields[1]), "30"));
    CHECK(fields[2].len == 0);

    /* split_next walks the same fields with no allocation at all. */
    MySplit pos = mystr_split_begin();
    MyPos start = mystr_pos_none();
    uint32_t len = 0;
    uint32_t walked = 0;
    printf("    split_next:");
    while (mystr_split_next(csv, ",", &pos, &start, &len)) {
        printf(" [%.*s]", (int)len, mystr_cstr(csv) + start.v);
        ++walked;
    }
    printf("\n");
    CHECK(walked == n);
}

/* --- 4. New strings from old ---------------------------------------------- */
static void making(MyArena* arena) {

    MyStr* parts[] = {mystr_new(arena, "usr"),
                      mystr_new(arena, "local"),
                      mystr_new(arena, "bin")};
    MyStr* joined = mystr_join(arena, parts, 3, "/");
    MyStr* up = mystr_to_upper(arena, joined);
    MyStr* down = mystr_to_lower(arena, mystr_new(arena, "Hello, World"));

    printf("  making\n");
    printf("    join(\"/\")              \"%s\"\n", mystr_cstr(joined));
    printf("    to_upper               \"%s\"\n", mystr_cstr(up));
    printf("    to_lower               \"%s\"\n", mystr_cstr(down));
    CHECK(mystr_eq_cstr(joined, "usr/local/bin"));
    CHECK(mystr_eq_cstr(up, "USR/LOCAL/BIN"));
    CHECK(mystr_eq_cstr(down, "hello, world"));
}

/* --- 5. Reading numbers ----------------------------------------------------
 *
 * The whole string must be the number. On failure the value is left alone
 * and mymem_last_error says why. */
static void numbers(MyArena* arena) {

    int64_t port = 0;
    uint64_t big = 0;
    double ratio = 0;

    printf("  numbers\n");
    CHECK(mystr_to_i64(mystr_new(arena, "-8080"), &port) && port == -8080);
    CHECK(mystr_to_u64(mystr_new(arena, "18446744073709551615"), &big));
    CHECK(mystr_to_double(mystr_new(arena, "0.25"), &ratio) && //-V550
          ratio == 0.25);                                      //-V550
    printf("    to_i64(\"-8080\")        %lld\n", (long long)port);
    printf("    to_u64(\"1844...615\")   %llu\n", (unsigned long long)big);
    printf("    to_double(\"0.25\")      %g\n", ratio);

    CHECK(!mystr_to_i64(mystr_new(arena, "12abc"), &port));
    printf("    to_i64(\"12abc\") fails: %s\n", mymem_last_error());
    CHECK(!mystr_to_u64(mystr_new(arena, "99999999999999999999"), &big));
    printf("    to_u64(too big) fails: %s\n", mymem_last_error());

    /* The slice forms read fields straight out of a split. */
    MyStr* row = mystr_new(arena, "7,2.5,-1");
    uint32_t n = 0;
    MyStrView* f = mystr_split(arena, row, ",", &n);
    uint64_t count = 0;
    double price = 0;
    int64_t delta = 0;
    CHECK(n == 3);
    CHECK(mystr_slice_to_u64(&f[0], &count) && count == 7);
    CHECK(mystr_slice_to_double(&f[1], &price) && price == 2.5); //-V550
    CHECK(mystr_slice_to_i64(&f[2], &delta) && delta == -1);
    printf("    fields of \"%s\":     %llu, %g, %lld\n",
           mystr_cstr(row),
           (unsigned long long)count,
           price,
           (long long)delta);
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        fprintf(stderr, "%s\n", mymem_last_error());
        return 1;
    }
    comparing(arena);
    searching(arena);
    pieces(arena);
    making(arena);
    numbers(arena);
    mymem_arena_destroy(arena);
    if (failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
