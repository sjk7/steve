/* mystr_test.c - Strings in an arena: creation, length, builders, interning,
 * and that everything survives a save and load.
 */
#include "mystr.h"
#include "mystr_private.h" /* the byte helpers, tested directly */

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/mman.h>
#include <unistd.h>
#endif

#define STR_FILE "mystr_test_arena.bin"

/* mystr_fmt formats common conversions itself and hands the rest to
 * vsnprintf; either way the bytes must be printf's. Each case is checked
 * through mystr_fmt and through a builder's add_fmt, against snprintf. */
static int fmt_fails;
static MyArena* fmt_arena;

#define FMT_SAME(...)                                                          \
    do {                                                                       \
        char ref[600];                                                         \
        snprintf(ref, sizeof ref, __VA_ARGS__);                                \
        MyStr* got = mystr_fmt(fmt_arena, __VA_ARGS__);                        \
        MyStrBuilder* fb = mystr_builder_begin(fmt_arena);                     \
        mystr_builder_add(fb, "<", 1);                                         \
        mystr_builder_add_fmt(fb, __VA_ARGS__);                                \
        mystr_builder_add(fb, ">", 1);                                         \
        MyStr* built = mystr_builder_end(fb);                                  \
        char want[610];                                                        \
        snprintf(want, sizeof want, "<%s>", ref);                              \
        if (!mystr_ok(got) || strcmp(mystr_cstr(got), ref) != 0 ||             \
            mystr_len(got) != strlen(ref) || !mystr_ok(built) ||               \
            strcmp(mystr_cstr(built), want) != 0) {                            \
            fprintf(stderr,                                                    \
                    "fmt differs from snprintf: %s -> '%s' / '%s', "           \
                    "want '%s'\n",                                             \
                    #__VA_ARGS__,                                              \
                    got ? mystr_cstr(got) : "(NULL)",                          \
                    built ? mystr_cstr(built) : "(NULL)",                      \
                    ref);                                                      \
            ++fmt_fails;                                                       \
        }                                                                      \
    } while (0)

static void fmt_matches_printf(void) {

    fmt_arena = mymem_arena_create(MYMEM_MIB);
    assert(fmt_arena != NULL);
    char wide[400];
    memset(wide, 'w', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    FMT_SAME("%s", "");
    FMT_SAME("plain text, no conversions");
    FMT_SAME("item %ld;", 42L);
    FMT_SAME("%d %d %d %d", 0, -1, INT_MAX, INT_MIN);
    FMT_SAME("%i|%5d|%-5d|%05d|%-6d|%1d", 7, -42, -42, -42, 42, 12345);
    FMT_SAME("%u %u", 0u, UINT_MAX);
    FMT_SAME("%x %X %08x %-8X|", 0xBEEFu, 0xBEEFu, 0x1Fu, 0xABu);
    FMT_SAME("%ld %lu %lx", LONG_MIN, ULONG_MAX, ULONG_MAX);
    FMT_SAME("%lld %llu %llX", LLONG_MIN, ULLONG_MAX, ULLONG_MAX);
    FMT_SAME("%zu %zx", (size_t)SIZE_MAX, (size_t)1234);
    FMT_SAME("%zd %td", (ptrdiff_t)-5, (ptrdiff_t)PTRDIFF_MIN);
    FMT_SAME("%jd %ju", (intmax_t)INTMAX_MIN, (uintmax_t)UINTMAX_MAX);
    FMT_SAME("%hd %hu %hhd %hhu", 70000, 70000, 200, 300); //-V576
    FMT_SAME("[%c][%3c][%-3c]", 'a', 'b', 'c');
    FMT_SAME("[%s][%8s][%-8s][%2s]", "abc", "abc", "abc", "abcdef");
    FMT_SAME("100%% sure %%d");
    FMT_SAME("%s-%03d", "item", 7);
    /* Past the 256-byte quick room: the long path. */
    FMT_SAME("%s", wide);
    FMT_SAME("%300d|", 5);
    FMT_SAME("x%-280s|", "left");
    /* Left to vsnprintf: precision, *, +, space, #, floats. */
    FMT_SAME("%.3d %.2s %+d % d %#x %#o %o", 5, "abc", 5, 5, 255u, 8u, 8u);
    FMT_SAME("%*d|%-*d|%.*s", 6, 42, 6, 42, 2, "abc");
    FMT_SAME("%f %.2f %e %g", 1.5, 2.345, 1e10, 0.1);
    FMT_SAME("mixed %d then %f then %s", 1, 2.5, "end");
    mymem_arena_destroy(fmt_arena);
    assert(fmt_fails == 0);
}

/* Interning keeps working when what it pushed is popped: a clear, a pop to
 * below the index, and pops above it (mystr_fmt trims its own room). */
static void intern_survives_pops(void) {

    MyArena* ia = mymem_arena_create(MYMEM_MIB);
    assert(ia != NULL);
    const MyStr* k1 = mystr_intern(ia, "alpha").s;
    assert(mystr_ok(k1) && mystr_interned_eq(mystr_intern(ia, "alpha"),
                                             mystr_intern(ia, "alpha")));

    /* Pops above the index leave it intact: grow the table past several
     * doublings with fmt trims in between, and every key comes back. */
    MyInterned keys[600];
    char name[32];
    for (int i = 0; i < 600; ++i) {
        snprintf(name, sizeof name, "key-%d", i);
        keys[i] = mystr_intern(ia, name);
        assert(mystr_ok(keys[i].s) && strcmp(mystr_cstr(keys[i].s), name) == 0);
        assert(mystr_fmt(ia, "noise %d", i) != NULL);
    }
    for (int i = 0; i < 600; ++i) {
        snprintf(name, sizeof name, "key-%d", i);
        assert(mystr_interned_eq(mystr_intern(ia, name), keys[i]));
        assert(mystr_hash(keys[i].s) != 0);
    }
    assert(mystr_eq(mystr_intern(ia, "alpha").s, k1));

    /* Cleared: interning starts over and is consistent again. */
    mymem_arena_clear(ia);
    const MyInterned k2 = mystr_intern(ia, "alpha");
    assert(mystr_ok(k2.s) && strcmp(mystr_cstr(k2.s), "alpha") == 0);
    assert(mystr_interned_eq(mystr_intern(ia, "alpha"), k2));
    assert(!mystr_interned_eq(mystr_intern(ia, "beta"), k2));

    /* Popped to below an interned string: that string is gone, so it is
     * made again, and found again after that. */
    const MyMark mark = mymem_arena_mark(ia);
    const MyInterned g1 = mystr_intern(ia, "gamma");
    assert(mystr_ok(g1.s));
    assert(mymem_arena_pop_to(ia, mark));
    const MyInterned g2 = mystr_intern(ia, "gamma");
    assert(mystr_ok(g2.s) && strcmp(mystr_cstr(g2.s), "gamma") == 0);
    assert(mystr_interned_eq(mystr_intern(ia, "gamma"), g2));
    mymem_arena_destroy(ia);
}

/* Numbers come out as printf's %lld, %llu and %f, which is what
 * std::to_string is defined as. */
static void numbers_match_printf(void) {

    MyArena* na = mymem_arena_create(64u * MYMEM_KIB);
    assert(na != NULL);
    const long long ints[] = {
        0, 1, -1, 9, 10, -10, 123456789, LLONG_MAX, LLONG_MIN};
    char ref[64];
    for (size_t i = 0; i < sizeof ints / sizeof ints[0]; ++i) {
        snprintf(ref, sizeof ref, "%lld", ints[i]);
        MyStr* got = mystr_from_i64(na, ints[i]);
        assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
        assert(mystr_len(got) == strlen(ref));
        snprintf(ref, sizeof ref, "%llu", (unsigned long long)ints[i]);
        got = mystr_from_u64(na, (unsigned long long)ints[i]);
        assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
    }
    const int32_t i32s[] = {0,
                            1,
                            -1,
                            9,
                            10,
                            -10,
                            99,
                            100,
                            -100,
                            999999999,
                            1000000000,
                            INT32_MAX,
                            INT32_MIN,
                            INT32_MIN + 1};
    for (size_t i = 0; i < sizeof i32s / sizeof i32s[0]; ++i) {
        snprintf(ref, sizeof ref, "%d", (int)i32s[i]);
        MyStr* got = mystr_from_i32(na, i32s[i]);
        assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
        assert(mystr_len(got) == strlen(ref));
        snprintf(ref, sizeof ref, "%u", (uint32_t)(uint32_t)i32s[i]);
        got = mystr_from_u32(na, (uint32_t)i32s[i]);
        assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
    }
    /* Every power of ten and its neighbours, where digit counts change. */
    for (uint32_t p10 = 1; p10 <= 1000000000u; p10 *= 10u) {
        for (uint32_t k = p10 - 1; k <= p10 + 1; ++k) {
            snprintf(ref, sizeof ref, "%u", (uint32_t)k);
            MyStr* got = mystr_from_u32(na, k);
            assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
            snprintf(ref, sizeof ref, "%d", -(int)k);
            got = mystr_from_i32(na, -(int32_t)k);
            assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
        }
        if (p10 == 1000000000u) {
            break;
        }
    }
    snprintf(ref, sizeof ref, "%u", 4294967295u);
    assert(strcmp(mystr_cstr(mystr_from_u32(na, UINT32_MAX)), ref) == 0);
    const double reals[] = {0.0, -0.5, 3.14159265, 1e20, -123.456};
    for (size_t i = 0; i < sizeof reals / sizeof reals[0]; ++i) {
        snprintf(ref, sizeof ref, "%f", reals[i]);
        MyStr* got = mystr_from_float(na, reals[i]);
        assert(mystr_ok(got) && strcmp(mystr_cstr(got), ref) == 0);
    }
    /* The builder's number adds write the same digits. */
    MyStrBuilder* nb = mystr_builder_begin(na);
    mystr_builder_add_int(nb, -1234567890123LL);
    mystr_builder_add_char(nb, '|');
    mystr_builder_add_uint(nb, ULLONG_MAX);
    MyStr* joined = mystr_builder_end(nb);
    snprintf(ref, sizeof ref, "%lld|%llu", -1234567890123LL, ULLONG_MAX);
    assert(mystr_ok(joined) && strcmp(mystr_cstr(joined), ref) == 0);

    /* A builder's end leaves the top just past its NUL, unaligned for most
     * lengths; a string made next must still start aligned for its header. */
    for (int k = 0; k < 8; ++k) {
        MyStrBuilder* ab = mystr_builder_begin(na);
        mystr_builder_add(ab, "abcdefgh", (size_t)k);
        assert(mystr_builder_end(ab) != NULL);
        MyStr* after = mystr_new(na, "next");
        assert(mystr_ok(after) && strcmp(mystr_cstr(after), "next") == 0);
        assert((uintptr_t)after % 4u == 0);
    }
    mymem_arena_destroy(na);
}

/* The inline compares agree with memcmp: equal or not, and the same sign,
 * for every length a word compare covers and either side of it, including
 * bytes with the high bit set (memcmp compares them uint32_t). */
static int sign_of(int v) { return (v > 0) - (v < 0); }

static void compares_match_memcmp(void) {

    MyArena* ca = mymem_arena_create(64u * MYMEM_KIB);
    assert(ca != NULL);
    uint32_t seed = 12345u;
    char x[24];
    char y[24];
    for (int round = 0; round < 20000; ++round) {
        const size_t n = (size_t)(round % 21);
        for (size_t i = 0; i < n; ++i) {
            seed = seed * 1103515245u + 12345u;
            x[i] = (char)(seed >> 16);
            y[i] = x[i];
        }
        if (n != 0 && round % 3 != 0) { /* differ in one byte, anywhere */
            seed = seed * 1103515245u + 12345u;
            const size_t at = (seed >> 16) % n;
            y[at] = (char)(y[at] ^ (char)(1 + (seed >> 24) % 255));
        }
        const int want = sign_of(n == 0 ? 0 : memcmp(x, y, n));
        assert(sign_of(mystr_bytes_order(x, y, n)) == want);
        assert((mystr_bytes_equal(x, y, n) != 0) == (want == 0));
        MyStr* sx = mystr_new_exact(ca, x, n);
        MyStr* sy = mystr_new_exact(ca, y, n);
        assert(sign_of(mystr_cmp(sx, sy)) == want);
        assert((mystr_eq(sx, sy) != 0) == (want == 0));
        mymem_arena_clear(ca);
    }

    /* mystr_copy_small copies exactly [0, n) for every n, touching nothing
     * either side of it. */
    for (size_t n = 0; n <= 80; ++n) {
        char src[96];
        char dst[100];
        for (size_t i = 0; i < sizeof src; ++i) {
            src[i] = (char)(i * 7 + 1);
        }
        memset(dst, 0x5A, sizeof dst);
        for (int which = 0; which < 2; ++which) {
            memset(dst, 0x5A, sizeof dst);
            if (which == 0) {
                mystr_copy_small(dst + 2, src, n);
            } else {
                mystr_copy_short(dst + 2, src, n);
            }
            assert(memcmp(dst + 2, src, n) == 0);
            assert(dst[0] == 0x5A && dst[1] == 0x5A);
            for (size_t i = n + 2; i < sizeof dst; ++i) {
                assert(dst[i] == 0x5A);
            }
        }
    }

    /* A builder on the stack makes the same string as one in the arena. */
    MyStrBuilderStorage storage;
    MyStrBuilder* sb = mystr_builder_init(&storage, ca);
    assert(sb != NULL);
    mystr_builder_add_cstr(sb, "item ");
    mystr_builder_add_int(sb, 42);
    mystr_builder_add_char(sb, ';');
    MyStr* built = mystr_builder_end(sb);
    assert(mystr_ok(built) && strcmp(mystr_cstr(built), "item 42;") == 0);
    assert(mymem_arena_get_used(ca) % 4u == 0); /* end leaves it aligned */
    mymem_arena_destroy(ca);
}

/* A builder on the stack builds a short string in its storage and makes it
 * at end; a long one moves to the arena partway. Every way in and every
 * length across the move must give the same bytes as one plain copy, and the
 * arena must be free for other use while a short builder is open. */
/* An in-place builder takes nothing from its arena until it ends, so the
 * arena can be used while it is open: strings made, pushes given back,
 * nested builders ended or abandoned, a clear. None of that may change the
 * builder's bytes or anyone else's. */
static void stack_builder_shares_arena(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    for (int mode = 0; mode < 7; ++mode) {
        mymem_arena_clear(a);
        MyStr* before = mystr_new(a, "kept");
        MyStrBuilderStorage storage;
        MyStrBuilder* b = mystr_builder_init(&storage, a);
        mystr_builder_add_cstr(b, "item ");
        MyStr* other = NULL;
        if (mode == 1) { /* a string made in the middle stays whole */
            other = mystr_new(a, "middle-string-xyz");
        } else if (mode == 2) { /* pushed and given back to the same mark */
            const MyMark mark = mymem_arena_mark(a);
            assert(mymem_arena_push(a, 40, mymem_count(1), mymem_align(1)) !=
                   NULL);
            memset(mymem_arena_get_data(a) + mark.v, '#', 40);
            mymem_arena_pop_to(a, mark);
        } else if (mode == 3) { /* a nested builder, ended */
            MyStrBuilderStorage inner_storage;
            MyStrBuilder* inner = mystr_builder_init(&inner_storage, a);
            mystr_builder_add_cstr(inner, "INNER-INNER");
            other = mystr_builder_end(inner);
        } else if (mode == 4) { /* a nested builder, abandoned */
            MyStrBuilderStorage inner_storage;
            MyStrBuilder* inner = mystr_builder_init(&inner_storage, a);
            mystr_builder_add_cstr(inner, "ABANDONED-ABANDONED");
            mystr_builder_add_char(inner, '!');
        } else if (mode == 5) { /* formatted text: no second copy */
            mystr_builder_add_fmt(b, "%d-", 42);
        } else if (mode == 6) { /* past the in-place room */
            for (int i = 0; i < 30; ++i) {
                mystr_builder_add_cstr(b, "0123456789");
            }
        }
        mystr_builder_add_cstr(b, "k123:xxx");
        mystr_builder_add_char(b, ';');
        MyStr* s = mystr_builder_end(b);
        assert(s != NULL);
        char want[400] = "item ";
        if (mode == 5) {
            strcat(want, "42-");
        } else if (mode == 6) {
            for (int i = 0; i < 30; ++i) {
                strcat(want, "0123456789");
            }
        }
        strcat(want, "k123:xxx;");
        assert(strcmp(mystr_cstr(s), want) == 0);
        assert(mystr_len(s) == strlen(want));
        assert(strcmp(mystr_cstr(before), "kept") == 0);
        if (mode == 1) {
            assert(strcmp(mystr_cstr(other), "middle-string-xyz") == 0);
        } else if (mode == 3) {
            assert(strcmp(mystr_cstr(other), "INNER-INNER") == 0);
        }
        /* The next string lands after it, unharmed by it. */
        MyStr* after = mystr_new(a, "after");
        assert(strcmp(mystr_cstr(after), "after") == 0);
        assert(strcmp(mystr_cstr(s), want) == 0);
        if (mode == 0) {
            /* Nothing else ran: the string is made at the arena's top. */
            assert((const void*)s ==
                   (const void*)(mymem_arena_get_data(a) + 20));
        }
    }
    /* A clear while it is open: the builder still ends with its bytes. */
    mymem_arena_clear(a);
    MyStrBuilderStorage storage;
    MyStrBuilder* b = mystr_builder_init(&storage, a);
    mystr_builder_add_cstr(b, "before-clear ");
    mymem_arena_clear(a);
    MyStr* z = mystr_new(a, "zzzzzzzzzzzzzzzzzzzzzzzzzz");
    mystr_builder_add_cstr(b, "after");
    MyStr* s = mystr_builder_end(b);
    assert(strcmp(mystr_cstr(s), "before-clear after") == 0);
    assert(strcmp(mystr_cstr(z), "zzzzzzzzzzzzzzzzzzzzzzzzzz") == 0);
    mymem_arena_destroy(a);
}

static void stack_builder_in_place(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    char text[600];
    for (size_t i = 0; i < sizeof text; ++i) {
        text[i] = (char)('a' + i % 26);
    }
    /* Every total from 0 to 500, in pieces of 1 to 7 bytes, across the
     * move from the storage into the arena. */
    for (size_t total = 0; total <= 500; ++total) {
        mymem_arena_clear(a);
        MyStrBuilderStorage storage;
        MyStrBuilder* b = mystr_builder_init(&storage, a);
        assert(b != NULL);
        size_t at = 0;
        while (at < total) {
            size_t n = 1 + (at * 7 + total) % 7;
            if (n > total - at) { //-V658
                n = total - at;
            }
            assert(mystr_builder_add(b, text + at, n));
            at += n;
        }
        MyStr* s = mystr_builder_end(b);
        assert(s != NULL && mystr_len(s) == total);
        assert(memcmp(mystr_cstr(s), text, total) == 0);
        assert(mystr_cstr(s)[total] == '\0');
    }

    /* Short: nothing is pushed until end, so the arena can be used while
     * the builder is open, and the string still comes out whole. */
    mymem_arena_clear(a);
    MyStrBuilderStorage st;
    MyStrBuilder* b = mystr_builder_init(&st, a);
    assert(mymem_arena_get_used(a) == 0);
    mystr_builder_add_cstr(b, "key=");
    MyStr* other = mystr_new(a, "pushed meanwhile");
    mystr_builder_add_int(b, -7);
    assert(mystr_builder_add_fmt(b, "/%s/%03d", "x", 5));
    MyStr* s = mystr_builder_end(b);
    assert(s != NULL && mystr_eq_cstr(s, "key=-7/x/005"));
    assert(mystr_eq_cstr(other, "pushed meanwhile"));

    /* add_fmt that outgrows the storage moves it, then formats into the
     * arena room. */
    char wide[200];
    memset(wide, 'w', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    b = mystr_builder_init(&st, a);
    mystr_builder_add_cstr(b, "<");
    assert(mystr_builder_add_fmt(b, "%s|%d", wide, 12));
    mystr_builder_add_char(b, '>');
    s = mystr_builder_end(b);
    assert(s != NULL && mystr_len(s) == 1 + 199 + 3 + 1);
    assert(mystr_cstr(s)[0] == '<' && mystr_cstr(s)[200] == '|');

    /* reserve within the storage pushes nothing; past it, moves. */
    b = mystr_builder_init(&st, a);
    const uint32_t before = mymem_arena_get_used(a);
    assert(mystr_builder_reserve(b, 16));
    assert(mymem_arena_get_used(a) == before);
    assert(mystr_builder_reserve(b, 1000));
    assert(mymem_arena_get_used(a) > before);
    mystr_builder_add_cstr(b, "after reserve");
    s = mystr_builder_end(b);
    assert(s != NULL && mystr_eq_cstr(s, "after reserve"));

    /* An empty stack builder makes the empty string. */
    b = mystr_builder_init(&st, a);
    s = mystr_builder_end(b);
    assert(s != NULL && mystr_len(s) == 0);
    mymem_arena_destroy(a);
}

/* mystr_sort against qsort + mystr_cmp_qsort, on inputs that break a
 * careless quicksort: random, few distinct keys (long runs of equals), already
 * sorted, reversed, all equal, and organ-pipe. Sizes cross the insertion-sort
 * cutoff and are big enough to reach the heapsort fallback's checks. */
static void sort_matches_qsort(void) {

    MyArena* sa = mymem_arena_create(4u * MYMEM_MIB);
    assert(sa != NULL);
    enum { MAXN = 3000 };
    static MyStr* want[MAXN];
    static MyStr* got[MAXN];
    static const size_t sizes[] = {0, 1, 2, 3, 15, 16, 17, 33, 100, 1000, MAXN};
    uint32_t seed = 777u;
    for (int shape = 0; shape < 6; ++shape) {
        for (size_t si = 0; si < sizeof sizes / sizeof sizes[0]; ++si) {
            const size_t n = sizes[si];
            mymem_arena_clear(sa);
            for (size_t i = 0; i < n; ++i) {
                char text[16];
                uint32_t key = 0;
                seed = seed * 1103515245u + 12345u;
                switch (shape) {
                case 0:
                    key = seed >> 8;
                    break; /* random */
                case 1:
                    key = (seed >> 16) % 5u;
                    break; /* few keys */
                case 2:
                    key = (uint32_t)i;
                    break; /* sorted */
                case 3:
                    key = (uint32_t)(n - i);
                    break; /* reversed */
                case 4:
                    key = 7u;
                    break; /* all equal */
                default:   /* organ pipe */
                    key = (uint32_t)(i < n / 2 ? i : n - i);
                    break;
                }
                /* Mixed lengths, so both the length and byte orders count. */
                const int len = snprintf(
                    text, sizeof text, "%u", key % 2u ? key : key * 1000u);
                want[i] = mystr_new_exact(sa, text, (size_t)len);
                assert(mystr_ok(want[i]));
                got[i] = want[i];
            }
            qsort(want, n, sizeof want[0], mystr_cmp_qsort);
            mystr_sort(got, n);
            for (size_t i = 0; i < n; ++i) {
                assert(mystr_cmp(want[i], got[i]) == 0);
            }
            for (size_t i = 1; i < n; ++i) {
                assert(mystr_cmp(got[i - 1], got[i]) <= 0);
            }
            /* Descending: the same array read backwards. Equal strings may
             * stand in any order, so only their groups have to line up. */
            mystr_sort_desc(got, n);
            for (size_t i = 0; i < n; ++i) {
                assert(mystr_cmp(want[n - 1 - i], got[i]) == 0 || //-V557
                       (i > 0 && mystr_cmp(got[i - 1], got[i]) == 0));
            }
            for (size_t i = 1; i < n; ++i) {
                assert(mystr_cmp(got[i - 1], got[i]) >= 0);
                assert(mystr_cmp_desc(got[i - 1], got[i]) <= 0);
            }
        }
    }
    mystr_sort(NULL, 0);
    mystr_sort_desc(NULL, 0);
    mymem_arena_destroy(sa);
}

/* A caller's own order for mystr_sort_by: case-insensitive, by bytes. */
static int by_nocase(const MyStr* a, const MyStr* b) {

    const size_t n = mystr_len(a) < mystr_len(b) ? mystr_len(a) : mystr_len(b);
    for (size_t i = 0; i < n; ++i) {
        const int x = tolower((uchar)mystr_cstr(a)[i]);
        const int y = tolower((uchar)mystr_cstr(b)[i]);
        if (x != y) {
            return x - y;
        }
    }
    return (mystr_len(a) > n) - (mystr_len(b) > n);
}

static int by_nocase_qsort(const void* a, const void* b) {

    return by_nocase(*(const MyStr* const*)a, *(const MyStr* const*)b);
}

/* mystr_sort_by against qsort with the same order, on mixed-case words with
 * many case-only duplicates, at sizes either side of the insertion cutoff. */
static void sort_by_matches_qsort(void) {

    MyArena* sa = mymem_arena_create(MYMEM_MIB);
    assert(sa != NULL);
    enum { MAXN = 2000 };
    static MyStr* want[MAXN];
    static MyStr* got[MAXN];
    static const size_t sizes[] = {0, 1, 2, 16, 17, 200, MAXN};
    uint32_t seed = 99u;
    for (size_t si = 0; si < sizeof sizes / sizeof sizes[0]; ++si) {
        const size_t n = sizes[si];
        mymem_arena_clear(sa);
        for (size_t i = 0; i < n; ++i) {
            char word[8];
            seed = seed * 1103515245u + 12345u;
            const size_t len = 1 + (seed >> 28) % 4u;
            for (size_t k = 0; k < len; ++k) {
                seed = seed * 1103515245u + 12345u;
                const char c = (char)('a' + (seed >> 16) % 3u);
                word[k] = (seed >> 24) & 1u ? (char)toupper((uchar)c) : c;
            }
            want[i] = mystr_new_exact(sa, word, len);
            assert(mystr_ok(want[i]));
            got[i] = want[i];
        }
        qsort(want, n, sizeof want[0], by_nocase_qsort);
        mystr_sort_by(got, n, by_nocase);
        for (size_t i = 0; i < n; ++i) {
            assert(by_nocase(want[i], got[i]) == 0);
        }
    }
    mystr_sort_by(NULL, 0, by_nocase);
    mymem_arena_destroy(sa);
}

/* The naive answers the search functions must agree with. */
static uint32_t naive_find(const char* h, size_t hn, size_t from,
                           const char* nd, size_t nn) {

    if (from > hn) {
        return MYSTR_NPOS;
    }
    for (size_t i = from; i + nn <= hn; ++i) {
        if (memcmp(h + i, nd, nn) == 0) {
            return (uint32_t)i;
        }
    }
    return MYSTR_NPOS;
}

static uint32_t naive_rfind(const char* h, size_t hn, const char* nd,
                            size_t nn) {

    uint32_t found = MYSTR_NPOS;
    for (size_t i = 0; i + nn <= hn; ++i) {
        if (memcmp(h + i, nd, nn) == 0) {
            found = (uint32_t)i;
        }
    }
    return found;
}

/* mystr_first / mystr_next visit every string of an arena of strings, in
 * the order made, for every length 0..40 and each way of making one. */
static void walk_matches_made(void) {

    MyArena* a = mymem_arena_create(64u * MYMEM_KIB);
    assert(a != NULL);
    assert(mystr_first(a) == NULL); /* an empty arena has none */
    const MyStr* made[123];
    uint32_t count = 0;
    char text[48];
    for (uint32_t len = 0; len <= 40; ++len) {
        for (uint32_t k = 0; k < len; ++k) {
            text[k] = (char)('a' + (len + k) % 26);
        }
        text[len] = '\0';
        made[count++] = mystr_new(a, text);
        made[count] = mystr_new_n(a, text, len);
        made[count + 1] = mystr_to_upper(a, made[count]);
        count += 2;
    }
    uint32_t seen = 0;
    for (const MyStr* s = mystr_first(a); s != NULL; s = mystr_next(a, s)) {
        assert(seen < count && s == made[seen]);
        ++seen;
    }
    assert(seen == count);
    mymem_arena_destroy(a);
}

/* Random strings over a small alphabet, so needles are found often, checked
 * against the naive search, count and split. Needles run to 12 bytes, past
 * the 8-byte word, so a long needle's middle compare is reached on short
 * and long haystacks alike. */
/* eq_cstr reads the C string a word at a time only where the word cannot
 * reach into the next page: a C string ending on the last byte before a
 * page nobody may read must still compare, with no fault. */
static void eq_cstr_at_page_edges(void) {

#ifndef _WIN32
    const long page = sysconf(_SC_PAGESIZE);
    assert(page > 0);
    uchar* two = (uchar*)mmap(NULL,
                              (size_t)page * 2,
                              PROT_READ | PROT_WRITE,
                              MAP_PRIVATE | MAP_ANON,
                              -1,
                              0);
    assert(two != MAP_FAILED);
    assert(mprotect(two + page, (size_t)page, PROT_NONE) == 0);
    MyArena* a = mymem_arena_create(64u * MYMEM_KIB);
    assert(a != NULL);
    for (size_t n = 0; n <= 40; ++n) {
        /* t is n bytes and its NUL, the NUL the last readable byte. */
        char* text = (char*)two + page - (long)n - 1;
        for (size_t i = 0; i < n; ++i) {
            text[i] = (char)('a' + i % 26);
        }
        text[n] = '\0';
        mymem_arena_clear(a);
        MyStr* same = mystr_new_n(a, text, n);
        assert(mystr_eq_cstr(same, text) == 1);
        char longer[48];
        memcpy(longer, text, n);
        longer[n] = 'q';
        longer[n + 1] = '\0';
        MyStr* more = mystr_new(a, longer);
        assert(mystr_eq_cstr(more, text) == 0);
        if (n != 0) {
            MyStr* fewer = mystr_new_n(a, text, n - 1);
            assert(mystr_eq_cstr(fewer, text) == 0);
        }
    }
    mymem_arena_destroy(a);
    assert(munmap(two, (size_t)page * 2) == 0);
#endif
}

/* rfind_char at every length 0..80 (the 16-byte steps, the 8-byte words
 * and the bytes before them), the byte at each place, at two, or absent. */
static void rfind_char_every_place(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    char h[81];
    for (uint32_t n = 0; n <= 80; ++n) {
        for (uint32_t at = 0; at <= n; ++at) {
            for (uint32_t also = 0; also <= at; ++also) {
                mymem_arena_clear(a);
                memset(h, 'a', n);
                h[n] = '\0';
                uint32_t want = MYSTR_NPOS;
                if (at < n) {
                    h[at] = 'x';
                    h[also] = 'x';
                    want = at;
                }
                MyStr* s = mystr_new(a, h);
                assert(s != NULL);
                assert(mystr_rfind_char(s, 'x').v == want);
                assert(mystr_rfind(s, "x").v == want);
            }
        }
    }
    mymem_arena_destroy(a);
}

/* The four any-set searches at every length 0..70 and set size 1..18
 * (the word, 16-byte and byte paths), against a naive scan: strings of set
 * bytes with one or two others in them, and the other way round. */
static uint32_t naive_set_pos(const char* h, uint32_t n, const char* set,
                              int want, int last) {

    uint32_t found = MYSTR_NPOS;
    for (uint32_t i = 0; i < n; ++i) {
        if ((strchr(set, h[i]) != NULL) == (want != 0)) {
            found = i;
            if (!last) {
                break;
            }
        }
    }
    return found;
}

static void any_set_every_place(void) {

    static const char all[] = "abcdefghijklmnopqr";
    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    char h[71];
    char set[19];
    for (uint32_t size = 1; size <= 18; ++size) {
        memcpy(set, all, size);
        set[size] = '\0';
        for (uint32_t n = 0; n <= 70; ++n) {
            for (uint32_t at = 0; at <= n; ++at) {
                for (int flip = 0; flip < 2; ++flip) {
                    mymem_arena_clear(a);
                    for (uint32_t i = 0; i < n; ++i) {
                        h[i] = flip ? 'Z' : set[i % size];
                    }
                    if (at < n) {
                        h[at] = flip ? set[at % size] : 'Z';
                        h[at / 3] = h[at];
                    }
                    h[n] = '\0';
                    MyStr* s = mystr_new(a, h);
                    assert(s != NULL);
                    assert(mystr_find_any(s, set).v ==
                           naive_set_pos(h, n, set, 1, 0));
                    assert(mystr_find_not_any(s, set).v ==
                           naive_set_pos(h, n, set, 0, 0));
                    assert(mystr_rfind_any(s, set).v ==
                           naive_set_pos(h, n, set, 1, 1));
                    assert(mystr_rfind_not_any(s, set).v ==
                           naive_set_pos(h, n, set, 0, 1));
                }
            }
        }
    }
    mymem_arena_destroy(a);
}

/* cmp_natural for numbers at every offset 0..17 behind a shared prefix of
 * letters, digits or both, so the numbers start and differ on each side of
 * an 8-byte word edge, with leading zeros and runs of 1 to 12 digits. */
static int naive_natural(const char* a, size_t an, const char* b, size_t bn);

static void natural_every_offset(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    unsigned seed = 777u;
    char x[64];
    char y[64];
    for (uint32_t pre = 0; pre <= 17; ++pre) {
        for (int round = 0; round < 400; ++round) {
            mymem_arena_clear(a);
            for (uint32_t i = 0; i < pre; ++i) {
                seed = seed * 1103515245u + 12345u;
                x[i] = "ab0z9-"[(seed >> 16) % 6];
                y[i] = x[i];
            }
            uint32_t xn = pre;
            uint32_t yn = pre;
            seed = seed * 1103515245u + 12345u;
            const uint32_t dx = 1 + (seed >> 16) % 12;
            seed = seed * 1103515245u + 12345u;
            const uint32_t dy = (seed >> 20) % 3 == 0 ? dx
                                                      : 1 + (seed >> 16) % 12;
            for (uint32_t i = 0; i < dx; ++i) {
                seed = seed * 1103515245u + 12345u;
                x[xn++] = (char)('0' +
                                 (seed >> 16) % ((seed >> 28) % 2 ? 10 : 2));
            }
            for (uint32_t i = 0; i < dy; ++i) {
                seed = seed * 1103515245u + 12345u;
                y[yn++] = i < dx && (seed >> 16) % 3 != 0
                              ? x[pre + i]
                              : (char)('0' + (seed >> 16) % 10);
            }
            seed = seed * 1103515245u + 12345u;
            const uint32_t tail = (seed >> 16) % 4;
            for (uint32_t i = 0; i < tail; ++i) {
                x[xn++] = "q7"[i % 2];
                y[yn++] = "q8"[i % 2];
            }
            MyStr* s = mystr_new_exact(a, x, xn);
            MyStr* t = mystr_new_exact(a, y, yn);
            assert(s != NULL && t != NULL);
            const int want = naive_natural(x, xn, y, yn);
            assert(mystr_cmp_natural(s, t) == want);
            assert(mystr_cmp_natural(t, s) == -want);
        }
    }
    mymem_arena_destroy(a);
}

static void search_matches_naive(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    unsigned seed = 12345u;
    for (int round = 0; round < 6000; ++round) {
        mymem_arena_clear(a);
        char h[40];
        char nd[13];
        seed = seed * 1103515245u + 12345u;
        const size_t hn = (seed >> 16) % (sizeof h - 1);
        for (size_t i = 0; i < hn; ++i) {
            seed = seed * 1103515245u + 12345u;
            h[i] = (char)('a' + (seed >> 16) % 3);
        }
        h[hn] = '\0';
        seed = seed * 1103515245u + 12345u;
        const size_t nn = 1 + (seed >> 16) % (sizeof nd - 1);
        for (size_t i = 0; i < nn; ++i) {
            seed = seed * 1103515245u + 12345u;
            nd[i] = (char)('a' + (seed >> 16) % 3);
        }
        nd[nn] = '\0';
        MyStr* s = mystr_new(a, h);
        assert(s != NULL);
        assert(mystr_find(s, nd).v == naive_find(h, hn, 0, nd, nn));
        assert(mystr_rfind(s, nd).v == naive_rfind(h, hn, nd, nn));
        for (size_t from = 0; from <= hn + 1; ++from) {
            assert(mystr_find_from(s, mystr_pos((uint32_t)from), nd).v ==
                   naive_find(h, hn, from, nd, nn));
        }
        assert(mystr_find_char(s, nd[0]).v ==
               (uint32_t)naive_find(h, hn, 0, nd, 1));
        assert(mystr_rfind_char(s, nd[0]).v == naive_rfind(h, hn, nd, 1));
        assert((mystr_contains(s, nd) != 0) ==
               (naive_find(h, hn, 0, nd, nn) != MYSTR_NPOS));

        /* find_any with sets of 1 to 4 bytes from 'b'..'e': the haystack
         * holds only 'a'..'c', so many sets miss. */
        char set[5];
        seed = seed * 1103515245u + 12345u;
        const size_t sn = 1 + (seed >> 16) % 4;
        for (size_t i = 0; i < sn; ++i) {
            seed = seed * 1103515245u + 12345u;
            set[i] = (char)('b' + (seed >> 16) % 4);
        }
        set[sn] = '\0';
        uint32_t any = MYSTR_NPOS;
        for (size_t i = 0; i < hn && any == MYSTR_NPOS; ++i) {
            if (strchr(set, h[i]) != NULL) {
                any = (uint32_t)i;
            }
        }
        assert(mystr_find_any(s, set).v == any);

        /* eq_cstr against strlen + memcmp: the needle, the string itself,
         * and the string with its last byte changed. */
        assert((mystr_eq_cstr(s, nd) != 0) ==
               (nn == hn && memcmp(h, nd, nn) == 0));
        assert(mystr_eq_cstr(s, h) == 1);
        if (hn != 0) {
            char g[40];
            memcpy(g, h, hn + 1);
            g[hn - 1] = 'z';
            assert(mystr_eq_cstr(s, g) == 0);
            g[hn - 1] = '\0'; /* one byte shorter */
            assert(mystr_eq_cstr(s, g) == 0);
        }
        assert((mystr_starts_with(s, nd) != 0) ==
               (nn <= hn && memcmp(h, nd, nn) == 0));
        assert((mystr_ends_with(s, nd) != 0) ==
               (nn <= hn && memcmp(h + hn - nn, nd, nn) == 0));

        /* count, split and split_next agree with a naive walk, and joining
         * the pieces with the separator gives back the string. */
        uint32_t want = 0;
        size_t at = naive_find(h, hn, 0, nd, nn);
        while (at != MYSTR_NPOS) {
            ++want;
            at = naive_find(h, hn, at + nn, nd, nn);
        }
        assert(mystr_count(s, nd) == want);
        uint32_t n = 0;
        MyStrView* parts = mystr_split(a, s, nd, &n);
        assert(parts != NULL && n == want + 1);
        MyStr* strs[40];
        assert(n <= 40);
        for (uint32_t i = 0; i < n; ++i) {
            strs[i] = mystr_from_view(a, &parts[i]);
            assert(mystr_ok(strs[i]));
        }
        MyStr* back = mystr_join(a, strs, n, nd);
        assert(mystr_ok(back) && mystr_eq(back, s));
        MySplit pos = mystr_split_begin();
        MyPos start = mystr_pos_none();
        uint32_t len = 0, k = 0;
        while (mystr_split_next(s, nd, &pos, &start, &len)) {
            assert(k < n);
            assert(len == parts[k].len);
            assert(mystr_cstr(s) + start.v == (const char*)parts[k].data);
            ++k;
        }
        assert(k == n);
    }
    mymem_arena_destroy(a);
}

/* mystr_to_double reads short decimals itself (Clinger's fast path) and
 * leaves the rest to strtod: either way the double must be strtod's, bit for
 * bit, from the string and from a slice of it. */
/* --- Batch A: replace, cut, fields, lines, trims, any-sets, nocase -------- */

static unsigned next_rand(unsigned* seed) {

    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 16;
}

static int view_is(MyStrView v, const char* p, size_t n) {

    return v.len == n && (n == 0 || memcmp(v.data, p, n) == 0);
}

static int in_set(char c, const char* set) {

    for (; *set != '\0'; ++set) {
        if (*set == c) {
            return 1;
        }
    }
    return 0;
}

static char fold_c(char c) {

    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static int eq_fold(const char* a, const char* b, size_t n) {

    for (size_t i = 0; i < n; ++i) {
        if (fold_c(a[i]) != fold_c(b[i])) {
            return 0;
        }
    }
    return 1;
}

static int is_ws(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

/* Replaces into out (room for 4x), returns the length. */
static size_t naive_replace(const char* h, size_t hn, const char* f, size_t fn,
                            const char* to, size_t tn, int most, char* out) {

    size_t o = 0, i = 0;
    int done = 0;
    while (i < hn) {
        if (fn != 0 && done < most && i + fn <= hn &&
            memcmp(h + i, f, fn) == 0) {
            memcpy(out + o, to, tn);
            o += tn;
            i += fn;
            ++done;
        } else {
            out[o++] = h[i++];
        }
    }
    return o;
}

static void batch_a_matches_naive(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    const char alpha[] = "aAbB \t\n\r,x\xC3";
    unsigned seed = 777u;
    char h[96];
    char f[11];
    char to[8];
    char out[96 * 8];
    for (int round = 0; round < 20000; ++round) {
        mymem_arena_clear(a);
        const size_t hn = next_rand(&seed) % 90;
        const unsigned span = 2 + next_rand(&seed) % (sizeof alpha - 2);
        for (size_t i = 0; i < hn; ++i) {
            h[i] = alpha[next_rand(&seed) % span];
        }
        h[hn] = '\0';
        const size_t fn = next_rand(&seed) % ((round & 3) == 0 ? 10 : 4);
        for (size_t i = 0; i < fn; ++i) {
            f[i] = alpha[next_rand(&seed) % span];
        }
        f[fn] = '\0';
        const size_t tn = next_rand(&seed) % 6;
        for (size_t i = 0; i < tn; ++i) {
            to[i] = (char)('0' + next_rand(&seed) % 10);
        }
        to[tn] = '\0';
        MyStr* s = hn != 0 || (round & 1) ? mystr_new(a, h) : mystr_new(a, "");
        assert(hn == 0 || s != NULL);

        /* replace_all / replace_first / replace_char */
        size_t on = naive_replace(h, hn, f, fn, to, tn, 1 << 30, out);
        MyStr* r = mystr_replace_all(a, s, mystr_this(f), mystr_with(to));
        assert(mystr_ok(r) && mystr_len(r) == on &&
               memcmp(mystr_cstr(r), out, on) == 0 &&
               mystr_cstr(r)[on] == '\0');
        on = naive_replace(h, hn, f, fn, to, tn, 1, out);
        r = mystr_replace_first(a, s, mystr_this(f), mystr_with(to));
        assert(mystr_ok(r) && mystr_len(r) == on &&
               memcmp(mystr_cstr(r), out, on) == 0);
        if (fn != 0) {
            for (size_t i = 0; i < hn; ++i) {
                out[i] = h[i] == f[0] ? 'Z' : h[i];
            }
            r = mystr_replace_char(a, s, f[0], 'Z');
            assert(mystr_ok(r) && mystr_len(r) == hn &&
                   memcmp(mystr_cstr(r), out, hn) == 0);
        }
        /* Interleave a later push, so a shrunk result left room right. */
        assert(mystr_new(a, "tail") != NULL);

        /* cut / rcut */
        {
            MyCut cut;
            const uint32_t at = fn == 0 ? 0 : naive_find(h, hn, 0, f, fn);
            const uint32_t got = mystr_cut(s, f, &cut);
            if (at == MYSTR_NPOS) {
                assert(got == 0 && view_is(cut.before, h, hn) &&
                       cut.after.len == 0);
            } else {
                assert(got == 1 && view_is(cut.before, h, at) &&
                       view_is(cut.after, h + at + fn, hn - at - fn));
            }
            const uint32_t rat = fn == 0 ? (uint32_t)hn
                                         : naive_rfind(h, hn, f, fn);
            const uint32_t rgot = mystr_rcut(s, f, &cut);
            if (rat == MYSTR_NPOS) {
                assert(rgot == 0 && view_is(cut.before, h, hn) &&
                       cut.after.len == 0);
            } else {
                assert(rgot == 1 && view_is(cut.before, h, rat) &&
                       view_is(cut.after, h + rat + fn, hn - rat - fn));
            }
        }

        /* fields */
        {
            uint32_t n = 99;
            MyStrView* w = mystr_fields(a, s, &n);
            assert(w != NULL);
            uint32_t k = 0;
            size_t i = 0;
            while (i < hn) {
                while (i < hn && is_ws(h[i])) {
                    ++i;
                }
                if (i == hn) {
                    break;
                }
                size_t e = i;
                while (e < hn && !is_ws(h[e])) {
                    ++e;
                }
                assert(k < n && view_is(w[k], h + i, e - i));
                ++k;
                i = e;
            }
            assert(k == n);
        }

        /* lines */
        {
            uint32_t n = 99;
            MyStrView* l = mystr_lines(a, s, &n);
            assert(l != NULL);
            uint32_t k = 0;
            size_t i = 0;
            while (i < hn) {
                size_t e = i;
                while (e < hn && h[e] != '\n') {
                    ++e;
                }
                size_t le = e;
                if (le > i && h[le - 1] == '\r') {
                    --le;
                }
                assert(k < n && view_is(l[k], h + i, le - i));
                ++k;
                i = e + 1;
            }
            assert(k == n);
        }

        /* trim_prefix / trim_suffix */
        {
            const MyStrView p = mystr_trim_prefix(s, f);
            if (fn <= hn && memcmp(h, f, fn) == 0) {
                assert(view_is(p, h + fn, hn - fn));
            } else {
                assert(view_is(p, h, hn));
            }
            const MyStrView q = mystr_trim_suffix(s, f);
            if (fn <= hn && memcmp(h + hn - fn, f, fn) == 0) {
                assert(view_is(q, h, hn - fn));
            } else {
                assert(view_is(q, h, hn));
            }
        }

        /* any-set searches and trim_chars, f as the set */
        {
            uint32_t fa = MYSTR_NPOS, fna = MYSTR_NPOS;
            uint32_t ra = MYSTR_NPOS, rna = MYSTR_NPOS;
            for (size_t i = 0; i < hn; ++i) {
                if (in_set(h[i], f)) {
                    ra = (uint32_t)i;
                    if (fa == MYSTR_NPOS) {
                        fa = (uint32_t)i;
                    }
                } else {
                    rna = (uint32_t)i;
                    if (fna == MYSTR_NPOS) {
                        fna = (uint32_t)i;
                    }
                }
            }
            assert(mystr_find_any(s, f).v == fa);
            assert(mystr_find_not_any(s, f).v == fna);
            assert(mystr_rfind_any(s, f).v == ra);
            assert(mystr_rfind_not_any(s, f).v == rna);
            const MyStrView tc = mystr_trim_chars(s, f);
            if (fna == MYSTR_NPOS) {
                assert(tc.len == 0);
            } else {
                assert(view_is(tc, h + fna, rna + 1 - fna));
            }
        }

        /* nocase */
        {
            uint32_t at = fn == 0 ? 0 : MYSTR_NPOS;
            for (size_t i = 0; fn != 0 && i + fn <= hn; ++i) {
                if (eq_fold(h + i, f, fn)) {
                    at = (uint32_t)i;
                    break;
                }
            }
            assert(mystr_find_nocase(s, f).v == at);
            assert(mystr_starts_with_nocase(s, f) ==
                   (uint32_t)(fn <= hn && eq_fold(h, f, fn)));
            assert(mystr_ends_with_nocase(s, f) ==
                   (uint32_t)(fn <= hn && eq_fold(h + hn - fn, f, fn)));
        }

        /* split_strs, plain and interned, against split */
        if (fn != 0) {
            uint32_t n = 0, m = 0, k = 0;
            MyStrView* v = mystr_split(a, s, f, &n);
            MyStr** ps = mystr_split_strs(a, s, f, &m, 0);
            MyStr** is = mystr_split_strs(a, s, f, &k, MYSTR_SPLIT_INTERN);
            assert(v != NULL && ps != NULL && is != NULL && n == m && n == k);
            for (uint32_t i = 0; i < n; ++i) {
                assert(view_is(v[i], mystr_cstr(ps[i]), mystr_len(ps[i])));
                assert(view_is(v[i], mystr_cstr(is[i]), mystr_len(is[i])));
                for (uint32_t j = 0; j < i; ++j) {
                    assert((uint32_t)(is[i] == is[j]) ==
                           (uint32_t)view_is(
                               v[i], (const char*)v[j].data, v[j].len));
                }
            }
        }
    }
    mymem_arena_destroy(a);
}

/* --- Batch B: UTF-8, hex, JSON, pad, repeat, natural order ---------------- */

/* Well-formed UTF-8 by the code point it decodes to: the shortest form, not
 * a surrogate, at most U+10FFFF. Returns the length, or 0. */
static size_t naive_utf8(const unsigned char* p, size_t n, uint32_t* cp) {

    if (p[0] < 0x80) {
        *cp = p[0];
        return 1;
    }
    size_t k = 0;
    uint32_t v = 0;
    if ((p[0] & 0xE0) == 0xC0) {
        k = 2;
        v = p[0] & 0x1Fu;
    } else if ((p[0] & 0xF0) == 0xE0) {
        k = 3;
        v = p[0] & 0x0Fu;
    } else if ((p[0] & 0xF8) == 0xF0) {
        k = 4;
        v = p[0] & 0x07u;
    } else {
        return 0;
    }
    if (k > n) {
        return 0;
    }
    for (size_t i = 1; i < k; ++i) {
        if ((p[i] & 0xC0) != 0x80) {
            return 0;
        }
        v = (v << 6) | (p[i] & 0x3Fu);
    }
    const uint32_t least[5] = {0, 0, 0x80, 0x800, 0x10000};
    if (v < least[k] || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) {
        return 0;
    }
    *cp = v;
    return k;
}

static int is_dig(char c) { return c >= '0' && c <= '9'; }

/* Natural order by tokens: digit runs by value (length without leading
 * zeros, then digits), other bytes one by one; leading zeros as the last
 * tie-break, the first such difference deciding. */
static int naive_natural(const char* a, size_t an, const char* b, size_t bn) {

    size_t i = 0, j = 0;
    int zeros = 0;
    while (i < an && j < bn) {
        if (is_dig(a[i]) && is_dig(b[j])) {
            size_t za = 0, zb = 0, la = 0, lb = 0;
            while (i < an && a[i] == '0') {
                ++i;
                ++za;
            }
            while (j < bn && b[j] == '0') {
                ++j;
                ++zb;
            }
            while (i + la < an && is_dig(a[i + la])) {
                ++la;
            }
            while (j + lb < bn && is_dig(b[j + lb])) {
                ++lb;
            }
            if (la != lb) {
                return la < lb ? -1 : 1;
            }
            for (size_t k = 0; k < la; ++k) {
                if (a[i + k] != b[j + k]) {
                    return a[i + k] < b[j + k] ? -1 : 1;
                }
            }
            if (zeros == 0 && za != zb) {
                zeros = za < zb ? -1 : 1;
            }
            i += la;
            j += lb;
        } else {
            if (a[i] != b[j]) {
                return (unsigned char)a[i] < (unsigned char)b[j] ? -1 : 1;
            }
            ++i;
            ++j;
        }
    }
    if (i < an || j < bn) {
        return i < an ? 1 : -1;
    }
    return zeros;
}

/* Four hex digits at `p` (`n` bytes there) into *v; 0 if they are not. */
static int naive_hex4(const unsigned char* p, size_t n, uint32_t* v) {

    if (n < 4) {
        return 0;
    }
    *v = 0;
    for (int k = 0; k < 4; ++k) {
        const unsigned char c = p[k];
        const int d = c >= '0' && c <= '9'   ? c - '0'
                      : c >= 'a' && c <= 'f' ? c - 'a' + 10
                      : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                             : -1;
        if (d < 0) {
            return 0;
        }
        *v = (*v << 4) | (uint32_t)d;
    }
    return 1;
}

static void batch_b_matches_naive(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    unsigned seed = 4242u;
    unsigned char h[80];
    char out[80 * 6 + 1];
    for (int round = 0; round < 20000; ++round) {
        mymem_arena_clear(a);
        const size_t hn = next_rand(&seed) % 72;
        const unsigned kind = next_rand(&seed) % 4;
        for (size_t i = 0; i < hn; ++i) {
            const unsigned r = next_rand(&seed);
            switch (kind) {
            case 0:
                h[i] = (unsigned char)r;
                break; /* any */
            case 1:
                h[i] = (unsigned char)(r % 3 == 0 ? 0x80 | (r >> 4)
                                                  : 'a' + r % 26);
                break;
            case 2:
                h[i] = (unsigned char)("ab0123\"\\\n\t\x01/u"[r % 13]);
                break;
            default:
                h[i] = (unsigned char)("a0b9*?x10"[r % 9]);
                break;
            }
        }
        /* Some valid multi-byte text: a code point encoded by hand. */
        if (kind == 1 && hn >= 4) {
            const uint32_t cps[] = {0xE9, 0x20AC, 0x1F600, 0x10FFFF, 0x7FF};
            const uint32_t c = cps[next_rand(&seed) % 5];
            unsigned char* d = h + hn - 4;
            if (c < 0x800) {
                d[0] = (unsigned char)(0xC0 | (c >> 6));
                d[1] = (unsigned char)(0x80 | (c & 0x3F));
                d[2] = 'z';
                d[3] = 'z';
            } else if (c < 0x10000) {
                d[0] = (unsigned char)(0xE0 | (c >> 12));
                d[1] = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
                d[2] = (unsigned char)(0x80 | (c & 0x3F));
                d[3] = 'z';
            } else {
                d[0] = (unsigned char)(0xF0 | (c >> 18));
                d[1] = (unsigned char)(0x80 | ((c >> 12) & 0x3F));
                d[2] = (unsigned char)(0x80 | ((c >> 6) & 0x3F));
                d[3] = (unsigned char)(0x80 | (c & 0x3F));
            }
        }
        MyStr* s = hn != 0 || (round & 1)
                       ? mystr_new_exact(a, (const char*)h, hn)
                       : mystr_new_exact(a, "", 0);

        /* UTF-8: valid, len, next */
        {
            int valid = 1;
            size_t cps = 0;
            for (size_t i = 0; i < hn; ++cps) {
                uint32_t cp = 0;
                const size_t k = naive_utf8(h + i, hn - i, &cp);
                if (k == 0) {
                    valid = 0;
                    break;
                }
                i += k;
            }
            assert(mystr_utf8_valid(s) == (uint32_t)valid);
            if (valid) {
                assert(mystr_utf8_len(s) == cps);
            }
            MyPos pos = mystr_pos(0);
            uint32_t cp = 0;
            size_t i = 0;
            while (mystr_utf8_next(s, &pos, &cp)) {
                uint32_t want = 0;
                size_t k = naive_utf8(h + i, hn - i, &want);
                if (k == 0) {
                    want = 0xFFFD;
                    k = 1;
                }
                assert(cp == want && pos.v == i + k);
                i += k;
            }
            assert(i == hn);
        }

        /* hex both ways */
        {
            for (size_t i = 0; i < hn; ++i) {
                snprintf(out + 2 * i, 3, "%02x", h[i]);
            }
            MyStr* x = mystr_to_hex(a, s);
            assert(mystr_ok(x) && mystr_len(x) == 2 * hn &&
                   memcmp(mystr_cstr(x), out, 2 * hn) == 0);
            MyStr* back = mystr_from_hex(a, x);
            assert(mystr_ok(back) && mystr_len(back) == hn &&
                   memcmp(mystr_cstr(back), h, hn) == 0);
            if (hn != 0) {
                /* Upper case reads the same; one bad digit fails. */
                for (size_t i = 0; i < 2 * hn; ++i) {
                    if (out[i] >= 'a') {
                        out[i] = (char)(out[i] - 32);
                    }
                }
                MyStr* up = mystr_new_exact(a, out, 2 * hn);
                back = mystr_from_hex(a, up);
                assert(mystr_ok(back) && memcmp(mystr_cstr(back), h, hn) == 0);
                out[next_rand(&seed) % (2 * hn)] = "g/: G@`"[round % 7];
                assert(!mystr_ok(
                    mystr_from_hex(a, mystr_new_exact(a, out, 2 * hn))));
                assert(!mystr_ok(
                    mystr_from_hex(a, mystr_new_exact(a, out, 2 * hn - 1))));
            }
        }

        /* JSON both ways */
        {
            size_t o = 0;
            for (size_t i = 0; i < hn; ++i) {
                const unsigned char c = h[i];
                const char* e = c == '"'    ? "\\\""
                                : c == '\\' ? "\\\\"
                                : c == '\b' ? "\\b"
                                : c == '\f' ? "\\f"
                                : c == '\n' ? "\\n"
                                : c == '\r' ? "\\r"
                                : c == '\t' ? "\\t"
                                            : NULL;
                if (e != NULL) {
                    memcpy(out + o, e, 2);
                    o += 2;
                } else if (c < 0x20) {
                    snprintf(out + o, 7, "\\u%04x", c);
                    o += 6;
                } else {
                    out[o++] = (char)c;
                }
            }
            MyStr* e = mystr_escape_json(a, s);
            assert(mystr_ok(e) && mystr_len(e) == o &&
                   memcmp(mystr_cstr(e), out, o) == 0);
            MyStr* u = mystr_unescape_json(a, e);
            assert(mystr_ok(u) && mystr_len(u) == hn &&
                   memcmp(mystr_cstr(u), h, hn) == 0);
            /* Raw text with backslashes: valid only as real escapes. */
            MyStr* r = mystr_unescape_json(a, s);
            int ok = 1;
            for (size_t i = 0; i < hn && ok; ++i) {
                if (h[i] != '\\') {
                    continue;
                }
                if (i + 1 < hn && h[i + 1] != '\0' && h[i + 1] != 'u' &&
                    strchr("\"\\/bfnrt", h[i + 1])) {
                    ++i;
                    continue;
                }
                uint32_t cp = 0;
                if (i + 1 >= hn || h[i + 1] != 'u' ||
                    !naive_hex4(h + i + 2, hn - i - 2, &cp) ||
                    (cp >= 0xDC00 && cp <= 0xDFFF)) {
                    ok = 0;
                    break;
                }
                i += 5;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    uint32_t low = 0;
                    if (i + 2 >= hn || h[i + 1] != '\\' || h[i + 2] != 'u' ||
                        !naive_hex4(h + i + 3, hn - i - 3, &low) ||
                        low < 0xDC00 || low > 0xDFFF) {
                        ok = 0;
                        break;
                    }
                    i += 6;
                }
            }
            assert((mystr_ok(r) != 0) == (ok != 0));
        }

        /* pad and repeat */
        {
            const uint32_t w = (uint32_t)(next_rand(&seed) % 80);
            MyStr* l = mystr_pad_left(a, s, mystr_width(w), '.');
            MyStr* rr = mystr_pad_right(a, s, mystr_width(w), '.');
            const size_t gap = w > hn ? w - hn : 0;
            assert(mystr_ok(l) && mystr_len(l) == hn + gap);
            assert(mystr_ok(rr) && mystr_len(rr) == hn + gap);
            for (size_t i = 0; i < gap; ++i) {
                assert(mystr_cstr(l)[i] == '.' &&
                       mystr_cstr(rr)[hn + i] == '.');
            }
            assert(memcmp(mystr_cstr(l) + gap, h, hn) == 0 &&
                   memcmp(mystr_cstr(rr), h, hn) == 0);
            const uint32_t times = (uint32_t)(next_rand(&seed) % 7);
            MyStr* rep = mystr_repeat(a, s, times);
            assert(mystr_ok(rep) && mystr_len(rep) == hn * times);
            for (uint32_t k = 0; k < times; ++k) {
                assert(memcmp(mystr_cstr(rep) + k * hn, h, hn) == 0);
            }
            assert(mystr_cstr(rep)[hn * times] == '\0');
        }

        /* natural order, against a second string much like the first */
        {
            unsigned char g[80];
            memcpy(g, h, hn);
            size_t gn = hn;
            const unsigned edits = next_rand(&seed) % 3;
            for (unsigned k = 0; k < edits && gn != 0; ++k) {
                g[next_rand(&seed) % gn] =
                    (unsigned char)("0129ab"[next_rand(&seed) % 6]);
            }
            if (next_rand(&seed) % 4 == 0 && gn != 0) {
                --gn;
            }
            MyStr* t2 = mystr_new_exact(a, (const char*)g, gn);
            const int want = naive_natural(
                (const char*)h, hn, (const char*)g, gn);
            assert(mystr_cmp_natural(s, t2) == want);
            assert(mystr_cmp_natural(t2, s) == -want);
        }
    }
    mymem_arena_destroy(a);
}

/* --- Batch C: base64, URL, edit distance, wrap, reverse ------------------- */

static size_t naive_edit(const unsigned char* a, size_t an,
                         const unsigned char* b, size_t bn) {

    size_t row[200];
    for (size_t i = 0; i <= an; ++i) {
        row[i] = i;
    }
    for (size_t j = 1; j <= bn; ++j) {
        size_t diag = row[0];
        row[0] = j;
        for (size_t i = 1; i <= an; ++i) {
            const size_t up = row[i];
            size_t best = diag + (a[i - 1] != b[j - 1]);
            if (row[i - 1] + 1 < best) {
                best = row[i - 1] + 1;
            }
            if (up + 1 < best) {
                best = up + 1;
            }
            row[i] = best;
            diag = up;
        }
    }
    return row[an];
}

/* Greedy wrap by words: a word goes on the line if the line stays within
 * `width`, else (if the line has a word already) a new line starts. */
static void naive_wrap(char* s, size_t n, size_t width) {

    size_t line = 0;
    size_t i = 0;
    int have_space = 0;
    size_t space = 0;
    while (i <= n) {
        size_t e = i;
        while (e < n && s[e] != ' ' && s[e] != '\n') {
            ++e;
        }
        if (e - line > width && have_space) {
            s[space] = '\n';
            line = space + 1;
        }
        if (e == n) {
            break;
        }
        if (s[e] == '\n') {
            line = e + 1;
            have_space = 0;
        } else {
            have_space = 1;
            space = e;
        }
        i = e + 1;
    }
}

static void batch_c_matches_naive(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    const char b64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned seed = 999u;
    unsigned char h[160];
    unsigned char g[160];
    char out[160 * 3 + 8];
    for (int round = 0; round < 20000; ++round) {
        mymem_arena_clear(a);
        const size_t hn = next_rand(&seed) % ((round & 7) == 0 ? 150 : 40);
        const unsigned kind = next_rand(&seed) % 3;
        for (size_t i = 0; i < hn; ++i) {
            const unsigned r = next_rand(&seed);
            h[i] = kind == 0   ? (unsigned char)r
                   : kind == 1 ? (unsigned char)("ab-._~ %+/Z9"[r % 12])
                               : (unsigned char)("ab   c\ndefg"[r % 11]);
        }
        MyStr* s = hn != 0 || (round & 1)
                       ? mystr_new_exact(a, (const char*)h, hn)
                       : mystr_new_exact(a, "", 0);

        /* base64 */
        {
            size_t o = 0;
            for (size_t i = 0; i < hn; i += 3) {
                const unsigned long n3 = ((unsigned long)h[i] << 16) |
                                         (i + 1 < hn
                                              ? (unsigned long)h[i + 1] << 8
                                              : 0) |
                                         (i + 2 < hn ? h[i + 2] : 0);
                out[o++] = b64[(n3 >> 18) & 63];
                out[o++] = b64[(n3 >> 12) & 63];
                out[o++] = i + 1 < hn ? b64[(n3 >> 6) & 63] : '=';
                out[o++] = i + 2 < hn ? b64[n3 & 63] : '=';
            }
            MyStr* e = mystr_to_base64(a, s);
            assert(mystr_ok(e) && mystr_len(e) == o &&
                   memcmp(mystr_cstr(e), out, o) == 0);
            MyStr* d = mystr_from_base64(a, e);
            assert(mystr_ok(d) && mystr_len(d) == hn &&
                   memcmp(mystr_cstr(d), h, hn) == 0);
            if (o != 0) {
                char bad[160 * 2];
                memcpy(bad, out, o);
                bad[next_rand(&seed) % o] = "!*- \x80"[round % 5];
                int still = 1; /* a '=' put where one already was is fine */
                for (size_t i = 0; i < o; ++i) {
                    still &= bad[i] == out[i];
                }
                assert(mystr_ok(mystr_from_base64(
                           a, mystr_new_exact(a, bad, o))) == (uint32_t)still);
                assert(!mystr_ok(
                    mystr_from_base64(a, mystr_new_exact(a, out, o - 1))));
                /* Bits past the data must be zero. */
                if (out[o - 1] == '=') {
                    memcpy(bad, out, o);
                    const size_t at = out[o - 2] == '=' ? o - 3 : o - 2;
                    const char* c = strchr(b64, bad[at]);
                    assert(c !=
                           NULL); /* the encoder only writes the alphabet */
                    const size_t mask = out[o - 2] == '=' ? 15 : 3;
                    if (c != NULL && ((size_t)(c - b64) & mask) == 0) {
                        bad[at] = b64[(size_t)(c - b64) + 1];
                        assert(!mystr_ok(
                            mystr_from_base64(a, mystr_new_exact(a, bad, o))));
                    }
                }
            }
        }

        /* URL */
        {
            size_t o = 0;
            for (size_t i = 0; i < hn; ++i) {
                const unsigned char c = h[i];
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '-' || c == '.' ||
                    c == '_' || c == '~') {
                    out[o++] = (char)c;
                } else {
                    snprintf(out + o, 4, "%%%02X", c);
                    o += 3;
                }
            }
            MyStr* e = mystr_url_encode(a, s);
            assert(mystr_ok(e) && mystr_len(e) == o &&
                   memcmp(mystr_cstr(e), out, o) == 0);
            MyStr* d = mystr_url_decode(a, e);
            assert(mystr_ok(d) && mystr_len(d) == hn &&
                   memcmp(mystr_cstr(d), h, hn) == 0);
            /* Raw text: valid exactly when each '%' has two hex digits. */
            int ok = 1;
            for (size_t i = 0; i < hn; ++i) {
                if (h[i] == '%') {
                    uint32_t v = 0;
                    unsigned char two[4] = {'0', '0', 0, 0};
                    if (i + 2 < hn) {
                        two[2] = h[i + 1];
                        two[3] = h[i + 2];
                    }
                    if (i + 2 >= hn || !naive_hex4(two, 4, &v)) {
                        ok = 0;
                        break;
                    }
                    i += 2;
                }
            }
            assert((mystr_ok(mystr_url_decode(a, s)) != 0) == (ok != 0));
        }

        /* edit distance, against a second string much like the first */
        {
            size_t gn = hn;
            memcpy(g, h, hn);
            const unsigned edits = next_rand(&seed) % 6;
            for (unsigned k = 0; k < edits; ++k) {
                const unsigned r = next_rand(&seed) % 3;
                if (r == 0 && gn != 0) {
                    g[next_rand(&seed) % gn] = (unsigned char)('a' + k);
                } else if (r == 1 && gn != 0) {
                    const size_t at = next_rand(&seed) % gn;
                    memmove(g + at, g + at + 1, gn - at - 1);
                    --gn;
                } else if (gn < sizeof g - 1) {
                    const size_t at = next_rand(&seed) % (gn + 1);
                    memmove(g + at + 1, g + at, gn - at);
                    g[at] = (unsigned char)('A' + k);
                    ++gn;
                }
            }
            if (round % 5 == 0) { /* sometimes wholly different */
                gn = next_rand(&seed) % 150;
                for (size_t i = 0; i < gn; ++i) {
                    g[i] = (unsigned char)("abc"[next_rand(&seed) % 3]);
                }
            }
            MyStr* t2 = mystr_new_exact(a, (const char*)g, gn);
            const size_t want = naive_edit(h, hn, g, gn);
            assert(mystr_edit_distance(a, s, t2) == want);
            assert(mystr_edit_distance(a, t2, s) == want);
        }

        /* wrap and reverse */
        {
            const size_t w = next_rand(&seed) % 12;
            memcpy(out, h, hn);
            naive_wrap(out, hn, w);
            MyStr* wr = mystr_wrap(a, s, (uint32_t)w);
            assert(mystr_ok(wr) && mystr_len(wr) == hn &&
                   memcmp(mystr_cstr(wr), out, hn) == 0);
            MyStr* rv = mystr_reverse(a, s);
            assert(mystr_ok(rv) && mystr_len(rv) == hn);
            for (size_t i = 0; i < hn; ++i) {
                assert((unsigned char)mystr_cstr(rv)[i] == h[hn - 1 - i]);
            }
        }
    }
    mymem_arena_destroy(a);
}

static void doubles_match_strtod(void) {

    MyArena* a = mymem_arena_create(MYMEM_MIB);
    assert(a != NULL);
    static const char* const fixed[] = {"0",
                                        "-0",
                                        "0.0",
                                        "-0.0",
                                        "1",
                                        "-1",
                                        ".5",
                                        "5.",
                                        "+2.5",
                                        "1e0",
                                        "1e22",
                                        "1e23",
                                        "1e-22",
                                        "1e-23",
                                        "9007199254740992",
                                        "9007199254740993",
                                        "123456789012345678",
                                        "1234567890123456789",
                                        "12345678901234567890",
                                        "0.1",
                                        "0.2",
                                        "0.3",
                                        "2.2250738585072014e-308",
                                        "1.7976931348623157e308",
                                        "4.9e-324",
                                        "0.000001",
                                        "1e-5",
                                        "3E8",
                                        "1.5e+3",
                                        "-7.25E-2",
                                        "00012.5000",
                                        "0.1e1",
                                        "123.456e-2"};
    for (size_t k = 0; k < sizeof fixed / sizeof fixed[0]; ++k) {
        double want = strtod(fixed[k], NULL);
        double got = -12345.0;
        double got_slice = -12345.0;
        MyStr* s = mystr_new(a, fixed[k]);
        assert(mystr_to_double(s, &got));
        assert(mystr_view_to_double(
            &(MyStrView){mystr_view(s).data, mystr_view(s).len}, &got_slice));
        assert(memcmp(&got, &want, sizeof got) == 0);
        assert(memcmp(&got_slice, &want, sizeof got) == 0);
    }
    unsigned seed = 777u;
    for (int round = 0; round < 20000; ++round) {
        mymem_arena_clear(a);
        seed = seed * 1103515245u + 12345u;
        const double mag = (double)(seed >> 8) / (double)(1u << 12);
        seed = seed * 1103515245u + 12345u;
        const int places = (int)((seed >> 16) % 18);
        const int sci = ((seed >> 8) & 1) != 0;
        char text[64];
        snprintf(text,
                 sizeof text,
                 sci ? "%.*e" : "%.*f",
                 places,
                 ((seed >> 9) & 1) != 0 ? -mag : mag);
        const double want = strtod(text, NULL);
        double got = 0;
        double got_slice = 0;
        MyStr* s = mystr_new(a, text);
        assert(mystr_to_double(s, &got));
        assert(mystr_view_to_double(
            &(MyStrView){mystr_view(s).data, mystr_view(s).len}, &got_slice));
        assert(memcmp(&got, &want, sizeof got) == 0);
        assert(memcmp(&got_slice, &want, sizeof got) == 0);
    }
    /* Not numbers, whichever path looks at them first. */
    static const char* const bad[] = {"",
                                      "-",
                                      "+",
                                      ".",
                                      "e5",
                                      "1e",
                                      "1e+",
                                      "1.5.2",
                                      "1,5",
                                      "--1",
                                      "1 ",
                                      " 1",
                                      "0x",
                                      "1e5x"};
    for (size_t k = 0; k < sizeof bad / sizeof bad[0]; ++k) {
        double v = 42.0;
        MyStr* s = mystr_new(a, bad[k]);
        assert(!mystr_to_double(s, &v) && v == 42.0); //-V550
        assert(!mystr_view_to_double(                 //-V550
                   &(MyStrView){mystr_view(s).data, mystr_view(s).len},
                   &v) &&
               v == 42.0);
    }
    mymem_arena_destroy(a);
}

static void string_functions(void) {

    MyArena* a = mymem_arena_create(64u * MYMEM_KIB);
    assert(a != NULL);
    MyStr* s = mystr_new(a, "Hello, World");
    MyStr* e = mystr_new(a, "");

    /* Comparing. */
    assert(mystr_eq_cstr(s, "Hello, World"));
    assert(!mystr_eq_cstr(s, "Hello, World!"));
    assert(!mystr_eq_cstr(s, "Hello, world"));
    assert(mystr_eq_cstr(e, ""));
    MyStr* abc = mystr_new(a, "abc");
    MyStr* abd = mystr_new(a, "abd");
    MyStr* ab = mystr_new(a, "ab");
    MyStr* b = mystr_new(a, "b");
    MyStr* hi = mystr_new(a, "\xff");
    assert(mystr_cmp(abc, abd) < 0);
    assert(mystr_cmp(abd, abc) > 0);
    assert(mystr_cmp(ab, abc) < 0); /* a prefix sorts first */
    assert(mystr_cmp(b, abc) > 0);  /* unlike mystr_cmp_len's length order */
    assert(mystr_cmp_len(b, abc) < 0);
    assert(mystr_cmp(abc, abc) == 0);
    assert(mystr_cmp(e, ab) < 0);
    assert(mystr_cmp(hi, abc) > 0); /* bytes compare unsigned */
    MyStr* up = mystr_new(a, "HELLO, world");
    assert(mystr_eq_nocase(s, up));
    assert(!mystr_eq_nocase(s, abc));
    assert(mystr_cmp_nocase(s, up) == 0);
    assert(mystr_cmp_nocase(mystr_new(a, "Apple"), mystr_new(a, "banana")) < 0);
    assert(mystr_cmp_nocase(mystr_new(a, "apple"), mystr_new(a, "BANANA")) < 0);
    assert(mystr_cmp_nocase(ab, mystr_new(a, "AbC")) < 0);
    /* '[' sits between 'Z' and 'a': folding must not reorder it. */
    assert(!mystr_eq_nocase(mystr_new(a, "["), mystr_new(a, "{")));
    {
        MyStr* words[] = {
            mystr_new(a, "pear"), mystr_new(a, "Apple"), mystr_new(a, "fig")};
        mystr_sort_by(words, 3, mystr_cmp_nocase);
        assert(mystr_eq_cstr(words[0], "Apple"));
        assert(mystr_eq_cstr(words[2], "pear"));
        mystr_sort_by(words, 3, mystr_cmp);
        assert(mystr_eq_cstr(words[0], "Apple")); /* 'A' < 'f' < 'p' */
    }

    /* Searching. */
    assert(mystr_find(s, "o").v == 4);
    assert(mystr_find(s, "World").v == 7);
    assert(mystr_find(s, "world").v == MYSTR_NPOS);
    assert(mystr_find(s, "").v == 0);
    assert(mystr_find(e, "").v == 0);
    assert(mystr_find(e, "x").v == MYSTR_NPOS);
    assert(mystr_find_from(s, mystr_pos(5), "o").v == 8);
    assert(mystr_find_from(s, mystr_pos(12), "").v == 12);
    assert(mystr_find_from(s, mystr_pos(13), "").v == MYSTR_NPOS);
    assert(mystr_rfind(s, "o").v == 8);
    assert(mystr_rfind(s, "").v == 12);
    assert(mystr_rfind(s, "Hello, World!").v == MYSTR_NPOS);
    assert(mystr_find_char(s, 'l').v == 2);
    assert(mystr_rfind_char(s, 'l').v == 10);
    assert(mystr_find_char(s, 'z').v == MYSTR_NPOS);
    assert(mystr_rfind_char(e, 'z').v == MYSTR_NPOS);
    assert(mystr_find_any(s, " ,").v == 5);
    assert(mystr_find_any(s, "W").v == 7);
    assert(mystr_find_any(s, "xyz").v == MYSTR_NPOS);
    assert(mystr_find_any(s, "").v == MYSTR_NPOS);
    assert(mystr_find_any(mystr_new(a, "a\xe9z"), "\xe9").v == 1);
    assert(mystr_contains(s, ", W"));
    assert(mystr_contains(s, ""));
    assert(!mystr_contains(s, "xyz"));
    assert(mystr_starts_with(s, "Hello"));
    assert(mystr_starts_with(s, ""));
    assert(!mystr_starts_with(s, "World"));
    assert(!mystr_starts_with(ab, "abc"));
    assert(mystr_ends_with(s, "World"));
    assert(mystr_ends_with(s, ""));
    assert(!mystr_ends_with(ab, "xab"));
    /* The shapes an 8-byte load at the string's end gets wrong when the
     * suffix's end is not the word's end: lengths either side of 8, with
     * every suffix from the whole string down to one byte, and a changed
     * byte past the suffix (it is not part of any match). */
    {
        static const char* const texts[] = {
            "a", "ab", "abcdefg", "abcdefgh", "abcdefghi", "abcdefghijkl"};
        for (int t = 0; t < (int)(sizeof texts / sizeof texts[0]); ++t) {
            const MyStr* x = mystr_new(a, texts[t]);
            const uint32_t len = mystr_len(x);
            assert(mystr_ok(x));
            for (uint32_t n = 0; n <= len + 1; ++n) {
                char suffix[16];
                /* A suffix longer than the string has no text to start
                 * from: "z" then the whole string. */
                if (n > len) {
                    suffix[0] = 'z';
                    memcpy(suffix + 1, texts[t], len);
                } else {
                    memcpy(suffix, texts[t] + (len - n), n);
                }
                suffix[n] = '\0';
                assert(mystr_ends_with(x, suffix) == (uint32_t)(n <= len));
            }
            char changed[16];
            snprintf(changed, sizeof changed, "%s", texts[t]);
            if (len != 0) {
                changed[len - 1] = 'z';
                assert(!mystr_ends_with(x, changed));
            }
        }
    }
    /* A suffix longer than the string made of the very bytes in front of
     * its text (the end of its 12-byte header, then the text): a compare
     * that reads before the text for a short string (GCC's branchless
     * ends_with) finds them equal, and only the length must say no. */
    {
        static const char* const shorts[] = {
            "", "a", "ab", "abc", "abcd", "abcde", "abcdef", "abcdefg"};
        for (int t = 0; t < (int)(sizeof shorts / sizeof shorts[0]); ++t) {
            const MyStr* x = mystr_new(a, shorts[t]);
            const uint32_t len = mystr_len(x);
            assert(mystr_ok(x));
            for (uint32_t n = len + 1; n <= 8; ++n) {
                char suffix[9];
                memcpy(suffix, mystr_cstr(x) + len - n, n);
                suffix[n] = '\0';
                /* A NUL among the header bytes would end the suffix early:
                 * the length form takes the bytes as they are. */
                assert(!mystr_ends_with_len(x, suffix, n));
                assert(mystr_ends_with(x, suffix) ==
                       (uint32_t)(strlen(suffix) <= len &&
                                  memcmp(mystr_cstr(x) + len - strlen(suffix),
                                         suffix,
                                         strlen(suffix)) == 0));
            }
        }
    }
    const MyStr* failed = mystr_from_hex(
        a, mystr_new(a, "zz")); /* a failed make */
    assert(!mystr_ok(failed));
    /* A failed make is the failed string: empty to every predicate and
     * search, not a crash. */
    assert(mystr_eq(failed, failed) == 1);
    assert(mystr_eq(failed, s) == 0);
    assert(mystr_eq_cstr(failed, "") == 1);
    assert(mystr_eq_cstr(failed, "x") == 0);
    assert(mystr_eq_nocase(failed, s) == 0);
    assert(mystr_starts_with(failed, "") == 1);
    assert(mystr_starts_with(failed, "x") == 0);
    assert(mystr_ends_with(failed, "") == 1);
    assert(mystr_contains(failed, "") == 1);
    assert(mystr_contains(failed, "x") == 0);
    assert(mystr_find(failed, "").v == 0);
    assert(mystr_find(failed, "x").v == MYSTR_NPOS);
    assert(mystr_find_from(failed, mystr_pos(1), "").v == MYSTR_NPOS);
    assert(mystr_rfind(failed, "").v == 0);
    assert(mystr_rfind(failed, "x").v == MYSTR_NPOS);
    assert(mystr_find_char(failed, 'x').v == MYSTR_NPOS);
    assert(mystr_rfind_char(failed, 'x').v == MYSTR_NPOS);
    assert(mystr_find_any(failed, "x").v == MYSTR_NPOS);
    assert(mystr_count(mystr_new(a, "aaaa"), "aa") == 2);
    assert(mystr_count(s, "l") == 3);
    assert(mystr_count(s, "") == 0);
    /* A NUL inside a string is data: the search sees past it. */
    MyStr* nul = mystr_new_exact(a, "ab\0cd", 5);
    assert(mystr_find(nul, "cd").v == 3);
    assert(mystr_find_char(nul, '\0').v == 2);

    /* Pieces. */
    MyStrView w = mystr_sub(s, mystr_pos(7), 5);
    assert(w.len == 5 && memcmp(w.data, "World", 5) == 0);
    MyStrView tail = mystr_sub(s, mystr_pos(7), MYSTR_TO_END);
    assert(tail.len == 5);
    MyStrView none = mystr_sub(s, mystr_pos(12), 3);
    assert(none.len == 0);
    assert(mystr_sub(s, mystr_pos(13), 1).len == 0); /* past the end is empty */
    MyStr* hello = mystr_substr(a, s, mystr_pos(0), 5);
    assert(mystr_ok(hello) && mystr_eq_cstr(hello, "Hello"));
    assert(mystr_cstr(hello)[5] == '\0');
    assert(!mystr_ok(mystr_substr(a, s, mystr_pos(99), 1)));
    MyStr* world = mystr_from_view(a, &w);
    assert(mystr_ok(world) && mystr_eq_cstr(world, "World"));
    const MyInterned iw = mystr_intern_view(a, &w);
    assert(mystr_ok(iw.s) && mystr_interned_eq(iw, mystr_intern(a, "World")));

    MyStr* padded = mystr_new(a, " \t\n hi there \r\v\f ");
    MyStrView t = mystr_trim(padded);
    assert(t.len == 8 && memcmp(t.data, "hi there", 8) == 0);
    MyStrView tl = mystr_trim_left(padded);
    assert(memcmp(tl.data, "hi there \r\v\f ", 13) == 0);
    assert(tl.len == 13);
    MyStrView tr = mystr_trim_right(padded);
    assert(tr.len == 12);
    assert(tr.data == (const uchar*)mystr_cstr(padded));
    assert(mystr_trim(mystr_new(a, "   ")).len == 0);
    assert(mystr_trim(e).len == 0);
    /* " hi " is bytes 3..6 of padded; trim it by hand via the view forms. */
    MyStrView tv = mystr_sub(padded, mystr_pos(3), 4);
    MyStrView tv2 = mystr_sub(padded, mystr_pos(4), 2);
    assert(tv2.len == 2 &&
           (const uchar*)tv.data == (const uchar*)mystr_cstr(padded) + 3);
    (void)tv;

    uint32_t n = 0;
    MyStrView* f = mystr_split(a, mystr_new(a, "a,,b"), ",", &n);
    assert(f != NULL && n == 3);
    assert(f[0].len == 1 && f[1].len == 0);
    assert(memcmp(f[2].data, "b", 1) == 0);
    /* A view passes to the slice functions as it is. */
    assert(mystr_view_len(&f[0]) == 1);
    f = mystr_split(a, e, ",", &n);
    assert(f != NULL && n == 1 && f[0].len == 0);
    f = mystr_split(a, mystr_new(a, "a::b::"), "::", &n);
    assert(f != NULL && n == 3 && f[2].len == 0);
    assert(mystr_split(a, s, "", &n) == NULL);
    assert(strstr(mymem_last_error(), "empty separator") != NULL);
    {
        MySplit pos = mystr_split_begin();
        MyPos start = mystr_pos_none();
        uint32_t len = 0;
        assert(!mystr_split_next(s, "", &pos, &start, &len));
    }

    /* Making new strings. */
    MyStr* parts[] = {mystr_new(a, "x"), mystr_new(a, "yy"), mystr_new(a, "")};
    MyStr* j = mystr_join(a, parts, 3, ", ");
    assert(mystr_ok(j) && mystr_eq_cstr(j, "x, yy, "));
    j = mystr_join(a, parts, 2, NULL);
    assert(mystr_ok(j) && mystr_eq_cstr(j, "xyy"));
    j = mystr_join(a, parts, 0, ",");
    assert(mystr_ok(j) && mystr_len(j) == 0);
    j = mystr_join(a, parts, 1, ",");
    assert(mystr_ok(j) && mystr_eq_cstr(j, "x"));
    MyStr* u = mystr_to_upper(a, mystr_new(a, "MiXed 123 \xc3\xa9z"));
    assert(mystr_ok(u) && mystr_eq_cstr(u, "MIXED 123 \xc3\xa9Z"));
    MyStr* l = mystr_to_lower(a, mystr_new(a, "MiXed [@`{]"));
    assert(mystr_ok(l) && mystr_eq_cstr(l, "mixed [@`{]"));
    assert(mystr_len(mystr_to_upper(a, e)) == 0);

    /* Reading numbers. */
    int64_t i = 7;
    uint64_t v = 7;
    double d = 7;
    assert(mystr_to_i64(mystr_new(a, "-42"), &i) && i == -42);
    assert(mystr_to_i64(mystr_new(a, "+42"), &i) && i == 42);
    assert(mystr_to_i64(mystr_new(a, "0"), &i) && i == 0);
    assert(mystr_to_i64(mystr_new(a, "9223372036854775807"), &i) &&
           i == INT64_MAX);
    assert(mystr_to_i64(mystr_new(a, "-9223372036854775808"), &i) &&
           i == INT64_MIN);
    i = 7;
    assert(!mystr_to_i64(mystr_new(a, "9223372036854775808"), &i) && i == 7);
    assert(strstr(mymem_last_error(), "out of range") != NULL);
    assert(!mystr_to_i64(mystr_new(a, "-9223372036854775809"), &i));
    assert(!mystr_to_i64(mystr_new(a, "12x"), &i));
    assert(strstr(mymem_last_error(), "is not") != NULL);
    assert(!mystr_to_i64(mystr_new(a, " 12"), &i));
    assert(!mystr_to_i64(mystr_new(a, "-"), &i));
    assert(!mystr_to_i64(e, &i));
    assert(!mystr_to_i64(mystr_new(a, "99999999999999999999999x"), &i));
    assert(strstr(mymem_last_error(), "is not") != NULL);
    assert(i == 7);
    assert(mystr_to_u64(mystr_new(a, "18446744073709551615"), &v) &&
           v == UINT64_MAX);
    /* The word-at-a-time path reads 8 digits a step, so its edges are the
       lengths either side of that: 7, 8, 9, 15, 16, 17, and a non-digit in
       each position of the first word. */
    assert(mystr_to_i64(mystr_new(a, "1234567"), &i) && i == 1234567);
    assert(mystr_to_i64(mystr_new(a, "12345678"), &i) && i == 12345678);
    assert(mystr_to_i64(mystr_new(a, "123456789"), &i) && i == 123456789);
    assert(mystr_to_i64(mystr_new(a, "123456789012345"), &i) &&
           i == 123456789012345LL);
    assert(mystr_to_i64(mystr_new(a, "1234567890123456"), &i) &&
           i == 1234567890123456LL);
    assert(mystr_to_i64(mystr_new(a, "12345678901234567"), &i) &&
           i == 12345678901234567LL);
    assert(mystr_to_i64(mystr_new(a, "00000000"), &i) && i == 0);
    assert(mystr_to_i64(mystr_new(a, "000000000000000042"), &i) && i == 42);
    assert(mystr_to_i64(mystr_new(a, "-12345678"), &i) && i == -12345678);
    assert(mystr_to_i64(mystr_new(a, "-12345678901234567"), &i) &&
           i == -12345678901234567LL);
    /* A non-digit anywhere in a whole word must be refused, not skipped. */
    {
        const char* const bad[] = {"1234567x",
                                   "1234x678",
                                   "x2345678",
                                   "12345678x123456789",
                                   "12345678 2345678",
                                   "12345-6",
                                   "+12345x78",
                                   "-1234567x"};
        for (size_t k = 0; k < sizeof bad / sizeof bad[0]; ++k) {
            i = 7;
            assert(!mystr_to_i64(mystr_new(a, bad[k]), &i) && i == 7);
        }
    }
    /* An empty string is not a number, and reading one must not touch its
       byte past the end. */
    assert(!mystr_to_i64(mystr_new(a, ""), &i) && i == 7);
    assert(!mystr_to_i64(mystr_new(a, "-"), &i) && i == 7);
    assert(!mystr_to_i64(mystr_new(a, "+"), &i) && i == 7);
    /* A byte over 127 in a word is not a digit either. */
    assert(!mystr_to_i64(mystr_new(a, "\xff\xff\xff\xff\xff\xff\xff\xff"), &i));
    assert(!mystr_to_u64(mystr_new(a, "18446744073709551616"), &v));
    assert(!mystr_to_u64(mystr_new(a, "-1"), &v));
    assert(mystr_to_u64(mystr_new(a, "+5"), &v) && v == 5);
    assert(mystr_to_double(mystr_new(a, "1.5"), &d) && d == 1.5);     //-V550
    assert(mystr_to_double(mystr_new(a, "-2e-3"), &d) && d == -2e-3); //-V550
    assert(mystr_to_double(mystr_new(a, "0x1p4"), &d) && d == 16.0);  //-V550
    assert(!mystr_to_double(mystr_new(a, "1e999"), &d));
    assert(strstr(mymem_last_error(), "out of range") != NULL);
    assert(!mystr_to_double(mystr_new(a, "1.5 "), &d));
    assert(!mystr_to_double(mystr_new(a, " 1.5"), &d));
    assert(!mystr_to_double(e, &d));
    assert(!mystr_to_double(mystr_new_exact(a,
                                            "1\0"
                                            "2",
                                            3),
                            &d));
    assert(d == -2e-3 || d == 16.0); //-V550

    /* The view forms, on fields straight out of a split. */
    MyStr* row = mystr_new(a, " 12 ,-3,2.25,x");
    f = mystr_split(a, row, ",", &n);
    assert(f != NULL && n == 4);
    assert(!mystr_view_to_i64(&f[0], &i)); /* trim first */
    {
        /* " 12 " -> "12" */
        const MyStrView tv0 = mystr_view_trim(&f[0]);
        assert(mystr_view_to_i64(&tv0, &i) && i == 12);
    }
    {
        /* mystr_view_sub: " 12 " cut as mystr_sub cuts a string. */
        const MyStrView s1 = mystr_view_sub(&f[0], mystr_pos(1), 2);
        assert(s1.len == 2 && s1.data == f[0].data + 1);
        const MyStrView s2 = mystr_view_sub(&f[0], mystr_pos(2), MYSTR_TO_END);
        assert(s2.len == 2 && s2.data == f[0].data + 2);
        const MyStrView s3 = mystr_view_sub(&f[0], mystr_pos(4), 1);
        assert(s3.len == 0 && s3.data == f[0].data + 4);
        const MyStrView s4 = mystr_view_sub(&f[0], mystr_pos(9), 1);
        assert(s4.len == 0 && s4.data == f[0].data + 4);
        const MyStrView s5 = mystr_view_sub(&f[0], mystr_pos(0), 0);
        assert(s5.len == 0 && s5.data == f[0].data);
    }
    assert(mystr_view_to_i64(&f[1], &i) && i == -3);
    assert(!mystr_view_to_u64(&f[1], &v));
    assert(mystr_view_to_double(&f[2], &d) && d == 2.25); //-V550
    /* The slice is not NUL-terminated: "2.25" is followed by ",x". */
    assert(!mystr_view_to_double(&f[3], &d));
    {
        /* A number longer than the stack copy goes through the heap. */
        char longnum[300];
        memset(longnum, '0', sizeof longnum);
        longnum[sizeof longnum - 3] = '.';
        longnum[sizeof longnum - 2] = '5';
        longnum[sizeof longnum - 1] = '\0';
        MyStrView lv = mystr_view(mystr_new(a, longnum));
        assert(mystr_view_to_double(&lv, &d) && d == 0.5); //-V550
        MyStrView sub280 = mystr_sub(mystr_new(a, longnum), mystr_pos(0), 280);
        assert(mystr_view_to_u64(&sub280, &v) && v == 0);
    }

    mymem_arena_destroy(a);
}

/* The failed string: what a make that could not succeed returns. It is a
 * real, empty, never-NULL string that is the same one everywhere, reads like
 * the empty string, and is never written. mystr_ok tells it from the rest. */
static void failed_string(void) {

    MyArena* a = mymem_arena_create(4096);
    assert(a != NULL);

    /* Three different failures give one and the same string. */
    const MyStr* bad_hex = mystr_from_hex(a, mystr_new(a, "zz"));
    const MyStr* bad_b64 = mystr_from_base64(a, mystr_new(a, "!!!!"));
    const MyStr* no_text = mystr_substr(
        a, mystr_new(a, "abc"), mystr_pos(99), 1);
    assert(bad_hex != NULL && bad_b64 != NULL && no_text != NULL);
    assert(bad_hex == bad_b64 && bad_b64 == no_text);
    assert(!mystr_ok(bad_hex));
    const MyStr* const f = bad_hex;

    /* ...and it is the same in another arena, and after a clear. */
    MyArena* other = mymem_arena_create(4096);
    assert(other != NULL);
    assert(mystr_from_hex(other, mystr_new(other, "q")) == f);
    mymem_arena_clear(a);
    assert(mystr_from_hex(a, mystr_new(a, "q")) == f);
    mymem_arena_destroy(other);

    /* A string that worked is ok, the empty one included; a copy of the
     * failed string is a real string. */
    const MyStr* real_empty = mystr_new(a, "");
    const MyStr* real_x = mystr_new(a, "x");
    assert(mystr_ok(real_empty) && mystr_ok(real_x));
    assert(real_empty != f && mystr_len(real_empty) == 0);
    assert(mystr_ok(mystr_new_exact(a, mystr_cstr(f), mystr_len(f))));
    assert(mystr_ok(mystr_to_upper(a, f)) && mystr_ok(mystr_reverse(a, f)));
    assert(mystr_ok(mystr_replace_all(a, f, mystr_this("a"), mystr_with("b"))));
    assert(mystr_ok(mystr_repeat(a, f, 5)) &&
           mystr_len(mystr_repeat(a, f, 5)) == 0);

    /* It reads as empty, and is never written by being read. */
    assert(mystr_len(f) == 0);
    assert(mystr_cstr(f)[0] == '\0');
    assert(MYSTR_HEAD(f)->len == 0);
    const uint64_t h = mystr_hash(f);
    assert(h == mystr_hash(real_empty) && h == mystr_hash(f));
    assert(mystr_len(f) == 0 && mystr_cstr(f)[0] == '\0');
    assert(mystr_eq(f, f) && mystr_eq(f, real_empty) &&
           mystr_eq(real_empty, f));
    assert(!mystr_eq(f, real_x) && !mystr_eq(real_x, f));
    assert(mystr_eq_cstr(f, "") && !mystr_eq_cstr(f, "x"));
    assert(mystr_cmp(f, real_empty) == 0 && mystr_cmp(f, real_x) < 0);
    assert(mystr_cmp(real_x, f) > 0 && mystr_cmp(f, f) == 0);
    assert(mystr_eq_nocase(f, real_empty) && !mystr_eq_nocase(f, real_x));

    /* Every search treats it as the empty string. */
    assert(mystr_starts_with(f, "") && !mystr_starts_with(f, "x"));
    assert(mystr_ends_with(f, "") && !mystr_ends_with(f, "x"));
    assert(mystr_ends_with_len(f, "", 0) && !mystr_ends_with_len(f, "xy", 2));
    assert(mystr_contains(f, "") && !mystr_contains(f, "x"));
    assert(mystr_find(f, "").v == 0 && mystr_find(f, "x").v == MYSTR_NPOS);
    assert(mystr_rfind(f, "x").v == MYSTR_NPOS);
    assert(mystr_find_char(f, 'x').v == MYSTR_NPOS);
    assert(mystr_count(f, "x") == 0 && mystr_count(f, "") == 0);
    assert(mystr_view(f).len == 0 && mystr_trim(f).len == 0);
    assert(mystr_sub(f, mystr_pos(0), 5).len == 0);
    int64_t i = 7;
    assert(!mystr_to_i64(f, &i));

    /* Every maker given it as input makes a real string from the empty one. */
    const MyStr* up = mystr_to_upper(a, f);
    assert(mystr_ok(up) && up != f && mystr_len(up) == 0);
    const MyStrPiece parts[] = {{"a", 1}, {mystr_cstr(f), 0}, {"b", 1}};
    const MyStr* joined = mystr_concat(a, parts, 3);
    assert(mystr_ok(joined) && mystr_eq_cstr(joined, "ab"));
    MyStr* strs[] = {(MyStr*)(void*)(uintptr_t)real_x,
                     (MyStr*)(void*)(uintptr_t)f};
    const MyStr* sep_joined = mystr_join(a, strs, 2, ",");
    assert(mystr_ok(sep_joined) && mystr_eq_cstr(sep_joined, "x,"));
    mystr_sort(strs, 2); /* the failed string sorts as the empty one: first */
    assert(strs[0] == f && strs[1] == real_x);

    /* It is what interning gives back when the string does not fit, too. */
    MyArena* tiny = mymem_arena_create(256);
    assert(tiny != NULL);
    int made = 0;
    char key[24];
    MyInterned in = {NULL};
    for (; made < 1000; ++made) {
        snprintf(key, sizeof key, "intern%d", made);
        in = mystr_intern(tiny, key);
        if (!mystr_ok(in.s)) {
            break;
        }
    }
    assert(made > 0 && made < 1000 && in.s == f);
    assert(mystr_interned_eq(in, mystr_intern(tiny, "another-new-string-xx")));
    mymem_arena_destroy(tiny);

    /* A full arena: every maker returns it, never NULL, and the arena is
     * left as it was (nothing half-made). */
    MyArena* full = mymem_arena_create(256);
    assert(full != NULL);
    for (int n = 0; n < 1000 && mystr_ok(mystr_new(full, "fill fill fill"));
         ++n) {
    }
    const uint32_t used = mymem_arena_get_used(full);
    const MyStr* big = mystr_new(a, "some text to work on");
    assert(!mystr_ok(mystr_new(full, "x")));
    assert(mystr_new(full, "x") == f);
    assert(mystr_new_n(full, "xyz", 2) == f);
    assert(mystr_new_exact(full, "xyz", 3) == f);
    assert(mystr_fmt(full, "%d", 42) == f);
    assert(mystr_fmt(full,
                     "%s",
                     "a rather long string that overflows the stack buffer "
                     "of the formatter, which is two hundred and fifty "
                     "six bytes, so this one takes the long path "
                     "through the arena as well: 0123456789 0123456789 "
                     "0123456789 0123456789 0123456789 0123456789") == f);
    assert(mystr_from_i64(full, -42) == f && mystr_from_u64(full, 42) == f);
    assert(mystr_from_i32(full, -42) == f && mystr_from_u32(full, 42) == f);
    assert(mystr_from_float(full, 1.5) == f);
    assert(mystr_substr(full, big, mystr_pos(0), 4) == f);
    assert(mystr_to_upper(full, big) == f && mystr_to_lower(full, big) == f);
    assert(mystr_replace_all(full, big, mystr_this("o"), mystr_with("0")) == f);
    assert(mystr_replace_first(full, big, mystr_this("o"), mystr_with("0")) ==
           f);
    assert(mystr_replace_first(
               full, big, mystr_this("text"), mystr_with("TEXT")) == f);
    assert(mystr_replace_char(full, big, 'o', '0') == f);
    assert(mystr_repeat(full, big, 3) == f && mystr_reverse(full, big) == f);
    assert(mystr_to_hex(full, big) == f && mystr_to_base64(full, big) == f);
    assert(mystr_escape_json(full, big) == f &&
           mystr_url_encode(full, big) == f);
    assert(mystr_join(full, strs, 2, ",") == f);
    assert(mystr_concat(full, parts, 3) == f);
    assert(mymem_arena_get_used(full) == used);
    assert(strlen(mymem_last_error()) > 0);
    /* A failed builder ends in it as well. */
    MyStrBuilder* bld = mystr_builder_begin(full);
    if (bld != NULL) {
        (void)mystr_builder_add_cstr(bld, "more than there is room for here");
        assert(mystr_builder_end(bld) == f);
    }
    mymem_arena_destroy(full);

    mymem_arena_destroy(a);
}

int mystr_test_main(void) {

    failed_string();
    walk_matches_made();
    rfind_char_every_place();
    any_set_every_place();
    natural_every_offset();
    search_matches_naive();
    batch_a_matches_naive();
    batch_b_matches_naive();
    batch_c_matches_naive();
    eq_cstr_at_page_edges();
    stack_builder_in_place();
    stack_builder_shares_arena();
    doubles_match_strtod();
    string_functions();
    compares_match_memcmp();
    sort_matches_qsort();
    sort_by_matches_qsort();
    fmt_matches_printf();
    numbers_match_printf();
    intern_survives_pops();

    MyArena* a = mymem_arena_create(4096);
    assert(a != NULL);

    MyStr* hello = mystr_new(a, "hello");
    assert(mystr_ok(hello));
    assert(strcmp(mystr_cstr(hello), "hello") == 0);
    assert(mystr_len(hello) == 5);
    assert(mystr_cstr(hello)[mystr_len(hello)] == '\0');

    /* Equal by bytes; not equal by length, and ordered byte-wise. */
    MyStr* hello2 = mystr_new(a, "hello");
    MyStr* hell = mystr_new(a, "hell");
    MyStr* world = mystr_new(a, "world");
    assert(mystr_eq(hello, hello2));
    assert(!mystr_eq(hello, hell));
    assert(mystr_cmp_len(hell, hello) < 0);
    assert(mystr_cmp_len(hello, world) < 0);
    assert(mystr_cmp_len(hello, hello2) == 0);

    /* mystr_cmp_qsort is a qsort comparator on a MyStr* array: same answer
     * as mystr_cmp, and qsort puts the strings in mystr_cmp order. */
    assert(mystr_cmp_qsort(&hello, &world) < 0);
    assert(mystr_cmp_qsort(&hell, &hello) < 0);
    assert(mystr_cmp_qsort(&hello, &hello2) == 0);
    {
        MyStr* unsorted[] = {world, hello, hell, hello2};
        qsort(unsorted, 4, sizeof unsorted[0], mystr_cmp_qsort);
        assert(mystr_len(unsorted[0]) <= mystr_len(unsorted[1]));
        assert(mystr_len(unsorted[1]) <= mystr_len(unsorted[2]));
        assert(mystr_len(unsorted[2]) <= mystr_len(unsorted[3]));
        assert(strcmp(mystr_cstr(unsorted[0]), "hell") == 0);
    }

    /* new_n stops at a NUL, like strndup; an empty string is fine. */
    MyStr* cut = mystr_new_n(a, "abcdef", 3);
    assert(mystr_ok(cut) && mystr_len(cut) == 3);
    assert(memcmp(mystr_cstr(cut), "abc", 3) == 0);

    /* new_exact stores all n bytes and does not look for a NUL, so a NUL in
     * the middle is data, not a terminator - that is the whole difference from
     * new_n, and the reason it can skip the scan. */
    MyStr* mid = mystr_new_exact(a, "ab\0cd", 5);
    assert(mystr_ok(mid) && mystr_len(mid) == 5);
    assert(memcmp(mystr_cstr(mid), "ab\0cd", 5) == 0);
    char no_nul3[3] = {'x', 'y', 'z'}; /* no NUL, no slack */
    MyStr* nx = mystr_new_exact(a, no_nul3, sizeof no_nul3);
    assert(mystr_ok(nx) && mystr_len(nx) == 3);
    assert(memcmp(mystr_cstr(nx), "xyz", 3) == 0);
    MyStr* early = mystr_new_n(a, "ab\0cd", 5);
    assert(mystr_ok(early) && mystr_len(early) == 2);
    MyStr* empty = mystr_new(a, "");
    assert(mystr_ok(empty) && mystr_len(empty) == 0);
    assert(strcmp(mystr_cstr(empty), "") == 0);

    /* A source with no NUL and no slack must not be read past its n bytes.
     * The 8-byte copy path only runs at exactly len == 8, so these shorter
     * buffers stay inside what the caller promised. */
    char exact3[3] = {'x', 'y', 'z'};
    MyStr* e3 = mystr_new_n(a, exact3, sizeof exact3);
    assert(mystr_ok(e3) && mystr_len(e3) == 3);
    assert(memcmp(mystr_cstr(e3), "xyz", 3) == 0);
    char exact8[8] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
    MyStr* e8 = mystr_new_n(a, exact8, sizeof exact8);
    assert(mystr_ok(e8) && mystr_len(e8) == 8);
    assert(memcmp(mystr_cstr(e8), "abcdefgh", 8) == 0);
    char exact9[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    MyStr* e9 = mystr_new_n(a, exact9, sizeof exact9);
    assert(mystr_ok(e9) && mystr_len(e9) == 9);
    assert(memcmp(mystr_cstr(e9), "123456789", 9) == 0);

    /* Formatting. */
    MyStr* made = mystr_fmt(a, "%s-%03d", "item", 7);
    assert(mystr_ok(made) && strcmp(mystr_cstr(made), "item-007") == 0);

    /* The fast path reserves room for the longest short result, formats into
     * it, then gives the unused tail back. Every length must come back with
     * the right string and leave the arena exactly as the string needs, so a
     * seqence of them must stay consistent and packed. */
    MyArena* fa = mymem_arena_create(64u * MYMEM_KIB);
    assert(fa != NULL);
    uint32_t prev_end = mymem_arena_get_used(fa);
    for (int k = 0; k <= 300; k += 7) {
        char want[400];
        const int wl = snprintf(want, sizeof want, "%0*d", k, k);
        MyStr* f = mystr_fmt(fa, "%0*d", k, k);
        assert(mystr_ok(f));
        assert(mystr_len(f) == (uint32_t)wl);
        assert(strcmp(mystr_cstr(f), want) == 0);
        /* Packed: the string begins where the previous one ended. */
        const uint32_t off = mymem_arena_get_used(fa) - mystr_len(f) - 1 - 12;
        assert(off >= prev_end);
        prev_end = mymem_arena_get_used(fa);
    }
    /* Long output still works and lands in the arena, not on the stack. */
    char longtext[512];
    memset(longtext, 'z', sizeof longtext);
    longtext[sizeof longtext - 1] = '\0';
    MyStr* fbig = mystr_fmt(fa, "%s", longtext);
    assert(mystr_ok(fbig) && mystr_len(fbig) == sizeof longtext - 1);
    assert(strcmp(mystr_cstr(fbig), longtext) == 0);
    mymem_arena_destroy(fa);

    /* Hash is stable, and non-zero so "not computed" stays distinct. */
    assert(mystr_hash(hello) != 0);
    assert(mystr_hash(hello) == mystr_hash(hello2));
    assert(mystr_hash(hello) != mystr_hash(world));

    /* A slice of a string borrows its bytes. */
    MyStrView view = mystr_view(hello);
    assert(view.len == 5 && memcmp(view.data, "hello", 5) == 0);

    /* Builders: one string from many pieces, with no extra copy of the
     * bytes when nothing else pushed. */
    MyStrBuilder* b = mystr_builder_begin(a);
    assert(b != NULL);
    assert(mystr_builder_add(b, "id=", 3));
    assert(mystr_builder_add_fmt(b, "%d", 42));
    assert(mystr_builder_add_char(b, ':'));
    assert(mystr_builder_add_str(b, hello));
    assert(mystr_builder_add_view(b, &view));
    MyStr* built = mystr_builder_end(b);
    assert(mystr_ok(built));
    assert(strcmp(mystr_cstr(built), "id=42:hellohello") == 0);

    /* An empty builder makes an empty string. */
    MyStrBuilder* eb = mystr_builder_begin(a);
    MyStr* ebuilt = mystr_builder_end(eb);
    assert(mystr_ok(ebuilt) && mystr_len(ebuilt) == 0);

    /* A reservation covers every add up to the stated total and end()'s
     * header re-push, so a builder filled exactly to its reservation still
     * ends without the arena having to grow. */
    MyStrBuilder* rb = mystr_builder_begin(a);
    assert(rb != NULL);
    const uint32_t rres = mystr_builder_reserve(rb, 8);
    assert(rres);
    assert(mystr_builder_add(rb, "abcd", 4));
    assert(mystr_builder_add(rb, "efgh", 4));
    MyStr* rbuilt = mystr_builder_end(rb);
    assert(mystr_ok(rbuilt));
    assert(strcmp(mystr_cstr(rbuilt), "abcdefgh") == 0);

    /* The reservation is a floor, not a limit: adding more than it promised
     * still builds the right string, falling back to the checked write once
     * the committed room is spent. This is what lets the unchecked append
     * trust the room it was given. */
    MyArena* small = mymem_arena_create(256);
    assert(small != NULL);
    MyStrBuilder* ob = mystr_builder_begin(small);
    assert(ob != NULL);
    assert(mystr_builder_reserve(ob, 4));
    assert(mystr_builder_add(ob, "abcd", 4));
    assert(mystr_builder_add(ob, "ef", 2)); /* past the reservation */
    assert(mystr_builder_add(ob, "ghijklmnop", 10));
    MyStr* obuilt = mystr_builder_end(ob);
    assert(mystr_ok(obuilt));
    assert(strcmp(mystr_cstr(obuilt), "abcdefghijklmnop") == 0);

    /* Same with pieces far larger than the reservation, so the overflow runs
     * well past the committed step and has to take the slow path repeatedly. */
    MyArena* roomy = mymem_arena_create(1024);
    assert(roomy != NULL);
    MyStrBuilder* lb = mystr_builder_begin(roomy);
    assert(lb != NULL);
    assert(mystr_builder_reserve(lb, 1));
    char big[200];
    memset(big, 'z', sizeof(big));
    big[sizeof(big) - 1] = '\0';
    assert(mystr_builder_add(lb, big, sizeof(big) - 1));
    MyStr* lbuilt = mystr_builder_end(lb);
    assert(mystr_ok(lbuilt) && mystr_len(lbuilt) == sizeof(big) - 1);
    assert(strcmp(mystr_cstr(lbuilt), big) == 0);
    mymem_arena_destroy(roomy);
    mymem_arena_destroy(small);

    /* A reservation past the arena's room fails and marks the builder failed;
     * the builder reports that and ends as NULL. */
    MyArena* tiny = mymem_arena_create(256);
    assert(tiny != NULL);
    MyStrBuilder* tb = mystr_builder_begin(tiny);
    assert(tb != NULL);
    assert(!mystr_builder_reserve(tb, MYMEM_MIB));
    assert(!mystr_builder_add(tb, "x", 1));
    assert(!mystr_ok(mystr_builder_end(tb)));
    mymem_arena_destroy(tiny);

    /* Interning: the same bytes come back as the same string. */
    const MyStr* in1 = mystr_intern(a, "key").s;
    const MyInterned in2 = mystr_intern(a, "key");
    assert(mystr_ok(in1) && mystr_interned_eq(in2, mystr_intern(a, "key")));
    const MyInterned in3 = mystr_intern(a, "other");
    assert(mystr_ok(in3.s) && !mystr_interned_eq(in3, in2));
    assert(mystr_ok(mystr_intern(a, "hello").s));
    const MyOffset in1_offset = mystr_offset_of(a, in1);

    /* Offsets: found again by offset, in this arena. Save the offset in a
     * variable: later calls (interning, here) push more and may move the
     * intern header, but never move a string that is already there. */
    const MyOffset off = mystr_offset_of(a, in1); //-V656
    assert(mymem_offset_valid(off));
    assert(mystr_at(a, off) == in1);

    /* Save, load into a fresh arena: every offset still names its string. */
    assert(mymem_arena_save(a, STR_FILE));
    MyArena* loaded = mymem_arena_create(4096);
    assert(loaded != NULL);
    assert(mymem_arena_load(loaded, STR_FILE));
    const MyStr* reloaded = mystr_at(loaded, in1_offset);
    assert(reloaded != NULL && strcmp(mystr_cstr(reloaded), "key") == 0);
    /* The loaded copy is a new address, but the same string. */
    assert(reloaded != in1 && mystr_eq(reloaded, in1));
    /* Interning works after a load too. */
    assert(mystr_intern(loaded, "key").s == reloaded);
    remove(STR_FILE);
    mymem_arena_destroy(loaded);

    mymem_arena_destroy(a);
    return 0;
}
