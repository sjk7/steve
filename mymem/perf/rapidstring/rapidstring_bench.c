/* rapidstring_bench.c - Wall-clock timing of mystr against rapidstring.
 *
 *   rapidstring_bench           time every operation (default: 50,000 calls)
 *   rapidstring_bench 200000    the same with 200,000 calls
 *   rapidstring_bench --quick   the same with 25,000 calls
 *   rapidstring_bench --checks  check that both sides make the same bytes,
 *                               then exit (no timing)
 *
 * rapidstring (https://github.com/cenit/rapidstring, a fork of John Boyer's
 * library, MIT licence) is a single C header: a 32-byte string that keeps up
 * to 31 bytes in place (its small-string buffer) and the rest on the heap.
 * It is not part of this repo: CMake fetches it, pinned, only when this
 * program is asked for (MYMEM_BENCH_RAPIDSTRING=ON). mystr and mymem never
 * use it.
 *
 * The rules are the std::string benchmark's (bindings/cpp/perf/
 * mystr_bench_test.cpp), on both sides alike:
 *
 *   1. Same output, kept: mystr's strings in an arena, rapidstring's in an
 *      array of rapidstring, until the next call.
 *   2. Same reuse: one arena per row, cleared each call; one array per row,
 *      whose strings are freed each call (rs_free, timed: what owning
 *      strings costs, against an arena's O(1) clear).
 *   3. Same loop and checksum: length plus first byte (sum_of / rs_sum).
 *   4. Where rapidstring has no function for the job (search, compare,
 *      case, numbers, split, trim), its side is what a rapidstring user
 *      writes: the C library on rs_data_c (memcmp, strstr, memchr,
 *      strtoll), and for pieces rs_init_w_n. The label names it.
 *
 * Two sizes: 8-byte pieces (in place on both: rapidstring's buffer holds 31)
 * and 64-byte pieces (heap for rapidstring, the arena for mystr).
 */
#include "mystr.h"

#include "rapidstring.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif

/* --- Timing --------------------------------------------------------------- */

static int64_t now_ns(void) {

#if defined(_WIN32)
    LARGE_INTEGER t;
    LARGE_INTEGER f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    return (int64_t)((double)t.QuadPart * 1e9 / (double)f.QuadPart);
#else
    struct timespec t = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + (int64_t)t.tv_nsec;
#endif
}

static uint64_t sink = 0; /* every result, so nothing is optimised away */

typedef uint64_t (*MyBenchFn)(long n);

static void sort_doubles(double* v, int count) {

    for (int a = 1; a < count; ++a) {
        const double x = v[a];
        int b = a - 1;
        while (b >= 0 && v[b] > x) {
            v[b + 1] = v[b];
            --b;
        }
        v[b + 1] = x;
    }
}

/* Nanoseconds per call of `fn(n)`: four untimed warm-up runs, then the
 * median of `tries` timed ones. */
static double ns_per_unit(MyBenchFn fn, long n, int tries) {

    double runs[16];
    if (tries > 16) {
        tries = 16;
    }
    for (int w = 0; w < 4; ++w) {
        sink += fn(n);
    }
    for (int t = 0; t < tries; ++t) {
        const int64_t t0 = now_ns();
        sink += fn(n);
        runs[t] = (double)(now_ns() - t0);
    }
    sort_doubles(runs, tries);
    return runs[tries / 2] / (double)(n > 0 ? n : 1);
}

/* --- Inputs, built once per size, before any timing ----------------------- */

enum { PIECE_MAX = 1000, JOIN_GROUP = 8 };

static long piece_size = 8;
static long piece_count = 0;

/* The same text three ways: C strings, mystr strings, rapidstrings. */
static char** pieces = NULL;
static size_t* piece_lens = NULL;
static const MyStr** my_pieces = NULL;
static rapidstring* rs_pieces = NULL;
/* "  " + piece + " \n", for trim. */
static char** padded = NULL;
static const MyStr** my_padded = NULL;
/* The piece with every 4th byte a ',', for split. */
static char** csv = NULL;
static const MyStr** my_csv = NULL;
/* Signed decimal numbers, for to_i64. */
static char** ints = NULL;
static const MyStr** my_ints = NULL;
static MyArena* input_arena = NULL;

static MyArena* start_arena(size_t bytes) {

    MyArena* a = mymem_arena_create(bytes + 64);
    if (a == NULL) {
        fprintf(stderr, "rapidstring_bench: %s\n", mymem_last_error());
        exit(2);
    }
    return a;
}

/* One arena per row, cleared each call; remade only to grow. */
static MyArena* reuse_arena(MyArena** kept, size_t bytes) {

    if (*kept != NULL && mymem_arena_get_capacity(*kept) >= bytes + 64) {
        mymem_arena_clear(*kept);
        return *kept;
    }
    if (*kept != NULL) {
        mymem_arena_destroy(*kept);
    }
    *kept = start_arena(bytes);
    return *kept;
}

static size_t bytes_for(long n) {

    return (size_t)n * ((size_t)piece_size + 40);
}

static char* copy_text(const char* s) {

    const size_t n = strlen(s);
    char* out = (char*)malloc(n + 1);
    if (out == NULL) {
        fprintf(stderr, "rapidstring_bench: out of memory\n");
        exit(2);
    }
    memcpy(out, s, n + 1);
    return out;
}

static long long number_for(long i) {

    static const long long scale[] = {
        1, 97, 9973, 999983, 99999989, 9999999967LL};
    const long long v = (long long)(i % PIECE_MAX) * scale[i % 6];
    return (i & 1) != 0 ? -v : v;
}

static void free_inputs(void) {

    for (long i = 0; i < piece_count; ++i) {
        free(pieces[i]);
        free(padded[i]);
        free(csv[i]);
        free(ints[i]);
        rs_free(&rs_pieces[i]);
    }
    free((void*)pieces);
    free(piece_lens);
    free((void*)my_pieces);
    free(rs_pieces);
    free((void*)padded);
    free((void*)my_padded);
    free((void*)csv);
    free((void*)my_csv);
    free((void*)ints);
    free((void*)my_ints);
    if (input_arena != NULL) {
        mymem_arena_destroy(input_arena);
        input_arena = NULL;
    }
    piece_count = 0;
}

static void* alloc_array(long n, size_t each) {

    void* p = calloc((size_t)n, each);
    if (p == NULL) {
        fprintf(stderr, "rapidstring_bench: out of memory\n");
        exit(2);
    }
    return p;
}

static void fill_inputs(long n) {

    free_inputs();
    piece_count = n;
    pieces = (char**)alloc_array(n, sizeof(char*));
    piece_lens = (size_t*)alloc_array(n, sizeof(size_t));
    my_pieces = (const MyStr**)alloc_array(n, sizeof(MyStr*));
    rs_pieces = (rapidstring*)alloc_array(n, sizeof(rapidstring));
    padded = (char**)alloc_array(n, sizeof(char*));
    my_padded = (const MyStr**)alloc_array(n, sizeof(MyStr*));
    csv = (char**)alloc_array(n, sizeof(char*));
    my_csv = (const MyStr**)alloc_array(n, sizeof(MyStr*));
    ints = (char**)alloc_array(n, sizeof(char*));
    my_ints = (const MyStr**)alloc_array(n, sizeof(MyStr*));
    input_arena = start_arena((size_t)n * (3 * (size_t)piece_size + 300));
    /* Each kind of input made in its own pass, so each lies together on
     * both sides: mystr's in a run of the arena, rapidstring's heap buffers
     * in a run of malloc's. Made all at once, a row would read strings
     * spread among the others, and the side that happened to be laid out
     * more compactly would win on cache misses, not on the code. */
    for (long i = 0; i < n; ++i) {
        char text[256];
        const int prefix = snprintf(text, 16, "k%ld:", i % PIECE_MAX);
        const long total = piece_size > 0 ? piece_size : 1;
        for (long k = prefix; k < total; ++k) {
            text[k] = 'x';
        }
        text[total] = '\0'; /* cuts the prefix short if total is less */
        pieces[i] = copy_text(text);
        piece_lens[i] = strlen(text);
    }
    for (long i = 0; i < n; ++i) {
        my_pieces[i] = mystr_new_exact(input_arena, pieces[i], piece_lens[i]);
    }
    for (long i = 0; i < n; ++i) {
        rs_init_w_n(&rs_pieces[i], pieces[i], piece_lens[i]);
    }
    for (long i = 0; i < n; ++i) {
        char pad[300];
        snprintf(pad, sizeof pad, "  %s \n", pieces[i]);
        padded[i] = copy_text(pad);
    }
    for (long i = 0; i < n; ++i) {
        my_padded[i] = mystr_new(input_arena, padded[i]);
    }
    for (long i = 0; i < n; ++i) {
        csv[i] = copy_text(pieces[i]);
        for (size_t k = 3; k < piece_lens[i]; k += 4) {
            csv[i][k] = ',';
        }
    }
    for (long i = 0; i < n; ++i) {
        my_csv[i] = mystr_new(input_arena, csv[i]);
    }
    for (long i = 0; i < n; ++i) {
        char num[32];
        snprintf(num, sizeof num, "%lld", number_for(i));
        ints[i] = copy_text(num);
    }
    for (long i = 0; i < n; ++i) {
        my_ints[i] = mystr_new(input_arena, ints[i]);
    }
}

/* The checksums, the same two reads on each side (rule 3); never 0. */
static uint64_t sum_of(const MyStr* s) {

    return s == NULL ? 1 : (uint64_t)mystr_len(s) + (uchar)mystr_cstr(s)[0];
}

static uint64_t rs_sum(const rapidstring* s) {

    return (uint64_t)rs_len(s) + (uchar)rs_data_c(s)[0];
}

/* rapidstring's side of rule 2: one array per row whose strings are freed at
 * the start of each call. */
typedef struct MyKept {
    rapidstring* strs;
    long count;
    long cap;
} MyKept;

static rapidstring* kept_reset(MyKept* k, long n) {

    for (long i = 0; i < k->count; ++i) {
        rs_free(&k->strs[i]);
    }
    k->count = 0;
    if (k->cap < n) {
        free(k->strs);
        k->strs = (rapidstring*)alloc_array(n, sizeof(rapidstring));
        k->cap = n;
    }
    return k->strs;
}

/* --- Making strings ------------------------------------------------------- */

static uint64_t new_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_new_exact(a, pieces[i], piece_lens[i]));
    }
    return sum;
}

static uint64_t new_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        rs_init_w_n(&out[i], pieces[i], piece_lens[i]);
        kept.count = i + 1;
        sum += rs_sum(&out[i]);
    }
    return sum;
}

static uint64_t new_cstr_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_new(a, pieces[i]));
    }
    return sum;
}

static uint64_t new_cstr_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        rs_init_w(&out[i], pieces[i]);
        kept.count = i + 1;
        sum += rs_sum(&out[i]);
    }
    return sum;
}

/* A copy of a string of the library's own kind. */
static uint64_t copy_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStr* s = my_pieces[i];
        sum += sum_of(mystr_new_exact(a, mystr_cstr(s), mystr_len(s)));
    }
    return sum;
}

static uint64_t copy_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        rs_init_w_rs(&out[i], &rs_pieces[i]);
        kept.count = i + 1;
        sum += rs_sum(&out[i]);
    }
    return sum;
}

/* All n pieces appended into one string. */
static uint64_t append_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) + (size_t)n * 4);
    MyStrBuilder* b = mystr_builder_begin(a);
    for (long i = 0; i < n; ++i) {
        mystr_builder_add(b, pieces[i], piece_lens[i]);
    }
    return sum_of(mystr_builder_end(b));
}

static uint64_t append_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, 1);
    rs_init(&out[0]);
    kept.count = 1;
    for (long i = 0; i < n; ++i) {
        rs_cat_n(&out[0], pieces[i], piece_lens[i]);
    }
    return rs_sum(&out[0]);
}

static uint64_t append_reserved_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) + (size_t)n * 4);
    MyStrBuilder* b = mystr_builder_begin(a);
    mystr_builder_reserve(b, (size_t)n * (size_t)piece_size);
    for (long i = 0; i < n; ++i) {
        mystr_builder_add(b, pieces[i], piece_lens[i]);
    }
    return sum_of(mystr_builder_end(b));
}

static uint64_t append_reserved_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, 1);
    rs_init_w_cap(&out[0], (size_t)n * (size_t)piece_size);
    kept.count = 1;
    for (long i = 0; i < n; ++i) {
        rs_cat_n(&out[0], pieces[i], piece_lens[i]);
    }
    return rs_sum(&out[0]);
}

/* Three pieces into one short string, each result kept: a builder on the
 * stack against rs_init_w_n then two rs_cat_n. */
static uint64_t concat_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) * 2);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        MyStrBuilderStorage storage;
        MyStrBuilder* b = mystr_builder_init(&storage, a);
        mystr_builder_add(b, "item ", 5);
        mystr_builder_add(b, pieces[i], piece_lens[i]);
        mystr_builder_add(b, ";", 1);
        sum += sum_of(mystr_builder_end(b));
    }
    return sum;
}

/* The same three pieces in one call, every piece known at the call. */
static uint64_t concat_one_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) * 2);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStrPiece parts[3] = {
            {"item ", 5}, {pieces[i], piece_lens[i]}, {";", 1}};
        sum += sum_of(mystr_concat(a, parts, 3));
    }
    return sum;
}

static uint64_t concat_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        rs_init_w_n(&out[i], "item ", 5);
        kept.count = i + 1;
        rs_cat_n(&out[i], pieces[i], piece_lens[i]);
        rs_cat_n(&out[i], ";", 1);
        sum += rs_sum(&out[i]);
    }
    return sum;
}

/* Bytes 2 .. 2 + size/2 as a new string. */
static uint64_t substr_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    const uint32_t len = (uint32_t)piece_size / 2;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_substr(a, my_pieces[i], 2, len));
    }
    return sum;
}

static uint64_t substr_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    const size_t len = (size_t)piece_size / 2;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const rapidstring* s = &rs_pieces[i];
        const size_t room = rs_len(s) - 2;
        rs_init_w_n(&out[i], rs_data_c(s) + 2, len < room ? len : room);
        kept.count = i + 1;
        sum += rs_sum(&out[i]);
    }
    return sum;
}

/* Eight pieces to a result with ", " between, sized once on both sides. */
static uint64_t join_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) * 2);
    MyStr* const* parts = (MyStr* const*)(void*)my_pieces;
    uint64_t sum = 0;
    for (long i = 0; i + JOIN_GROUP <= n; i += JOIN_GROUP) {
        sum += sum_of(mystr_join(a, parts + i, JOIN_GROUP, ", "));
    }
    return sum;
}

static uint64_t join_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n / JOIN_GROUP + 1);
    const char* sep = ", ";
    uint64_t sum = 0;
    long made = 0;
    for (long i = 0; i + JOIN_GROUP <= n; i += JOIN_GROUP) {
        const size_t sep_len = strlen(sep);
        size_t total = sep_len * (JOIN_GROUP - 1);
        for (long k = 0; k < JOIN_GROUP; ++k) {
            total += rs_len(&rs_pieces[i + k]);
        }
        rapidstring* r = &out[made];
        rs_init_w_cap(r, total);
        kept.count = ++made;
        for (long k = 0; k < JOIN_GROUP; ++k) {
            if (k != 0) {
                rs_cat_n(r, sep, sep_len);
            }
            rs_cat_rs(r, &rs_pieces[i + k]);
        }
        sum += rs_sum(r);
    }
    return sum;
}

static uchar upper_ascii(uchar c) {

    return (uchar)(c - 'a') < 26u ? (uchar)(c - 32) : c;
}

static uint64_t upper_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_to_upper(a, my_pieces[i]));
    }
    return sum;
}

static uint64_t upper_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        rs_init_w_rs(&out[i], &rs_pieces[i]);
        kept.count = i + 1;
        char* d = rs_data(&out[i]);
        const size_t len = rs_len(&out[i]);
        for (size_t k = 0; k < len; ++k) {
            d[k] = (char)upper_ascii((uchar)d[k]);
        }
        sum += rs_sum(&out[i]);
    }
    return sum;
}

/* --- Reading: compare and search, nothing made ---------------------------- */

/* Length alone: mystr_len reads the string's head in place, rs_len a member. */
/* Both sides cycle over the first LEN_SPAN strings (i & (LEN_SPAN - 1)),
 * which stay in cache, so the row times the length read and not the memory
 * around it. Over all n strings it timed the layouts: rapidstring's length
 * is in its 24-byte struct, all side by side in one array; mystr's is in
 * each string's header next to its bytes, a new cache line per string at
 * 64 bytes whichever function reads it. */
#define LEN_SPAN 1024 /* a power of two */

static uint64_t len_my(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStr* s = my_pieces[i & (LEN_SPAN - 1)];
        sum += 1 + mystr_len(s);
    }
    return sum;
}

static uint64_t len_rs(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += 1 + rs_len(&rs_pieces[i & (LEN_SPAN - 1)]);
    }
    return sum;
}

static uint64_t eq_my(long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += 1 + (uint64_t)mystr_eq(my_pieces[i - 1], my_pieces[i]);
    }
    return sum;
}

static int rs_equal(const rapidstring* a, const rapidstring* b) {

    const size_t n = rs_len(a);
    return n == rs_len(b) && memcmp(rs_data_c(a), rs_data_c(b), n) == 0;
}

static uint64_t eq_rs(long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += 1 + (uint64_t)rs_equal(&rs_pieces[i - 1], &rs_pieces[i]);
    }
    return sum;
}

static uint64_t cmp_lex_my(long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += 1 +
               (uint64_t)(mystr_cmp_lex(my_pieces[i - 1], my_pieces[i]) < 0);
    }
    return sum;
}

/* strcmp's order: memcmp over the shorter, then the shorter first. */
static int rs_compare(const rapidstring* a, const rapidstring* b) {

    const size_t la = rs_len(a);
    const size_t lb = rs_len(b);
    const int r = memcmp(rs_data_c(a), rs_data_c(b), la < lb ? la : lb);
    return r != 0 ? r : (la > lb) - (la < lb);
}

static uint64_t cmp_lex_rs(long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += 1 + (uint64_t)(rs_compare(&rs_pieces[i - 1], &rs_pieces[i]) < 0);
    }
    return sum;
}

/* Each search twice, with a needle every piece holds (hit) and one none
 * holds (miss), the needles the std::string harness uses: a miss reads the
 * whole string, a hit stops early, and the two can rank differently. */
#define FIND_ROWS(name, needle)                                                \
    static uint64_t name##_my(long n) {                                        \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const uint32_t at = mystr_find(my_pieces[i], needle);              \
            sum += 1 + (at == MYSTR_NPOS ? 0 : (uint64_t)at);                  \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    static uint64_t name##_rs(long n) {                                        \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const char* d = rs_data_c(&rs_pieces[i]);                          \
            const char* at = strstr(d, needle);                                \
            sum += 1 + (at == NULL ? 0 : (uint64_t)(at - d));                  \
        }                                                                      \
        return sum;                                                            \
    }
FIND_ROWS(find_hit, ":x")
FIND_ROWS(find_miss, "xxy")

#define FIND_CHAR_ROWS(name, c)                                                \
    static uint64_t name##_my(long n) {                                        \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const uint32_t at = mystr_find_char(my_pieces[i], c);              \
            sum += 1 + (at == MYSTR_NPOS ? 0 : (uint64_t)at);                  \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    static uint64_t name##_rs(long n) {                                        \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const rapidstring* s = &rs_pieces[i];                              \
            const char* d = rs_data_c(s);                                      \
            const char* at = (const char*)memchr(d, c, rs_len(s));             \
            sum += 1 + (at == NULL ? 0 : (uint64_t)(at - d));                  \
        }                                                                      \
        return sum;                                                            \
    }
FIND_CHAR_ROWS(find_char_hit, ':')
FIND_CHAR_ROWS(find_char_miss, 'z')

#define STARTS_WITH_ROWS(name, prefix)                                         \
    static uint64_t name##_my(long n) {                                        \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            sum += 1 + (uint64_t)mystr_starts_with(my_pieces[i], prefix);      \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    static uint64_t name##_rs(long n) {                                        \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const rapidstring* s = &rs_pieces[i];                              \
            const size_t len = strlen(prefix);                                 \
            sum += 1 + (uint64_t)(rs_len(s) >= len &&                          \
                                  memcmp(rs_data_c(s), prefix, len) == 0);     \
        }                                                                      \
        return sum;                                                            \
    }
STARTS_WITH_ROWS(starts_with_hit, "k")
STARTS_WITH_ROWS(starts_with_miss, "q")

static uint64_t count_my(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += 1 + (uint64_t)mystr_count(my_pieces[i], "x");
    }
    return sum;
}

static uint64_t count_rs(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const rapidstring* s = &rs_pieces[i];
        const char* p = rs_data_c(s);
        const char* end = p + rs_len(s);
        uint64_t count = 0;
        while ((p = (const char*)memchr(p, 'x', (size_t)(end - p))) != NULL) {
            ++count;
            ++p;
        }
        sum += 1 + count;
    }
    return sum;
}

static uint64_t to_i64_my(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        int64_t v = 0;
        const uint32_t ok = mystr_to_i64(my_ints[i], &v);
        sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);
    }
    return sum;
}

/* strtoll with the same whole-string and range checks mystr makes. */
static int rs_to_i64(const rapidstring* s, int64_t* out) {

    const char* d = rs_data_c(s);
    char* end = NULL;
    errno = 0;
    const long long v = strtoll(d, &end, 10);
    if (rs_len(s) == 0 || end != d + rs_len(s) || errno == ERANGE ||
        d[0] == ' ') {
        return 0;
    }
    *out = (int64_t)v;
    return 1;
}

static rapidstring* rs_ints = NULL;
static long rs_int_count = 0;

static uint64_t to_i64_rs(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        int64_t v = 0;
        const int ok = rs_to_i64(&rs_ints[i], &v);
        sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);
    }
    return sum;
}

/* --- Pieces: mystr's views against rapidstring copies --------------------- *
 *
 * rapidstring has no view type, so a rapidstring program that cuts a string
 * up makes a string per piece. These rows say what that costs against
 * mystr's views; they compare the two libraries' ways, not the same work. */

static uint64_t trim_my(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStrView v = mystr_trim(my_padded[i]);
        sum += 1 + (uint64_t)v.len;
    }
    return sum;
}

static int is_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

static uint64_t trim_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const char* p = padded[i];
        size_t b = 0;
        size_t e = strlen(p);
        while (b < e && is_space(p[b])) {
            ++b;
        }
        while (e > b && is_space(p[e - 1])) {
            --e;
        }
        rs_init_w_n(&out[i], p + b, e - b);
        kept.count = i + 1;
        sum += 1 + (uint64_t)rs_len(&out[i]);
    }
    return sum;
}

static uint64_t split_my(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(
        &kept, (size_t)n * (((size_t)piece_size / 4 + 2) * 24 + 64));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t count = 0;
        if (mystr_split(a, my_csv[i], ",", &count) == NULL) {
            return 0; /* out of room: reported as a failed row */
        }
        sum += 1 + (uint64_t)count;
    }
    return sum;
}

static uint64_t split_rs(long n) {

    static MyKept kept = {NULL, 0, 0};
    rapidstring* out = kept_reset(&kept, n * (piece_size / 4 + 2));
    long made = 0;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const char* p = csv[i];
        const char* end = p + strlen(p);
        uint64_t count = 0;
        for (;;) {
            const char* at = (const char*)memchr(p, ',', (size_t)(end - p));
            const char* stop = at != NULL ? at : end;
            rs_init_w_n(&out[made], p, (size_t)(stop - p));
            kept.count = ++made;
            ++count;
            if (at == NULL) {
                break;
            }
            p = at + 1;
        }
        sum += 1 + count;
    }
    return sum;
}

/* --- Checks: the two sides agree ------------------------------------------ */

static int same_bytes(const MyStr* m, const rapidstring* r) {

    return m != NULL && mystr_len(m) == rs_len(r) &&
           memcmp(mystr_cstr(m), rs_data_c(r), rs_len(r)) == 0;
}

static void fill_rs_ints(long n);

static int run_checks(void) {

    int bad = 0;
    MyArena* a = start_arena(1u << 22);
    static const long sizes[] = {8, 64};
    for (size_t z = 0; z < sizeof sizes / sizeof sizes[0]; ++z) {
        piece_size = sizes[z];
        fill_inputs(300);
        fill_rs_ints(300);
        for (long i = 0; i < 300; ++i) {
            mymem_arena_clear(a);
            rapidstring r = {{{0}, 0}};
            rs_init_w_n(&r, pieces[i], piece_lens[i]);
            bad += !same_bytes(mystr_new_exact(a, pieces[i], piece_lens[i]),
                               &r);
            bad += !same_bytes(my_pieces[i], &rs_pieces[i]);
            rs_cat_n(&r, ";", 1);
            MyStrBuilder* b = mystr_builder_begin(a);
            mystr_builder_add(b, pieces[i], piece_lens[i]);
            mystr_builder_add(b, ";", 1);
            bad += !same_bytes(mystr_builder_end(b), &r);
            const MyStrPiece two[2] = {{pieces[i], piece_lens[i]}, {";", 1}};
            bad += !same_bytes(mystr_concat(a, two, 2), &r);
            rs_free(&r);
            if (i > 0) {
                bad += (mystr_eq(my_pieces[i - 1], my_pieces[i]) != 0) !=
                       rs_equal(&rs_pieces[i - 1], &rs_pieces[i]);
                bad += (mystr_cmp_lex(my_pieces[i - 1], my_pieces[i]) < 0) !=
                       (rs_compare(&rs_pieces[i - 1], &rs_pieces[i]) < 0);
            }
            const char* d = rs_data_c(&rs_pieces[i]);
            const char* hit = strstr(d, "x");
            bad += mystr_find(my_pieces[i], "x") !=
                   (hit == NULL ? MYSTR_NPOS : (uint32_t)(hit - d));
            int64_t mv = 0;
            int64_t rv = 0;
            bad += !mystr_to_i64(my_ints[i], &mv) ||
                   !rs_to_i64(&rs_ints[i], &rv) || mv != rv;
            uint32_t count = 0;
            MyStrView* parts = mystr_split(a, my_csv[i], ",", &count);
            uint32_t commas = 0;
            for (const char* p = csv[i]; *p != '\0'; ++p) {
                commas += *p == ',';
            }
            bad += parts == NULL || count != commas + 1;
        }
    }
    mymem_arena_destroy(a);
    if (bad != 0) {
        fprintf(stderr, "rapidstring_bench: %d check(s) disagree\n", bad);
    }
    return bad != 0;
}

/* --- The table ------------------------------------------------------------ */

typedef struct MyRow {
    const char* label;
    MyBenchFn mine;
    MyBenchFn theirs;
} MyRow;

static void fill_rs_ints(long n) {

    for (long i = 0; i < rs_int_count; ++i) {
        rs_free(&rs_ints[i]);
    }
    free(rs_ints);
    rs_ints = (rapidstring*)alloc_array(n, sizeof(rapidstring));
    for (long i = 0; i < n; ++i) {
        rs_init_w(&rs_ints[i], ints[i]);
    }
    rs_int_count = n;
}

int main(int argc, char** argv) {

#if !defined(MYMEM_OPTIMISED)
    fprintf(stderr,
            "rapidstring_bench: the library was built without optimisation "
            "(not a Release/RelWithDebInfo build), so these times would not "
            "mean anything. Build it with the release preset.\n");
    return 2;
#endif
    int checks = 0;
    long reps = 50000;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--checks") == 0) {
            checks = 1;
        } else if (strcmp(argv[i], "--quick") == 0) {
            reps /= 2;
        } else {
            reps = strtol(argv[i], NULL, 10);
            if (reps <= 0) {
                fprintf(
                    stderr, "usage: %s [--checks] [--quick] [reps]\n", argv[0]);
                return 2;
            }
        }
    }
    if (checks) {
        return run_checks();
    }

    static const MyRow rows[] = {
        {"new vs rs_init_w_n", new_my, new_rs},
        {"new (C string) vs rs_init_w", new_cstr_my, new_cstr_rs},
        {"copy vs rs_init_w_rs", copy_my, copy_rs},
        {"builder vs rs_cat_n", append_my, append_rs},
        {"builder (reserved) vs rs_cat_n (reserved)",
         append_reserved_my,
         append_reserved_rs},
        {"concat 3 vs rs_init_w_n + rs_cat_n", concat_my, concat_rs},
        {"concat 3 (mystr_concat) vs the same", concat_one_my, concat_rs},
        {"substr vs rs_init_w_n", substr_my, substr_rs},
        {"join vs rs_init_w_cap + rs_cat", join_my, join_rs},
        {"to_upper vs copy + loop", upper_my, upper_rs},
        {"len vs rs_len (in cache)", len_my, len_rs},
        {"eq vs len + memcmp", eq_my, eq_rs},
        {"cmp_lex vs memcmp", cmp_lex_my, cmp_lex_rs},
        {"find (hit) vs strstr(rs_data)", find_hit_my, find_hit_rs},
        {"find (miss) vs strstr(rs_data)", find_miss_my, find_miss_rs},
        {"find_char (hit) vs memchr(rs_data)",
         find_char_hit_my,
         find_char_hit_rs},
        {"find_char (miss) vs memchr(rs_data)",
         find_char_miss_my,
         find_char_miss_rs},
        {"starts_with (hit) vs memcmp(rs_data)",
         starts_with_hit_my,
         starts_with_hit_rs},
        {"starts_with (miss) vs memcmp(rs_data)",
         starts_with_miss_my,
         starts_with_miss_rs},
        {"count vs memchr loop", count_my, count_rs},
        {"to_i64 vs strtoll(rs_data)", to_i64_my, to_i64_rs},
        {"trim (view) vs trim + rs_init_w_n", trim_my, trim_rs},
        {"split (views) vs memchr + rs_init_w_n", split_my, split_rs},
    };
    const int tries = 5;
    static const long sizes[] = {8, 64};
    int fails = 0;
    printf("mystr vs rapidstring, ns per call, %ld calls, median of %d\n",
           reps,
           tries);
    for (size_t z = 0; z < sizeof sizes / sizeof sizes[0]; ++z) {
        piece_size = sizes[z];
        fill_inputs(reps);
        fill_rs_ints(reps);
        printf("\n--- pieces of %ld bytes (%s) ---\n",
               piece_size,
               piece_size <= 31 ? "rapidstring in place"
                                : "rapidstring on the heap");
        // Every row timed first, printed after: the ones mystr loses
        // (slower than rapidstring) go at the top, marked, so the losses
        // are the first thing read. Ties are not losses (under 3%).
        const size_t count = sizeof rows / sizeof rows[0];
        double mine[MYMEM_COUNTOF(rows)] = {0};
        double theirs[MYMEM_COUNTOF(rows)] = {0};
        for (size_t r = 0; r < count; ++r) {
            const uint64_t before = sink;
            mine[r] = ns_per_unit(rows[r].mine, reps, tries);
            theirs[r] = ns_per_unit(rows[r].theirs, reps, tries);
            if (rows[r].mine(reps) == 0 || rows[r].theirs(reps) == 0 ||
                sink == before) {
                fprintf(
                    stderr, "  %s: a side produced no result\n", rows[r].label);
                ++fails;
            }
        }
        for (int pass = 0; pass < 2; ++pass) {
            for (size_t r = 0; r < count; ++r) {
                const int lost = mine[r] > 0 && theirs[r] / mine[r] < 0.97;
                if (lost != (pass == 0)) {
                    continue;
                }
                printf("%-44s %10.1f %12.1f %7.2fx%s\n",
                       rows[r].label,
                       mine[r],
                       theirs[r],
                       mine[r] > 0 ? theirs[r] / mine[r] : 0.0,
                       lost ? "  <-- slower" : "");
            }
            if (pass == 0) {
                printf("%-44s %10s %12s %8s %s\n",
                       "operation",
                       "mystr",
                       "rapidstring",
                       "speedup",
                       "(losses first)");
            }
        }
    }
    printf("\n(sink %llu)\n", (unsigned long long)sink);
    return fails != 0;
}
