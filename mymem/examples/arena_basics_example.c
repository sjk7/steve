/* arena_basics_example.c - The everyday arena calls, and handling failure.
 *
 * An arena is one block of memory that you push things onto and free all
 * at once. There is no free() for one object: you roll the arena back to
 * an earlier point, or clear it. That makes allocation a pointer bump and
 * cleanup a single call, and nothing can leak piece by piece.
 *
 * The capacity is fixed when it is created and the arena never moves, so a
 * pointer into it stays valid until you roll back past it, clear it or
 * destroy it. A push that does not fit fails instead of growing.
 *
 * Failing, everywhere in mymem and mystr: a call that does something
 * returns 1 or 0; a call that returns a pointer returns NULL; one that
 * returns an offset returns an invalid MyOffset. mymem_last_error() then says
 * why. Section 6 shows it.
 *
 * This program checks each claim it prints, so it fails (as a test) if one
 * ever stops being true.
 */
#include "mymem.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what) {

    if (!ok) {
        printf("    FAILED: %s\n", what);
        ++failures;
    }
}

typedef struct MyPoint {
    double x;
    double y;
} MyPoint;

/* --- 1. Pushing typed arrays ----------------------------------------------
 *
 * The macros work out the size and alignment from the type. PUSH_ARRAY is
 * uninitialised (debug builds fill it with 0xCD so a forgotten field shows);
 * PUSH_ARRAY_ZERO is zeroed; PUSH_COPY copies an existing array in. */
static void typed_arrays(MyArena* arena) {

    MyPoint* pts = MYMEM_PUSH_ARRAY(arena, MyPoint, 3);
    for (int i = 0; i < 3; ++i) {
        pts[i].x = i;
        pts[i].y = i * 2.0;
    }
    int* counts = MYMEM_PUSH_ARRAY_ZERO(arena, int, 100);
    static const short primes[] = {2, 3, 5, 7, 11, 13};
    short* copy = MYMEM_PUSH_COPY(arena, short, primes, MYMEM_COUNTOF(primes));

    printf("    3 Points, 100 zeroed ints, 6 copied shorts: %u bytes used\n",
           mymem_arena_get_used(arena));
    check(pts[2].y == 4.0, "a pushed array is ordinary memory");
    check(counts[0] == 0 && counts[99] == 0, "PUSH_ARRAY_ZERO zeroes");
    check(memcmp(copy, primes, sizeof primes) == 0, "PUSH_COPY copies");
    check((uintptr_t)pts % MYMEM_ALIGNOF(MyPoint) == 0, "pushes are aligned");
}

/* --- 2. Strings -------------------------------------------------------------
 *
 * Copies in the arena, NUL-terminated. (For strings with a length, hash and
 * interning, see mystr.) */
static void strings(MyArena* arena) {

    const char* name = mymem_arena_push_str(arena, "config.ini");
    const char* stem = mymem_arena_push_strn(arena, "config.ini", 6);
    const char* path = mymem_arena_push_fmt(arena, "/etc/%s", name);

    printf("    push_str \"%s\", push_strn \"%s\", push_fmt \"%s\"\n",
           name,
           stem,
           path);
    check(strcmp(stem, "config") == 0, "push_strn stops at n");
    check(strcmp(path, "/etc/config.ini") == 0, "push_fmt formats");
}

/* --- 3. Rolling back to a mark ----------------------------------------------
 *
 * Note the used size, push freely, then pop back to it: everything pushed
 * after the mark goes in one call. */
static int sum_of_squares(MyArena* arena, int n) {

    const uint32_t mark = mymem_arena_get_used(arena);
    int* squares = MYMEM_PUSH_ARRAY(arena, int, n);
    int sum = 0;
    for (int i = 0; i < n; ++i) {
        squares[i] = i * i;
        sum += squares[i];
    }
    mymem_arena_pop_to(arena, mark); /* squares is gone from here on */
    return sum;
}

static void marks(MyArena* arena) {

    const uint32_t before = mymem_arena_get_used(arena);
    const int sum = sum_of_squares(arena, 1000);
    printf("    sum of squares below 1000: %d; used %u bytes before, %u "
           "after\n",
           sum,
           before,
           mymem_arena_get_used(arena));
    check(mymem_arena_get_used(arena) == before, "pop_to undoes the pushes");
}

/* --- 4. Temp scopes, nested ----------------------------------------------
 *
 * The same thing wrapped up: temp_begin records the mark, temp_end rolls
 * back to it. Scopes nest; end them in reverse order. */
static void temp_scopes(MyArena* arena) {

    const uint32_t start = mymem_arena_get_used(arena);
    MyArenaTemp outer = mymem_arena_temp_begin(arena);
    (void)mymem_arena_push_str(arena, "kept until the outer scope ends");
    const uint32_t in_outer = mymem_arena_get_used(arena);

    MyArenaTemp inner = mymem_arena_temp_begin(arena);
    (void)MYMEM_PUSH_ARRAY(arena, double, 512);
    const uint32_t in_inner = mymem_arena_get_used(arena);
    mymem_arena_temp_end(inner);
    const uint32_t after_inner = mymem_arena_get_used(arena);

    mymem_arena_temp_end(outer);
    printf("    used: %u, outer %u, inner %u, inner ended %u, outer ended %u\n",
           start,
           in_outer,
           in_inner,
           after_inner,
           mymem_arena_get_used(arena));
    check(after_inner == in_outer, "ending the inner scope keeps the outer's");
    check(mymem_arena_get_used(arena) == start, "ending the outer drops all");
}

/* --- 5. Offsets, not pointers, for anything kept --------------------------
 *
 * A pointer is only good while the arena is at this address. An offset is
 * good in any copy of the bytes (after save and load, in another process),
 * so keep offsets in data that outlives the arena's address. MYMEM_GET reads
 * a typed value from an offset safely, aligned or not. */
static void offsets(MyArena* arena) {

    MyPoint* p = MYMEM_PUSH_ARRAY(arena, MyPoint, 1);
    p->x = 1.5;
    p->y = -2.5;
    const MyOffset at = mymem_arena_offset_of(arena, p);

    MyPoint copy = {0.0, 0.0};
    const int got = MYMEM_GET(arena, at, copy);
    const void* again = mymem_arena_at(arena, at);

    printf("    the MyPoint is at offset %u; read back (%g, %g)\n",
           at.v,
           copy.x,
           copy.y);
    check(mymem_offset_valid(at) && got == 1 && copy.y == -2.5,
          "an offset finds the value again");
    check(again == (const void*)p,
          "mymem_arena_at turns it back into a pointer");
}

/* --- 6. Failure, and mymem_last_error -------------------------------------
 *
 * The arena never grows: a push that does not fit returns NULL and changes
 * nothing. The message is per thread, and only failures write it, so read
 * it straight after the call that failed. */
static void failures_and_messages(void) {

    MyArena* small = mymem_arena_create(256);
    if (small == NULL) {
        check(0, "create a 256-byte arena");
        return;
    }
    const uint32_t before = mymem_arena_get_used(small);
    double* big = MYMEM_PUSH_ARRAY(small, double, 1000);
    printf("    push 8000 bytes into 256: %s\n", big == NULL ? "NULL" : "?");
    printf("      why: %s\n", mymem_last_error());
    check(big == NULL, "a push that does not fit returns NULL");
    check(mymem_arena_get_used(small) == before, "and changes nothing");

    const int popped = mymem_arena_pop(small, 10);
    printf("    pop 10 bytes from an empty arena: %d\n", popped);
    printf("      why: %s\n", mymem_last_error());
    check(popped == 0, "a pop past the used bytes returns 0");

    char kept[256];
    snprintf(kept, sizeof kept, "%s", mymem_last_error());
    (void)mymem_arena_push_str(small, "fits");
    check(strcmp(mymem_last_error(), kept) == 0,
          "a success leaves the last message alone");
    mymem_arena_destroy(small);
}

/* --- 7. Reuse: clear, and commit ahead ------------------------------------
 *
 * create only reserves address space; memory is committed as it is reached.
 * clear empties the arena but keeps what is committed, so a reused arena
 * pays for its memory once. reserve commits room ahead of a big write. */
static void reuse(void) {

    MyArena* arena = mymem_arena_create(64u << 20); /* 64 MiB reserved */
    if (arena == NULL) {
        check(0, "create a 64 MiB arena");
        return;
    }
    const uint32_t committed_empty = mymem_arena_get_committed(arena);
    const int reserved = mymem_arena_reserve(arena, 1u << 20);
    const uint32_t committed_after = mymem_arena_get_committed(arena);
    (void)MYMEM_PUSH_ARRAY(arena, char, 1u << 20);
    mymem_arena_clear(arena);

    printf("    capacity %u MiB; committed: %u KiB empty, %u KiB after "
           "reserving 1 MiB; used after clear: %u\n",
           mymem_arena_get_capacity(arena) >> 20,
           committed_empty >> 10,
           committed_after >> 10,
           mymem_arena_get_used(arena));
    check(reserved == 1 && committed_after >= (1u << 20),
          "reserve commits room ahead");
    check(mymem_arena_get_committed(arena) == committed_after,
          "clear keeps the committed memory");
    check(mymem_arena_get_used(arena) == 0, "clear empties the arena");
    mymem_arena_destroy(arena);
}

int main(void) {

    MyArena* arena = mymem_arena_create(1u << 20);
    if (arena == NULL) {
        printf("create failed: %s\n", mymem_last_error());
        return 1;
    }
    printf("\n1. Pushing typed arrays\n");
    typed_arrays(arena);
    printf("\n2. Strings\n");
    strings(arena);
    printf("\n3. Rolling back to a mark\n");
    marks(arena);
    printf("\n4. Temp scopes, nested\n");
    temp_scopes(arena);
    printf("\n5. Offsets, not pointers, for anything kept\n");
    offsets(arena);
    printf("\n6. Failure, and mymem_last_error\n");
    failures_and_messages();
    printf("\n7. Reuse: clear, and commit ahead\n");
    reuse();

    mymem_arena_destroy(arena);
    printf("\n%s\n", failures == 0 ? "all checks passed" : "CHECKS FAILED");
    return failures == 0 ? 0 : 1;
}
