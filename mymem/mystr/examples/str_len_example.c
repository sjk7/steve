/* str_len_example.c - Reading string lengths through the head.
 *
 * Every MyStr begins with a MyStrHead, the one part of a string's layout a
 * program may read: its length, as a uint32_t, first. So a length is never
 * a call and never a scan:
 *
 *   - mystr_len(s) is a macro for MYSTR_HEAD(s)->len: one load, inlined
 *     into the loop with or without link-time optimisation. strlen on
 *     mystr_cstr(s) gives the same number but reads every byte to find it.
 *   - Code that only needs lengths can take `const MyStrHead*`: it states
 *     that the bytes are not read, and MYSTR_HEAD turns any MyStr* into one.
 *   - The bytes are at a fixed offset after the head (mystr_cstr), so the
 *     length and the first bytes of a short string share a cache line.
 *
 * This program checks each claim it prints, so it fails (as a test) if one
 * ever stops being true.
 */
#include "mystr.h"

#include <stdio.h>
#include <string.h>

/* mystr_len reads the head, and so does MYSTR_HEAD: the check compares the
 * two on purpose. */
//-V:MYSTR_HEAD:501

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

/* Needs only lengths, so it takes heads: the bytes are never touched. */
static uint64_t total_len(const MyStrHead* const* heads, size_t n) {

    uint64_t total = 0;
    for (size_t i = 0; i < n; ++i) {
        total += heads[i]->len;
    }
    return total;
}

/* The index of the longest string: lengths only, one load each. */
static size_t longest(const MyStr* const* strs, size_t n) {

    size_t best = 0;
    for (size_t i = 1; i < n; ++i) {
        if (MYSTR_HEAD(strs[i])->len > MYSTR_HEAD(strs[best])->len) {
            best = i;
        }
    }
    return best;
}

int main(void) {

    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);
    if (arena == NULL) {
        fprintf(stderr, "%s\n", mymem_last_error());
        return 1;
    }
    const char* words[] = {"head", "of", "a", "string", "is", "its length"};
    enum { N = sizeof words / sizeof words[0] };

    const MyStr* strs[N];
    for (size_t i = 0; i < N; ++i) {
        strs[i] = mystr_new(arena, words[i]);
        if (!mystr_ok(strs[i])) {
            fprintf(stderr, "%s\n", mymem_last_error());
            return 1;
        }
    }

    /* 1. mystr_len is the head's len: no call, no scan. */
    const MyStr* s = strs[5];
    printf("mystr_len(\"%s\") = %u\n", mystr_cstr(s), (unsigned)mystr_len(s));
    check(mystr_len(s) == MYSTR_HEAD(s)->len, "mystr_len reads the head");
    check(mystr_len(s) == strlen(mystr_cstr(s)), "the head agrees with strlen");

    /* 2. Lengths only: hand the heads to code that never reads bytes. */
    const MyStrHead* heads[N];
    size_t want = 0;
    for (size_t i = 0; i < N; ++i) {
        heads[i] = MYSTR_HEAD(strs[i]);
        want += strlen(words[i]);
    }
    const uint64_t total = total_len(heads, N);
    printf("total length of %d strings: %llu\n",
           (int)N,
           (unsigned long long)total);
    check(total == want, "summing heads gives the total length");

    /* 3. Picking by length touches only the heads. */
    const size_t at = longest(strs, N);
    printf("longest: \"%s\" (%u bytes)\n",
           mystr_cstr(strs[at]),
           (unsigned)mystr_len(strs[at]));
    check(at == 5, "the longest is found from the heads alone");

    /* 4. Walking an arena of strings: each head gives the length, and the
     *    next string follows the bytes, so the walk reads memory in order. */
    uint64_t walked = 0;
    for (const MyStr* w = mystr_first(arena); w != NULL;
         w = mystr_next(arena, w)) {
        walked += mystr_len(w);
    }
    printf("walked total: %llu\n", (unsigned long long)walked);
    check(walked == want, "walking the arena sees every head");

    /* 5. The bytes sit right after the head, at a fixed offset. */
    const char* const after_head = (const char*)(const void*)s +
                                   MYSTR_HEADER_BYTES;
    check(mystr_cstr(s) == after_head, "the bytes follow the head"); //-V547

    mymem_arena_destroy(arena);
    if (failures == 0) {
        printf("all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
