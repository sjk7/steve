/* mymem_bounds_test.c - Exhaustive tests of the uint32_t size limit.
 *
 * Every size and offset in mymem is at most MYMEM_MAX_SIZE (0xFFFFFFFF).
 * The only way that limit may show is a failure whose message ends
 * ": uint32 max is the maximum size: 4294967295 bytes": never a value cut
 * short, a wrapped sum, a wrong answer or a changed arena.
 *
 * 1. The size arithmetic (src/common/myarena_bounds.c) against a reference
 *    model that shares no code with it: plain 64-bit sums, and size * count
 *    exact in 128 bits. Checked on every combination of edge values, on an
 *    exhaustive small world, and on millions of random edge-biased cases.
 * 2. Every public function that takes a size or offset, on a real arena,
 *    at every edge value: it does exactly what the model says, and on
 *    failure leaves the arena as it was, with the uint32_t message exactly when
 *    the value is over the limit and never otherwise.
 * 3. Messages are per thread: another thread's failure does not touch this
 *    thread's mymem_last_error.
 */
#include "mymem.h"
#include "mymem_private.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

#define MAX32 0xFFFFFFFFu
static const char too_large_text[] =
    ": uint32 max is the maximum size: 4294967295 bytes";

static uint64_t case_count = 0;
static uint64_t mismatch_count = 0;

/* Report a mismatch (the first few in full), and count it. On stderr:
 * unexpected, so shown even with --quiet, and unbuffered, so seen even if a
 * later case crashes. */
#define MISMATCH(...)                                                          \
    do {                                                                       \
        if (++mismatch_count <= 10) {                                          \
            fprintf(stderr, "  MISMATCH line %d: ", __LINE__);                 \
            fprintf(stderr, __VA_ARGS__);                                      \
            fprintf(stderr, "\n");                                             \
        }                                                                      \
    } while (0)

/* --- Reference model ------------------------------------------------------ */

/* a * b, exact: the high and low 64 bits, from 32-bit halves. */
static void mul_128(uint64_t a, uint64_t b, uint64_t* hi, uint64_t* lo) {

    const uint64_t a_lo = a & MAX32;
    const uint64_t a_hi = a >> 32;
    const uint64_t b_lo = b & MAX32;
    const uint64_t b_hi = b >> 32;
    const uint64_t p0 = a_lo * b_lo;
    const uint64_t p1 = a_lo * b_hi;
    const uint64_t p2 = a_hi * b_lo;
    const uint64_t p3 = a_hi * b_hi;
    /* At most 3 * (2^32 - 1): cannot overflow. */
    const uint64_t middle = (p0 >> 32) + (p1 & MAX32) + (p2 & MAX32);
    *lo = (middle << 32) | (p0 & MAX32);
    *hi = p3 + (p1 >> 32) + (p2 >> 32) + (middle >> 32);
}

/* Is size * count over the limit? */
static int model_too_large(uint64_t size, uint64_t count) {

    uint64_t hi = 0;
    uint64_t lo = 0;
    mul_128(size, count, &hi, &lo);
    return hi != 0 || lo > MAX32;
}

/* Every value below is at most 2^32 - 1 by then, so sums of three fit. */
static int model_push(uint64_t base, uint64_t used, uint64_t capacity,
                      uint64_t size, uint64_t count, uint64_t align,
                      uint64_t* start, uint64_t* bytes) {

    uint64_t hi = 0;
    uint64_t lo = 0;
    mul_128(size, count, &hi, &lo);
    if (hi != 0 || lo > MAX32) {
        return 0;
    }
    const uint64_t misalign = (base % align + used % align) % align;
    const uint64_t pad = (align - misalign) % align;
    if (used + pad + lo > capacity) {
        return 0;
    }
    *start = used + pad;
    *bytes = lo;
    return 1;
}

static int model_range(uint64_t used, uint64_t offset, uint64_t size) {

    return offset <= used && size <= used && offset + size <= used;
}

static int model_room(uint64_t used, uint64_t capacity, uint64_t size) {

    return size <= capacity && used + size <= capacity;
}

static uint64_t model_commit(uint64_t end, uint64_t capacity) {

    const uint64_t steps = (end + MYMEM_COMMIT_STEP - 1) / MYMEM_COMMIT_STEP;
    const uint64_t target = steps * MYMEM_COMMIT_STEP;
    return target < capacity ? target : capacity;
}

/* --- Edge values ---------------------------------------------------------- */

/* Around every power of two that matters, and the factors of 2^32 - 1
 * (3 * 5 * 17 * 257 * 65537), so that size * count lands exactly on the
 * limit as well as one either side of it. */
static const uint64_t edges32[] = {
    0,          1,          2,          3,          5,          7,
    8,          9,          15,         16,         17,         255,
    257,        0x7FFF,     0x8000,     0x8001,     0xFFFF,     0x10000,
    0x10001,    0x33333333, 0x55555555, 0x55555556, 0x7FFFFFFE, 0x7FFFFFFF,
    0x80000000, 0x80000001, 0xFFFEFFFF, 0xFFFF0000, 0xFFFF0001, 0xFFFFFFFD,
    0xFFFFFFFE, 0xFFFFFFFF};
#define EDGES32_COUNT (sizeof(edges32) / sizeof(edges32[0]))

/* The 32-bit edges, then values only a 64-bit size_t can hold. */
static uint64_t edges64[EDGES32_COUNT + 9];
static size_t edges64_count = 0;

static void make_edges64(void) {

    for (size_t i = 0; i < EDGES32_COUNT; ++i) {
        edges64[edges64_count++] = edges32[i];
    }
    const uint64_t two_32 = (uint64_t)1 << 32;
    const uint64_t two_63 = (uint64_t)1 << 63;
    const uint64_t more[] = {two_32,
                             two_32 + 1,
                             two_32 + 3,
                             2 * two_32 - 1,
                             two_32 * 3,
                             two_63 - 1,
                             two_63,
                             ~(uint64_t)0 - 1,
                             ~(uint64_t)0};
    for (size_t i = 0; i < sizeof(more) / sizeof(more[0]); ++i) {
        edges64[edges64_count++] = more[i];
    }
}

static const uint64_t aligns[] = {1, 2, 4, 8, 16, 4096, 65536, 0x80000000};
#define ALIGN_COUNT (sizeof(aligns) / sizeof(aligns[0]))

/* --- 1. Arithmetic against the model ------------------------------------- */

static void check_push(uintptr_t base, uint64_t used, uint64_t capacity,
                       uint64_t size, uint64_t count, uint64_t align) {

    uint32_t start = 0xA5A5A5A5u;
    uint32_t bytes = 0xA5A5A5A5u;
    const int got = mymem_push_fits(base,
                                    (uint32_t)used,
                                    (uint32_t)capacity,
                                    size,
                                    count,
                                    (uint32_t)align,
                                    &start,
                                    &bytes);
    uint64_t want_start = 0;
    uint64_t want_bytes = 0;
    const int want = model_push((uint64_t)base,
                                used,
                                capacity,
                                size,
                                count,
                                align,
                                &want_start,
                                &want_bytes);
    ++case_count;
    if (got != want || (got && (start != want_start || bytes != want_bytes))) {
        MISMATCH("push_fits(base %#llx, used %llu, cap %llu, size %llu, "
                 "count %llu, align %llu) = %d, model %d",
                 (unsigned long long)base,
                 (unsigned long long)used,
                 (unsigned long long)capacity,
                 (unsigned long long)size,
                 (unsigned long long)count,
                 (unsigned long long)align,
                 got,
                 want);
    }
}

static void check_range(uint64_t used, uint64_t offset, uint64_t size) {

    const int got = mymem_range_ok((uint32_t)used, offset, size);
    ++case_count;
    if (got != model_range(used, offset, size)) {
        MISMATCH("range_ok(used %llu, offset %llu, size %llu) = %d",
                 (unsigned long long)used,
                 (unsigned long long)offset,
                 (unsigned long long)size,
                 got);
    }
}

static void check_room(uint64_t used, uint64_t capacity, uint64_t size) {

    const int got = mymem_room_for((uint32_t)used, (uint32_t)capacity, size);
    ++case_count;
    if (got != model_room(used, capacity, size)) {
        MISMATCH("room_for(used %llu, cap %llu, size %llu) = %d",
                 (unsigned long long)used,
                 (unsigned long long)capacity,
                 (unsigned long long)size,
                 got);
    }
}

static void check_commit(uint64_t end, uint64_t capacity) {

    const uint32_t got = mymem_commit_target((uint32_t)end, (uint32_t)capacity);
    ++case_count;
    if (got != model_commit(end, capacity)) {
        MISMATCH("commit_target(end %llu, cap %llu) = %lu",
                 (unsigned long long)end,
                 (unsigned long long)capacity,
                 (unsigned long)got);
    }
}

static void edge_grid(void) {

    const uintptr_t bases[] = {
        0, 1, 0xFFF, 0x1000, UINTPTR_MAX, UINTPTR_MAX - 0xFFF};
    for (size_t u = 0; u < EDGES32_COUNT; ++u) {
        for (size_t c = u; c < EDGES32_COUNT; ++c) {
            const uint64_t used = edges32[u];
            const uint64_t capacity = edges32[c]; /* edges32 is sorted */
            check_commit(used, capacity);
            for (size_t s = 0; s < edges64_count; ++s) {
                check_room(used, capacity, edges64[s]);
                for (size_t n = 0; n < edges64_count; ++n) {
                    for (size_t a = 0; a < ALIGN_COUNT; ++a) {
                        for (size_t b = 0; b < sizeof(bases) / sizeof(bases[0]);
                             ++b) {
                            check_push(bases[b],
                                       used,
                                       capacity,
                                       edges64[s],
                                       edges64[n],
                                       aligns[a]);
                        }
                    }
                }
            }
        }
        for (size_t o = 0; o < edges64_count; ++o) {
            for (size_t s = 0; s < edges64_count; ++s) {
                check_range(edges32[u], edges64[o], edges64[s]);
            }
        }
    }
}

/* Every combination of small values: no edge can hide between them. */
static void small_world(void) {

    for (uint64_t capacity = 0; capacity <= 24; ++capacity) {
        for (uint64_t used = 0; used <= capacity; ++used) {
            check_commit(used, capacity);
            for (uint64_t size = 0; size <= 30; ++size) {
                check_room(used, capacity, size);
                check_range(used, size / 2, size % 16);
                for (uint64_t count = 0; count <= 12; ++count) {
                    for (size_t a = 0; a < 5; ++a) { /* 1 .. 16 */
                        for (uintptr_t base = 0; base < 16; ++base) {
                            check_push(
                                base, used, capacity, size, count, aligns[a]);
                        }
                    }
                }
            }
        }
    }
}

/* xorshift64: reproducible, and good enough to pick test values. */
static uint64_t rng_state = 0x9E3779B97F4A7C15u;
static uint64_t next_random(void) {

    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

/* Half the time an edge value nudged by -2..+2, else a random value of a
 * random bit width. `max` caps it (for uint32_t values). */
static uint64_t random_value(uint64_t max) {

    const uint64_t r = next_random();
    uint64_t v = 0;
    if (r & 1) {
        v = edges64[(r >> 1) % edges64_count] + ((r >> 20) % 5) - 2;
    } else {
        const uint32_t bits = (uint32_t)((r >> 1) % 65);
        v = bits == 64 ? next_random()
                       : next_random() & (((uint64_t)1 << bits) - 1);
    }
    return v <= max ? v : v % ((max == ~(uint64_t)0) ? max : max + 1); //-V547
}

static void random_cases(uint64_t n) {

    for (uint64_t i = 0; i < n; ++i) {
        uint64_t used = random_value(MAX32);
        uint64_t capacity = random_value(MAX32);
        if (used > capacity) {
            const uint64_t t = used;
            used = capacity;
            capacity = t;
        }
        const uint64_t size = random_value(~(uint64_t)0);
        const uint64_t count = random_value(~(uint64_t)0);
        const uint64_t align = aligns[next_random() % ALIGN_COUNT];
        check_push(
            (uintptr_t)next_random(), used, capacity, size, count, align);
        check_range(used, random_value(~(uint64_t)0), size);
        check_room(used, capacity, size);
        check_commit(used, capacity);
    }
}

/* Every end value in the last three commit steps below 2^32. */
static void commit_sweep(void) {

    const uint64_t capacities[] = {MAX32,
                                   MAX32 - 1,
                                   MAX32 - MYMEM_COMMIT_STEP,
                                   (uint64_t)MAX32 + 1 - MYMEM_COMMIT_STEP};
    for (size_t c = 0; c < sizeof(capacities) / sizeof(capacities[0]); ++c) {
        const uint64_t capacity = capacities[c];
        for (uint64_t end = capacity - 3 * MYMEM_COMMIT_STEP; end <= capacity;
             ++end) {
            check_commit(end, capacity);
        }
    }
}

/* --- 2. The public functions on a real arena ------------------------------ */

#define CAPACITY 64
#define USED 10
static const char contents[USED + 1] = "0123456789";
#define BOUNDS_FILE "mymem_bounds.bin"

typedef struct Snapshot {
    uint32_t used;
    uint32_t committed;
    uchar bytes[CAPACITY];
} Snapshot;

static Snapshot take(const MyArena* a) {

    Snapshot s;
    memset(&s, 0, sizeof(s));
    s.used = mymem_arena_get_used(a);
    s.committed = mymem_arena_get_committed(a);
    memcpy(s.bytes, mymem_arena_get_data(a), s.used);
    return s;
}

static int same(const MyArena* a, const Snapshot* s) {

    return mymem_arena_get_used(a) == s->used && //-V522
           mymem_arena_get_committed(a) == s->committed &&
           memcmp(mymem_arena_get_data(a), s->bytes, s->used) == 0;
}

/* Back to exactly the 10 bytes of `contents`. */
static void reset(MyArena* a) {

    mymem_arena_clear(a);
    const int r = mymem_arena_write(a, contents, USED);
    assert(r);
    (void)r;
}

static int ends_with(const char* s, const char* end) {

    const size_t n = strlen(s);
    const size_t m = strlen(end);
    return n >= m && strcmp(s + n - m, end) == 0;
}

/* A failure: the arena is unchanged, and the message is the uint32_t one
 * exactly when the value was over the limit. */
static void expect_failure(const char* what, int r, int too_large,
                           const MyArena* a, const Snapshot* before) {

    ++case_count;
    if (r) {
        MISMATCH("%s: succeeded, model says it fails", what);
        return;
    }
    if (a != NULL && !same(a, before)) {
        MISMATCH("%s: failed but changed the arena", what);
    }
    if (too_large && !ends_with(mymem_last_error(), too_large_text)) {
        MISMATCH("%s: message '%s' lacks the uint32_t limit",
                 what,
                 mymem_last_error());
    }
    if (!too_large && strstr(mymem_last_error(), "uint32 max") != NULL) {
        MISMATCH("%s: message '%s' blames the uint32_t limit",
                 what,
                 mymem_last_error());
    }
}

/* A failed pointer-returning call, judged by mymem_last_error. */
static void expect_null(const char* what, const void* p, int too_large,
                        const MyArena* a, const Snapshot* before) {

    if (p != NULL) {
        ++case_count;
        MISMATCH("%s: returned a pointer, model says NULL", what);
        return;
    }
    expect_failure(what, 0, too_large, a, before);
}

/* A size_t can hold it (always on 64-bit; on 32-bit, only uint32_t values). */
static int fits_size_t(uint64_t v) { return v <= (uint64_t)SIZE_MAX; } //-V547

static void write_file(uint64_t length, size_t data_bytes) {

    uchar file[16 + CAPACITY];
    memset(file, 'x', sizeof(file));
    for (int i = 0; i < 4; ++i) {
        file[i] = (uchar)((uint32_t)MYMEM_ARENA_MAGIC >> (8 * i));
        file[4 + i] = (uchar)((uint32_t)MYMEM_ARENA_VERSION >> (8 * i));
    }
    for (int i = 0; i < 8; ++i) {
        file[8 + i] = (uchar)(length >> (8 * i));
    }
    FILE* f = fopen(BOUNDS_FILE, "wb");
    assert(f != NULL);
    fwrite(file, 1, 16 + data_bytes, f); //-V575
    fclose(f);
}

static void api_sizes(MyArena* a) {

    uchar src[CAPACITY];
    uchar dst[CAPACITY];
    memset(src, 'S', sizeof(src));
    const uint64_t free_bytes = CAPACITY - USED;

    for (size_t i = 0; i < edges64_count; ++i) {
        const uint64_t v = edges64[i];
        if (!fits_size_t(v)) {
            continue;
        }
        const size_t n = (size_t)v;
        const int over = v > MAX32;
        reset(a);
        const Snapshot before = take(a);

        /* write */
        int r = mymem_arena_write(a, src, n);
        if (v <= free_bytes) {
            ++case_count;
            if (!r || mymem_arena_get_used(a) != USED + v) {
                MISMATCH("write %llu bytes failed", (unsigned long long)v);
            }
            reset(a);
        } else {
            expect_failure("write", r, over, a, &before);
        }

        /* pop and pop_to */
        r = mymem_arena_pop(a, n);
        if (v <= USED) {
            ++case_count;
            if (!r || mymem_arena_get_used(a) != USED - v) {
                MISMATCH("pop %llu failed", (unsigned long long)v);
            }
            reset(a);
        } else {
            expect_failure("pop", r, over, a, &before);
        }
        if (v <= MAX32) { /* a MyMark is a uint32_t: no larger mark exists */
            r = mymem_arena_pop_to(a, mymem_mark((uint32_t)v));
            if (v <= USED) {
                ++case_count;
                if (!r || mymem_arena_get_used(a) != v) {
                    MISMATCH("pop_to %llu failed", (unsigned long long)v);
                }
                reset(a);
            } else {
                expect_failure("pop_to", r, over, a, &before);
            }
        }

        /* load and append_file, with a header claiming v bytes */
        const size_t follow = v <= CAPACITY ? (size_t)v : 0;
        write_file(v, follow);
        r = mymem_arena_load(a, BOUNDS_FILE);
        if (v <= CAPACITY) {
            ++case_count;
            if (!r || mymem_arena_get_used(a) != v) {
                MISMATCH("load of %llu bytes failed", (unsigned long long)v);
            }
            reset(a);
        } else {
            expect_failure("load", r, over, a, &before);
        }
        MyOffset at = mymem_offset_none();
        r = mymem_arena_append_file(a, BOUNDS_FILE, &at);
        if (v <= free_bytes) {
            ++case_count;
            if (!r || at.v != USED || mymem_arena_get_used(a) != USED + v) {
                MISMATCH("append of %llu bytes failed", (unsigned long long)v);
            }
            reset(a);
        } else {
            expect_failure("append_file", r, over, a, &before);
        }

        /* push_strn: n is only a limit; "hello" stops it at 5 */
        char* s = mymem_arena_push_strn(a, "hello", n);
        ++case_count;
        if (s == NULL || strlen(s) != (v < 5 ? v : 5)) {
            MISMATCH("push_strn(\"hello\", %llu)", (unsigned long long)v);
        }
        reset(a);

        /* read and get, at every offset */
        for (size_t j = 0; j < edges64_count; ++j) {
            const uint64_t off = edges64[j];
            /* An offset is a MyOffset, a uint32_t: the type cannot hold a
             * larger one, so those cases no longer exist to test. */
            if (!fits_size_t(off) || off > MAX32) {
                continue;
            }
            const int over_either = over;
            const int ok = model_range(USED, off, v);
            const uchar* p = mymem_arena_read(
                a, mymem_offset((uint32_t)off), n);
            if (ok) {
                ++case_count;
                if (p != mymem_arena_get_data(a) + off) {
                    MISMATCH("read(%llu, %llu)",
                             (unsigned long long)off,
                             (unsigned long long)v);
                }
            } else {
                expect_null("read", p, over_either, a, &before);
            }
            r = mymem_arena_get(a, mymem_offset((uint32_t)off), dst, n);
            if (ok) {
                ++case_count;
                if (!r || memcmp(dst, contents + off, (size_t)v) != 0) {
                    MISMATCH("get(%llu, %llu)",
                             (unsigned long long)off,
                             (unsigned long long)v);
                }
            } else {
                expect_failure("get", r, over_either, a, &before);
            }
        }
    }
}

static void api_pushes(MyArena* a) {

    uchar src[CAPACITY];
    memset(src, 'S', sizeof(src));
    /* Valid alignments, ones that are not a power of two, and ones over
     * the limit (a uint32_t would cut 2^32 to 0 and 2^32 + 8 to 8). */
    const uint64_t two_32 = (uint64_t)1 << 32;
    const uint64_t test_aligns[] = {
        1, 8, 4096, 0x80000000, 0, 3, 12, MAX32, two_32, two_32 + 8};
    const size_t align_count = sizeof(test_aligns) / sizeof(test_aligns[0]);

    for (size_t i = 0; i < edges64_count; ++i) {
        for (size_t j = 0; j < edges64_count; ++j) {
            const uint64_t size = edges64[i];
            const uint64_t count = edges64[j];
            if (!fits_size_t(size) || !fits_size_t(count)) {
                continue;
            }
            for (size_t k = 0; k < align_count; ++k) {
                const uint64_t align = test_aligns[k];
                if (!fits_size_t(align)) {
                    continue;
                }
                /* Over the limit is checked first, then the power of two,
                 * then the size: the message names the first problem. */
                const int align_over = align > MAX32;
                const int align_ok = align != 0 && (align & (align - 1)) == 0;
                reset(a);
                const Snapshot before = take(a);
                uint64_t start = 0;
                uint64_t bytes = 0;
                const int fits = !align_over && align_ok &&
                                 model_push((uint64_t)(uintptr_t)
                                                mymem_arena_get_data(a),
                                            USED,
                                            CAPACITY,
                                            size,
                                            count,
                                            align,
                                            &start,
                                            &bytes);
                const int over = align_over ||
                                 (align_ok && model_too_large(size, count));
                for (int fn = 0; fn < 3; ++fn) {
                    void* p = NULL;
                    if (fn == 0) {
                        p = mymem_arena_push(a,
                                             (size_t)size,
                                             mymem_count((size_t)count),
                                             mymem_align((size_t)align));
                    } else if (fn == 1) {
                        p = mymem_arena_push_zero(a,
                                                  (size_t)size,
                                                  mymem_count((size_t)count),
                                                  mymem_align((size_t)align));
                    } else {
                        p = mymem_arena_push_copy(a,
                                                  src,
                                                  (size_t)size,
                                                  mymem_count((size_t)count),
                                                  mymem_align((size_t)align));
                    }
                    if (fits) {
                        ++case_count;
                        if (p != mymem_arena_get_data(a) + start ||
                            mymem_arena_get_used(a) != start + bytes) {
                            MISMATCH("push %d (%llu x %llu, align %llu)",
                                     fn,
                                     (unsigned long long)size,
                                     (unsigned long long)count,
                                     (unsigned long long)align);
                        }
                        reset(a);
                    } else {
                        expect_null("push", p, over, a, &before);
                    }
                }
            }
        }
    }
}

/* create, and the two sides of the limit on an arena of the full size. */
static void api_create(void) {

    for (size_t i = 0; i < edges64_count; ++i) {
        const uint64_t v = edges64[i];
        if (v <= MAX32 || !fits_size_t(v)) {
            continue;
        }
        expect_null("create", mymem_arena_create((size_t)v), 1, NULL, NULL);
    }

    /* 4 GiB - 1 of address space, nothing committed: the largest arena. */
    MyArena* big = mymem_arena_create(MAX32);
    assert(big != NULL);
    assert(mymem_arena_get_capacity(big) == MAX32);
    const char one = '1';
    int r = mymem_arena_write(big, &one, 1);
    assert(r);
    const Snapshot after_one = take(big);

    /* With 1 byte used, MAX32 more bytes is not over the limit: it just
     * does not fit. One more than MAX32 is over the limit. */
    expect_failure("write 2^32 - 1 after 1",
                   mymem_arena_write(big, &one, MAX32),
                   0,
                   big,
                   &after_one);
    expect_null("push 2^32 - 1 after 1",
                mymem_arena_push(big, 1, mymem_count(MAX32), mymem_align(1)),
                0,
                big,
                &after_one);
    if (fits_size_t((uint64_t)MAX32 + 1)) {
        const size_t over = (size_t)((uint64_t)MAX32 + 1);
        expect_failure("write 2^32",
                       mymem_arena_write(big, &one, over),
                       1,
                       big,
                       &after_one);
        expect_null("push 2^32",
                    mymem_arena_push(big, 1, mymem_count(over), mymem_align(1)),
                    1,
                    big,
                    &after_one);
        expect_null(
            "push 2 x 2^31",
            mymem_arena_push(big, 2, mymem_count(0x80000000u), mymem_align(1)),
            1,
            big,
            &after_one);
    }
    /* Exactly the limit, from empty, is allowed by the arithmetic: the
     * model must agree that size * count == MAX32 is not over it. */
    ++case_count;
    if (model_too_large(3, 0x55555555u) ||     //-V560
        model_too_large(0xFFFF, 0x10001u) ||   //-V560
        !model_too_large(0x10000, 0x10000u)) { //-V560
        MISMATCH("model limits");
    }
    mymem_arena_destroy(big);
}

/* --- 3. Messages are per thread ------------------------------------------- */

static char thread_message[256];
static int thread_saw_clean_start = 0;

static void thread_body(void) {

    /* A new thread has seen no failure yet. */
    thread_saw_clean_start = mymem_last_error()[0] == '\0';
    MyArena* a = mymem_arena_create(64);
    assert(a != NULL);
    const uchar* p = mymem_arena_read(a, mymem_offset(100), 1);
    assert(p == NULL);
    (void)p;
    snprintf(thread_message, sizeof(thread_message), "%s", mymem_last_error());
    mymem_arena_destroy(a);
}

#ifdef _WIN32
static DWORD WINAPI thread_entry(LPVOID arg) {

    (void)arg;
    thread_body();
    return 0;
}
#else
static void* thread_entry(void* arg) {

    (void)arg;
    thread_body();
    return NULL;
}
#endif

static void per_thread_messages(void) {

    /* This thread fails first, then the other thread fails differently. */
    const MyArena* none = mymem_arena_create((size_t)MAX32 + 1);
    (void)none;
    char mine[256];
    snprintf(mine, sizeof(mine), "%s", mymem_last_error());
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, thread_entry, NULL, 0, NULL); //-V513
    assert(t != NULL);
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
#else
    pthread_t t = 0;
    const int err = pthread_create(&t, NULL, thread_entry, NULL);
    assert(err == 0);
    (void)err;
    pthread_join(t, NULL);
#endif
    ++case_count;
    const uint64_t mismatches_before = mismatch_count;
    if (!thread_saw_clean_start) {
        MISMATCH("a new thread started with an old failure");
    }
    if (strstr(thread_message, "offset 100") == NULL) {
        MISMATCH("other thread's message: '%s'", thread_message);
    }
    if (strcmp(mymem_last_error(), mine) != 0) {
        MISMATCH("the other thread overwrote this thread's message");
    }
    if (mismatch_count == mismatches_before) {
        printf("  (both failures are deliberate; each thread kept its own "
               "message)\n"
               "  this thread failed\n      ** AS EXPECTED **\n      %s\n\n"
               "  other thread failed\n      ** AS EXPECTED **\n      %s\n\n",
               mine,
               thread_message);
    }
}

int mymem_bounds_test_main(void) {

    make_edges64();

    printf("1. arithmetic against the model\n");
    uint64_t before = case_count;
    edge_grid();
    printf("  edge grid:     %llu cases\n",
           (unsigned long long)(case_count - before));
    before = case_count;
    small_world();
    printf("  small world:   %llu cases\n",
           (unsigned long long)(case_count - before));
    before = case_count;
    random_cases(2000000);
    printf("  random:        %llu cases\n",
           (unsigned long long)(case_count - before));
    before = case_count;
    commit_sweep();
    printf("  commit sweep:  %llu cases\n",
           (unsigned long long)(case_count - before));

    printf("2. public functions at every edge\n");
    fflush(stdout);
    before = case_count;
    MyArena* a = mymem_arena_create(CAPACITY);
    assert(a != NULL);
    api_sizes(a);
    api_pushes(a);
    mymem_arena_destroy(a);
    api_create();
    remove(BOUNDS_FILE);
    printf("  api:           %llu cases\n",
           (unsigned long long)(case_count - before));

    printf("3. messages are per thread\n");
    per_thread_messages();

    printf("%llu cases, %llu mismatches\n",
           (unsigned long long)case_count,
           (unsigned long long)mismatch_count);
    if (mismatch_count != 0) {
        fprintf(stderr,
                "mymem_bounds_test_main: %llu MISMATCHES\n",
                (unsigned long long)mismatch_count);
    }
    return mismatch_count == 0 ? 0 : 1;
}
