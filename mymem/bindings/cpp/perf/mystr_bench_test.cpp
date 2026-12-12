// mystr_bench_test.cpp - Wall-clock timing of mystr against std::string.
//
//   mystr_bench_test          time every operation (default: 50,000 calls)
//   mystr_bench_test 200000   time every operation with 200,000 calls
//   mystr_bench_test --quick  time every operation with 25,000 calls
//   mystr_bench_test --checks check that both sides make the same bytes,
//                             then exit (no timing)
//
// Each operation is timed in the same file, the same way, back to back.
// Every row is apples to apples, by these rules, on both sides alike:
//
//   1. Same output. Both sides make the same bytes, and keep every result
//      alive until the next call: mystr's in its arena, std's in a container.
//   2. Same storage reuse. mystr keeps one arena per row and clears it; std
//      keeps one container per row and clears it, which keeps its capacity.
//      Neither side gets fresh, never-touched pages inside the timed loop,
//      and neither is denied the warm memory the other has. Destroying the
//      previous call's std::strings happens in clear(), so it is timed:
//      that is what owning strings costs, against an arena's O(1) clear.
//   3. Same loop shape. One pass, and the same checksum per result: its
//      length plus its first byte (sum_of / std_sum).
//   4. Same algorithm class where std has one: intern is a hash table on
//      both sides (std::unordered_set), sort is std::sort on both sides in
//      its own row. Rows that deliberately differ say so in their label:
//      mystr_sort (the C API) and the cached hash (a feature std lacks).
//   5. Same I/O calls: fopen/fread/fwrite/fclose on both sides. Writes also
//      flush and sync on both (fsync, or _commit on Windows), because
//      mymem_arena_write_file does: it returns only once the bytes are on
//      disk.
//
// This is a test, so it exits non-zero if the two sides disagree (--checks)
// or if a timed call finished without doing its work. Timing uses
// QueryPerformanceCounter on Windows (MSVC) and steady_clock elsewhere
// (clang on macOS). Absolute times, and so the ratios, depend on the
// machine, the std::string implementation, and the optimiser level: run it
// in a Release build for figures worth comparing.

#if defined(_MSC_VER) && !defined(_CRT_SECURE_NO_WARNINGS)
// fopen/fread, as the library itself uses them (see CMakeLists).
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "mystr.h"

#include <algorithm>
#if defined(_WIN32)
#include <io.h>
// windows.h must come first: mmsystem.h uses its types without including it.
#include <windows.h>
#include <mmsystem.h> // timeBeginPeriod
// MSVC auto-links the import library from this pragma; MinGW needs an
// explicit -lwinmm on the link line instead, so the pragma is MSVC-only.
#if defined(_MSC_VER)
#pragma comment(lib, "winmm.lib")
#endif
#else
#include <unistd.h> // fsync
#endif
// std::format needs C++20. MSVC keeps __cplusplus at 199711 unless
// /Zc:__cplusplus, so check _MSVC_LANG too.
#if defined(_MSVC_LANG)
#define MYSTR_BENCH_CPLUSPLUS _MSVC_LANG
#else
#define MYSTR_BENCH_CPLUSPLUS __cplusplus
#endif
#if MYSTR_BENCH_CPLUSPLUS >= 202002L && defined(__has_include)
#if __has_include(<format>)
#include <format>
#define HAVE_STD_FORMAT 1
#endif
#endif
// std::string_view and std::from_chars (C++17), for the view and parse rows.
#if MYSTR_BENCH_CPLUSPLUS >= 201703L
#include <charconv>
#include <string_view>
#define HAVE_STRING_VIEW 1
// from_chars for floating point came later than for integers, and the
// feature macro waits for all of to_chars too (libc++ 22 has double
// from_chars but no __cpp_lib_to_chars), so name the libraries that have it:
// libc++ 20, libstdc++ 11, MSVC 2019 16.4.
#if (defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L) ||          \
    (defined(_LIBCPP_VERSION) && _LIBCPP_VERSION >= 200000) ||                 \
    (defined(_GLIBCXX_RELEASE) && _GLIBCXX_RELEASE >= 11) ||                   \
    (defined(_MSC_VER) && _MSC_VER >= 1924)
#define HAVE_FROM_CHARS_DOUBLE 1
#endif
#endif
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <system_error>
#include <unordered_set>
#include <stdint.h>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#include <crtdbg.h>
#include <windows.h>
#endif

namespace {

// --- Timing ------------------------------------------------------------------

#if defined(_MSC_VER)
// The counter frequency never changes, so ask for it once rather than on
// every reading. timers_init() also raises the system timer resolution: at
// the default 15.6 ms granularity a sub-millisecond measurement is rounded by
// the scheduler, which is exactly the noise this benchmark must not have.
static LONGLONG qpc_freq = 0;

void timers_init() {

    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    qpc_freq = f.QuadPart != 0 ? f.QuadPart : 1;
    timeBeginPeriod(1);
}

void timers_done() { timeEndPeriod(1); }
#else
void timers_init() {}
void timers_done() {}
#endif

int64_t now_ns() {

#if defined(_MSC_VER)
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    const long double ns = (long double)t.QuadPart * 1e9L /
                           (long double)qpc_freq;
    return (int64_t)(ns > 0 ? ns : 0);
#else
    return (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
#endif
}

uint64_t g_sink = 0; // the sum of all the work, so nothing is optimised away

// Time one call of `fn` (which does `n` units of work) and return nanoseconds
// per unit. Runs it once untimed to warm caches and branch predictors, then
// takes the best of `tries` timed runs, so a scheduler hiccup or a slow page
// fault on one run does not skew the figure.
template <typename Fn> double ns_per_unit(Fn fn, long n, int tries) {

    const long units = n > 0 ? n : 1;
    // Warm up with several runs, not one. Between rows the harness touches
    // other data (it builds the mystr input arena, allocates, frees), which
    // evicts this row's pages and input from cache; a single warm-up leaves
    // that cold-start cost to land on the first timed run, and the median
    // then reports it. Several warm-ups make the timed runs measure the
    // operation, not the state the previous row left behind.
    for (int w = 0; w < 4; ++w) {
        g_sink += fn();
    }
    double runs[32];
    if (tries > 32) {
        tries = 32;
    }
    for (int t = 0; t < tries; ++t) {
        const int64_t t0 = now_ns();
        g_sink += fn();
        const int64_t t1 = now_ns();
        runs[t] = (double)(t1 - t0);
    }
    // Median, not minimum: for I/O a fast run just means the data stayed in
    // the OS cache, and picking it would understate the real cost.
    for (int a = 1; a < tries; ++a) {
        const double v = runs[a];
        int b = a - 1;
        while (b >= 0 && runs[b] > v) {
            runs[b + 1] = runs[b];
            --b;
        }
        runs[b + 1] = v;
    }
    const double pick = runs[tries / 2];
    return pick / (double)units;
}

// The median of `count` values, sorting them in place.
static double median_of(double* v, int count) {

    for (int a = 1; a < count; ++a) {
        const double x = v[a];
        int b = a - 1;
        while (b >= 0 && v[b] > x) {
            v[b + 1] = v[b];
            --b;
        }
        v[b + 1] = x;
    }
    return v[count / 2];
}

// For the file rows. Timing all of one side's runs and then all of the
// other's let the filesystem's state drift between them: writing 1 MiB
// leaves dirty pages that the OS flushes when it chooses, and whichever side
// was running then paid for it. The same binary measured write file anywhere
// from 0.19x to 4.40x. So here the two sides alternate, run by run, swapping
// which goes first each time, and each side's figure is the median of
// `pairs` runs: both see the same conditions, and a flush lands on either
// side equally often.
template <typename FnA, typename FnB>
void ns_per_unit_paired(FnA fa, FnB fb, long n, int pairs, double* a_ns,
                        double* b_ns) {

    const long units = n > 0 ? n : 1;
    for (int w = 0; w < 2; ++w) {
        g_sink += fa();
        g_sink += fb();
    }
    double ra[64];
    double rb[64];
    if (pairs > 64) {
        pairs = 64;
    }
    for (int t = 0; t < pairs; ++t) {
        for (int side = 0; side < 2; ++side) {
            const bool a_now = (side == 0) == (t % 2 == 0);
            const int64_t t0 = now_ns();
            g_sink += a_now ? fa() : fb();
            const int64_t t1 = now_ns();
            (a_now ? ra : rb)[t] = (double)(t1 - t0);
        }
    }
    *a_ns = median_of(ra, pairs) / (double)units;
    *b_ns = median_of(rb, pairs) / (double)units;
}

// --- The work each side does -------------------------------------------------

// The pieces: short words, at most "item 999;" long, so a std::string grows
// past its small-string buffer either way. Each timed call makes and frees
// these on both sides, so only the operation differs.

static const long kPieceMax = 1000;

// How many bytes each piece is. Set per row: a small value (SSO-sized on every
// stdlib: 15 chars or fewer) and a large value (beyond every stdlib's
// small-string buffer) let the same operation be compared for strings that
// std::string keeps in place versus strings it heap-allocates.
static long g_piece_size = 8;

// The text of piece `i`: a distinct prefix, then filler to exactly
// g_piece_size bytes. Distinct per i so eq/cmp/sort have real work, and the
// same length on both sides so the copy cost is comparable.
void piece_text(long i, char out[], std::string* text) {

    std::snprintf(out, 16, "k%ld:", i % kPieceMax);
    const std::size_t prefix = std::strlen(out);
    const std::size_t total = g_piece_size > 0 ? (std::size_t)g_piece_size : 1;
    text->assign(out);
    if (total > prefix) {
        text->append(total - prefix, 'x');
    } else {
        text->resize(total);
    }
}

// The pieces, made once, before any timing. Every operation below reads these
// instead of rebuilding text with snprintf inside the timed loop: otherwise
// both sides pay the same formatting cost and it hides the difference the
// benchmark is meant to show. (fmt vs to_string is the exception: there the
// formatting *is* the operation, so it builds its own input.)
static std::vector<std::string> g_pieces;

MyArena* start_arena(std::size_t bytes); // defined below
std::size_t bytes_for(long n);           // defined below

// The same pieces as mystr strings, in one arena that lives for the whole
// run, so the pairs operations (eq, cmp, hash, sort) read prebuilt strings on
// both sides instead of one side building them in the timed loop.
static MyArena* g_input_arena = NULL;
static std::vector<const MyStr*> g_mystrs;

// Arena bytes for `n` strings of the current piece size: a MyStr header, the
// bytes, a NUL, and alignment slack each.
std::size_t bytes_for(long n) {

    return (std::size_t)n *
           ((std::size_t)(g_piece_size > 0 ? g_piece_size : 1) + 40);
}

void fill_pieces(long n) {

    g_pieces.clear();
    g_pieces.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        char out[16];
        std::string text;
        piece_text(i, out, &text);
        g_pieces.push_back(text);
    }
}

void fill_mystrs(long n) {

    g_input_arena = start_arena(bytes_for(n));
    g_mystrs.clear();
    g_mystrs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        const MyStr* s = mystr_new_n(g_input_arena, text.data(), text.size());
        (void)mystr_hash(s); // fill the cache, so the "cached" row is a hit
        g_mystrs.push_back(s);
    }
}

// Never 0, so a call that ran cannot be mistaken for one that did nothing.
// This is the mystr analogue of `s.size()` and nothing more: reading the
// length keeps the construction from being elided without also charging a
// full-string hash that the std side never does. It used to add
// mystr_hash(s) as well, which hashed every result byte (a full FNV pass over
// a 160 KB builder result) and made mystr look several times slower on every
// row that used it. Hash work belongs only in the hash rows.
uint64_t sum_of(const MyStr* s) {

    return s == NULL ? 1 : (uint64_t)mystr_len(s) + (uchar)mystr_cstr(s)[0];
}

// The std side's checksum, the same two reads (rule 3).
uint64_t std_sum(const std::string& s) {

    return (uint64_t)s.size() + (uchar)s.c_str()[0];
}

// The arena is made between the clock readings, as the std side's container
// is, so nothing but the operation is timed. For the pairs operations the
// arena must outlive the strings, which point into it.

// Fresh arena with room for `bytes` (plus a little for alignment). A refused
// arena would otherwise be dereferenced by the library, so stop clearly.
MyArena* start_arena(std::size_t bytes) {

    MyArena* a = mymem_arena_create(bytes + 64);
    if (a == NULL) {
        std::fprintf(stderr, "mystr_bench_test: %s\n", mymem_last_error());
        std::exit(2);
    }
    return a;
}

// One arena per row, kept across calls and cleared each time: the pattern an
// arena exists for, and the like-for-like match for std's side, whose malloc
// recycles blocks that are already faulted in (see readfile_mystr). A fresh
// arena per call pays a page fault on every 4 KiB of its first use, which
// measured ~6 ns per append on the builder rows. Grown (remade) only if a
// call needs more room than the last one.
MyArena* reuse_arena(MyArena** kept, std::size_t bytes) {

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

// --- Builders: many small pieces in a row, vs += ----------------------------

uint64_t appends_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(
        &kept, bytes_for(n) + (std::size_t)n * 4); // builder destination
    MyStrBuilder* b = mystr_builder_begin(a);
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        mystr_builder_add(b, text.data(), text.size());
    }
    const uint64_t sum = sum_of(mystr_builder_end(b));
    return sum;
}

uint64_t appends_std(long n) {

    static std::string s; // kept and cleared, as the mystr arena is (rule 2)
    s.clear();
    for (long i = 0; i < n; ++i) {
        s += g_pieces[(std::size_t)i];
    }
    return std_sum(s);
}

// The same loops with the final size reserved up front on both sides, so a
// row pairs reserved builder against reserved += rather than against the
// reallocating default.

uint64_t appends_reserved_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) + (std::size_t)n * 4);
    MyStrBuilder* b = mystr_builder_begin(a);
    mystr_builder_reserve(b, (std::size_t)n * (std::size_t)g_piece_size);
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        mystr_builder_add(b, text.data(), text.size());
    }
    const uint64_t sum = sum_of(mystr_builder_end(b));
    return sum;
}

uint64_t appends_reserved_std(long n) {

    static std::string s;
    s.clear();
    s.reserve((std::size_t)n * (std::size_t)g_piece_size);
    for (long i = 0; i < n; ++i) {
        s += g_pieces[(std::size_t)i];
    }
    return std_sum(s);
}

// --- New: from known bytes, vs a constructed std::string ---------------------

uint64_t news_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n)); // header + bytes + pad
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        sum += sum_of(mystr_new_exact(a, text.data(), text.size()));
    }
    return sum;
}

// Both sides keep every string alive until the loop ends. The mystr strings
// all live in one arena; a std::string that is constructed and destroyed each
// iteration is a different workload, and at 8 bytes it does no allocation at
// all (SSO), which made this row look like a 7x loss that was really a
// comparison against a stack copy.
uint64_t news_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(g_pieces[(std::size_t)i]);
        sum += std_sum(kept.back());
    }
    return sum;
}

// --- Fmt: printf-style, vs to_string ----------------------------------------

uint64_t fmt_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_fmt(a, "item %ld;", i % kPieceMax));
    }
    return sum;
}

// Concat: "item " + N + ";" by concatenation on both sides, each result kept.
// std's is "item " + to_string(N) + ";"; mystr's is a builder adding the
// same three pieces. Formatting is the fmt rows' business, not this one's.
uint64_t concat_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) + 512);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        MyStrBuilderStorage storage; // on the stack, as std's temporaries are
        MyStrBuilder* b = mystr_builder_init(&storage, a);
        mystr_builder_add(b, "item ", 5);
        mystr_builder_add_int(b, i % kPieceMax);
        mystr_builder_add_char(b, ';');
        sum += sum_of(mystr_builder_end(b));
    }
    return sum;
}

uint64_t concat_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back("item " + std::to_string(i % kPieceMax) + ";");
        sum += std_sum(kept.back());
    }
    return sum;
}

// The printf-for-printf comparison: the same format string on both sides,
// each result kept as a string. Buffers are sized past the longest possible
// output so snprintf returns the true length.
uint64_t snprintf_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        char buf[32];
        const int len = std::snprintf(
            buf, sizeof buf, "item %ld;", (long)(i % kPieceMax));
        kept.emplace_back(buf, (std::size_t)len);
        sum += std_sum(kept.back());
    }
    return sum;
}

// C++20 std::format: the modern replacement for printf-style formatting.
// Present only when the toolchain ships <format> (all three here do at C++20);
// the row is skipped otherwise.
#ifdef HAVE_STD_FORMAT
uint64_t format_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std::format("item {};", i % kPieceMax));
        sum += std_sum(kept.back());
    }
    return sum;
}
#endif

// --- Number to string: mystr_from_i64 vs std::to_string ---------------------
//
// The same numbers on both sides, spread over 1 to 10 digits and both signs,
// each result kept (rules 1 and 2).
long long number_for(long i) {

    static const long long scale[] = {
        1, 97, 9973, 999983, 99999989, 9999999967LL};
    const long long v = (long long)(i % kPieceMax) * scale[i % 6];
    return (i & 1) != 0 ? -v : v;
}

uint64_t to_string_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_i64(a, number_for(i)));
    }
    return sum;
}

uint64_t to_string_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std::to_string(number_for(i)));
        sum += std_sum(kept.back());
    }
    return sum;
}

// The 32-bit forms, against to_string's int and unsigned overloads: the same
// numbers on both sides, spread over 1 to 10 digits, results kept.
int32_t number32_for(long i) {

    static const int32_t scale[] = {1, 97, 9973, 999983, 2147483};
    const int32_t v = (int32_t)(i % kPieceMax) * scale[i % 5];
    return (i & 1) != 0 ? -v : v;
}

uint32_t unumber32_for(long i) {

    return (uint32_t)number32_for(i) * 2u + 1u; // spans to 4294967295
}

uint64_t to_string_i32_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_i32(a, number32_for(i)));
    }
    return sum;
}

uint64_t to_string_i32_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std::to_string((int)number32_for(i)));
        sum += std_sum(kept.back());
    }
    return sum;
}

uint64_t to_string_u32_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_u32(a, unumber32_for(i)));
    }
    return sum;
}

uint64_t to_string_u32_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std::to_string((unsigned)unumber32_for(i)));
        sum += std_sum(kept.back());
    }
    return sum;
}

// --- Eq: equality of neighbors, vs == ---------------------------------------

// Neighbors are unequal, so the result is always positive (unlike `==`,
// whose 0 for "not equal" would look like a call that did nothing).
uint64_t eq_pairs(const MyStr** strs, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        // No NULL test: the std side does none either (prev is always a
        // valid string), so neither side is charged for a check the other
        // skips.
        sum += 1 + (uint64_t)mystr_eq(strs[i - 1], strs[i]);
    }
    return sum;
}

uint64_t eq_mystr(long n) { return eq_pairs(g_mystrs.data(), n); }

uint64_t eq_std(long n) {

    // Same shape as eq_pairs: start at 1, no per-iteration `if (i > 0)`.
    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += 1 + (uint64_t)(g_pieces[(std::size_t)i - 1] ==
                              g_pieces[(std::size_t)i]);
    }
    return sum;
}

// --- Cmp: ordering of neighbors, vs compare ---------------------------------

uint64_t cmp_pairs(const MyStr** strs, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += (uint64_t)(mystr_cmp(strs[i - 1], strs[i]) < 0);
    }
    return sum;
}

uint64_t cmp_mystr(long n) { return cmp_pairs(g_mystrs.data(), n); }

uint64_t cmp_std(long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += (uint64_t)(g_pieces[(std::size_t)i - 1].compare(
                              g_pieces[(std::size_t)i]) < 0);
    }
    return sum;
}

// --- Hash: the one cached computation, a miss vs std::hash ------------------
//
// Both sides make each string and then hash it, so even the miss includes
// the cost of making what is hashed; the difference is the hash itself.

uint64_t hash_mystr(long n) {

    // Make each string fresh, then hash it: hash starts at 0, so this is a
    // true miss (compute from the bytes), which is what std::hash always
    // does. Reusing g_mystrs would let the first run's cache make the rest
    // hits.
    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        sum += mystr_hash(mystr_new_exact(a, text.data(), text.size()));
    }
    return sum;
}

// Both sides hash a string they just made, so the row is "make one, then
// hash it cold". Hashing the shared g_mystrs on the mystr side while std
// made a fresh copy would time an allocation on one side only.
uint64_t hash_std(long n) {

    std::hash<std::string> hasher;
    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(g_pieces[(std::size_t)i]);
        sum += (uint64_t)hasher(kept.back());
    }
    return sum;
}

// --- Intern: insert each, then look each up (vs std::unordered_set) ---------
//
// The fair comparison for interning is a hash set: insert every string, then
// find every string. The pieces repeat every kPieceMax, so most inserts find
// the string already there, as interning is used. A linear one-of-each scan
// would be O(n^2) and a straw man, so it is not measured.

uint64_t intern_multi_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) * 2); // + intern table
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        sum += sum_of(mystr_intern_exact(a, text.data(), text.size()));
    }
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        sum += sum_of(
            mystr_intern_exact(a, text.data(), text.size())); // lookup
    }
    return sum;
}

// A hash set, as mystr's intern table is a hash table: std::set is a tree,
// and pairing a hash lookup against a tree is not like for like (rule 4).
// Insert returns the stored string, as mystr_intern_n does.
uint64_t intern_multi_std(long n) {

    static std::unordered_set<std::string> seen;
    seen.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += std_sum(*seen.insert(g_pieces[(std::size_t)i]).first);
    }
    for (long i = 0; i < n; ++i) {
        sum += std_sum(*seen.find(g_pieces[(std::size_t)i])); // lookup
    }
    return sum;
}

// --- Hash, cache hit: mystr's memoized hash vs std::hash recomputed ---------
//
// Both sides hash `n` strings a second time. mystr computes each hash once and
// keeps it, so the repeat is a load; std::hash has no cache and recomputes.
// The strings are made before the clock starts, on both sides, so only the
// repeat hash is timed.

uint64_t hash_hit_mystr(long n) {

    // A second hash of the same strings: the repeat is a cached load.
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += mystr_hash(g_mystrs[(std::size_t)i]); // cache filled below
    }
    return sum;
}

uint64_t hash_hit_std(long n) {

    // Only the repeat hash is timed: std::hash has no cache, so it recomputes
    // from the prebuilt strings (as it did on the first pass).
    std::hash<std::string> hasher;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += (uint64_t)hasher(g_pieces[(std::size_t)i]);
    }
    return sum;
}

// --- Sort: ordering many strings (the reason cmp exists) --------------------

uint64_t sort_mystr(long n) {

    // Build this side's own copies, then sort them: the same two steps std
    // takes (copy the strings into a vector, then sort). Sorting the shared
    // g_mystrs pointers instead would skip the copy std pays.
    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    static std::vector<MyStr*> strs;
    strs.clear();
    strs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        strs.push_back(mystr_new_exact(a, text.data(), text.size()));
    }
    mystr_sort(strs.data(), (std::size_t)n);
    const uint64_t sum = mystr_len(strs[0]) + (uint64_t)n;
    return sum;
}

// The like-for-like sort: the same algorithm on both sides, so the row
// measures the strings and the comparator alone. The row above is what a C
// caller has: mystr_sort, an introsort with mystr_cmp inlined, which
// replaced qsort there (qsort calls the comparator through a pointer and
// lost to std::sort on MSVC for that reason alone).
uint64_t sort_inline_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    static std::vector<const MyStr*> strs;
    strs.clear();
    strs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        const std::string& text = g_pieces[(std::size_t)i];
        strs.push_back(mystr_new_exact(a, text.data(), text.size()));
    }
    std::sort(strs.begin(), strs.end(), [](const MyStr* x, const MyStr* y) {
        return mystr_cmp(x, y) < 0;
    });
    const uint64_t sum = mystr_len(strs[0]) + (uint64_t)n;
    return sum;
}

uint64_t sort_std(long n) {

    static std::vector<std::string> strs;
    strs.clear();
    strs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        strs.push_back(g_pieces[(std::size_t)i]);
    }
    std::sort(strs.begin(), strs.end());
    return (uint64_t)strs.front().size() + (uint64_t)n;
}

// --- Push a C string: mystr_new vs std::string(const char*) ------------------

uint64_t from_cstr_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_new(a, g_pieces[(std::size_t)i].c_str()));
    }
    return sum;
}

// As for `new`: both sides keep every string alive, so the row measures
// making a string from a C string rather than one side's freedom to recycle
// a single SSO buffer.
uint64_t from_cstr_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(g_pieces[(std::size_t)i].c_str());
        sum += std_sum(kept.back());
    }
    return sum;
}

// --- Whole-file I/O: read a file into the arena vs into a std::string --------
//
// Both sides use the C stdio FILE API on the same file, so the comparison is
// arena-vs-owning-buffer, not one I/O API vs another. The file is written once
// (binary, mixed bytes) and each op reads or writes the whole thing.
static const char* kBigFile = "bench_big_in.bin";
static const char* kOutFile = "bench_big_out.bin";
static long kBigFileBytes = 1 << 20; // 1 MiB: past any SSO, a real file
static std::string g_big_bytes;

void make_big_file() {

    g_big_bytes.resize((std::size_t)kBigFileBytes);
    for (long i = 0; i < kBigFileBytes; ++i) {
        g_big_bytes[(std::size_t)i] = (char)((i * 7 + 3) & 0xFF);
    }
    FILE* f = std::fopen(kBigFile, "wb");
    if (f != NULL) {
        if (kBigFileBytes != 0) {
            std::fwrite(g_big_bytes.data(), 1, (std::size_t)kBigFileBytes, f);
        }
        std::fclose(f);
    }
}

// Read the whole file into a std::string with one allocation and one read:
// size the file first, resize the string, then a single fread. This is the
// like-for-like of mymem_arena_read_file (which also sizes then reads once),
// so the comparison is arena-vs-string, not "many appends" vs "one read".
bool read_whole_std(const char* path, std::string* out) {

    FILE* f = std::fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    if (std::fseek(f, 0, SEEK_END) != 0) {
        std::fclose(f);
        return false;
    }
    const long size = std::ftell(f);
    if (size < 0 || std::fseek(f, 0, SEEK_SET) != 0) {
        std::fclose(f);
        return false;
    }
    out->resize((std::size_t)size);
    const std::size_t got = size != 0 ? std::fread(
                                            &(*out)[0], 1, (std::size_t)size, f)
                                      : 0;
    std::fclose(f);
    return got == (std::size_t)size;
}

uint64_t readfile_mystr(long n) {

    // One arena, cleared between reads - the pattern an arena exists for.
    //
    // Making and destroying the arena per call looked fair ("std makes and
    // frees its string each time") but is not: a fresh mmap hands back pages
    // that have never been touched, so every byte written by fread takes a
    // page fault, measured 117 us for a 1 MiB read against 52 us into memory
    // that has been used before. malloc does not pay that, because for 1 MiB
    // it recycles a block that stays faulted in. Reusing the arena is
    // therefore the like-for-like comparison, and 52 us is what it measures.
    static MyArena* kept = NULL; // one arena for every call (rule 2)
    MyArena* a = reuse_arena(&kept, (std::size_t)kBigFileBytes + 64);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_clear(a);
        uint32_t at = 0;
        if (!mymem_arena_read_file(a, kBigFile, &at)) {
            return 0;
        }
        sum += (uint64_t)mymem_arena_get_used(a) +
               ((const uchar*)mymem_arena_at(a, at))[0];
    }
    return sum;
}

uint64_t readfile_std(long n) {

    uint64_t sum = 0;
    static std::string s; // reused, as the mystr arena is (rule 2)
    for (long i = 0; i < n; ++i) {
        if (!read_whole_std(kBigFile, &s)) {
            return 0;
        }
        sum += std_sum(s);
    }
    return sum;
}

uint64_t writefile_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, (std::size_t)kBigFileBytes + 64);
    uint32_t at = 0;
    if (!mymem_arena_read_file(a, kBigFile, &at)) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        if (!mymem_arena_write_file(a, kOutFile)) {
            return 0;
        }
        sum += (uint64_t)mymem_arena_get_used(a);
    }
    return sum;
}

uint64_t writefile_std(long n) {

    static std::string s;
    if (!read_whole_std(kBigFile, &s)) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        FILE* f = std::fopen(kOutFile, "wb");
        if (f == NULL) {
            return 0;
        }
        // Exactly the calls mymem_arena_write_file makes (rule 5): write,
        // flush, sync to disk, close.
        std::fwrite(s.data(), 1, s.size(), f);
        std::fflush(f);
#if defined(_WIN32)
        _commit(_fileno(f));
#else
        fsync(fileno(f));
#endif
        std::fclose(f);
        sum += (uint64_t)s.size();
    }
    return sum;
}

// --- The string functions: search, compare, pieces, numbers ------------------
//
// One row per mystr function against the std::string (or std::string_view,
// std::from_chars) code that does the same job. Each side reads the same
// prebuilt input: g_pieces / g_mystrs ("k123:xxxx", the size of the
// section), and the extra inputs below, built once per size before timing.
// Needles are C strings on both sides, so both measure the strlen too.
//
// Rows that need std::string_view or std::from_chars (C++17) are left out
// of a C++11 build, as the std::format row is below C++20.

static MyArena* g_extra_arena = NULL;
static std::vector<std::string> g_padded; // "  " + piece + " \n"
static std::vector<const MyStr*> g_padded_mystrs;
static std::vector<MyStrView> g_padded_slices; // each whole, for slice_trim
static std::vector<std::string> g_csv; // the piece with every 4th byte a ','
static std::vector<const MyStr*> g_csv_mystrs;
static std::vector<std::string> g_ints; // number_for(i) as text
static std::vector<const MyStr*> g_int_mystrs;
static std::vector<MyStrView> g_int_slices;
static std::vector<std::string> g_uints; // its magnitude: no sign
static std::vector<const MyStr*> g_uint_mystrs;
static std::vector<MyStrView> g_uint_slices;
static std::vector<std::string> g_doubles; // number_for(i) / 1000, "%.3f"
static std::vector<const MyStr*> g_double_mystrs;
static std::vector<MyStrView> g_double_slices;

void fill_extras(long n) {

    if (g_extra_arena != NULL) {
        mymem_arena_destroy(g_extra_arena);
    }
    g_extra_arena = start_arena((std::size_t)n *
                                (2 * (std::size_t)g_piece_size + 400));
    MyArena* a = g_extra_arena;
    g_padded.clear();
    g_padded_mystrs.clear();
    g_padded_slices.clear();
    g_csv.clear();
    g_csv_mystrs.clear();
    g_ints.clear();
    g_int_mystrs.clear();
    g_int_slices.clear();
    g_uints.clear();
    g_uint_mystrs.clear();
    g_uint_slices.clear();
    g_doubles.clear();
    g_double_mystrs.clear();
    g_double_slices.clear();
    for (long i = 0; i < n; ++i) {
        const std::string& piece = g_pieces[(std::size_t)i];
        g_padded.push_back("  " + piece + " \n");
        g_padded_mystrs.push_back(mystr_new(a, g_padded.back().c_str()));
        std::string csv = piece;
        for (std::size_t k = 3; k < csv.size(); k += 4) {
            csv[k] = ',';
        }
        g_csv.push_back(csv);
        g_csv_mystrs.push_back(mystr_new(a, csv.c_str()));
        const long long v = number_for(i);
        g_ints.push_back(std::to_string(v));
        g_int_mystrs.push_back(mystr_new(a, g_ints.back().c_str()));
        g_uints.push_back(std::to_string((unsigned long long)(v < 0 ? -v : v)));
        g_uint_mystrs.push_back(mystr_new(a, g_uints.back().c_str()));
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.3f", (double)v / 1000.0);
        g_doubles.push_back(buf);
        g_double_mystrs.push_back(mystr_new(a, buf));
    }
    // After the loop, so the views lie together, as std's strings do in
    // their vector: slice_trim reads them in order.
    for (long i = 0; i < n; ++i) {
        const std::size_t k = (std::size_t)i;
        g_padded_slices.push_back(mystr_slice(g_padded_mystrs[k]));
    }
    for (long i = 0; i < n; ++i) {
        const std::size_t k = (std::size_t)i;
        g_int_slices.push_back(mystr_slice(g_int_mystrs[k]));
    }
    for (long i = 0; i < n; ++i) {
        const std::size_t k = (std::size_t)i;
        g_uint_slices.push_back(mystr_slice(g_uint_mystrs[k]));
    }
    for (long i = 0; i < n; ++i) {
        const std::size_t k = (std::size_t)i;
        g_double_slices.push_back(mystr_slice(g_double_mystrs[k]));
    }
}

// What a search found, as a checksum that is never 0 (rule 3's never-0).
inline uint64_t pos_sum(uint32_t at) {

    return 1 + (at == MYSTR_NPOS ? 0 : (uint64_t)at);
}

inline uint64_t std_pos_sum(std::size_t at) {

    return 1 + (at == std::string::npos ? 0 : (uint64_t)at);
}

// A search row: the same loop on both sides, over every piece.
#define SEARCH_ROW(name, mystr_expr, std_expr)                                 \
    uint64_t name##_mystr(long n) {                                            \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = g_mystrs[(std::size_t)i];                         \
            sum += (mystr_expr);                                               \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(long n) {                                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const std::string& s = g_pieces[(std::size_t)i];                   \
            sum += (std_expr);                                                 \
        }                                                                      \
        return sum;                                                            \
    }

// Every search is timed twice: a hit and a miss, so a table can show both.
// Every piece is "k<n>:" then 'x's, so ":x", 'k' and ':' are in every one,
// near the start, and "xxy", 'q', 'z' and '#' are in none (a miss scans the
// whole string). rfind's hit, 'k', is the first byte, so its backward scan
// reads the whole string too.
SEARCH_ROW(find_hit, pos_sum(mystr_find(s, ":x")), std_pos_sum(s.find(":x")))
SEARCH_ROW(find_miss, pos_sum(mystr_find(s, "xxy")), std_pos_sum(s.find("xxy")))
SEARCH_ROW(find_from_hit, pos_sum(mystr_find_from(s, 2, ":x")),
           std_pos_sum(s.find(":x", 2)))
SEARCH_ROW(find_from_miss, pos_sum(mystr_find_from(s, 2, "xxy")),
           std_pos_sum(s.find("xxy", 2)))
SEARCH_ROW(rfind_hit, pos_sum(mystr_rfind(s, "k")), std_pos_sum(s.rfind("k")))
SEARCH_ROW(rfind_miss, pos_sum(mystr_rfind(s, "q")), std_pos_sum(s.rfind("q")))
SEARCH_ROW(find_char_hit, pos_sum(mystr_find_char(s, ':')),
           std_pos_sum(s.find(':')))
SEARCH_ROW(find_char_miss, pos_sum(mystr_find_char(s, 'z')),
           std_pos_sum(s.find('z')))
SEARCH_ROW(rfind_char_hit, pos_sum(mystr_rfind_char(s, ':')),
           std_pos_sum(s.rfind(':')))
SEARCH_ROW(rfind_char_miss, pos_sum(mystr_rfind_char(s, 'z')),
           std_pos_sum(s.rfind('z')))
SEARCH_ROW(find_any_hit, pos_sum(mystr_find_any(s, ":;")),
           std_pos_sum(s.find_first_of(":;")))
SEARCH_ROW(find_any_miss, pos_sum(mystr_find_any(s, "#;")),
           std_pos_sum(s.find_first_of("#;")))
#if defined(__cpp_lib_string_contains)
SEARCH_ROW(contains_hit, 1 + (uint64_t)mystr_contains(s, ":x"),
           1 + (uint64_t)s.contains(":x"))
SEARCH_ROW(contains_miss, 1 + (uint64_t)mystr_contains(s, "xxy"),
           1 + (uint64_t)s.contains("xxy"))
#else
SEARCH_ROW(contains_hit, 1 + (uint64_t)mystr_contains(s, ":x"),
           1 + (uint64_t)(s.find(":x") != std::string::npos))
SEARCH_ROW(contains_miss, 1 + (uint64_t)mystr_contains(s, "xxy"),
           1 + (uint64_t)(s.find("xxy") != std::string::npos))
#endif
#if defined(__cpp_lib_starts_ends_with)
SEARCH_ROW(starts_with_hit, 1 + (uint64_t)mystr_starts_with(s, "k"),
           1 + (uint64_t)s.starts_with("k"))
SEARCH_ROW(starts_with_miss, 1 + (uint64_t)mystr_starts_with(s, "q"),
           1 + (uint64_t)s.starts_with("q"))
SEARCH_ROW(ends_with_hit, 1 + (uint64_t)mystr_ends_with(s, "xx"),
           1 + (uint64_t)s.ends_with("xx"))
SEARCH_ROW(ends_with_miss, 1 + (uint64_t)mystr_ends_with(s, "xy"),
           1 + (uint64_t)s.ends_with("xy"))
#else
// Before C++20: the compare idiom starts_with/ends_with replaced.
SEARCH_ROW(starts_with_hit, 1 + (uint64_t)mystr_starts_with(s, "k"),
           1 + (uint64_t)(s.size() >= 1 && s.compare(0, 1, "k") == 0))
SEARCH_ROW(starts_with_miss, 1 + (uint64_t)mystr_starts_with(s, "q"),
           1 + (uint64_t)(s.size() >= 1 && s.compare(0, 1, "q") == 0))
SEARCH_ROW(ends_with_hit, 1 + (uint64_t)mystr_ends_with(s, "xx"),
           1 + (uint64_t)(s.size() >= 2 &&
                          s.compare(s.size() - 2, 2, "xx") == 0))
SEARCH_ROW(ends_with_miss, 1 + (uint64_t)mystr_ends_with(s, "xy"),
           1 + (uint64_t)(s.size() >= 2 &&
                          s.compare(s.size() - 2, 2, "xy") == 0))
#endif

// std has no count: the find loop everyone writes.
std::size_t std_count(const std::string& s, const char* needle) {

    const std::size_t len = std::strlen(needle);
    std::size_t count = 0;
    for (std::size_t at = s.find(needle); at != std::string::npos;
         at = s.find(needle, at + len)) {
        ++count;
    }
    return count;
}

SEARCH_ROW(count, 1 + (uint64_t)mystr_count(s, "x"),
           1 + (uint64_t)std_count(s, "x"))

// --- Compares of neighbours, as the eq and cmp rows --------------------------

inline unsigned char fold_ascii(unsigned char c) {

    return c >= 'A' && c <= 'Z' ? (unsigned char)(c + 32) : c;
}

inline unsigned char upper_ascii(unsigned char c) {

    return c >= 'a' && c <= 'z' ? (unsigned char)(c - 32) : c;
}

// The std side's case-insensitive byte tests: the same ASCII fold mystr uses.
bool eq_folded(char x, char y) {

    return fold_ascii((unsigned char)x) == fold_ascii((unsigned char)y);
}

bool lt_folded(char x, char y) {

    return fold_ascii((unsigned char)x) < fold_ascii((unsigned char)y);
}

#define PAIR_ROW(name, mystr_expr, std_expr)                                   \
    uint64_t name##_mystr(long n) {                                            \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 1; i < n; ++i) {                                         \
            const MyStr* a = g_mystrs[(std::size_t)i - 1];                     \
            const MyStr* b = g_mystrs[(std::size_t)i];                         \
            const char* b_text = g_pieces[(std::size_t)i].c_str();             \
            (void)b;                                                           \
            (void)b_text;                                                      \
            sum += 1 + (uint64_t)(mystr_expr);                                 \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(long n) {                                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 1; i < n; ++i) {                                         \
            const std::string& a = g_pieces[(std::size_t)i - 1];               \
            const std::string& b = g_pieces[(std::size_t)i];                   \
            const char* b_text = b.c_str();                                    \
            (void)b_text;                                                      \
            sum += 1 + (uint64_t)(std_expr);                                   \
        }                                                                      \
        return sum;                                                            \
    }

// Length alone, a load on both sides. Leave this in every run.
PAIR_ROW(len, mystr_len(a), a.size())
PAIR_ROW(eq_cstr, mystr_eq_cstr(a, b_text), a == b_text)
PAIR_ROW(cmp_lex, mystr_cmp_lex(a, b) < 0, a.compare(b) < 0)
PAIR_ROW(eq_nocase, mystr_eq_nocase(a, b),
         a.size() == b.size() &&
             std::equal(a.begin(), a.end(), b.begin(), eq_folded))
PAIR_ROW(cmp_nocase, mystr_cmp_nocase(a, b) < 0,
         std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                      lt_folded))

// --- Making strings: substr, join, case --------------------------------------

uint64_t substr_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    const uint32_t len = (uint32_t)g_piece_size / 2;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_substr(a, g_mystrs[(std::size_t)i], 2, len));
    }
    return sum;
}

uint64_t substr_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    const std::size_t len = (std::size_t)g_piece_size / 2;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(g_pieces[(std::size_t)i].substr(2, len));
        sum += std_sum(kept.back());
    }
    return sum;
}

// Eight pieces to a result, ", " between: each side sizes the result once
// (mystr_join measures, std reserves) and copies each piece once.
static const long kJoinGroup = 8;

uint64_t join_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) * 2);
    MyStr* const* parts = const_cast<MyStr* const*>(g_mystrs.data());
    uint64_t sum = 0;
    for (long i = 0; i + kJoinGroup <= n; i += kJoinGroup) {
        sum += sum_of(mystr_join(a, parts + i, (std::size_t)kJoinGroup, ", "));
    }
    return sum;
}

uint64_t join_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)(n / kJoinGroup + 1));
    const char* sep = ", ";
    uint64_t sum = 0;
    for (long i = 0; i + kJoinGroup <= n; i += kJoinGroup) {
        const std::size_t sep_len = std::strlen(sep);
        std::size_t total = sep_len * (std::size_t)(kJoinGroup - 1);
        for (long k = 0; k < kJoinGroup; ++k) {
            total += g_pieces[(std::size_t)(i + k)].size();
        }
        std::string out;
        out.reserve(total);
        for (long k = 0; k < kJoinGroup; ++k) {
            if (k != 0) {
                out.append(sep, sep_len);
            }
            out += g_pieces[(std::size_t)(i + k)];
        }
        kept.push_back(std::move(out));
        sum += std_sum(kept.back());
    }
    return sum;
}

#define CASE_ROW(name, mystr_fn, map)                                          \
    uint64_t name##_mystr(long n) {                                            \
                                                                               \
        static MyArena* kept = NULL;                                           \
        MyArena* a = reuse_arena(&kept, bytes_for(n));                         \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            sum += sum_of(mystr_fn(a, g_mystrs[(std::size_t)i]));              \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(long n) {                                              \
                                                                               \
        static std::vector<std::string> kept;                                  \
        kept.clear();                                                          \
        kept.reserve((std::size_t)n);                                          \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            std::string r = g_pieces[(std::size_t)i];                          \
            std::transform(r.begin(), r.end(), r.begin(), map());              \
            kept.push_back(std::move(r));                                      \
            sum += std_sum(kept.back());                                       \
        }                                                                      \
        return sum;                                                            \
    }

// Function objects, not function pointers, so std::transform inlines them.
struct UpperChar {
    char operator()(char c) const {

        return (char)upper_ascii((unsigned char)c);
    }
};

struct LowerChar {
    char operator()(char c) const { return (char)fold_ascii((unsigned char)c); }
};

CASE_ROW(to_upper, mystr_to_upper, UpperChar)
CASE_ROW(to_lower, mystr_to_lower, LowerChar)

// --- Reading numbers ---------------------------------------------------------
//
// std::stoll and friends are what most code calls; std::from_chars (C++17)
// is the fast one, with no locale, no exceptions and no allocation, and the
// fair match for the slice forms, which read bytes with no terminator.

#define PARSE_ROW(name, T, mystr_call, std_call)                               \
    uint64_t name##_mystr(long n) {                                            \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            T v = 0;                                                           \
            const uint32_t ok = (uint32_t)(mystr_call);                        \
            sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);                      \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(long n) {                                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            T v = 0;                                                           \
            const int ok = (std_call);                                         \
            sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);                      \
        }                                                                      \
        return sum;                                                            \
    }

PARSE_ROW(to_i64_stoll, int64_t, mystr_to_i64(g_int_mystrs[(std::size_t)i], &v),
          (v = std::stoll(g_ints[(std::size_t)i]), 1))
PARSE_ROW(to_u64_stoull, uint64_t,
          mystr_to_u64(g_uint_mystrs[(std::size_t)i], &v),
          (v = std::stoull(g_uints[(std::size_t)i]), 1))
PARSE_ROW(to_double_stod, double,
          mystr_to_double(g_double_mystrs[(std::size_t)i], &v),
          (v = std::stod(g_doubles[(std::size_t)i]), 1))

#ifdef HAVE_STRING_VIEW
// from_chars with the whole-string rule mystr applies: it must use every byte.
template <typename T> int std_parse(const std::string& s, T* v) {

    const char* end = s.data() + s.size();
    const std::from_chars_result r = std::from_chars(s.data(), end, *v);
    return r.ec == std::errc() && r.ptr == end;
}

PARSE_ROW(to_i64_from_chars, int64_t,
          mystr_to_i64(g_int_mystrs[(std::size_t)i], &v),
          std_parse(g_ints[(std::size_t)i], &v))
PARSE_ROW(to_u64_from_chars, uint64_t,
          mystr_to_u64(g_uint_mystrs[(std::size_t)i], &v),
          std_parse(g_uints[(std::size_t)i], &v))
PARSE_ROW(slice_to_i64, int64_t,
          mystr_slice_to_i64((const MySlice*)&g_int_slices[(std::size_t)i], &v),
          std_parse(g_ints[(std::size_t)i], &v))
PARSE_ROW(slice_to_u64, uint64_t,
          mystr_slice_to_u64((const MySlice*)&g_uint_slices[(std::size_t)i],
                             &v),
          std_parse(g_uints[(std::size_t)i], &v))
#ifdef HAVE_FROM_CHARS_DOUBLE
PARSE_ROW(to_double_from_chars, double,
          mystr_to_double(g_double_mystrs[(std::size_t)i], &v),
          std_parse(g_doubles[(std::size_t)i], &v))
PARSE_ROW(
    slice_to_double, double,
    mystr_slice_to_double((const MySlice*)&g_double_slices[(std::size_t)i], &v),
    std_parse(g_doubles[(std::size_t)i], &v))
#endif

// --- Views: sub, trim, split, against std::string_view -----------------------
//
// A MySlice and a string_view are both a pointer and a length into bytes
// someone else owns. Both sides keep every view: mystr's in its arena (16
// bytes each), std's in a vector (rule 1).

inline uint64_t slice_sum(MyStrView v) { return 1 + (uint64_t)v.len; }

inline uint64_t view_sum(std::string_view v) { return 1 + (uint64_t)v.size(); }

#define VIEW_ROW(name, mystrs, strs, mystr_expr, std_expr)                     \
    uint64_t name##_mystr(long n) {                                            \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = mystrs[(std::size_t)i];                           \
            sum += slice_sum(mystr_expr);                                      \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(long n) {                                              \
                                                                               \
        static std::vector<std::string_view> kept;                             \
        kept.clear();                                                          \
        kept.reserve((std::size_t)n);                                          \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const std::string_view s = strs[(std::size_t)i];                   \
            kept.push_back(std_expr);                                          \
            sum += view_sum(kept.back());                                      \
        }                                                                      \
        return sum;                                                            \
    }

static const char kSpace[] = " \t\n\v\f\r";

std::string_view std_trim(std::string_view v, bool left, bool right) {

    if (left) {
        const std::size_t b = v.find_first_not_of(kSpace);
        v.remove_prefix(b == std::string_view::npos ? v.size() : b);
    }
    if (right) {
        const std::size_t e = v.find_last_not_of(kSpace);
        v.remove_suffix(e == std::string_view::npos ? v.size()
                                                    : v.size() - e - 1);
    }
    return v;
}

VIEW_ROW(sub, g_mystrs, g_pieces, mystr_sub(s, 2, (uint32_t)g_piece_size / 2),
         s.substr(2, (std::size_t)g_piece_size / 2))
VIEW_ROW(trim, g_padded_mystrs, g_padded, mystr_trim(s),
         std_trim(s, true, true))
VIEW_ROW(trim_left, g_padded_mystrs, g_padded, mystr_trim_left(s),
         std_trim(s, true, false))
VIEW_ROW(trim_right, g_padded_mystrs, g_padded, mystr_trim_right(s),
         std_trim(s, false, true))

// slice_trim starts from a view: the whole padded string as one, made before
// the clock (in fill_extras) on both sides.
uint64_t slice_trim_mystr(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += slice_sum(
            mystr_slice_trim((const MySlice*)&g_padded_slices[(std::size_t)i]));
    }
    return sum;
}

uint64_t slice_trim_std(long n) {

    static std::vector<std::string_view> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(
            std_trim(std::string_view(g_padded[(std::size_t)i]), true, true));
        sum += view_sum(kept.back());
    }
    return sum;
}

// A slice back to a string, and to the interned string, against the
// std::string made from a string_view (kept, and put in a hash set).
uint64_t from_slice_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(
            mystr_from_slice(a, (const MySlice*)&g_int_slices[(std::size_t)i]));
    }
    return sum;
}

uint64_t from_slice_std(long n) {

    static std::vector<std::string> kept;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(std::string_view(g_ints[(std::size_t)i]));
        sum += std_sum(kept.back());
    }
    return sum;
}

uint64_t intern_slice_mystr(long n) {

    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(&kept, bytes_for(n) * 2);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_intern_slice(
            a, (const MySlice*)&g_int_slices[(std::size_t)i]));
    }
    return sum;
}

uint64_t intern_slice_std(long n) {

    static std::unordered_set<std::string> seen;
    seen.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += std_sum(
            *seen.emplace(std::string_view(g_ints[(std::size_t)i])).first);
    }
    return sum;
}

// Split each CSV piece at "," into views, all kept.
uint64_t split_mystr(long n) {

    // Each piece is a 16-byte view; a CSV piece has a
    // ',' every 4 bytes.
    static MyArena* kept = NULL;
    MyArena* a = reuse_arena(
        &kept,
        (std::size_t)n * (((std::size_t)g_piece_size / 4 + 2) * 24 + 64));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t count = 0;
        MyStrView* parts = mystr_split(
            a, g_csv_mystrs[(std::size_t)i], ",", &count);
        if (parts == NULL) {
            return 0; // out of room: the harness reports the row
        }
        sum += 1 + (uint64_t)count + 1;
    }
    return sum;
}

uint64_t split_std(long n) {

    static std::vector<std::string_view> kept;
    kept.clear();
    const char* sep = ",";
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = g_csv[(std::size_t)i];
        const std::size_t sep_len = std::strlen(sep);
        std::size_t count = 0;
        std::size_t pos = 0;
        for (;;) {
            const std::size_t at = s.find(sep, pos, sep_len);
            ++count;
            if (at == std::string_view::npos) {
                kept.push_back(s.substr(pos));
                break;
            }
            kept.push_back(s.substr(pos, at - pos));
            pos = at + sep_len;
        }
        sum += 1 + (uint64_t)count + 1;
    }
    return sum;
}

// The same pieces with nothing kept: split_next against the find loop.
uint64_t split_next_mystr(long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t pos = 0;
        uint32_t start = 0;
        uint32_t len = 0;
        while (mystr_split_next(
            g_csv_mystrs[(std::size_t)i], ",", &pos, &start, &len)) {
            sum += 1 + (uint64_t)len;
        }
    }
    return sum;
}

uint64_t split_next_std(long n) {

    const char* sep = ",";
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = g_csv[(std::size_t)i];
        const std::size_t sep_len = std::strlen(sep);
        std::size_t pos = 0;
        for (;;) {
            const std::size_t at = s.find(sep, pos, sep_len);
            const std::size_t end = at == std::string_view::npos ? s.size()
                                                                 : at;
            sum += 1 + (uint64_t)(end - pos);
            if (at == std::string_view::npos) {
                break;
            }
            pos = at + sep_len;
        }
    }
    return sum;
}
#endif // HAVE_STRING_VIEW

// --- The table
// ----------------------------------------------------------------

typedef uint64_t (*Fn)(long n);

struct Row {
    const char* label;
    Fn mystr;
    Fn std_;
    long calls; // 0 = use reps; a small value for expensive (file) rows
};

// --- Checks: the two sides make the same bytes ------------------------------

int run_checks() {

    MyArena* a = mymem_arena_create(1 << 22);
    if (a == NULL) {
        std::fprintf(stderr, "mystr_bench_test: %s\n", mymem_last_error());
        return 2;
    }
    int fails = 0;

    // Builders.
    std::string ref;
    MyStrBuilder* b = mystr_builder_begin(a);
    char out[16];
    std::string text;
    for (long i = 0; i < 100; ++i) {
        piece_text(i, out, &text);
        mystr_builder_add(b, text.data(), text.size());
        ref += text;
    }
    const MyStr* built = mystr_builder_end(b);
    if (built == NULL || std::strcmp(mystr_cstr(built), ref.c_str()) != 0) {
        std::fprintf(stderr, "  builders disagree\n");
        ++fails;
    }
    mymem_arena_clear(a);

    // Fmt, against the same expression the std side uses.
    const long v = 42;
    const MyStr* made = mystr_fmt(a, "item %ld;", v % kPieceMax);
    const std::string fmt_ref = "item " + std::to_string(v % kPieceMax) + ";";
    if (made == NULL || std::strcmp(mystr_cstr(made), fmt_ref.c_str()) != 0) {
        std::fprintf(stderr, "  fmt disagrees with std::to_string\n");
        ++fails;
    }
    mymem_arena_clear(a);

    MyStrBuilder* cb = mystr_builder_begin(a);
    mystr_builder_add(cb, "item ", 5);
    mystr_builder_add_int(cb, 42);
    mystr_builder_add_char(cb, ';');
    const MyStr* cat = mystr_builder_end(cb);
    if (cat == NULL || std::strcmp(mystr_cstr(cat), "item 42;") != 0) {
        std::fprintf(stderr, "  concat disagrees with to_string\n");
        ++fails;
    }
    for (long i = 0; i < 2000; ++i) {
        mymem_arena_clear(a);
        const MyStr* n32 = mystr_from_i32(a, number32_for(i));
        const MyStr* u32s = mystr_from_u32(a, unumber32_for(i));
        if (n32 == NULL || u32s == NULL ||
            std::to_string((int)number32_for(i)) != mystr_cstr(n32) ||
            std::to_string((unsigned)unumber32_for(i)) != mystr_cstr(u32s)) {
            std::fprintf(stderr,
                         "  from_i32/from_u32 disagree with to_string\n");
            ++fails;
            break;
        }
        const MyStr* num = mystr_from_i64(a, number_for(i));
        if (num == NULL || std::to_string(number_for(i)) != mystr_cstr(num)) {
            std::fprintf(stderr, "  from_i64 disagrees with to_string\n");
            ++fails;
            break;
        }
    }
    // The string functions: each against the std code its row times.
    {
        const long saved_size = g_piece_size;
        const long sizes[] = {8, 64};
        for (long sz : sizes) {
            g_piece_size = sz;
            fill_pieces(300);
            fill_mystrs(300);
            fill_extras(300);
            int bad = 0;
            for (std::size_t i = 0; i < 300; ++i) {
                const MyStr* s = g_mystrs[i];
                const std::string& t = g_pieces[i];
                const char* needles[] = {"xxy", "k", ":", "x", "xx", ""};
                for (const char* nd : needles) {
                    const std::size_t f = t.find(nd);
                    const std::size_t r = t.rfind(nd);
                    bad += mystr_find(s, nd) !=
                           (f == std::string::npos ? MYSTR_NPOS : (uint32_t)f);
                    bad += mystr_rfind(s, nd) !=
                           (r == std::string::npos ? MYSTR_NPOS : (uint32_t)r);
                    bad += mystr_contains(s, nd) != (f != std::string::npos);
                    bad += *nd != '\0' &&
                           mystr_count(s, nd) != (uint32_t)std_count(t, nd);
                    bad += mystr_starts_with(s, nd) != (t.rfind(nd, 0) == 0);
                }
                bad += mystr_find_any(s, ":;") !=
                       (uint32_t)t.find_first_of(":;");
                bad += mystr_rfind_char(s, ':') != (uint32_t)t.rfind(':');
                if (i > 0) {
                    const MyStr* p = g_mystrs[i - 1];
                    const std::string& u = g_pieces[i - 1];
                    bad += (mystr_cmp_lex(p, s) < 0) != (u.compare(t) < 0);
                    bad += mystr_eq_cstr(p, t.c_str()) != (u == t ? 1 : 0);
                }
                const MyStr* up = mystr_to_upper(a, s);
                std::string want = t;
                for (char& c : want) {
                    c = (char)upper_ascii((unsigned char)c);
                }
                bad += up == NULL || want != mystr_cstr(up);
                bad += !mystr_eq_nocase(up, s);
                bad += mystr_cmp_nocase(up, s) != 0;
                int64_t iv = 0;
                uint64_t uv = 0;
                double dv = 0;
                bad += !mystr_to_i64(g_int_mystrs[i], &iv) ||
                       iv != std::stoll(g_ints[i]);
                bad += !mystr_to_u64(g_uint_mystrs[i], &uv) ||
                       uv != std::stoull(g_uints[i]);
                bad += !mystr_to_double(g_double_mystrs[i], &dv) ||
                       dv != std::stod(g_doubles[i]);
                bad += !mystr_slice_to_double(
                           (const MySlice*)&g_double_slices[i], &dv) ||
                       dv != std::stod(g_doubles[i]);
#ifdef HAVE_STRING_VIEW
                const MyStrView tr = mystr_trim(g_padded_mystrs[i]);
                const std::string_view tv = std_trim(g_padded[i], true, true);
                bad += std::string_view((const char*)tr.data, tr.len) != tv;
                uint32_t count = 0;
                MyStrView* parts = mystr_split(a, g_csv_mystrs[i], ",", &count);
                std::vector<std::string_view> want_parts;
                {
                    const std::string_view cs = g_csv[i];
                    std::size_t pos = 0;
                    for (;;) {
                        const std::size_t at = cs.find(',', pos);
                        want_parts.push_back(
                            cs.substr(pos,
                                      at == std::string_view::npos
                                          ? std::string_view::npos
                                          : at - pos));
                        if (at == std::string_view::npos) {
                            break;
                        }
                        pos = at + 1;
                    }
                }
                bad += parts == NULL || count != want_parts.size();
                for (uint32_t k = 0;
                     parts != NULL && k < count && k < want_parts.size();
                     ++k) {
                    bad += std::string_view((const char*)parts[k].data,
                                            parts[k].len) != want_parts[k];
                }
#endif
            }
            // join, against the std loop.
            const MyStr* j = mystr_join(
                a, const_cast<MyStr* const*>(g_mystrs.data()), 8, ", ");
            std::string jw;
            for (std::size_t k = 0; k < 8; ++k) {
                jw += (k != 0 ? ", " : "") + g_pieces[k];
            }
            bad += j == NULL || jw != mystr_cstr(j);
            if (bad != 0) {
                std::fprintf(stderr,
                             "  string functions disagree with std (%d, "
                             "%ld-byte pieces)\n",
                             bad,
                             sz);
                ++fails;
            }
            mymem_arena_clear(a);
        }
        g_piece_size = saved_size;
    }
    mymem_arena_clear(a);
    mymem_arena_destroy(a);
    return fails;
}

} // namespace

int main(int argc, char** argv) {

#if defined(_MSC_VER)
    // No debugger under Wine, so an assert or abort() otherwise shows a
    // dialog that never answers: send these to stderr and exit instead.
    _set_error_mode(_OUT_TO_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif

    // Timing a library built without optimisation measures the compiler, not
    // the library: the same rows differ by 2-4x. Refuse rather than print a
    // table someone might quote.
#if !defined(MYMEM_OPTIMISED) && !defined(MYSTR_BENCH_ALLOW_UNOPTIMISED)
    std::fprintf(stderr,
                 "mystr_bench_test: the library was built without "
                 "optimisation (not a Release/RelWithDebInfo build), so these "
                 "times would not mean anything.\n"
                 "Build it with the release preset, or define "
                 "MYSTR_BENCH_ALLOW_UNOPTIMISED to measure anyway.\n");
    return 2;
#endif

    timers_init();

    bool checks = false;
    long reps = 50000;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--checks") == 0) {
            checks = true;
        } else if (std::strcmp(argv[i], "--quick") == 0) {
            reps /= 2;
        } else {
            reps = std::strtol(argv[i], (char**)NULL, 10);
            if (reps <= 0) {
                std::fprintf(
                    stderr, "usage: %s [--checks] [--quick] [reps]\n", argv[0]);
                return 2;
            }
        }
    }

    if (checks) {
        return run_checks();
    }

    static const Row rows[] = {
        {"builder vs +=", appends_mystr, appends_std, 0},
        {"builder (reserved) vs += (reserved)",
         appends_reserved_mystr,
         appends_reserved_std,
         0},
        {"new vs std::string", news_mystr, news_std, 0},
        {"push_str vs string()", from_cstr_mystr, from_cstr_std, 0},
        {"fmt vs snprintf", fmt_mystr, snprintf_std, 0},
#ifdef HAVE_STD_FORMAT
        {"fmt vs std::format", fmt_mystr, format_std, 0},
#endif
        {"concat vs to_string", concat_mystr, concat_std, 0},
        {"from_i64 vs to_string", to_string_mystr, to_string_std, 0},
        {"from_i32 vs to_string", to_string_i32_mystr, to_string_i32_std, 0},
        {"from_u32 vs to_string", to_string_u32_mystr, to_string_u32_std, 0},
        {"len vs size()", len_mystr, len_std, 0},
        {"eq vs ==", eq_mystr, eq_std, 0},
        {"cmp vs compare", cmp_mystr, cmp_std, 0},
        {"hash vs std::hash", hash_mystr, hash_std, 0},
        {"hash cached vs std::hash", hash_hit_mystr, hash_hit_std, 0},
        {"sort (mystr_sort) vs std::sort", sort_mystr, sort_std, 0},
        {"sort (std::sort+cmp) vs std::sort", sort_inline_mystr, sort_std, 0},
        {"intern vs std::unordered_set",
         intern_multi_mystr,
         intern_multi_std,
         0},
        {"read file vs std::string", readfile_mystr, readfile_std, 20},
        {"write file vs std::string", writefile_mystr, writefile_std, 20},
        {"find (hit) vs find", find_hit_mystr, find_hit_std, 0},
        {"find (miss) vs find", find_miss_mystr, find_miss_std, 0},
        {"find_from (hit) vs find(pos)",
         find_from_hit_mystr,
         find_from_hit_std,
         0},
        {"find_from (miss) vs find(pos)",
         find_from_miss_mystr,
         find_from_miss_std,
         0},
        {"rfind (hit) vs rfind", rfind_hit_mystr, rfind_hit_std, 0},
        {"rfind (miss) vs rfind", rfind_miss_mystr, rfind_miss_std, 0},
        {"find_char (hit) vs find(char)",
         find_char_hit_mystr,
         find_char_hit_std,
         0},
        {"find_char (miss) vs find(char)",
         find_char_miss_mystr,
         find_char_miss_std,
         0},
        {"rfind_char (hit) vs rfind(char)",
         rfind_char_hit_mystr,
         rfind_char_hit_std,
         0},
        {"rfind_char (miss) vs rfind(char)",
         rfind_char_miss_mystr,
         rfind_char_miss_std,
         0},
        {"find_any (hit) vs find_first_of",
         find_any_hit_mystr,
         find_any_hit_std,
         0},
        {"find_any (miss) vs find_first_of",
         find_any_miss_mystr,
         find_any_miss_std,
         0},
        {"contains (hit) vs contains", contains_hit_mystr, contains_hit_std, 0},
        {"contains (miss) vs contains",
         contains_miss_mystr,
         contains_miss_std,
         0},
        {"starts_with (hit) vs starts_with",
         starts_with_hit_mystr,
         starts_with_hit_std,
         0},
        {"starts_with (miss) vs starts_with",
         starts_with_miss_mystr,
         starts_with_miss_std,
         0},
        {"ends_with (hit) vs ends_with",
         ends_with_hit_mystr,
         ends_with_hit_std,
         0},
        {"ends_with (miss) vs ends_with",
         ends_with_miss_mystr,
         ends_with_miss_std,
         0},
        {"count vs find loop", count_mystr, count_std, 0},
        {"eq_cstr vs == const char*", eq_cstr_mystr, eq_cstr_std, 0},
        {"cmp_lex vs compare", cmp_lex_mystr, cmp_lex_std, 0},
        {"eq_nocase vs std::equal", eq_nocase_mystr, eq_nocase_std, 0},
        {"cmp_nocase vs lexicographical_compare",
         cmp_nocase_mystr,
         cmp_nocase_std,
         0},
        {"substr vs substr", substr_mystr, substr_std, 0},
        {"join vs reserve+append", join_mystr, join_std, 0},
        {"to_upper vs std::transform", to_upper_mystr, to_upper_std, 0},
        {"to_lower vs std::transform", to_lower_mystr, to_lower_std, 0},
        {"to_i64 vs stoll", to_i64_stoll_mystr, to_i64_stoll_std, 0},
        {"to_u64 vs stoull", to_u64_stoull_mystr, to_u64_stoull_std, 0},
        {"to_double vs stod", to_double_stod_mystr, to_double_stod_std, 0},
#ifdef HAVE_STRING_VIEW
        {"to_i64 vs from_chars",
         to_i64_from_chars_mystr,
         to_i64_from_chars_std,
         0},
        {"to_u64 vs from_chars",
         to_u64_from_chars_mystr,
         to_u64_from_chars_std,
         0},
        {"slice_to_i64 vs from_chars", slice_to_i64_mystr, slice_to_i64_std, 0},
        {"slice_to_u64 vs from_chars", slice_to_u64_mystr, slice_to_u64_std, 0},
#ifdef HAVE_FROM_CHARS_DOUBLE
        {"to_double vs from_chars",
         to_double_from_chars_mystr,
         to_double_from_chars_std,
         0},
        {"slice_to_double vs from_chars",
         slice_to_double_mystr,
         slice_to_double_std,
         0},
#endif
        {"sub vs string_view::substr", sub_mystr, sub_std, 0},
        {"trim vs string_view trim", trim_mystr, trim_std, 0},
        {"trim_left vs string_view trim", trim_left_mystr, trim_left_std, 0},
        {"trim_right vs string_view trim", trim_right_mystr, trim_right_std, 0},
        {"slice_trim vs string_view trim", slice_trim_mystr, slice_trim_std, 0},
        {"from_slice vs string(string_view)",
         from_slice_mystr,
         from_slice_std,
         0},
        {"intern_slice vs unordered_set",
         intern_slice_mystr,
         intern_slice_std,
         0},
        {"split vs string_view split", split_mystr, split_std, 0},
        {"split_next vs find loop", split_next_mystr, split_next_std, 0},
#endif
    };
    const std::size_t nrow = sizeof rows / sizeof rows[0];
    const int tries = 5;

    // Two runs over the same rows: small pieces that fit every stdlib's
    // small-string buffer (SSO: no heap allocation) and large pieces past it
    // (heap). 8 bytes is within SSO everywhere (libc++ 22, libstdc++/MSVC 15);
    // 64 is past all of them. The input is (re)built for each size.
    struct Size {
        long bytes;
        const char* label;
    };
    const Size sizes[] = {{8, "SSO"}, {64, "non-SSO"}};

    int fails = 0;
    make_big_file(); // the binary file the whole-file rows read and write
    std::printf("string functions vs std::string, ns per call, %ld calls, "
                "best of %d\n",
                reps,
                tries);
    for (std::size_t sz = 0; sz < sizeof sizes / sizeof sizes[0]; ++sz) {
        g_piece_size = sizes[sz].bytes;
        fill_pieces(reps);
        fill_mystrs(reps);
        fill_extras(reps);
        std::printf("\n--- pieces of %ld bytes (%s) ---\n",
                    sizes[sz].bytes,
                    sizes[sz].label);
        std::printf(
            "%-24s %12s %12s %10s\n", "operation", "mystr", "std", "speedup");
        for (std::size_t r = 0; r < nrow; ++r) {
            const long calls = rows[r].calls != 0 ? rows[r].calls : reps;
            const uint64_t before = g_sink;
            double m = 0;
            double s = 0;
            if (rows[r].calls != 0) {
                // File rows: interleaved, ten times the runs (see
                // ns_per_unit_paired).
                ns_per_unit_paired([&] { return rows[r].mystr(calls); },
                                   [&] { return rows[r].std_(calls); },
                                   calls,
                                   tries * 10,
                                   &m,
                                   &s);
            } else {
                m = ns_per_unit(
                    [&] { return rows[r].mystr(calls); }, calls, tries);
                s = ns_per_unit(
                    [&] { return rows[r].std_(calls); }, calls, tries);
            }
            std::printf("%-24s %12.1f %12.1f %9.2fx\n",
                        rows[r].label,
                        m,
                        s,
                        m > 0 ? s / m : 0.0);
            // Each row as it lands: piped (to a log or tee) stdout is fully
            // buffered, so without this nothing shows until the program exits.
            std::fflush(stdout);
            if (rows[r].mystr(calls) == 0 || rows[r].std_(calls) == 0 ||
                g_sink == before) {
                std::fprintf(
                    stderr, "  %s: a side produced no result\n", rows[r].label);
                ++fails;
            }
        }
    }
    std::printf("\n(sink %llu)\n", (unsigned long long)g_sink);
    std::remove(kBigFile);
    std::remove(kOutFile);
    timers_done();
    return fails;
}
