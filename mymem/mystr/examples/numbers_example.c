/* numbers_example.c - Numbers to strings.
 *
 * mystr_from_i32, _u32, _i64 and _u64 write an integer's digits straight
 * into a new string: no format string to parse, no buffer to size. They
 * give exactly what printf's %d / %u / %lld / %llu would, and are faster,
 * because they do only that. mystr_from_float is printf's "%f".
 *
 * Inside a builder, mystr_builder_add_int and _add_uint add the same digits
 * to the string being built, with no string of their own in between.
 *
 * Use the 32-bit forms for 32-bit values: on 32-bit machines their
 * arithmetic is cheaper, and on 64-bit machines it costs no more.
 *
 * This program checks every result against snprintf, so it fails (as a
 * test) if they ever disagree.
 */
#include "mystr.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

/* Print a result next to what snprintf made, and check they match. */
static void show(const char* call, const MyStr* s, const char* want) {

    printf("    %-34s \"%s\"\n", call, mystr_cstr(s));
    check(mystr_ok(s) && strcmp(mystr_cstr(s), want) == 0, call);
}

/* --- 1. Each width and sign, including the extremes ------------------------
 *
 * The extremes are where hand-written conversions usually go wrong: the
 * most negative value has no positive counterpart of the same type. */
static void extremes(MyArena* arena) {

    char want[32];
    snprintf(want, sizeof want, "%" PRId32, INT32_MIN);
    show("mystr_from_i32(INT32_MIN)", mystr_from_i32(arena, INT32_MIN), want);
    snprintf(want, sizeof want, "%" PRIu32, UINT32_MAX);
    show("mystr_from_u32(UINT32_MAX)", mystr_from_u32(arena, UINT32_MAX), want);
    snprintf(want, sizeof want, "%" PRId64, INT64_MIN);
    show("mystr_from_i64(INT64_MIN)", mystr_from_i64(arena, INT64_MIN), want);
    snprintf(want, sizeof want, "%" PRIu64, UINT64_MAX);
    show("mystr_from_u64(UINT64_MAX)", mystr_from_u64(arena, UINT64_MAX), want);
    show("mystr_from_i32(0)", mystr_from_i32(arena, 0), "0");
    show("mystr_from_i64(-7)", mystr_from_i64(arena, -7), "-7");
}

/* --- 2. Floating point -----------------------------------------------------
 *
 * mystr_from_float is "%f": six decimals. For any other format, use
 * mystr_fmt, which takes printf's formats. */
static void floats(MyArena* arena) {

    char want[64];
    snprintf(want, sizeof want, "%f", 3.25);
    show("mystr_from_float(3.25)", mystr_from_float(arena, 3.25), want);
    snprintf(want, sizeof want, "%.2f", 2.0 / 3.0);
    show("mystr_fmt(\"%.2f\", 2.0 / 3.0)",
         mystr_fmt(arena, "%.2f", 2.0 / 3.0),
         want);
}

/* --- 3. Numbers inside a bigger string ------------------------------------
 *
 * Making each number a string and then joining them would leave the
 * pieces behind in the arena. A builder adds the digits where they go. */
static void in_a_builder(MyArena* arena) {

    const int64_t balance = -1250;
    const uint64_t bytes = 5000000000u;

    mymem_arena_clear(arena);
    MyStrBuilderStorage storage;
    MyStrBuilder* b = mystr_builder_init(&storage, arena);
    mystr_builder_add_cstr(b, "balance=");
    mystr_builder_add_int(b, balance);
    mystr_builder_add_cstr(b, " bytes=");
    mystr_builder_add_uint(b, bytes);
    const MyStr* line = mystr_builder_end(b);

    char want[64];
    snprintf(want,
             sizeof want,
             "balance=%" PRId64 " bytes=%" PRIu64,
             balance,
             bytes);
    show("builder with add_int and add_uint", line, want);
    check(mymem_arena_get_used(arena) < 64,
          "only the finished string is in the arena");
}

/* --- 4. Every value in a range ---------------------------------------------
 *
 * Not something to do in a program: a check that the fast digits agree
 * with snprintf at every length, from one digit to nine, both signs. */
static void sweep(MyArena* arena) {

    int checked = 0;
    char want[32];
    for (int64_t v = 1; v <= 1000000000; v = v * 10 + 7) {
        for (int sign = -1; sign <= 1; sign += 2) {
            const int64_t x = v * sign;
            mymem_arena_clear(arena);
            snprintf(want, sizeof want, "%" PRId64, x);
            check(strcmp(mystr_cstr(mystr_from_i64(arena, x)), want) == 0,
                  "from_i64 agrees with snprintf");
            snprintf(want, sizeof want, "%" PRId32, (int32_t)x);
            check(strcmp(mystr_cstr(mystr_from_i32(arena, (int32_t)x)), want) ==
                      0,
                  "from_i32 agrees with snprintf");
            ++checked;
        }
    }
    printf("    %d values, each as i32 and i64: all agree with snprintf\n",
           checked);
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        return 1;
    }
    printf("\n1. Each width and sign, including the extremes\n");
    extremes(arena);
    printf("\n2. Floating point\n");
    floats(arena);
    printf("\n3. Numbers inside a bigger string\n");
    in_a_builder(arena);
    printf("\n4. Every length of number, against snprintf\n");
    sweep(arena);

    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
