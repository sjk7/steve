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
#include "mystr_map.h"
#include "mymem.hpp"
#include "mystr.hpp" // mystr::Str, the C++ wrapper: the *_cpp rows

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
#include <functional>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <stdint.h>
#include <string>
#include <vector>

#if defined(_MSC_VER)
#include <crtdbg.h>
#include <windows.h>

// Rows are made by macros, and rows that time the same mystr call against two
// different std calls (or the same std call twice) have equal bodies on
// purpose: PVS-Studio V524 is expected for them.
//-V:SEARCH_ROW:524 //-V:STRING_VIEW_ROW:524 //-V:VIEW_ROW:524
//-V:PARSE_ROW:524 //-V:PARSE_VIEW_ROW:524
#endif

namespace {

// --- Timing ------------------------------------------------------------------

// The clock the rows are timed by, made once in main. On Windows it holds
// the counter frequency, which never changes, so it is asked for once rather
// than on every reading, and it raises the system timer resolution while it
// lives: at the default 15.6 ms granularity a sub-millisecond measurement is
// rounded by the scheduler, which is exactly the noise this benchmark must
// not have.
struct Clock {
#if defined(_MSC_VER)
    LONGLONG freq;

    Clock() {

        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        freq = f.QuadPart != 0 ? f.QuadPart : 1;
        timeBeginPeriod(1);
    }
    ~Clock() { timeEndPeriod(1); }
#endif

    int64_t now_ns() const {

#if defined(_MSC_VER)
        LARGE_INTEGER t;
        QueryPerformanceCounter(&t);
        const long double ns = (long double)t.QuadPart * 1e9L /
                               (long double)freq;
        return (int64_t)(ns > 0 ? ns : 0);
#else
        return (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
#endif
    }
};

// Time one call of `fn` (which does `n` units of work) and return nanoseconds
// per unit. Every result is added to `*sink`, so nothing is optimised away.
// Runs it once untimed to warm caches and branch predictors, then takes the
// best of `tries` timed runs, so a scheduler hiccup or a slow page fault on one
// run does not skew the figure.
template <typename Fn>
double ns_per_unit(const Clock& clock, Fn fn, long n, int tries,
                   uint64_t* sink) {

    const long units = n > 0 ? n : 1;
    // Warm up with several runs, not one. Between rows the harness touches
    // other data (it builds the mystr input arena, allocates, frees), which
    // evicts this row's pages and input from cache; a single warm-up leaves
    // that cold-start cost to land on the first timed run, and the median
    // then reports it. Several warm-ups make the timed runs measure the
    // operation, not the state the previous row left behind.
    for (int w = 0; w < 4; ++w) {
        *sink += fn();
    }
    double runs[32];
    if (tries > 32) {
        tries = 32;
    }
    for (int t = 0; t < tries; ++t) {
        const int64_t t0 = clock.now_ns();
        *sink += fn();
        const int64_t t1 = clock.now_ns();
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

// The median of the pairs above is half of each side's samples thrown away:
// sound on an idle machine, but a background process (a monitor, an editor,
// a task manager polling) lands on whichever side it lands on, and on this
// machine that alone moved one row between 0.58x and 1.30x. The same pairing
// with the best of `pairs` instead: both sides still see the same conditions
// run by run, and the figure is the cost of the work rather than the cost of
// the machine's worst moment. Best-of is what every micro-benchmark uses for
// exactly this reason.
template <typename FnA, typename FnB>
void ns_per_unit_paired(const Clock& clock, FnA fa, FnB fb, long n, int pairs,
                        double* a_ns, double* b_ns, uint64_t* sink) {

    const long units = n > 0 ? n : 1;
    for (int w = 0; w < 2; ++w) {
        *sink += fa();
        *sink += fb();
    }
    if (pairs > 64) {
        pairs = 64;
    }
    double best_a = 0;
    double best_b = 0;
    for (int t = 0; t < pairs; ++t) {
        // Each side goes first in every other pair. The side that runs
        // second finds the first side's inputs (the pieces) still in cache:
        // with a fixed order, that warm start always went to std. Mac clang,
        // 64 B builder rows: 0.58x with mystr always first, 0.73x alternating.
        const bool a_first = t % 2 == 0;
        const int64_t t0 = clock.now_ns();
        *sink += a_first ? fa() : fb();
        const int64_t t1 = clock.now_ns();
        *sink += a_first ? fb() : fa();
        const int64_t t2 = clock.now_ns();
        const double a = (double)(a_first ? t1 - t0 : t2 - t1);
        const double b = (double)(a_first ? t2 - t1 : t1 - t0);
        if (t == 0 || a < best_a) {
            best_a = a;
        }
        if (t == 0 || b < best_b) {
            best_b = b;
        }
    }
    *a_ns = best_a / (double)units;
    *b_ns = best_b / (double)units;
}

// --- The work each side does -------------------------------------------------

// The pieces: short words, at most "item 999;" long, so a std::string grows
// past its small-string buffer either way. Each timed call makes and frees
// these on both sides, so only the operation differs.

const long piece_max = 1000;

// The text of piece `i` of a set whose pieces are `size` bytes: a distinct
// prefix, then filler to exactly `size` bytes. Distinct per i so eq/cmp/sort
// have real work, and the same length on both sides so the copy cost is
// comparable.
void piece_text(long i, long size, char out[], std::string* text) {

    std::snprintf(out, 16, "k%ld:", i % piece_max);
    const std::size_t prefix = std::strlen(out);
    const std::size_t total = size > 0 ? (std::size_t)size : 1;
    text->assign(out);
    if (total > prefix) {
        text->append(total - prefix, 'x');
    } else {
        text->resize(total);
    }
}

long long number_for(long i); // defined with the number rows below

#ifndef HAVE_STRING_VIEW
// Before C++17 mystr.h has no mystr_sv (it returns a std::string_view):
// the same comparisons against a std::string made from the head's length,
// still with no scan for the NUL.
std::string mystr_sv(const MyStr* s) {

    return s == NULL ? std::string()
                     : std::string(mystr_cstr(s), MYSTR_HEAD(s)->len);
}
#endif

// The std side of the hex and JSON rows, also used to make their inputs.
// Each is the usual loop: reserve, then append from a small table.
std::string std_to_hex(const std::string& s) {

    const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() * 2);
    for (const char ch : s) {
        const unsigned char c = (unsigned char)ch;
        out += digits[c >> 4];
        out += digits[c & 15u];
    }
    return out;
}

std::string std_to_base64(const std::string& s) {

    const char chars[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((s.size() + 2) / 3 * 4);
    std::size_t i = 0;
    for (; i + 3 <= s.size(); i += 3) {
        const uint32_t n = ((uint32_t)(unsigned char)s[i] << 16) |
                           ((uint32_t)(unsigned char)s[i + 1] << 8) |
                           (unsigned char)s[i + 2];
        out += chars[n >> 18];
        out += chars[(n >> 12) & 63u];
        out += chars[(n >> 6) & 63u];
        out += chars[n & 63u];
    }
    if (s.size() - i == 1) {
        const uint32_t n = (uint32_t)(unsigned char)s[i] << 16;
        out += chars[n >> 18];
        out += chars[(n >> 12) & 63u];
        out += "==";
    } else if (s.size() - i == 2) {
        const uint32_t n = ((uint32_t)(unsigned char)s[i] << 16) |
                           ((uint32_t)(unsigned char)s[i + 1] << 8);
        out += chars[n >> 18];
        out += chars[(n >> 12) & 63u];
        out += chars[(n >> 6) & 63u];
        out += '=';
    }
    return out;
}

std::string std_url_encode(const std::string& s) {

    const char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 3);
    for (const char ch : s) {
        const unsigned char c = (unsigned char)ch;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
            c == '~') {
            out += ch;
        } else {
            out += '%';
            out += digits[c >> 4];
            out += digits[c & 15u];
        }
    }
    return out;
}

std::string std_escape_json(const std::string& s) {

    const char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 8);
    for (const char ch : s) {
        const unsigned char c = (unsigned char)ch;
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out += digits[c >> 4];
                out += digits[c & 15u];
            } else {
                out += ch;
            }
        }
    }
    return out;
}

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

// Everything one run of the rows reads and reuses, for one piece size: made
// once, before any timing, and handed to every row. Nothing a row reads or
// reuses lives anywhere else.
//
// The inputs are made once because every row reads them instead of building
// text inside the timed loop, where both sides would pay the same formatting
// cost and hide the difference being measured. (fmt vs to_string is the
// exception: there the formatting *is* the operation.)
//
// Each mystr input set is alone in its own arena, its strings made one after
// another, and a row reads string i from an array of pointers to them, kept
// in the `made` arena. Indexing lets the loads of many strings overlap;
// walking with mystr_next would make each wait for the last one's length.
struct Bench {
    // How many bytes each piece is: a small size (SSO on every stdlib, 15
    // chars or fewer) and a large one (past every stdlib's small-string
    // buffer) compare strings std::string keeps in place against strings it
    // heap-allocates.
    long piece_size;

    // The std side: "k123:xxx...", and the same pieces padded with white
    // space, with every 4th byte a ',', and numbers as text.
    std::vector<std::string> pieces;
    // The pieces by pointer, as strs_at holds the mystr side, so the len row
    // reads both sides through the same kind of array.
    std::vector<const std::string*> pieces_at;
#ifdef HAVE_STRING_VIEW
    // The pieces as string_views, as piece_views holds the mystr side.
    std::vector<std::string_view> piece_svs;
#endif
    std::vector<std::string> padded;  // "  " + piece + " \n"
    std::vector<std::string> csv;     // the piece with every 4th byte a ','
    std::vector<std::string> ints;    // number_for(i) as text
    std::vector<std::string> uints;   // its magnitude: no sign
    std::vector<std::string> doubles; // number_for(i) / 1000, "%.3f"
    std::vector<std::string> words;   // the csv piece with ' ' for ','
    std::vector<std::string> lines;   // the csv piece with '\n' for ','
    std::vector<std::string> hexes;   // the piece as lowercase hex
    std::vector<std::string> jsons;   // the padded piece, JSON-escaped
    std::vector<std::string> b64s;    // the piece as base64
    std::vector<std::string> urls;    // the piece percent-encoded

    // The mystr side: the same text, one arena per set.
    MyArena* strs;
    MyArena* padded_strs;
    MyArena* csv_strs;
    MyArena* int_strs;
    MyArena* uint_strs;
    MyArena* double_strs;
    MyArena* word_strs;
    MyArena* line_strs;
    MyArena* hex_strs;
    MyArena* json_strs;
    MyArena* b64_strs;
    MyArena* url_strs;
    const MyStr** strs_at; // string i of each set, in the `made` arena
    mystr::Str* strs_held; // the same strings as a Str user holds them
    const MyStr** padded_strs_at;
    const MyStr** csv_strs_at;
    const MyStr** int_strs_at;
    mystr::Str* int_strs_held;  // the int set as a Str user holds it
    mystr::Str* uint_strs_held; // the same for the unsigned set
    const MyStr** uint_strs_at;
    const MyStr** double_strs_at;
    const MyStr** word_strs_at;
    const MyStr** line_strs_at;
    const MyStr** hex_strs_at;
    const MyStr** json_strs_at;
    const MyStr** b64_strs_at;
    const MyStr** url_strs_at;

    // Made before the clock, in one arena of their own: the whole of each
    // string as a view, for the rows that start from a view (as std's start
    // from a string_view), and the pieces as the array mystr_join takes.
    MyArena* made;
    MyStrView* padded_views;
    MyStrView* piece_views; // strs_at's strings as views, for view_sub
    // The view rows' views, each in a 32-byte block with its own digits just
    // after it (view, then up to 16 bytes), as a short std::string holds its
    // bytes inside itself: one place to read for each number on both sides.
    std::vector<unsigned char> int_blocks;
    std::vector<unsigned char> uint_blocks;
    MyStrView* int_views;
    MyStrView* uint_views;
    MyStrView* double_views;
    MyStr** join_parts;

    // Rule 2's reuse: one arena for the mystr side of every row, cleared at
    // the start of each call, and one of each container for the std side,
    // cleared the same way (which keeps their capacity). Kept across calls,
    // the pattern an arena exists for, and the like-for-like match for std,
    // whose malloc recycles blocks already faulted in (see readfile_mystr):
    // a fresh arena per call pays a page fault on every 4 KiB of its first
    // use, which measured ~6 ns per append on the builder rows.
    MyArena* scratch_arena;
    std::vector<std::string> strings;
    std::string str;
    std::unordered_map<std::string, uint64_t> umap;
#ifdef HAVE_STRING_VIEW
    std::vector<std::string_view> views;
#endif
    std::unordered_set<std::string> set;

    Bench(long size, long n);
    ~Bench();
    Bench(const Bench&) = delete;
    Bench& operator=(const Bench&) = delete;

    // Arena bytes for `n` strings of this piece size: a MyStr header, the
    // bytes, a NUL, and alignment slack each.
    std::size_t bytes_for(long n) const {

        return (std::size_t)n *
               ((std::size_t)(piece_size > 0 ? piece_size : 1) + 40);
    }

    // The reuse arena, cleared, with room for `bytes`: remade only if a call
    // needs more room than any before it.
    MyArena* scratch(std::size_t bytes) {

        if (scratch_arena != NULL &&
            mymem_arena_get_capacity(scratch_arena) >= bytes + 64) {
            mymem_arena_clear(scratch_arena);
            return scratch_arena;
        }
        if (scratch_arena != NULL) {
            mymem_arena_destroy(scratch_arena);
        }
        scratch_arena = start_arena(bytes);
        return scratch_arena;
    }
};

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

// --- Builders: many small pieces in a row, vs += ----------------------------

uint64_t appends_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) +
                               (std::size_t)n * 4); // builder destination
    MyStrBuilder* b = mystr_builder_begin(a);
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        mystr_builder_add(b, text.data(), text.size());
    }
    const uint64_t sum = sum_of(mystr_builder_end(b));
    return sum;
}

uint64_t appends_std(Bench& bench, long n) {

    std::string& s = bench.str;
    s.clear();
    for (long i = 0; i < n; ++i) {
        s += bench.pieces[(std::size_t)i];
    }
    return std_sum(s);
}

// The same loops with the final size reserved up front on both sides, so a
// row pairs reserved builder against reserved += rather than against the
// reallocating default.

uint64_t appends_reserved_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) + (std::size_t)n * 4);
    MyStrBuilder* b = mystr_builder_begin(a);
    mystr_builder_reserve(b, (std::size_t)n * (std::size_t)bench.piece_size);
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        mystr_builder_add(b, text.data(), text.size());
    }
    const uint64_t sum = sum_of(mystr_builder_end(b));
    return sum;
}

uint64_t appends_reserved_std(Bench& bench, long n) {

    std::string& s = bench.str;
    s.clear();
    s.reserve((std::size_t)n * (std::size_t)bench.piece_size);
    for (long i = 0; i < n; ++i) {
        s += bench.pieces[(std::size_t)i];
    }
    return std_sum(s);
}

// --- New: from known bytes, vs a constructed std::string ---------------------

uint64_t news_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n)); // header + bytes + pad
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        sum += sum_of(mystr_new_exact(a, text.data(), text.size()));
    }
    return sum;
}

// Both sides keep every string alive until the loop ends. The mystr strings
// all live in one arena; a std::string that is constructed and destroyed each
// iteration is a different workload, and at 8 bytes it does no allocation at
// all (SSO), which made this row look like a 7x loss that was really a
// comparison against a stack copy.
uint64_t news_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(bench.pieces[(std::size_t)i]);
        sum += std_sum(kept.back());
    }
    return sum;
}

// --- Fmt: printf-style, vs to_string ----------------------------------------

uint64_t fmt_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_fmt(a, "item %ld;", i % piece_max));
    }
    return sum;
}

// Concat: "item " + N + ";" by concatenation on both sides, each result kept.
// std's is "item " + to_string(N) + ";"; mystr's is a builder adding the
// same three pieces. Formatting is the fmt rows' business, not this one's.
// The printf-for-printf comparison: the same format string on both sides,
// each result kept as a string. Buffers are sized past the longest possible
// output so snprintf returns the true length.
uint64_t snprintf_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        char buf[32];
        const int len = std::snprintf(
            buf, sizeof buf, "item %ld;", (long)(i % piece_max));
        kept.emplace_back(buf, (std::size_t)len);
        sum += std_sum(kept.back());
    }
    return sum;
}

// C++20 std::format: the modern replacement for printf-style formatting.
// Present only when the toolchain ships <format> (all three here do at C++20);
// the row is skipped otherwise.
#ifdef HAVE_STD_FORMAT
uint64_t format_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std::format("item {};", i % piece_max));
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

    const long long scale[] = {1, 97, 9973, 999983, 99999989, 9999999967LL};
    const long long v = (long long)(i % piece_max) * scale[i % 6];
    return (i & 1) != 0 ? -v : v;
}

uint64_t to_string_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_i64(a, number_for(i)));
    }
    return sum;
}

uint64_t to_string_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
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

    const int32_t scale[] = {1, 97, 9973, 999983, 2147483};
    const int32_t v = (int32_t)(i % piece_max) * scale[i % 5];
    return (i & 1) != 0 ? -v : v;
}

uint32_t unumber32_for(long i) {

    return (uint32_t)number32_for(i) * 2u + 1u; // spans to 4294967295
}

uint64_t to_string_i32_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_i32(a, number32_for(i)));
    }
    return sum;
}

uint64_t to_string_i32_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std::to_string((int)number32_for(i)));
        sum += std_sum(kept.back());
    }
    return sum;
}

uint64_t to_string_u32_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_u32(a, unumber32_for(i)));
    }
    return sum;
}

uint64_t to_string_u32_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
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
uint64_t eq_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        // No NULL test: the std side does none either (every string is
        // valid), so neither side is charged for a check the other skips.
        sum += 1 + (uint64_t)mystr_eq(bench.strs_at[i - 1], bench.strs_at[i]);
    }
    return sum;
}

uint64_t eq_std(Bench& bench, long n) {

    // Same shape as eq_pairs: start at 1, no per-iteration `if (i > 0)`.
    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += 1 + (uint64_t)(bench.pieces[(std::size_t)i - 1] ==
                              bench.pieces[(std::size_t)i]);
    }
    return sum;
}

// --- Cmp: ordering of neighbors, vs compare ---------------------------------

uint64_t cmp_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += (uint64_t)(mystr_cmp(bench.strs_at[i - 1], bench.strs_at[i]) <
                          0);
    }
    return sum;
}

uint64_t cmp_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += (uint64_t)(bench.pieces[(std::size_t)i - 1].compare(
                              bench.pieces[(std::size_t)i]) < 0);
    }
    return sum;
}

// --- Hash: the one cached computation, a miss vs std::hash ------------------
//
// Both sides make each string and then hash it, so even the miss includes
// the cost of making what is hashed; the difference is the hash itself.

uint64_t hash_mystr(Bench& bench, long n) {

    // Make each string fresh, then hash it: hash starts at 0, so this is a
    // true miss (compute from the bytes), which is what std::hash always
    // does. Reusing bench.strs would let the first run's cache make the rest
    // hits.
    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        sum += mystr_hash(mystr_new_exact(a, text.data(), text.size()));
    }
    return sum;
}

// Both sides hash a string they just made, so the row is "make one, then
// hash it cold". Hashing the shared bench.strs on the mystr side while std
// made a fresh copy would time an allocation on one side only.
uint64_t hash_std(Bench& bench, long n) {

    std::hash<std::string> hasher;
    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(bench.pieces[(std::size_t)i]);
        sum += (uint64_t)hasher(kept.back());
    }
    return sum;
}

// --- Intern: insert each, then look each up (vs std::unordered_set) ---------
//
// The fair comparison for interning is a hash set: insert every string, then
// find every string. The pieces repeat every piece_max, so most inserts find
// the string already there, as interning is used. A linear one-of-each scan
// would be O(n^2) and a straw man, so it is not measured.

uint64_t intern_multi_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) * 2); // + intern table
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        sum += sum_of(mystr_intern_exact(a, text.data(), text.size()).s);
    }
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        sum += sum_of(
            mystr_intern_exact(a, text.data(), text.size()).s); // lookup
    }
    return sum;
}

// A hash set, as mystr's intern table is a hash table: std::set is a tree,
// and pairing a hash lookup against a tree is not like for like (rule 4).
// Insert returns the stored string, as mystr_intern_n does.
uint64_t intern_multi_std(Bench& bench, long n) {

    std::unordered_set<std::string>& seen = bench.set;
    seen.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += std_sum(*seen.insert(bench.pieces[(std::size_t)i]).first);
    }
    for (long i = 0; i < n; ++i) {
        sum += std_sum(*seen.find(bench.pieces[(std::size_t)i])); // lookup
    }
    return sum;
}

// --- Sort: ordering many strings (the reason cmp exists) --------------------

uint64_t sort_mystr(Bench& bench, long n) {

    // Build this side's own copies, then sort them: the same two steps std
    // takes (copy the strings into a vector, then sort). Sorting the shared
    // input's pointers instead would skip the copy std pays. The array a
    // sort orders goes in the arena, as std's goes in its vector.
    MyArena* a = bench.scratch(bench.bytes_for(n) +
                               (std::size_t)n * sizeof(MyStr*));
    MyStr** strs = (MyStr**)mymem_arena_push(
        a,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        strs[i] = mystr_new_exact(a, text.data(), text.size());
    }
    mystr_sort(strs, (std::size_t)n);
    const uint64_t sum = mystr_len(strs[0]) + (uint64_t)n;
    return sum;
}

// The like-for-like sort: the same algorithm on both sides, so the row
// measures the strings and the comparator alone. The row above is what a C
// caller has: mystr_sort, an introsort with mystr_cmp inlined, which
// replaced qsort there (qsort calls the comparator through a pointer and
// lost to std::sort on MSVC for that reason alone).
uint64_t sort_inline_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) +
                               (std::size_t)n * sizeof(MyStr*));
    const MyStr** strs = (const MyStr**)mymem_arena_push(
        a,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        strs[i] = mystr_new_exact(a, text.data(), text.size());
    }
    std::sort(strs, strs + n, [](const MyStr* x, const MyStr* y) {
        return mystr_cmp(x, y) < 0;
    });
    const uint64_t sum = mystr_len(strs[0]) + (uint64_t)n;
    return sum;
}

uint64_t sort_std(Bench& bench, long n) {

    std::vector<std::string>& strs = bench.strings;
    strs.clear();
    strs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        strs.push_back(bench.pieces[(std::size_t)i]);
    }
    std::sort(strs.begin(), strs.end());
    return (uint64_t)strs.front().size() + (uint64_t)n;
}

// mystr_sort_desc: largest first, against std::sort with std::greater (or
// reverse iterators before C++14).
uint64_t sort_desc_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) +
                               (std::size_t)n * sizeof(MyStr*));
    MyStr** strs = (MyStr**)mymem_arena_push(
        a,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        strs[i] = mystr_new_exact(a, text.data(), text.size());
    }
    mystr_sort_desc(strs, (std::size_t)n);
    return mystr_len(strs[0]) + (uint64_t)n;
}

uint64_t sort_desc_std(Bench& bench, long n) {

    std::vector<std::string>& strs = bench.strings;
    strs.clear();
    strs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        strs.push_back(bench.pieces[(std::size_t)i]);
    }
    std::sort(strs.begin(), strs.end(), std::greater<std::string>());
    return (uint64_t)strs.front().size() + (uint64_t)n;
}

// ASCII case fold, as the mystr compares do it (defined with the other std
// helpers, below).
inline unsigned char fold_ascii(unsigned char c);

// The same custom order on both sides: ASCII case folded, then by bytes (a
// caller's "by name, ignoring case"). mystr_sort_by calls it through a
// pointer per compare, as std::sort calls its lambda, so the two do the same
// work; the no-predicate rows keep the inlined mystr_sort fast path apart.
static int by_nocase(const MyStr* a, const MyStr* b) {

    return mystr_cmp_nocase(a, b);
}

uint64_t sort_by_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) +
                               (std::size_t)n * sizeof(MyStr*));
    MyStr** strs = (MyStr**)mymem_arena_push(
        a,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        strs[i] = mystr_new_exact(a, text.data(), text.size());
    }
    mystr_sort_by(strs, (std::size_t)n, by_nocase);
    return mystr_len(strs[0]) + (uint64_t)n;
}

uint64_t sort_by_std(Bench& bench, long n) {

    std::vector<std::string>& strs = bench.strings;
    strs.clear();
    strs.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        strs.push_back(bench.pieces[(std::size_t)i]);
    }
    std::sort(
        strs.begin(),
        strs.end(),
        [](const std::string& x, const std::string& y) {
            return std::lexicographical_compare(
                x.begin(), x.end(), y.begin(), y.end(), [](char p, char q) {
                    return (unsigned char)fold_ascii((unsigned char)p) <
                           (unsigned char)fold_ascii((unsigned char)q);
                });
        });
    return (uint64_t)strs.front().size() + (uint64_t)n;
}

// mystr_cmp_natural against a digit-run comparator written in C++ (defined
// with the other std helpers, below).
int std_cmp_natural(const std::string& a, const std::string& b);

uint64_t cmp_natural_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += (uint64_t)(mystr_cmp_natural(bench.strs_at[i - 1],
                                            bench.strs_at[i]) < 0);
    }
    return sum;
}

uint64_t cmp_natural_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        sum += (uint64_t)(std_cmp_natural(bench.pieces[(std::size_t)i - 1],
                                          bench.pieces[(std::size_t)i]) < 0);
    }
    return sum;
}

// The same array of copies sorted with qsort and mystr_cmp_qsort, the other
// way the library orders strings (two pointer loads and a call per compare).
uint64_t sort_qsort_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) +
                               (std::size_t)n * sizeof(MyStr*));
    MyStr** strs = (MyStr**)mymem_arena_push(
        a,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        strs[i] = mystr_new_exact(a, text.data(), text.size());
    }
    std::qsort(strs, (std::size_t)n, sizeof(MyStr*), mystr_cmp_qsort);
    return mystr_len(strs[0]) + (uint64_t)n;
}

// --- Push a C string: mystr_new vs std::string(const char*) ------------------

uint64_t from_cstr_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_new(a, bench.pieces[(std::size_t)i].c_str()));
    }
    return sum;
}

// As for `new`: both sides keep every string alive, so the row measures
// making a string from a C string rather than one side's freedom to recycle
// a single SSO buffer.
uint64_t from_cstr_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(bench.pieces[(std::size_t)i].c_str());
        sum += std_sum(kept.back());
    }
    return sum;
}

// --- Whole-file I/O: read a file into the arena vs into a std::string --------
//
// Both sides use the C stdio FILE API on the same file, so the comparison is
// arena-vs-owning-buffer, not one I/O API vs another. The file is written once
// (binary, mixed bytes) and each op reads or writes the whole thing.
// In the OS temp folder, never in the repo or the folder the bench runs from,
// and named by process id so benches running at the same time (each on its own
// core) do not read, overwrite and delete each other's files. Removed at exit.
const char* bench_file_name(const char* stem, char* buf, std::size_t size) {

#if defined(_MSC_VER)
    const unsigned long pid = (unsigned long)GetCurrentProcessId();
#else
    const unsigned long pid = (unsigned long)getpid();
#endif
    const char* dir = std::getenv("TMPDIR");
    if (dir == NULL) {
        dir = std::getenv("TEMP");
    }
    if (dir == NULL) {
        dir = std::getenv("TMP");
    }
    if (dir == NULL) {
        dir = "/tmp";
    }
    std::snprintf(buf, size, "%s/%s_%lu.bin", dir, stem, pid);
    return buf;
}

const char* big_file() {

    static char name[512];
    return bench_file_name("bench_big_in", name, sizeof name);
}

const char* out_file() {

    static char name[512];
    return bench_file_name("bench_big_out", name, sizeof name);
}

const long big_file_bytes = MYMEM_MIB; // 1 MiB: past any SSO, a real file

void make_big_file() {

    std::string bytes;
    bytes.resize((std::size_t)big_file_bytes);
    for (long i = 0; i < big_file_bytes; ++i) {
        bytes[(std::size_t)i] = (char)((i * 7 + 3) & 0xFF);
    }
    FILE* f = std::fopen(big_file(), "wb");
    if (f != NULL) {
        std::fwrite(bytes.data(), 1, bytes.size(), f);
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

uint64_t readfile_mystr(Bench& bench, long n) {

    // One arena, cleared between reads - the pattern an arena exists for.
    //
    // Making and destroying the arena per call looked fair ("std makes and
    // frees its string each time") but is not: a fresh mmap hands back pages
    // that have never been touched, so every byte written by fread takes a
    // page fault, measured 117 us for a 1 MiB read against 52 us into memory
    // that has been used before. malloc does not pay that, because for 1 MiB
    // it recycles a block that stays faulted in. Reusing the arena is
    // therefore the like-for-like comparison, and 52 us is what it measures.
    MyArena* a = bench.scratch((std::size_t)big_file_bytes + 64);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_clear(a);
        MyOffset at = mymem_offset_none();
        if (!mymem_arena_read_file(a, big_file(), &at)) {
            return 0;
        }
        sum += (uint64_t)mymem_arena_get_used(a) +
               ((const uchar*)mymem_arena_at(a, at))[0];
    }
    return sum;
}

uint64_t readfile_std(Bench& bench, long n) {

    uint64_t sum = 0;
    std::string& s = bench.str;
    for (long i = 0; i < n; ++i) {
        if (!read_whole_std(big_file(), &s)) {
            return 0;
        }
        sum += std_sum(s);
    }
    return sum;
}

uint64_t writefile_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch((std::size_t)big_file_bytes + 64);
    MyOffset at = mymem_offset_none();
    if (!mymem_arena_read_file(a, big_file(), &at)) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        if (!mymem_arena_write_file(a, out_file())) {
            return 0;
        }
        sum += (uint64_t)mymem_arena_get_used(a);
    }
    return sum;
}

uint64_t writefile_std(Bench& bench, long n) {

    std::string& s = bench.str;
    if (!read_whole_std(big_file(), &s)) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        FILE* f = std::fopen(out_file(), "wb");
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
// prebuilt input: bench.pieces / bench.strs ("k123:xxxx", the size of the
// section), and the extra inputs below, built once per size before timing.
// Needles are C strings on both sides, so both measure the strlen too.
//
// Rows that need std::string_view or std::from_chars (C++17) are left out
// of a C++11 build, as the std::format row is below C++20.

// Each set: the std strings, then the mystr strings made one after another
// into the set's own arena.
MyArena* strings_arena(const std::vector<std::string>& texts) {

    std::size_t bytes = 0;
    for (const std::string& s : texts) {
        bytes += s.size() + 20; // header, NUL, rounding to 4
    }
    MyArena* a = start_arena(bytes);
    for (const std::string& s : texts) {
        if (!mystr_ok(mystr_new_n(a, s.data(), s.size()))) {
            std::fprintf(stderr, "mystr_bench_test: %s\n", mymem_last_error());
            std::exit(2);
        }
    }
    return a;
}

// Every string of `set`, in order, as an array pushed into `made`: the
// pointers lie together, as std's strings do in their vector.
const MyStr** array_of(MyArena* made, const MyArena* set, long n) {

    const MyStr** at = (const MyStr**)mymem_arena_push(
        made,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    const MyStr* s = mystr_first(set);
    for (long i = 0; i < n; ++i, s = mystr_next(set, s)) {
        at[i] = s;
    }
    return at;
}

// The whole of every string of `at` as a view, pushed into `made`.
MyStrView* views_of(MyArena* made, const MyStr* const* at, long n) {

    MyStrView* v = (MyStrView*)mymem_arena_push(
        made,
        sizeof(MyStrView),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStrView)));
    for (long i = 0; i < n; ++i) {
        v[i] = mystr_view(at[i]);
    }
    return v;
}

// One 32-byte block per text: a view (data, len) at the start and a copy of
// the text's bytes at offset 16, which the view points at.
void make_blocks(std::vector<unsigned char>& blocks,
                 const std::vector<std::string>& texts, long n) {

    blocks.assign((std::size_t)n * 32, 0);
    for (long i = 0; i < n; ++i) {
        const std::string& text = texts[(std::size_t)i];
        unsigned char* block = &blocks[(std::size_t)i * 32];
        memcpy(block + 16, text.data(), text.size()); // at most 16 bytes
        const MyStrView view = {block + 16, (uint32_t)text.size()};
        memcpy(block, &view, sizeof view);
    }
}

void check_step(const char* what); // with the checks, below

Bench::Bench(long size, long n)
    : piece_size(size), strs(NULL), padded_strs(NULL), csv_strs(NULL),
      int_strs(NULL), uint_strs(NULL), double_strs(NULL), word_strs(NULL),
      line_strs(NULL), hex_strs(NULL), json_strs(NULL), b64_strs(NULL),
      url_strs(NULL), strs_at(NULL), padded_strs_at(NULL), csv_strs_at(NULL),
      int_strs_at(NULL), uint_strs_held(NULL), uint_strs_at(NULL),
      double_strs_at(NULL), word_strs_at(NULL), line_strs_at(NULL),
      hex_strs_at(NULL), json_strs_at(NULL), b64_strs_at(NULL),
      url_strs_at(NULL), made(NULL), padded_views(NULL), piece_views(NULL),
      int_views(NULL), uint_views(NULL), double_views(NULL), join_parts(NULL),
      scratch_arena(NULL) {

    const std::size_t count = (std::size_t)n;
    pieces.reserve(count);
    padded.reserve(count);
    csv.reserve(count);
    ints.reserve(count);
    uints.reserve(count);
    doubles.reserve(count);
    words.reserve(count);
    lines.reserve(count);
    // The pieces first, on their own: made in the loop below, each one sat
    // between a dozen other strings of the same index, so reading them in
    // order missed the cache on most pieces, and a row timed the memory, not
    // the call. Mac clang, 64 B builder rows: 15.9 ns mystr (0.70x) with the
    // pieces scattered, 3.1 ns (1.14x) with them together.
    check_step("ctor: pieces");
    for (long i = 0; i < n; ++i) {
        char out[16];
        std::string piece;
        piece_text(i, size, out, &piece);
        pieces.push_back(piece);
    }
    for (long i = 0; i < n; ++i) {
        char out[16];
        std::string piece;
        piece_text(i, size, out, &piece);
        padded.push_back("  " + piece + " \n");
        std::string c = piece;
        for (std::size_t k = 3; k < c.size(); k += 4) {
            c[k] = ',';
        }
        csv.push_back(c);
        std::replace(c.begin(), c.end(), ',', ' ');
        words.push_back(c);
        std::replace(c.begin(), c.end(), ' ', '\n');
        lines.push_back(c);
        hexes.push_back(std_to_hex(piece));
        jsons.push_back(std_escape_json(padded.back()));
        b64s.push_back(std_to_base64(piece));
        urls.push_back(std_url_encode(piece));
        const long long v = number_for(i);
        ints.push_back(std::to_string(v));
        uints.push_back(std::to_string((unsigned long long)(v < 0 ? -v : v)));
        char buf[64];
        std::snprintf(buf, sizeof buf, "%.3f", (double)v / 1000.0);
        doubles.push_back(buf);
    }
    check_step("ctor: strs");
    strs = strings_arena(pieces);
    check_step("ctor: hash walk");
    // Fill every hash cache, so the "cached" row is a hit.
    for (const MyStr* s = mystr_first(strs); s != NULL;
         s = mystr_next(strs, s)) {
        (void)mystr_hash(s);
    }
    check_step("ctor: other arenas");
    padded_strs = strings_arena(padded);
    csv_strs = strings_arena(csv);
    int_strs = strings_arena(ints);
    uint_strs = strings_arena(uints);
    double_strs = strings_arena(doubles);
    word_strs = strings_arena(words);
    line_strs = strings_arena(lines);
    hex_strs = strings_arena(hexes);
    json_strs = strings_arena(jsons);
    b64_strs = strings_arena(b64s);
    url_strs = strings_arena(urls);

    check_step("ctor: pointer arrays");
    // The 13 sets of MyStr* below, plus the Strs the class rows hold: one
    // pointer each, three sets using them (strs, int_strs, uint_strs), so 16
    // pointer-sized arrays, and the five arrays of views (views_of). The
    // 512 is the padding the counts and alignments round up by.
    made = start_arena(count * (5 * sizeof(MyStrView) + 16 * sizeof(MyStr*)) +
                       512);
    strs_at = array_of(made, strs, n);
    strs_held = (mystr::Str*)mymem_arena_push(
        made,
        sizeof(mystr::Str) * (size_t)n,
        mymem_count(1),
        mymem_align((uint32_t)alignof(mystr::Str)));
    for (long i = 0; i < n; ++i) {
        strs_held[i] = mystr::Str(strs_at[i]); // built once, before the
    } // clock: a user's Strs
    for (const std::string& piece : pieces) {
        pieces_at.push_back(&piece);
#ifdef HAVE_STRING_VIEW
        piece_svs.push_back(std::string_view(piece));
#endif
    }
    padded_strs_at = array_of(made, padded_strs, n);
    csv_strs_at = array_of(made, csv_strs, n);
    int_strs_at = array_of(made, int_strs, n);
    int_strs_held = (mystr::Str*)mymem_arena_push(
        made,
        sizeof(mystr::Str) * (size_t)n,
        mymem_count(1),
        mymem_align((uint32_t)alignof(mystr::Str)));
    for (long i = 0; i < n; ++i) {
        int_strs_held[i] = mystr::Str(int_strs_at[i]); // once, before the clock
    }
    uint_strs_at = array_of(made, uint_strs, n);
    uint_strs_held = (mystr::Str*)mymem_arena_push(
        made,
        sizeof(mystr::Str) * (size_t)n,
        mymem_count(1),
        mymem_align((uint32_t)alignof(mystr::Str)));
    for (long i = 0; i < n; ++i) {
        uint_strs_held[i] = mystr::Str(
            uint_strs_at[i]); // once, before the clock
    }
    double_strs_at = array_of(made, double_strs, n);
    word_strs_at = array_of(made, word_strs, n);
    line_strs_at = array_of(made, line_strs, n);
    hex_strs_at = array_of(made, hex_strs, n);
    json_strs_at = array_of(made, json_strs, n);
    b64_strs_at = array_of(made, b64_strs, n);
    url_strs_at = array_of(made, url_strs, n);
    padded_views = views_of(made, padded_strs_at, n);
    piece_views = views_of(made, strs_at, n);
    int_views = views_of(made, int_strs_at, n);
    uint_views = views_of(made, uint_strs_at, n);
    make_blocks(int_blocks, ints, n);
    make_blocks(uint_blocks, uints, n);
    double_views = views_of(made, double_strs_at, n);
    join_parts = (MyStr**)mymem_arena_push(made,
                                           sizeof(MyStr*),
                                           mymem_count(count),
                                           mymem_align(MYMEM_ALIGNOF(MyStr*)));
    check_step("ctor: join parts");
    for (long i = 0; i < n; ++i) {
        join_parts[i] = const_cast<MyStr*>(strs_at[i]);
    }
    check_step("ctor: done");
}

Bench::~Bench() {

    MyArena* arenas[] = {strs,
                         padded_strs,
                         csv_strs,
                         int_strs,
                         uint_strs,
                         double_strs,
                         word_strs,
                         line_strs,
                         hex_strs,
                         json_strs,
                         b64_strs,
                         url_strs,
                         made,
                         scratch_arena};
    for (MyArena* a : arenas) {
        if (a != NULL) {
            mymem_arena_destroy(a);
        }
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
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = bench.strs_at[i];                                 \
            sum += (mystr_expr);                                               \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const std::string& s = bench.pieces[(std::size_t)i];               \
            sum += (std_expr);                                                 \
        }                                                                      \
        return sum;                                                            \
    }

// Every search is timed twice: a hit and a miss, so a table can show both.
// Every piece is "k<n>:" then 'x's, so ":x", 'k' and ':' are in every one,
// near the start, and "xxy", 'q', 'z' and '#' are in none (a miss scans the
// whole string). rfind's hit, 'k', is the first byte, so its backward scan
// reads the whole string too.
SEARCH_ROW(find_hit, pos_sum(mystr_find(s, ":x").v), std_pos_sum(s.find(":x")))
SEARCH_ROW(find_miss, pos_sum(mystr_find(s, "xxy").v),
           std_pos_sum(s.find("xxy")))
SEARCH_ROW(find_from_hit, pos_sum(mystr_find_from(s, mystr_pos(2), ":x").v),
           std_pos_sum(s.find(":x", 2)))
SEARCH_ROW(find_from_miss, pos_sum(mystr_find_from(s, mystr_pos(2), "xxy").v),
           std_pos_sum(s.find("xxy", 2)))
SEARCH_ROW(rfind_hit, pos_sum(mystr_rfind(s, "k").v), std_pos_sum(s.rfind("k")))
SEARCH_ROW(rfind_miss, pos_sum(mystr_rfind(s, "q").v),
           std_pos_sum(s.rfind("q")))
SEARCH_ROW(find_char_hit, pos_sum(mystr_find_char(s, ':').v),
           std_pos_sum(s.find(':')))
SEARCH_ROW(find_char_miss, pos_sum(mystr_find_char(s, 'z').v),
           std_pos_sum(s.find('z')))
SEARCH_ROW(rfind_char_hit, pos_sum(mystr_rfind_char(s, ':').v),
           std_pos_sum(s.rfind(':')))
SEARCH_ROW(rfind_char_miss, pos_sum(mystr_rfind_char(s, 'z').v),
           std_pos_sum(s.rfind('z')))
SEARCH_ROW(find_any_hit, pos_sum(mystr_find_any(s, ":;").v),
           std_pos_sum(s.find_first_of(":;")))
SEARCH_ROW(find_any_miss, pos_sum(mystr_find_any(s, "#;").v), //-V1119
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
SEARCH_ROW(ends_with_hit, 1 + (uint64_t)mystr_ends_with_len(s, "xx", 2),
           1 + (uint64_t)s.ends_with("xx"))
SEARCH_ROW(ends_with_miss, 1 + (uint64_t)mystr_ends_with_len(s, "xy", 2),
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

// The same find loop as std_count, written over mystr's own search: what the
// library's count saves over a caller's loop, with the string type the only
// difference from the std row.
uint32_t hand_count(const MyStr* s, const char* needle) {

    const uint32_t len = (uint32_t)std::strlen(needle);
    uint32_t count = 0;
    for (MyPos at = mystr_find(s, needle); mystr_pos_found(at);
         at = mystr_find_from(s, mystr_pos(at.v + len), needle)) {
        ++count;
    }
    return count;
}

SEARCH_ROW(count_loop, 1 + (uint64_t)hand_count(s, "x"),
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
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 1; i < n; ++i) {                                         \
            const MyStr* a = bench.strs_at[i - 1];                             \
            const MyStr* b = bench.strs_at[i];                                 \
            const char* b_text = bench.pieces[(std::size_t)i].c_str();         \
            (void)b;                                                           \
            (void)b_text;                                                      \
            sum += 1 + (uint64_t)(mystr_expr);                                 \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 1; i < n; ++i) {                                         \
            const std::string& a = bench.pieces[(std::size_t)i - 1];           \
            const std::string& b = bench.pieces[(std::size_t)i];               \
            const char* b_text = b.c_str();                                    \
            (void)b_text;                                                      \
            sum += 1 + (uint64_t)(std_expr);                                   \
        }                                                                      \
        return sum;                                                            \
    }

// Length alone, a load on both sides. Leave this in every run.
//
// Both sides cycle over the first len_span strings, which stay in cache, so
// the row times the length read and not the memory around it. Over all n
// strings it timed the layouts instead: std's size sits in the 24-byte
// objects of its vector, mystr's in each string's header, next to its bytes,
// so at 64 bytes every mystr string is a new cache line (about 4 MB against
// 1.2 MB for 50,000 strings) whichever function reads it.
// 1024 was too many: 1024 strings of 64 bytes are 80 KB for mystr (each length
// sits beside its bytes) but 32 KB for std, so only std stayed in the 32 KB L1
// and the row timed that gap, not the length read. 256 is 20 KB against 8 KB.
const long len_span = 256; // a power of two: i & (len_span - 1)

uint64_t len_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        // The same Str path the [Str] row uses, then the C macro: with the
        // [Str] row at 0.97x, the difference left is exactly what a test here
        // adds to each side.
        sum += 1 +
               (uint64_t)mystr_len(bench.strs_held[i & (len_span - 1)].get());
    }
    return sum;
}

uint64_t len_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += 1 + (uint64_t)bench.pieces_at[(std::size_t)(i & (len_span - 1))]
                       ->size();
    }
    return sum;
}

// The C string is the next piece's text from each side's own storage
// (mystr_cstr(b), b.c_str()): each side then reads one region and meets
// its previous right operand again as the next left one. With the mystr
// side reading std's heap for it, it read two regions to std's one, and a
// CPU with a 2 MB L2 timed that (64 B, Intel Xeon 6973P: 0.58x).
PAIR_ROW(eq_cstr, mystr_eq_cstr(a, mystr_cstr(b)), a == b_text)
PAIR_ROW(eq_nocase, mystr_eq_nocase(a, b),
         a.size() == b.size() &&
             std::equal(a.begin(), a.end(), b.begin(), eq_folded))
PAIR_ROW(cmp_nocase, mystr_cmp_nocase(a, b) < 0,
         std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                      lt_folded))

// --- Making strings: substr, join, case --------------------------------------

uint64_t substr_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    const uint32_t len = (uint32_t)bench.piece_size / 2;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStr* s = bench.strs_at[i];
        sum += sum_of(mystr_substr(a, s, mystr_pos(2), len));
    }
    return sum;
}

uint64_t substr_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    const std::size_t len = (std::size_t)bench.piece_size / 2;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(bench.pieces[(std::size_t)i].substr(2, len));
        sum += std_sum(kept.back());
    }
    return sum;
}

// Eight pieces to a result, ", " between: each side sizes the result once
// (mystr_join measures, std reserves) and copies each piece once.
const long join_group = 8;

uint64_t join_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) * 2);
    MyStr* const* parts = bench.join_parts; // the array mystr_join takes
    uint64_t sum = 0;
    for (long i = 0; i + join_group <= n; i += join_group) {
        sum += sum_of(mystr_join(a, parts + i, (std::size_t)join_group, ", "));
    }
    return sum;
}

uint64_t join_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)(n / join_group + 1)); //-V1028
    const char* sep = ", ";
    uint64_t sum = 0;
    for (long i = 0; i + join_group <= n; i += join_group) {
        const std::size_t sep_len = std::strlen(sep);
        std::size_t total = sep_len * (std::size_t)(join_group - 1);
        for (long k = 0; k < join_group; ++k) {
            total += bench.pieces[(std::size_t)(i + k)].size(); //-V1028
        }
        std::string out;
        out.reserve(total);
        for (long k = 0; k < join_group; ++k) {
            if (k != 0) {
                out.append(sep, sep_len);
            }
            out += bench.pieces[(std::size_t)(i + k)]; //-V1028
        }
        kept.push_back(std::move(out));
        sum += std_sum(kept.back());
    }
    return sum;
}

#define CASE_ROW(name, mystr_fn, map)                                          \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        MyArena* a = bench.scratch(bench.bytes_for(n));                        \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = bench.strs_at[i];                                 \
            sum += sum_of(mystr_fn(a, s));                                     \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        std::vector<std::string>& kept = bench.strings;                        \
        kept.clear();                                                          \
        kept.reserve((std::size_t)n);                                          \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            std::string r = bench.pieces[(std::size_t)i];                      \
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

// mystr_to_lower and mystr_to_upper are byte-copying: when the compiler sees
// the result is never read it elides the whole call, so the result is summed,
// as the std side's std_sum does (the like-for-like comparison).
uint64_t to_lower_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_to_lower(a, bench.strs_at[i]));
    }
    return sum;
}

uint64_t to_upper_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_to_upper(a, bench.strs_at[i]));
    }
    return sum;
}

uint64_t to_upper_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        std::string r = bench.pieces[(std::size_t)i];
        std::transform(r.begin(), r.end(), r.begin(), UpperChar());
        kept.push_back(std::move(r));
        sum += std_sum(kept.back());
    }
    return sum;
}

uint64_t to_lower_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        std::string r = bench.pieces[(std::size_t)i];
        std::transform(r.begin(), r.end(), r.begin(), LowerChar());
        kept.push_back(std::move(r));
        sum += std_sum(kept.back());
    }
    return sum;
}

// --- Reading numbers ---------------------------------------------------------
//
// std::stoll and friends are what most code calls; std::from_chars (C++17)
// is the fast one, with no locale, no exceptions and no allocation, and the
// fair match for the view forms, which read bytes with no terminator.

// The mystr side reads string `s`, walking `set`; the std side string i.
#define PARSE_ROW(name, T, set, mystr_call, std_call)                          \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = bench.set##_at[i];                                \
            T v = 0;                                                           \
            const uint32_t ok = (uint32_t)(mystr_call);                        \
            sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);                      \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    PARSE_STD(name, T, std_call)

// The mystr side reads view i of an array made before the clock, as the std
// side reads string i.
#define PARSE_VIEW_ROW(name, T, mystr_call, std_call)                          \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            T v = 0;                                                           \
            const uint32_t ok = (uint32_t)(mystr_call);                        \
            sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);                      \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    PARSE_STD(name, T, std_call)

#define PARSE_STD(name, T, std_call)                                           \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            T v = 0;                                                           \
            const int ok = (std_call);                                         \
            sum += 1 + (uint64_t)ok + (uint64_t)(v != 0);                      \
        }                                                                      \
        return sum;                                                            \
    }

PARSE_ROW(to_i64_stoll, int64_t, int_strs, mystr_to_i64(s, &v),
          (v = std::stoll(bench.ints[(std::size_t)i]), 1))
PARSE_ROW(to_u64_stoull, uint64_t, uint_strs, mystr_to_u64(s, &v),
          (v = std::stoull(bench.uints[(std::size_t)i]), 1))
PARSE_ROW(to_double_stod, double, double_strs, mystr_to_double(s, &v), //-V550
          (v = std::stod(bench.doubles[(std::size_t)i]), 1))

#ifdef HAVE_STRING_VIEW
// from_chars with the whole-string rule mystr applies: it must use every byte.
template <typename T> int std_parse(const std::string& s, T* v) {

    const char* end = s.data() + s.size();
    const std::from_chars_result r = std::from_chars(s.data(), end, *v);
    return r.ec == std::errc() && r.ptr == end;
}

PARSE_ROW(to_i64_from_chars, int64_t, int_strs, mystr_to_i64(s, &v),
          std_parse(bench.ints[(std::size_t)i], &v))
PARSE_ROW(to_u64_from_chars, uint64_t, uint_strs, mystr_to_u64(s, &v),
          std_parse(bench.uints[(std::size_t)i], &v))
PARSE_VIEW_ROW(view_to_i64, int64_t,
               mystr_view_to_i64(reinterpret_cast<const MyStrView*>(
                                     &bench.int_blocks[(std::size_t)i * 32]),
                                 &v),
               std_parse(bench.ints[(std::size_t)i], &v))
PARSE_VIEW_ROW(view_to_u64, uint64_t,
               mystr_view_to_u64(reinterpret_cast<const MyStrView*>(
                                     &bench.uint_blocks[(std::size_t)i * 32]),
                                 &v),
               std_parse(bench.uints[(std::size_t)i], &v))
#ifdef HAVE_FROM_CHARS_DOUBLE
PARSE_ROW(to_double_from_chars, double, double_strs, //-V550
          mystr_to_double(s, &v),                    //-V550
          std_parse(bench.doubles[(std::size_t)i], &v))
PARSE_VIEW_ROW(view_to_double, double, //-V550
               mystr_view_to_double(&bench.double_views[(std::size_t)i], &v),
               std_parse(bench.doubles[(std::size_t)i], &v))
#endif

// --- Views: sub, trim, split, against std::string_view -----------------------
//
// A MySlice and a string_view are both a pointer and a length into bytes
// someone else owns. Both sides keep every view: mystr's in its arena (16
// bytes each), std's in a vector (rule 1).

inline uint64_t view_sum(MyStrView v) { return 1 + (uint64_t)v.len; }

inline uint64_t view_sum(std::string_view v) { return 1 + (uint64_t)v.size(); }

#define VIEW_ROW(name, mystrs, strs, mystr_expr, std_expr)                     \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = bench.mystrs##_at[i];                             \
            sum += view_sum(mystr_expr);                                       \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        std::vector<std::string_view>& kept = bench.views;                     \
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

// As VIEW_ROW, for a std row that takes the std::string itself.
#define STRING_VIEW_ROW(name, mystrs, strs, mystr_expr, std_expr)              \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = bench.mystrs##_at[i];                             \
            sum += view_sum(mystr_expr);                                       \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        std::vector<std::string_view>& kept = bench.views;                     \
        kept.clear();                                                          \
        kept.reserve((std::size_t)n);                                          \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const std::string& s = strs[(std::size_t)i];                       \
            kept.push_back(std_expr);                                          \
            sum += view_sum(kept.back());                                      \
        }                                                                      \
        return sum;                                                            \
    }

const char space_set[] = " \t\n\v\f\r";

std::string_view std_trim(std::string_view v, bool left, bool right) {

    if (left) {
        const std::size_t b = v.find_first_not_of(space_set);
        v.remove_prefix(b == std::string_view::npos ? v.size() : b);
    }
    if (right) {
        const std::size_t e = v.find_last_not_of(space_set);
        v.remove_suffix(e == std::string_view::npos ? v.size()
                                                    : v.size() - e - 1);
    }
    return v;
}

// The trim rows. std_trim above builds its std::string_view from the piece's
// C string, through strlen; these read the std::string the row already holds,
// which is what a typical C++23 program trims.
std::string_view std_trim(const std::string& s) {

    return std_trim(std::string_view(s), true, true);
}

std::string_view std_trim_left(const std::string& s) {

    return std_trim(std::string_view(s), true, false);
}

std::string_view std_trim_right(const std::string& s) {

    return std_trim(std::string_view(s), false, true);
}

VIEW_ROW(sub, strs, bench.pieces,
         mystr_sub(s, mystr_pos(2), (uint32_t)bench.piece_size / 2),
         s.substr(2, (std::size_t)bench.piece_size / 2))
STRING_VIEW_ROW(trim, padded_strs, bench.padded, mystr_trim(s), std_trim(s))

// std_trim's find_first_not_of / find_last_not_of, as mystr's own search calls.
MyStrView hand_trim(const MyStr* s) {

    const MyPos b = mystr_find_not_any(s, space_set);
    if (!mystr_pos_found(b)) {
        return mystr_sub(s, mystr_pos(0), 0);
    }
    const MyPos e = mystr_rfind_not_any(s, space_set);
    return mystr_sub(s, b, e.v - b.v + 1);
}

STRING_VIEW_ROW(trim_loop, padded_strs, bench.padded, hand_trim(s), std_trim(s))
STRING_VIEW_ROW(trim_left, padded_strs, bench.padded, mystr_trim_left(s),
                std_trim_left(s))
STRING_VIEW_ROW(trim_right, padded_strs, bench.padded, mystr_trim_right(s),
                std_trim_right(s))

// view_trim starts from a view: the whole padded string as one, made before
// the clock (in Bench) on both sides.
uint64_t view_trim_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += view_sum(mystr_view_trim(&bench.padded_views[(std::size_t)i]));
    }
    return sum;
}

uint64_t view_trim_std(Bench& bench, long n) {

    std::vector<std::string_view>& kept = bench.views;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.push_back(std_trim(
            std::string_view(bench.padded[(std::size_t)i]), true, true));
        sum += view_sum(kept.back());
    }
    return sum;
}

// A view back to a string, and to the interned string, against the
// std::string made from a string_view (kept, and put in a hash set).
uint64_t from_view_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_from_view(a, &bench.int_views[(std::size_t)i]));
    }
    return sum;
}

uint64_t from_view_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        kept.emplace_back(std::string_view(bench.ints[(std::size_t)i]));
        sum += std_sum(kept.back());
    }
    return sum;
}

uint64_t intern_view_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n) * 2);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += sum_of(mystr_intern_view(a, &bench.int_views[(std::size_t)i]).s);
    }
    return sum;
}

uint64_t intern_view_std(Bench& bench, long n) {

    std::unordered_set<std::string>& seen = bench.set;
    seen.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += std_sum(
            *seen.emplace(std::string_view(bench.ints[(std::size_t)i])).first);
    }
    return sum;
}

// Split each CSV piece at "," into views, all kept.
uint64_t split_mystr(Bench& bench, long n) {

    // Each piece is a 16-byte view; a CSV piece has a
    // ',' every 4 bytes.
    MyArena* a = bench.scratch(
        (std::size_t)n * (((std::size_t)bench.piece_size / 4 + 2) * 24 + 64));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStr* s = bench.csv_strs_at[i];
        uint32_t count = 0;
        MyStrView* parts = mystr_split(a, s, ",", &count);
        if (parts == NULL) {
            return 0; // out of room: the harness reports the row
        }
        sum += 1 + (uint64_t)count + 1;
    }
    return sum;
}

uint64_t split_std(Bench& bench, long n) {

    std::vector<std::string_view>& kept = bench.views;
    kept.clear();
    const char* sep = ",";
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = bench.csv[(std::size_t)i];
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
uint64_t split_next_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const MyStr* s = bench.csv_strs_at[i];
        MySplit pos = mystr_split_begin();
        MyPos start = mystr_pos_none();
        uint32_t len = 0;
        while (mystr_split_next(s, ",", &pos, &start, &len)) {
            sum += 1 + (uint64_t)len;
        }
    }
    return sum;
}

uint64_t split_next_std(Bench& bench, long n) {

    const char* sep = ",";
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = bench.csv[(std::size_t)i];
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
// --- Replace, cut, fields, lines, any-sets, nocase, split into strings ------

// A row that makes one string per piece: mystr's in the reuse arena, std's
// kept in a vector (as CASE_ROW).
#define MAKE_ROW(name, mystrs, strs, mystr_expr, std_expr)                     \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        MyArena* a = bench.scratch(bench.bytes_for(n) * 2);                    \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const MyStr* s = bench.mystrs##_at[i];                             \
            sum += sum_of(mystr_expr);                                         \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        std::vector<std::string>& kept = bench.strings;                        \
        kept.clear();                                                          \
        kept.reserve((std::size_t)n);                                          \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const std::string& s = strs[(std::size_t)i];                       \
            kept.push_back(std_expr);                                          \
            sum += std_sum(kept.back());                                       \
        }                                                                      \
        return sum;                                                            \
    }

// The usual replace-all: find, append the run before, append the new text.
std::string std_replace_all(const std::string& s, std::string_view from,
                            std::string_view to) {

    std::string out;
    out.reserve(s.size());
    std::size_t pos = 0;
    for (;;) {
        const std::size_t at = s.find(from.data(), pos, from.size());
        if (at == std::string::npos) {
            break;
        }
        out.append(s, pos, at - pos);
        out.append(to);
        pos = at + from.size();
    }
    out.append(s, pos, std::string::npos);
    return out;
}

std::string std_replace_first(const std::string& s, std::string_view from,
                              std::string_view to) {

    std::string out = s;
    const std::size_t at = out.find(from.data(), 0, from.size());
    if (at != std::string::npos) {
        out.replace(at, from.size(), to);
    }
    return out;
}

std::string std_replace_char(const std::string& s, char from, char to) {

    std::string out = s;
    std::replace(out.begin(), out.end(), from, to);
    return out;
}

// Shrinking: "xx" is most of every piece. Growing: one "k" at the start.
MAKE_ROW(replace_all_shrink, strs, bench.pieces,
         mystr_replace_all(a, s, mystr_this("xx"), mystr_with("y")),
         std_replace_all(s, "xx", "y"))
MAKE_ROW(replace_all_grow, strs, bench.pieces,
         mystr_replace_all(a, s, mystr_this("k"), mystr_with("key")),
         std_replace_all(s, "k", "key"))
MAKE_ROW(replace_first, strs, bench.pieces,
         mystr_replace_first(a, s, mystr_this(":"), mystr_with("=")),
         std_replace_first(s, ":", "="))
MAKE_ROW(replace_char, strs, bench.pieces,
         mystr_replace_char(a, s, mystr_this_char('x'), mystr_with_char('y')),
         std_replace_char(s, 'x', 'y'))

// Cut at a separator: both halves as views, nothing kept.
inline uint64_t cut_sum(uint32_t found, MyStrView b, MyStrView a) {

    return 1 + (uint64_t)found + b.len + 2 * (uint64_t)a.len;
}

inline uint64_t std_cut_sum(std::string_view s, std::size_t at, std::size_t n) {

    if (at == std::string_view::npos) {
        return 1 + (uint64_t)s.size();
    }
    const std::string_view b = s.substr(0, at);
    const std::string_view a = s.substr(at + n);
    return 2 + (uint64_t)b.size() + 2 * (uint64_t)a.size();
}

#define CUT_ROW(name, fn, sep, std_find)                                       \
    uint64_t name##_mystr(Bench& bench, long n) {                              \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            MyCut c;                                                           \
            const uint32_t f = fn(bench.strs_at[i], sep, &c);                  \
            sum += cut_sum(f, c.before, c.after);                              \
        }                                                                      \
        return sum;                                                            \
    }                                                                          \
    uint64_t name##_std(Bench& bench, long n) {                                \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const std::string_view s = bench.pieces[(std::size_t)i];           \
            sum += std_cut_sum(s, s.std_find(sep), std::strlen(sep));          \
        }                                                                      \
        return sum;                                                            \
    }

CUT_ROW(cut_hit, mystr_cut, ":", find)
CUT_ROW(cut_miss, mystr_cut, "#", find)
CUT_ROW(rcut_hit, mystr_rcut, ":", rfind)
CUT_ROW(rcut_miss, mystr_rcut, "#", rfind)

// The words of each piece (a ' ' every 4th byte), all kept as views.
inline bool std_is_space(char c) {

    return c == ' ' || (c >= '\t' && c <= '\r');
}

uint64_t fields_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(
        (std::size_t)n * (((std::size_t)bench.piece_size / 2 + 2) * 16 + 64));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t count = 0;
        MyStrView* w = mystr_fields(a, bench.word_strs_at[i], &count);
        if (w == NULL) {
            return 0;
        }
        sum += 1 + (uint64_t)count;
    }
    return sum;
}

uint64_t fields_std(Bench& bench, long n) {

    std::vector<std::string_view>& kept = bench.views;
    kept.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = bench.words[(std::size_t)i];
        std::size_t count = 0;
        std::size_t k = 0;
        while (k < s.size()) {
            while (k < s.size() && std_is_space(s[k])) {
                ++k;
            }
            if (k == s.size()) {
                break;
            }
            const std::size_t start = k;
            while (k < s.size() && !std_is_space(s[k])) {
                ++k;
            }
            kept.push_back(s.substr(start, k - start));
            ++count;
        }
        sum += 1 + (uint64_t)count;
    }
    return sum;
}

// The lines of each piece (a '\n' every 4th byte), all kept as views.
uint64_t lines_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(
        (std::size_t)n * (((std::size_t)bench.piece_size / 4 + 2) * 24 + 64));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t count = 0;
        MyStrView* l = mystr_lines(a, bench.line_strs_at[i], &count);
        if (l == NULL) {
            return 0;
        }
        sum += 1 + (uint64_t)count;
    }
    return sum;
}

uint64_t lines_std(Bench& bench, long n) {

    std::vector<std::string_view>& kept = bench.views;
    kept.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = bench.lines[(std::size_t)i];
        std::size_t count = 0;
        std::size_t pos = 0;
        while (pos < s.size()) {
            std::size_t at = s.find('\n', pos);
            if (at == std::string_view::npos) {
                at = s.size();
            }
            std::string_view line = s.substr(pos, at - pos);
            if (!line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
            }
            kept.push_back(line);
            ++count;
            pos = at + 1;
        }
        sum += 1 + (uint64_t)count;
    }
    return sum;
}

std::string_view std_trim_prefix(std::string_view s, std::string_view p) {

    if (s.size() >= p.size() && s.compare(0, p.size(), p) == 0) {
        s.remove_prefix(p.size());
    }
    return s;
}

std::string_view std_trim_suffix(std::string_view s, std::string_view p) {

    if (s.size() >= p.size() &&
        s.compare(s.size() - p.size(), p.size(), p) == 0) {
        s.remove_suffix(p.size());
    }
    return s;
}

std::string_view std_trim_set(std::string_view v, const char* set) {

    const std::size_t b = v.find_first_not_of(set);
    if (b == std::string_view::npos) {
        return v.substr(v.size());
    }
    const std::size_t e = v.find_last_not_of(set);
    return v.substr(b, e + 1 - b);
}

VIEW_ROW(trim_prefix_hit, strs, bench.pieces, mystr_trim_prefix(s, "k"),
         std_trim_prefix(s, "k"))
VIEW_ROW(trim_prefix_miss, strs, bench.pieces, mystr_trim_prefix(s, "q"),
         std_trim_prefix(s, "q"))
VIEW_ROW(trim_suffix_hit, strs, bench.pieces, mystr_trim_suffix(s, "x"),
         std_trim_suffix(s, "x"))
VIEW_ROW(trim_suffix_miss, strs, bench.pieces, mystr_trim_suffix(s, "y"),
         std_trim_suffix(s, "y"))
VIEW_ROW(trim_chars, padded_strs, bench.padded, mystr_trim_chars(s, " \n"),
         std_trim_set(s, " \n"))

// Any-set searches: "k" or "x" stop at the first byte or two; the long set
// holds every byte a piece has, so a miss reads it all.
SEARCH_ROW(find_not_any_hit, pos_sum(mystr_find_not_any(s, "k").v),
           std_pos_sum(s.find_first_not_of("k")))
SEARCH_ROW(find_not_any_miss, pos_sum(mystr_find_not_any(s, "k:x0123456789").v),
           std_pos_sum(s.find_first_not_of("k:x0123456789")))
SEARCH_ROW(rfind_any_hit, pos_sum(mystr_rfind_any(s, ":;").v),
           std_pos_sum(s.find_last_of(":;")))
SEARCH_ROW(rfind_any_miss, pos_sum(mystr_rfind_any(s, "#;").v), //-V1119
           std_pos_sum(s.find_last_of("#;")))
SEARCH_ROW(rfind_not_any_hit, pos_sum(mystr_rfind_not_any(s, "x").v),
           std_pos_sum(s.find_last_not_of("x")))
SEARCH_ROW(rfind_not_any_miss,
           pos_sum(mystr_rfind_not_any(s, "k:x0123456789").v),
           std_pos_sum(s.find_last_not_of("k:x0123456789")))

// Without case: std::search, std::equal with the same ASCII fold.
std::size_t std_find_nocase(const std::string& s, const char* needle) {

    const char* const e = needle + std::strlen(needle);
    const auto at = std::search(s.begin(), s.end(), needle, e, eq_folded);
    return at == s.end() && needle != e ? std::string::npos
                                        : (std::size_t)(at - s.begin());
}

bool std_starts_with_nocase(const std::string& s, const char* p) {

    const std::size_t n = std::strlen(p);
    return s.size() >= n && std::equal(p, p + n, s.begin(), eq_folded);
}

bool std_ends_with_nocase(const std::string& s, const char* p) {

    const std::size_t n = std::strlen(p);
    return s.size() >= n &&
           std::equal(p, p + n, s.end() - (std::ptrdiff_t)n, eq_folded);
}

SEARCH_ROW(find_nocase_hit, pos_sum(mystr_find_nocase(s, ":X").v),
           std_pos_sum(std_find_nocase(s, ":X")))
SEARCH_ROW(find_nocase_miss, pos_sum(mystr_find_nocase(s, "XXY").v),
           std_pos_sum(std_find_nocase(s, "XXY")))
SEARCH_ROW(starts_with_nocase_hit,
           1 + (uint64_t)mystr_starts_with_nocase(s, "K"),
           1 + (uint64_t)std_starts_with_nocase(s, "K"))
SEARCH_ROW(starts_with_nocase_miss,
           1 + (uint64_t)mystr_starts_with_nocase(s, "Q"),
           1 + (uint64_t)std_starts_with_nocase(s, "Q"))
SEARCH_ROW(ends_with_nocase_hit, 1 + (uint64_t)mystr_ends_with_nocase(s, "XX"),
           1 + (uint64_t)std_ends_with_nocase(s, "XX"))
SEARCH_ROW(ends_with_nocase_miss, 1 + (uint64_t)mystr_ends_with_nocase(s, "XY"),
           1 + (uint64_t)std_ends_with_nocase(s, "XY"))

// Split each CSV piece into owning strings: mystr's in the arena (plain, or
// interned so equal pieces are one string), std's as std::string in a
// vector (or in an unordered_set, for the interned row).
uint64_t split_strs_bytes(const Bench& bench, long n) {

    return (uint64_t)n * (((uint64_t)bench.piece_size / 4 + 2) * 48 + 64);
}

uint64_t split_strs_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch((std::size_t)split_strs_bytes(bench, n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t count = 0;
        MyStr** parts = mystr_split_strs(
            a, bench.csv_strs_at[i], ",", &count, 0);
        if (parts == NULL) {
            return 0;
        }
        for (uint32_t k = 0; k < count; ++k) {
            sum += sum_of(parts[k]);
        }
    }
    return sum;
}

uint64_t split_strs_std(Bench& bench, long n) {

    std::vector<std::string>& kept = bench.strings;
    kept.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& s = bench.csv[(std::size_t)i];
        std::size_t pos = 0;
        for (;;) {
            const std::size_t at = s.find(',', pos);
            const std::size_t end = at == std::string::npos ? s.size() : at;
            kept.emplace_back(s, pos, end - pos);
            sum += std_sum(kept.back());
            if (at == std::string::npos) {
                break;
            }
            pos = at + 1;
        }
    }
    return sum;
}

uint64_t split_strs_intern_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch((std::size_t)split_strs_bytes(bench, n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        uint32_t count = 0;
        MyStr** parts = mystr_split_strs(
            a, bench.csv_strs_at[i], ",", &count, MYSTR_SPLIT_INTERN);
        if (parts == NULL) {
            return 0;
        }
        for (uint32_t k = 0; k < count; ++k) {
            sum += sum_of(parts[k]);
        }
    }
    return sum;
}

uint64_t split_strs_intern_std(Bench& bench, long n) {

    std::unordered_set<std::string>& seen = bench.set;
    seen.clear();
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string_view s = bench.csv[(std::size_t)i];
        std::size_t pos = 0;
        for (;;) {
            const std::size_t at = s.find(',', pos);
            const std::size_t end = at == std::string_view::npos ? s.size()
                                                                 : at;
            sum += std_sum(*seen.emplace(s.substr(pos, end - pos)).first);
            if (at == std::string_view::npos) {
                break;
            }
            pos = at + 1;
        }
    }
    return sum;
}
// --- A real text: Shakespeare, loaded and split by space -----------------
//
// The pieces are kept (each a string of its own), as split_strs keeps them:
// mystr_split_strs on one side, a vector of std::string on the other. The
// interned rows keep one string per distinct word: MYSTR_SPLIT_INTERN against
// an unordered_set. Only the first piece size prints them (the file is the
// same whatever the pieces are). A missing file skips them.

const char* shakespeare_path() {

#ifdef MYSTR_TESTDATA_DIR
    return MYSTR_TESTDATA_DIR "/shakespeare.txt";
#else
    return "mystr/testdata/shakespeare.txt";
#endif
}

// The file once, for the split-only rows and the checks; empty if absent.
const std::string& shakespeare_text() {

    static const std::string text = [] {
        std::string t;
        if (!read_whole_std(shakespeare_path(), &t)) {
            t.clear();
        }
        return t;
    }();
    return text;
}

bool shakespeare_ok() { return !shakespeare_text().empty(); }

// Arena bytes for every word of the text as a string of its own, at the
// worst: a piece costs its 12-byte header and 4 for the NUL and rounding,
// and 8 for its pointer; a word is at least one byte and one space.
std::size_t shakespeare_arena_bytes() {

    return shakespeare_text().size() * 14 + MYMEM_MIB;
}

// The text as a MyStr in `a`, read the way a caller loads a file: one read of
// the file into the arena, then the string made from those bytes.
const MyStr* shakespeare_load(MyArena* a) {

    MyOffset at = mymem_offset_none();
    if (!mymem_arena_read_file(a, shakespeare_path(), &at)) {
        return NULL;
    }
    return mystr_new_exact(
        a, (const char*)mymem_arena_at(a, at), shakespeare_text().size());
}

uint64_t shake_pieces_mystr(MyArena* a, const MyStr* text, uint32_t flags) {

    uint32_t count = 0;
    MyStr** parts = mystr_split_strs(a, text, " ", &count, flags);
    if (parts == NULL) {
        return 0;
    }
    uint64_t sum = count;
    for (uint32_t k = 0; k < count; ++k) {
        sum += sum_of(parts[k]);
    }
    return sum;
}

uint64_t shake_pieces_std(const std::string& s,
                          std::vector<std::string>& kept) {

    kept.clear();
    std::size_t pos = 0;
    for (;;) {
        const std::size_t at = s.find(' ', pos);
        const std::size_t end = at == std::string::npos ? s.size() : at;
        kept.emplace_back(s, pos, end - pos);
        if (at == std::string::npos) {
            break;
        }
        pos = at + 1;
    }
    uint64_t sum = kept.size();
    for (const std::string& p : kept) {
        sum += std_sum(p);
    }
    return sum;
}

uint64_t shake_interned_std(const std::string& s,
                            std::unordered_set<std::string>& seen) {

    seen.clear();
    std::size_t pos = 0;
    uint64_t sum = 0;
    uint64_t pieces = 0;
    for (;;) {
        const std::size_t at = s.find(' ', pos);
        const std::size_t end = at == std::string::npos ? s.size() : at;
        sum += std_sum(*seen.emplace(s, pos, end - pos).first);
        ++pieces;
        if (at == std::string::npos) {
            break;
        }
        pos = at + 1;
    }
    return sum + pieces; // as the other eight: pieces + their sums
}

uint64_t shake_load_split_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(shakespeare_arena_bytes());
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_clear(a);
        const MyStr* text = shakespeare_load(a);
        if (text == NULL) {
            return 0;
        }
        sum += shake_pieces_mystr(a, text, 0);
    }
    return sum;
}

uint64_t shake_load_split_cpp(Bench& bench, long n) {

    MyArena* a = bench.scratch(shakespeare_arena_bytes());
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_clear(a);
        const mystr::Str text = shakespeare_load(a);
        if (!text.ok()) {
            return 0;
        }
        sum += shake_pieces_mystr(a, text, 0);
    }
    return sum;
}

uint64_t shake_load_split_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        if (!read_whole_std(shakespeare_path(), &bench.str)) {
            return 0;
        }
        sum += shake_pieces_std(bench.str, bench.strings);
    }
    return sum;
}

uint64_t shake_load_interned_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(shakespeare_arena_bytes());
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_clear(a);
        const MyStr* text = shakespeare_load(a);
        if (text == NULL) {
            return 0;
        }
        sum += shake_pieces_mystr(a, text, MYSTR_SPLIT_INTERN);
    }
    return sum;
}

uint64_t shake_load_interned_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        if (!read_whole_std(shakespeare_path(), &bench.str)) {
            return 0;
        }
        sum += shake_interned_std(bench.str, bench.set);
    }
    return sum;
}

// Split only: the text is already in memory on both sides.
uint64_t shake_split_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(shakespeare_arena_bytes() * 2);
    const MyStr* text = shakespeare_load(a);
    if (text == NULL) {
        return 0;
    }
    const uint32_t mark = mymem_arena_get_used(a);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_pop_to(a, mymem_mark(mark));
        sum += shake_pieces_mystr(a, text, 0);
    }
    return sum;
}

uint64_t shake_split_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += shake_pieces_std(shakespeare_text(), bench.strings);
    }
    return sum;
}

uint64_t shake_split_interned_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(shakespeare_arena_bytes() * 2);
    const MyStr* text = shakespeare_load(a);
    if (text == NULL) {
        return 0;
    }
    const uint32_t mark = mymem_arena_get_used(a);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_pop_to(a, mymem_mark(mark));
        sum += shake_pieces_mystr(a, text, MYSTR_SPLIT_INTERN);
    }
    return sum;
}

uint64_t shake_split_interned_std(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += shake_interned_std(shakespeare_text(), bench.set);
    }
    return sum;
}

// Split into views, no string made: mystr_split's array of MyStrView against a
// std::string_view find loop. The checksum is the same as the string rows': the
// pieces counted, plus each one's length and first byte (0 when empty).
uint64_t shake_split_views_mystr(Bench& bench, long n) {

    MyArena* a = bench.scratch(shakespeare_arena_bytes() * 2);
    const MyStr* text = shakespeare_load(a);
    if (text == NULL) {
        return 0;
    }
    const uint32_t mark = mymem_arena_get_used(a);
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        mymem_arena_pop_to(a, mymem_mark(mark));
        uint32_t count = 0;
        const MyStrView* parts = mystr_split(a, text, " ", &count);
        if (parts == NULL) {
            return 0;
        }
        sum += count;
        for (uint32_t k = 0; k < count; ++k) {
            sum += parts[k].len +
                   (parts[k].len != 0 ? ((const uchar*)parts[k].data)[0] : 0);
        }
    }
    return sum;
}

uint64_t shake_split_views_std(Bench&, long n) {

    const std::string& text = shakespeare_text();
    std::vector<std::string_view> views;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        views.clear();
        const std::string_view all(text);
        std::size_t pos = 0;
        for (;;) {
            const std::size_t at = all.find(' ', pos);
            const std::size_t end = at == std::string_view::npos ? all.size()
                                                                 : at;
            views.push_back(all.substr(pos, end - pos));
            if (at == std::string_view::npos) {
                break;
            }
            pos = at + 1;
        }
        sum += views.size();
        for (const std::string_view& v : views) {
            sum += v.size() + (v.empty() ? 0 : (uchar)v[0]);
        }
    }
    return sum;
}

// Every shakespeare row, on one call, must return the same number: the pieces
// counted plus their content sums. So the C, C++ and std sides, plain and
// interned, load+split and split only, all produced the same pieces.
int shake_results_differ(Bench& bench) {

    typedef uint64_t (*Fn)(Bench&, long);
    static const Fn fns[] = {shake_load_split_mystr,
                             shake_load_split_cpp,
                             shake_load_split_std,
                             shake_load_interned_mystr,
                             shake_load_interned_std,
                             shake_split_mystr,
                             shake_split_std,
                             shake_split_interned_mystr,
                             shake_split_interned_std,
                             shake_split_views_mystr,
                             shake_split_views_std};
    const uint64_t want = shake_load_split_std(bench, 1);
    int bad = want == 0;
    for (std::size_t k = 0; k < sizeof fns / sizeof fns[0]; ++k) {
        const uint64_t got = fns[k](bench, 1);
        if (got != want) {
            std::fprintf(stderr,
                         "  shakespeare row %zu: %llu, the std split gives "
                         "%llu\n",
                         k,
                         (unsigned long long)got,
                         (unsigned long long)want);
            ++bad;
        }
    }
    return bad;
}

#endif // HAVE_STRING_VIEW

// The map rows need no std::string_view: a C++11 build has them too.

// --- String map: insert, find, remove and iterate vs unordered_map ---------

// Setup is per call: build both maps from the same pieces, then time only
// the operation over the occupied keys. Both sides use the same text and the
// same n entries (n is the row's call count, 50,000 by default).

uint64_t map_bytes_for(const Bench& bench, long n) {

    // The first table alone (16 slots) is 272 bytes plus the key array and
    // the key copies, so small call counts need a floor as well as the
    // linear term.
    const uint64_t linear = (uint64_t)n * 128 +
                            (uint64_t)bench.piece_size * (uint64_t)n * 2;
    return linear < 4096 ? 4096 : linear;
}

// A map key at index `i`: distinct from every other index and exactly
// `piece_size` bytes, so the map has n entries, not 1000 (the harness's
// pieces repeat every piece_max). The text is cached once for all map rows
// (and the std side's unordered_map); the MyStr copies are made in the map's
// own arena, because a map slot names its key by an offset into that arena.
struct MapKeys {
    std::vector<std::string> std_texts;
    std::vector<std::string> std_missing; // each text, its last byte changed
    const Bench* owner;
    long n;
    long piece_size;
};

static const std::string* map_std_key(const MapKeys& q, long i) {

    return &q.std_texts[(std::size_t)i];
}

std::string map_missing(const std::string& s);

static bool map_keys_once(Bench& bench, MapKeys* q, long n) {

    // `Bench bench` is a new object per piece size at the same stack
    // address, so the owner pointer alone cannot tell an old cache from a
    // current one: compare what the keys depend on as well.
    if (q->owner == &bench && q->n == n && q->piece_size == bench.piece_size) {
        return true;
    }
    q->owner = &bench;
    q->n = n;
    q->piece_size = bench.piece_size;
    q->std_texts.clear();
    q->std_texts.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        char out[24];
        std::snprintf(out, sizeof out, "m%ld:", i);
        std::string s = out;
        const std::size_t total = bench.piece_size > 0
                                      ? (std::size_t)bench.piece_size
                                      : 1;
        if (s.size() < total) {
            s.append(total - s.size(), 'x');
        } else {
            s.resize(total);
        }
        q->std_texts.push_back(s);
    }
    // The miss rows' keys, made here once like the hit rows' keys, so no
    // timed call builds a string: both sides look up the same bytes.
    q->std_missing.clear();
    q->std_missing.reserve((std::size_t)n);
    for (const std::string& t : q->std_texts) {
        q->std_missing.push_back(map_missing(t));
    }
    return true;
}

static MapKeys g_map_keys = {{}, {}, NULL, 0, 0};

static uint64_t map_sum(const MyStrMap* map) {

    uint64_t sum = (uint64_t)mystr_map_len(map);
    for (MyStrMapIt it = mystr_map_first(map); mystr_map_it_found(it);
         it = mystr_map_next(map, it)) {
        MyStrMapValue v;
        if (mystr_map_it_value(map, it, &v) == 0) {
            return 0;
        }
        sum += v.v;
    }
    return sum;
}

// A key whose text is not in the map: the piece with its last byte changed.
std::string map_missing(const std::string& s) {

    std::string out = s;
    if (!out.empty()) {
        out.back() = out.back() == 'x' ? 'y' : 'x';
    }
    return out;
}

// A key must live in the map's arena: its slot stores an offset into that
// arena, not a pointer. Copy each cached text into `a` here, outside the
// timed operation, and hand the array back for the lookup loops.
static bool map_build(const Bench& bench, MyArena* a, MyStrMap* map,
                      const MapKeys& q, long n, const MyStr*** keys_out) {

    const MyStr** keys = (const MyStr**)mymem_arena_push(
        a,
        sizeof(MyStr*),
        mymem_count((std::size_t)n),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    if (keys == NULL || mystr_map_init(map, a) == 0) {
        return false;
    }
    for (long i = 0; i < n; ++i) {
        const std::string* text = map_std_key(q, i);
        const MyStr* key = mystr_new_exact(a, text->data(), text->size());
        keys[i] = key;
        if (mystr_map_put(map, key, mystr_map_value((uint64_t)i + 1)) == 0) {
            return false;
        }
    }
    *keys_out = keys;
    (void)bench;
    return true;
}

static bool std_map_build(Bench& bench, const MapKeys& q, long n) {

    std::unordered_map<std::string, uint64_t>& m = bench.umap;
    m.clear();
    m.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        m.emplace(*map_std_key(q, i), (uint64_t)i + 1);
    }
    return true;
}

// A built map, ready for the lookup rows to time only the operation. The
// synthetic rows cache one per bench (piece size) and call count; the
// building (key copies, inserts) happens here, once, not on every timed
// call. The mutating remove rows rebuild it after they run, so the next
// call finds a whole map again.
struct BuiltMap {
    MyArena* arena;
    MyStrMap map;
    const MyStr** keys;
    std::unordered_map<std::string, uint64_t> std_map;
    const Bench* owner;
    long n;
    long piece_size;
};

static void built_map_release(BuiltMap* b) {

    if (b->arena != NULL) {
        mymem_arena_destroy(b->arena);
        b->arena = NULL;
    }
    b->keys = NULL;
    b->std_map.clear();
}

static bool built_map_matches(const BuiltMap* b, const Bench& bench, long n) {

    return b->owner == &bench && b->n == n && b->piece_size == bench.piece_size;
}

static bool built_map_build_synthetic(BuiltMap* b, Bench& bench, long n) {

    map_keys_once(bench, &g_map_keys, n);
    b->owner = &bench;
    b->n = n;
    b->piece_size = bench.piece_size;
    b->arena = start_arena((std::size_t)map_bytes_for(bench, n));
    if (!map_build(bench, b->arena, &b->map, g_map_keys, n, &b->keys)) {
        return false;
    }
    b->std_map.clear();
    b->std_map.reserve((std::size_t)n);
    for (long i = 0; i < n; ++i) {
        b->std_map.emplace(*map_std_key(g_map_keys, i), (uint64_t)i + 1);
    }
    return true;
}

static BuiltMap* built_map_get(Bench& bench, long n) {

    static BuiltMap cache = {NULL, {}, NULL, {}, NULL, 0, 0};
    if (!built_map_matches(&cache, bench, n)) {
        built_map_release(&cache);
        if (!built_map_build_synthetic(&cache, bench, n)) {
            return NULL;
        }
    }
    return &cache;
}

uint64_t map_insert_mystr(Bench& bench, long n) {

    map_keys_once(bench, &g_map_keys, n);
    MyArena* a = bench.scratch((std::size_t)map_bytes_for(bench, n));
    MyStrMap map;
    // reserve(n), as the std side's std_map_build does
    if (mystr_map_init(&map, a) == 0 ||
        mystr_map_reserve(&map, (uint32_t)n) == 0) {
        return 0;
    }
    for (long i = 0; i < n; ++i) {
        const std::string* text = map_std_key(g_map_keys, i);
        const MyStr* key = mystr_new_exact(a, text->data(), text->size());
        if (mystr_map_put(&map, key, mystr_map_value((uint64_t)i + 1)) == 0) {
            return 0;
        }
    }
    return map_sum(&map);
}

uint64_t map_insert_std(Bench& bench, long n) {

    map_keys_once(bench, &g_map_keys, n);
    (void)std_map_build(bench, g_map_keys, n);
    uint64_t sum = (uint64_t)bench.umap.size();
    for (const auto& e : bench.umap) {
        sum += e.second;
    }
    return sum;
}

uint64_t map_find_hit_mystr(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        MyStrMapValue v;
        if (mystr_map_get(&b->map, b->keys[i], &v) == 0) {
            continue;
        }
        sum += v.v;
    }
    return sum + (uint64_t)mystr_map_len(&b->map) + 1;
}

uint64_t map_find_hit_std(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const auto it = b->std_map.find(*map_std_key(g_map_keys, i));
        if (it == b->std_map.end()) {
            continue;
        }
        sum += it->second;
    }
    // Every key is in the map, so the count is what both sides make: the
    // sum cannot be zero, but the map-size term keeps a short run non-zero.
    return sum + (uint64_t)b->std_map.size() + 1;
}

// The same lookups by bytes: the key is the std side's own std::string,
// hashed on every call as std hashes it, and matched by its bytes. What a
// lookup costs when the key is not a string the map already holds.
uint64_t map_find_hit_view_mystr(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string* text = map_std_key(g_map_keys, i);
        const MyStrView key = {(const uchar*)text->data(),
                               (uint32_t)text->size()};
        MyStrMapValue v;
        if (mystr_map_get_view(&b->map, &key, &v) == 0) {
            continue;
        }
        sum += v.v;
    }
    return sum + (uint64_t)mystr_map_len(&b->map) + 1;
}

// Misses: keys made once (map_keys_once), the same bytes on both sides, each
// hashed per call on both. mystr looks them up by bytes, as a key from
// outside the map is.
uint64_t map_find_miss_mystr(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& missing = g_map_keys.std_missing[(std::size_t)i];
        const MyStrView key = {(const uchar*)missing.data(),
                               (uint32_t)missing.size()};
        MyStrMapValue v;
        if (mystr_map_get_view(&b->map, &key, &v) == 0) {
            sum += 1;
        }
    }
    return sum + (uint64_t)n;
}

uint64_t map_find_miss_std(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& missing = g_map_keys.std_missing[(std::size_t)i];
        if (b->std_map.find(missing) == b->std_map.end()) {
            sum += 1;
        }
    }
    return sum + (uint64_t)n;
}

// The remove rows take every other entry and put those same entries back, so
// the cached map is whole again for the next timed call. Both sides pay the
// same half-restore; the row is "remove, then re-add what was removed".
uint64_t map_remove_mystr(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t removed = 0;
    for (long i = 0; i < n; i += 2) {
        if (mystr_map_remove(&b->map, b->keys[i]) != 0) {
            ++removed;
        }
    }
    for (long i = 0; i < n; i += 2) {
        (void)mystr_map_put(
            &b->map, b->keys[i], mystr_map_value((uint64_t)i + 1));
    }
    return removed + (uint64_t)n;
}

uint64_t map_remove_std(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t removed = 0;
    for (long i = 0; i < n; i += 2) {
        removed += (uint64_t)b->std_map.erase(*map_std_key(g_map_keys, i));
    }
    for (long i = 0; i < n; i += 2) {
        b->std_map.emplace(*map_std_key(g_map_keys, i), (uint64_t)i + 1);
    }
    return removed + (uint64_t)n;
}

uint64_t map_iter_mystr(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (int round = 0; round < 4; ++round) {
        MyStrMapWalk walk;
        mystr_map_walk_begin(&b->map, &walk);
        const MyStr* key = NULL;
        MyStrMapValue v;
        MyStrMapIt it;
        while (mystr_map_walk_next(&walk, &key, &v, &it)) {
            sum += v.v;
        }
    }
    return sum + (uint64_t)mystr_map_len(&b->map);
}

uint64_t map_iter_std(Bench& bench, long n) {

    BuiltMap* b = built_map_get(bench, n);
    if (b == NULL) {
        return 0;
    }
    uint64_t sum = 0;
    for (int round = 0; round < 4; ++round) {
        for (const auto& e : b->std_map) {
            sum += e.second;
        }
    }
    return sum + (uint64_t)b->std_map.size(); // as the mystr side
}

#ifdef HAVE_STRING_VIEW

// --- Map on the Shakespeare words -------------------------------------------
//
// The five map operations keyed by the words of shakespeare.txt, the same
// corpus the split rows use. The words are made once; both sides insert the
// same text, look up the same words, and iterate the same entries. The
// checksum is the number of entries plus the sum of their values, which
// both sides agree on whatever order each holds them in.

static std::vector<std::string> shake_word_list() {

    std::vector<std::string> words;
    std::unordered_set<std::string> seen;
    const std::string& text = shakespeare_text();
    std::size_t pos = 0;
    for (;;) {
        const std::size_t at = text.find(' ', pos);
        const std::size_t end = at == std::string::npos ? text.size() : at;
        if (end > pos) {
            std::string w(text, pos, end - pos);
            if (seen.insert(w).second) {
                words.push_back(std::move(w));
            }
        }
        if (at == std::string::npos) {
            break;
        }
        pos = at + 1;
    }
    return words;
}

const std::vector<std::string>& shake_words_std() {

    static const std::vector<std::string> words = shake_word_list();
    return words;
}

// The checksum both sides make: entry count plus the sum of values.
static uint64_t
shake_sum_std(const std::unordered_map<std::string, uint64_t>& m) {

    uint64_t sum = (uint64_t)m.size();
    for (const auto& e : m) {
        sum += e.second;
    }
    return sum;
}

static bool shake_map_build(const std::vector<std::string>& words, MyArena* a,
                            MyStrMap* map) {

    // reserve, as shake_std_map_build does
    if (mystr_map_init(map, a) == 0 ||
        mystr_map_reserve(map, (uint32_t)words.size()) == 0) {
        return false;
    }
    for (std::size_t i = 0; i < words.size(); ++i) {
        const MyStr* key = mystr_new_exact(a, words[i].data(), words[i].size());
        if (mystr_map_put(map, key, mystr_map_value((uint64_t)i + 1)) == 0) {
            return false;
        }
    }
    return true;
}

// The Shakespeare words do not change between calls and have no remove
// row, so the built maps are made once and reused; the rows time only their
// operation. The lookup keys (and std's std::string) are still built per
// call, in a per-call scratch arena on the mystr side.
struct ShakeMap {
    MyArena* arena;
    MyStrMap map;
    const MyStr** keys;
    std::unordered_map<std::string, uint64_t> std_map;
    bool built;
};

static ShakeMap* shake_map_get() {

    static ShakeMap cache = {NULL, {}, NULL, {}, false};
    if (cache.built) {
        return &cache;
    }
    const std::vector<std::string>& words = shake_words_std();
    cache.arena = start_arena(shakespeare_arena_bytes() * 2);
    cache.keys = (const MyStr**)mymem_arena_push(
        cache.arena,
        sizeof(MyStr*),
        mymem_count(words.size()),
        mymem_align(MYMEM_ALIGNOF(MyStr*)));
    if (cache.keys == NULL || mystr_map_init(&cache.map, cache.arena) == 0) {
        return NULL;
    }
    for (std::size_t i = 0; i < words.size(); ++i) {
        const MyStr* key = mystr_new_exact(
            cache.arena, words[i].data(), words[i].size());
        cache.keys[i] = key;
        if (mystr_map_put(&cache.map, key, mystr_map_value((uint64_t)i + 1)) ==
            0) {
            return NULL;
        }
    }
    cache.std_map.clear();
    cache.std_map.reserve(words.size());
    for (std::size_t i = 0; i < words.size(); ++i) {
        cache.std_map.emplace(words[i], (uint64_t)i + 1);
    }
    cache.built = true;
    return &cache;
}

static bool shake_std_map_build(const std::vector<std::string>& words,
                                Bench& bench) {

    std::unordered_map<std::string, uint64_t>& m = bench.umap;
    m.clear();
    m.reserve(words.size());
    for (std::size_t i = 0; i < words.size(); ++i) {
        m.emplace(words[i], (uint64_t)i + 1);
    }
    return true;
}

uint64_t shake_map_insert_mystr(Bench& bench, long) {

    const std::vector<std::string>& words = shake_words_std();
    MyArena* a = bench.scratch(shakespeare_arena_bytes() * 2);
    MyStrMap map;
    if (!shake_map_build(words, a, &map)) {
        return 0;
    }
    return map_sum(&map);
}

uint64_t shake_map_insert_std(Bench& bench, long) {

    const std::vector<std::string>& words = shake_words_std();
    (void)shake_std_map_build(words, bench);
    return shake_sum_std(bench.umap);
}

uint64_t shake_map_find_hit_mystr(Bench& bench, long) {

    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    const std::size_t n = m->map.count.v;
    uint64_t sum = 0;
    for (std::size_t i = 0; i < n; ++i) {
        MyStrMapValue v;
        if (mystr_map_get(&m->map, m->keys[i], &v) == 0) {
            return 0;
        }
        sum += 1; // every word is in the map; the hitters are the words
        (void)v;
    }
    return sum + (uint64_t)m->map.count.v;
}

uint64_t shake_map_find_hit_std(Bench& bench, long) {

    const std::vector<std::string>& words = shake_words_std();
    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    uint64_t sum = 0;
    for (const std::string& w : words) {
        if (m->std_map.find(w) == m->std_map.end()) {
            return 0;
        }
        sum += 1;
    }
    return sum + (uint64_t)m->std_map.size();
}

// The words with their last byte changed, made once: the miss rows' keys.
static const std::vector<std::string>& shake_missing_std() {

    static const std::vector<std::string> missing = [] {
        std::vector<std::string> out;
        for (const std::string& w : shake_words_std()) {
            out.push_back(map_missing(w));
        }
        return out;
    }();
    return missing;
}

// Hits by bytes: the std side's own strings, hashed per call on both sides.
uint64_t shake_map_find_hit_view_mystr(Bench& bench, long) {

    const std::vector<std::string>& words = shake_words_std();
    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    uint64_t sum = 0;
    for (const std::string& w : words) {
        const MyStrView key = {(const uchar*)w.data(), (uint32_t)w.size()};
        if (mystr_map_get_view(&m->map, &key, NULL) == 0) {
            return 0;
        }
        sum += 1;
    }
    return sum + (uint64_t)m->map.count.v;
}

uint64_t shake_map_find_miss_mystr(Bench& bench, long) {

    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    uint64_t sum = 0;
    for (const std::string& w : shake_missing_std()) {
        const MyStrView key = {(const uchar*)w.data(), (uint32_t)w.size()};
        if (mystr_map_get_view(&m->map, &key, NULL) == 0) {
            sum += 1;
        }
    }
    return sum + (uint64_t)m->map.count.v;
}

uint64_t shake_map_find_miss_std(Bench& bench, long) {

    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    uint64_t sum = 0;
    for (const std::string& w : shake_missing_std()) {
        if (m->std_map.find(w) == m->std_map.end()) {
            sum += 1;
        }
    }
    return sum + (uint64_t)m->std_map.size();
}

uint64_t shake_map_iter_mystr(Bench& bench, long) {

    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    uint64_t sum = 0;
    for (int round = 0; round < 4; ++round) {
        MyStrMapWalk walk;
        mystr_map_walk_begin(&m->map, &walk);
        const MyStr* key = NULL;
        MyStrMapValue v;
        MyStrMapIt it;
        while (mystr_map_walk_next(&walk, &key, &v, &it)) {
            sum += 1;
        }
    }
    return sum + (uint64_t)m->map.count.v;
}

uint64_t shake_map_iter_std(Bench& bench, long) {

    ShakeMap* m = shake_map_get();
    if (m == NULL) {
        return 0;
    }
    (void)bench;
    uint64_t sum = 0;
    for (int round = 0; round < 4; ++round) {
        for (const auto& e : m->std_map) {
            sum += 1;
            (void)e;
        }
    }
    return sum + (uint64_t)m->std_map.size();
}

// --- UTF-8, hex, JSON, pad, repeat, natural order ----------------------

// The usual validator: a byte at a time, each lead byte's sequence checked.
bool std_utf8_valid(const std::string& s) {

    const unsigned char* p = (const unsigned char*)s.data();
    const std::size_t n = s.size();
    for (std::size_t i = 0; i < n;) {
        const unsigned char c = p[i];
        if (c < 0x80) {
            ++i;
            continue;
        }
        std::size_t k = 0;
        uint32_t cp = 0;
        uint32_t least = 0;
        if ((c & 0xE0) == 0xC0) {
            k = 2;
            cp = c & 0x1Fu;
            least = 0x80;
        } else if ((c & 0xF0) == 0xE0) {
            k = 3;
            cp = c & 0x0Fu;
            least = 0x800;
        } else if ((c & 0xF8) == 0xF0) {
            k = 4;
            cp = c & 0x07u;
            least = 0x10000;
        } else {
            return false;
        }
        if (n - i < k) {
            return false;
        }
        for (std::size_t j = 1; j < k; ++j) {
            if ((p[i + j] & 0xC0) != 0x80) {
                return false;
            }
            cp = (cp << 6) | (p[i + j] & 0x3Fu);
        }
        if (cp < least || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            return false;
        }
        i += k;
    }
    return true;
}

std::size_t std_utf8_len(const std::string& s) {

    return (std::size_t)std::count_if(s.begin(), s.end(), [](char c) {
        return ((unsigned char)c & 0xC0u) != 0x80u;
    });
}

inline int std_hex_value(unsigned char c) {

    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// The usual unescape: a switch per backslash, \uXXXX with surrogate pairs.
std::string std_unescape_json(const std::string& s) {

    std::string out;
    out.reserve(s.size());
    const std::size_t n = s.size();
    const auto hex4 = [&](std::size_t at) -> long {
        if (n - at < 4) {
            return -1;
        }
        long v = 0;
        for (std::size_t k = 0; k < 4; ++k) {
            const int d = std_hex_value((unsigned char)s[at + k]);
            if (d < 0) {
                return -1;
            }
            v = (v << 4) | d;
        }
        return v;
    };
    for (std::size_t i = 0; i < n; ++i) {
        const char c = s[i];
        if (c != '\\') {
            out += c;
            continue;
        }
        if (++i == n) {
            return std::string();
        }
        switch (s[i]) {
        case '"':
            out += '"';
            break;
        case '\\':
            out += '\\';
            break;
        case '/':
            out += '/';
            break;
        case 'b':
            out += '\b';
            break;
        case 'f':
            out += '\f';
            break;
        case 'n':
            out += '\n';
            break;
        case 'r':
            out += '\r';
            break;
        case 't':
            out += '\t';
            break;
        case 'u': {
            long cp = hex4(i + 1);
            if (cp < 0 || (cp >= 0xDC00 && cp <= 0xDFFF)) {
                return std::string();
            }
            i += 4;
            if (cp >= 0xD800 && cp <= 0xDBFF) {
                if (n - i < 7 || s[i + 1] != '\\' || s[i + 2] != 'u') {
                    return std::string();
                }
                const long lo = hex4(i + 3);
                if (lo < 0xDC00 || lo > 0xDFFF) {
                    return std::string();
                }
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                i += 6;
            }
            if (cp < 0x80) {
                out += (char)cp;
            } else if (cp < 0x800) {
                out += (char)(0xC0 | (cp >> 6));
                out += (char)(0x80 | (cp & 0x3F));
            } else if (cp < 0x10000) {
                out += (char)(0xE0 | (cp >> 12));
                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                out += (char)(0x80 | (cp & 0x3F));
            } else {
                out += (char)(0xF0 | (cp >> 18));
                out += (char)(0x80 | ((cp >> 12) & 0x3F));
                out += (char)(0x80 | ((cp >> 6) & 0x3F));
                out += (char)(0x80 | (cp & 0x3F));
            }
            break;
        }
        default:
            return std::string();
        }
    }
    return out;
}

std::string std_pad_left(const std::string& s, std::size_t width, char fill) {

    if (s.size() >= width) {
        return s;
    }
    std::string out(width - s.size(), fill);
    out += s;
    return out;
}

std::string std_repeat(const std::string& s, std::size_t times) {

    std::string out;
    out.reserve(s.size() * times);
    for (std::size_t k = 0; k < times; ++k) {
        out += s;
    }
    return out;
}

#endif // HAVE_STRING_VIEW

// No std::string_view: the cmp_natural row is in a C++11 build too.
// A typical natural compare: digit runs by value, the rest byte by byte.
int std_cmp_natural(const std::string& a, const std::string& b) {

    std::size_t i = 0;
    std::size_t j = 0;
    int zeros = 0;
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    while (i < a.size() && j < b.size()) {
        if (digit(a[i]) && digit(b[j])) {
            const std::size_t i0 = i;
            const std::size_t j0 = j;
            while (i < a.size() && a[i] == '0') {
                ++i;
            }
            while (j < b.size() && b[j] == '0') {
                ++j;
            }
            std::size_t ea = i;
            std::size_t eb = j;
            while (ea < a.size() && digit(a[ea])) {
                ++ea;
            }
            while (eb < b.size() && digit(b[eb])) {
                ++eb;
            }
            if (ea - i != eb - j) {
                return ea - i < eb - j ? -1 : 1;
            }
            const int c = a.compare(i, ea - i, b, j, eb - j);
            if (c != 0) {
                return c < 0 ? -1 : 1;
            }
            if (zeros == 0 && i - i0 != j - j0) {
                zeros = i - i0 < j - j0 ? -1 : 1;
            }
            i = ea;
            j = eb;
            continue;
        }
        if (a[i] != b[j]) {
            return (unsigned char)a[i] < (unsigned char)b[j] ? -1 : 1;
        }
        ++i;
        ++j;
    }
    if (i < a.size() || j < b.size()) {
        return i < a.size() ? 1 : -1;
    }
    return zeros;
}

#ifdef HAVE_STRING_VIEW

// --- Base64, URL, edit distance, wrap, reverse ------------------------------

inline int std_base64_value(unsigned char c) {

    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

std::string std_from_base64(const std::string& s) {

    std::string out;
    if (s.size() % 4 != 0) {
        return out;
    }
    out.reserve(s.size() / 4 * 3);
    for (std::size_t i = 0; i < s.size(); i += 4) {
        const int a = std_base64_value((unsigned char)s[i]);
        const int b = std_base64_value((unsigned char)s[i + 1]);
        const bool last = i + 4 == s.size();
        const bool p2 = last && s[i + 2] == '=' && s[i + 3] == '=';
        const bool p1 = last && !p2 && s[i + 3] == '=';
        const int c = p2 ? 0 : std_base64_value((unsigned char)s[i + 2]);
        const int d = p1 || p2 ? 0 : std_base64_value((unsigned char)s[i + 3]);
        if (a < 0 || b < 0 || c < 0 || d < 0) {
            return std::string();
        }
        const uint32_t n = ((uint32_t)a << 18) | ((uint32_t)b << 12) |
                           ((uint32_t)c << 6) | (uint32_t)d;
        out += (char)(n >> 16);
        if (!p2) {
            out += (char)(n >> 8);
        }
        if (!p1 && !p2) {
            out += (char)n;
        }
    }
    return out;
}

std::string std_url_decode(const std::string& s) {

    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '%') {
            out += s[i];
            continue;
        }
        if (s.size() - i < 3) { //-V658
            return std::string();
        }
        const int hi = std_hex_value((unsigned char)s[i + 1]);
        const int lo = std_hex_value((unsigned char)s[i + 2]);
        if (hi < 0 || lo < 0) {
            return std::string();
        }
        out += (char)((hi << 4) | lo);
        i += 2;
    }
    return out;
}

// The usual Levenshtein: one row of the table in a std::vector.
std::size_t std_edit_distance(const std::string& a, const std::string& b) {

    std::vector<std::size_t> row(a.size() + 1);
    for (std::size_t i = 0; i <= a.size(); ++i) {
        row[i] = i;
    }
    for (std::size_t j = 1; j <= b.size(); ++j) {
        std::size_t diag = row[0];
        row[0] = j;
        for (std::size_t i = 1; i <= a.size(); ++i) {
            const std::size_t up = row[i];
            // Not std::min({a, b, c}): MSVC needs <algorithm> for that
            // overload, and MinGW's windows.h defines min as a macro.
            std::size_t best = diag + (a[i - 1] != b[j - 1] ? 1u : 0u);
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
    return row[a.size()];
}

// Neighbouring pieces: "k122:xxx" and "k123:xxx" (one substitution), and
// a piece against its reverse, which shares little.
// The usual greedy wrap: a copy, then each overflowing line broken at its
// last space.
std::string std_wrap(const std::string& s, std::size_t width) {

    std::string out = s;
    std::size_t line = 0;
    std::size_t space = std::string::npos;
    for (std::size_t i = 0; i <= out.size(); ++i) {
        const bool end = i == out.size();
        if (!end && out[i] != ' ' && out[i] != '\n') { //-V557
            continue;
        }
        if (i - line > width && space != std::string::npos) { //-V658
            out[space] = '\n';
            line = space + 1;
        }
        if (end) {
            break;
        }
        if (out[i] == '\n') { //-V557
            line = i + 1;
            space = std::string::npos;
        } else {
            space = i;
        }
    }
    return out;
}

MAKE_ROW(reverse, strs, bench.pieces, mystr_reverse(a, s),
         std::string(s.rbegin(), s.rend()))
#endif // HAVE_STRING_VIEW

// --- The C++ wrapper: the same rows through mystr::Str ----------------------
//
// mystr::Str is one pointer over the same MyStr (static_assert-ed in
// mystr.hpp), so these rows must land on the C rows' own numbers: that is
// what "no cost for the class" means, measured rather than claimed. Each
// macro reads string i as the C row does; the std side is shared.

// The C++ Pos gives the same never-0 checksum: the C pos_sum of its offset.
inline uint64_t pos_sum(mystr::Pos at) { return pos_sum(at.offset()); }

#define STR_SEARCH_ROW(name, expr)                                             \
    uint64_t name##_cpp(Bench& bench, long n) {                                \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const mystr::Str s = bench.strs_at[i];                             \
            sum += (expr);                                                     \
        }                                                                      \
        return sum;                                                            \
    }

// Only the calls the table has a [Str] row for: an unused row function is a
// warning, and a warning is a failed build.
STR_SEARCH_ROW(ends_with_hit, 1 + (uint64_t)s.ends_with("xx"))
STR_SEARCH_ROW(ends_with_miss, 1 + (uint64_t)s.ends_with("xy"))
STR_SEARCH_ROW(find_hit, pos_sum(s.find(":x")))
STR_SEARCH_ROW(find_miss, pos_sum(s.find("xxy")))
#ifdef HAVE_STRING_VIEW // their std rows are string_view rows
STR_SEARCH_ROW(rfind_any_hit, pos_sum(s.rfind_any(":;")))
STR_SEARCH_ROW(rfind_any_miss, pos_sum(s.rfind_any("#;")))
#endif

#undef STR_SEARCH_ROW

// Length, equality and ordering, as their C rows.
#define STR_COMPARE_ROW(name, expr)                                            \
    uint64_t name##_cpp(Bench& bench, long n) {                                \
                                                                               \
        uint64_t sum = 0;                                                      \
        for (long i = 0; i < n; ++i) {                                         \
            const mystr::Str s = bench.strs_at[i];                             \
            sum += (expr);                                                     \
        }                                                                      \
        return sum;                                                            \
    }

// The same neighbour pairs the eq and cmp rows compare.
uint64_t eq_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        const mystr::Str a = bench.strs_at[i - 1];
        const mystr::Str b = bench.strs_at[i];
        sum += 1 + (uint64_t)(a == b); // never 0, as the C row's is not
    }
    return sum;
}

uint64_t cmp_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        const mystr::Str a = bench.strs_at[i - 1];
        const mystr::Str b = bench.strs_at[i];
        sum += (uint64_t)(a.compare(b) < 0);
    }
    return sum;
}

// The ordering operator, one call per iteration as std's compare one:
// whether a sorts before its neighbour, with < and with <=.
uint64_t cmp_op_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 1; i < n; ++i) {
        const mystr::Str a = bench.strs_at[i - 1];
        const mystr::Str b = bench.strs_at[i];
        sum += (uint64_t)(a < b);
    }
    return sum;
}

// Like eq, this is a plain compare: mystr has no cached hash. The C hash row
// also holds "make one, then hash it cold", so the make is here too.
uint64_t hash_cpp(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        sum += mystr::Str::make_exact(a, text.data(), text.size()).hash();
    }
    return sum;
}

#undef STR_COMPARE_ROW

// What a Str user holds: Strs, built once from the same pointers. The row
// copies a Str and reads .size(), so it measures the class as used, with
// no null normalising on the path (that lives in the MyStr* constructor,
// which runs where a C result comes in, not per read).
uint64_t len_cpp(Bench& bench, long n) {

    const mystr::Str* held = bench.strs_held;
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const mystr::Str s = held[i & (len_span - 1)];
        sum += 1 + (uint64_t)s.size();
    }
    return sum;
}

// The parse rows' checksum, in the C++ spelling.
uint64_t parse_sum_cpp(const mystr::Str& s, int64_t* v) {

    return 1 + (uint64_t)s.to_i64(v) + (uint64_t)(*v != 0);
}

// Making a string, reading numbers of every spelling, and views.
uint64_t news_cpp(Bench& bench, long n) {

    MyArena* a = bench.scratch(bench.bytes_for(n));
    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const std::string& text = bench.pieces[(std::size_t)i];
        const mystr::Str s = mystr::Str::make_exact(
            a, text.data(), text.size());
        sum += s.ok() ? (uint64_t)s.size() : 1;
    }
    return sum;
}

#ifdef HAVE_STRING_VIEW // the from_chars rows

uint64_t to_i64_from_chars_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        // A reference, as the std side binds one: a by-value copy of a Str is
        // one pointer copy, but it is charged to this row and to no other.
        const mystr::Str& s = bench.int_strs_held[i];
        int64_t v = 0;
        sum += 1 + (uint64_t)s.to_i64(&v) + (uint64_t)(v != 0);
    }
    return sum;
}

uint64_t to_u64_from_chars_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const mystr::Str& s = bench.uint_strs_held[i];
        uint64_t v = 0;
        sum += 1 + (uint64_t)s.to_u64(&v) + (uint64_t)(v != 0);
    }
    return sum;
}
#endif

uint64_t to_i64_stoll_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const mystr::Str s = bench.int_strs_at[i];
        int64_t v = 0;
        sum += parse_sum_cpp(s, &v);
    }
    return sum;
}

uint64_t to_u64_stoull_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        const mystr::Str s = bench.uint_strs_at[i];
        uint64_t v = 0;
        sum += 1 + (uint64_t)s.to_u64(&v) + (uint64_t)(v != 0);
    }
    return sum;
}

#ifdef HAVE_STRING_VIEW
// mystr_view_sub against the same substr: a view cut, both sides reading
// their views (pointer and length) from an array.
uint64_t view_sub_mystr(Bench& bench, long n) {

    uint64_t sum = 0;
    const uint32_t len = (uint32_t)bench.piece_size / 2;
    for (long i = 0; i < n; ++i) {
        sum += view_sum(mystr_view_sub(
            &bench.piece_views[(std::size_t)i], mystr_pos(2), len));
    }
    return sum;
}

uint64_t view_sub_std(Bench& bench, long n) {

    std::vector<std::string_view>& kept = bench.views;
    kept.clear();
    kept.reserve((std::size_t)n);
    uint64_t sum = 0;
    const std::size_t len = (std::size_t)bench.piece_size / 2;
    for (long i = 0; i < n; ++i) {
        kept.push_back(bench.piece_svs[(std::size_t)i].substr(2, len));
        sum += view_sum(kept.back());
    }
    return sum;
}

uint64_t sub_view_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    const uint32_t len = (uint32_t)bench.piece_size / 2;
    for (long i = 0; i < n; ++i) {
        const mystr::Str s = bench.strs_at[i];
        const mystr::View v = s.sub(mystr::Pos(mystr_pos(2)), len);
        sum += 1 + (uint64_t)v.size();
    }
    return sum;
}

// The view rows: the same call through the class.
uint64_t trim_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += 1 + (uint64_t)mystr::Str(bench.padded_strs_at[i]).trim().size();
    }
    return sum;
}

uint64_t trim_left_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += 1 +
               (uint64_t)mystr::Str(bench.padded_strs_at[i]).trim_left().size();
    }
    return sum;
}

uint64_t trim_right_cpp(Bench& bench, long n) {

    uint64_t sum = 0;
    for (long i = 0; i < n; ++i) {
        sum += 1 + (uint64_t)mystr::Str(bench.padded_strs_at[i])
                       .trim_right()
                       .size();
    }
    return sum;
}
#endif // HAVE_STRING_VIEW

// --- The table
// ----------------------------------------------------------------

typedef uint64_t (*Fn)(Bench& bench, long n);

struct Row {
    const char* label;
    Fn mystr;
    Fn std_side;
    long calls; // 0 = use reps; a small value for expensive (file) rows
};

// --- Checks: the two sides make the same bytes ------------------------------

// With MYSTR_BENCH_TRACE set, each part of the checks names itself on
// stderr before it runs, so a check that hangs (as on native Windows CI)
// shows where. Silent otherwise.
void check_step(const char* what) {

    static const bool trace = std::getenv("MYSTR_BENCH_TRACE") != NULL;
    if (trace) {
        std::fprintf(stderr, "check: %s\n", what);
        std::fflush(stderr);
    }
}

// The map rows' two sides make the same checksum: same entries, same values,
// the same hits and misses. Run on a small map at each piece size.
static int map_rows_agree(Bench& bench, long n) {

    struct Pair {
        Fn mystr;
        Fn std_side;
    };
    const Pair pairs[] = {
        {map_insert_mystr, map_insert_std},
        {map_find_hit_mystr, map_find_hit_std},
        {map_find_hit_view_mystr, map_find_hit_std},
        {map_find_miss_mystr, map_find_miss_std},
        {map_remove_mystr, map_remove_std},
        {map_iter_mystr, map_iter_std},
#ifdef HAVE_STRING_VIEW
        {shake_map_insert_mystr, shake_map_insert_std},
        {shake_map_find_hit_mystr, shake_map_find_hit_std},
        {shake_map_find_hit_view_mystr, shake_map_find_hit_std},
        {shake_map_find_miss_mystr, shake_map_find_miss_std},
        {shake_map_iter_mystr, shake_map_iter_std},
#endif
    };
    int bad = 0;
    for (std::size_t k = 0; k < sizeof pairs / sizeof pairs[0]; ++k) {
#ifdef HAVE_STRING_VIEW
        if (k >= 6 && !shakespeare_ok()) {
            break;
        }
#endif
        const uint64_t m = pairs[k].mystr(bench, n);
        const uint64_t s = pairs[k].std_side(bench, n);
        if (m == 0 || m != s) {
            std::fprintf(stderr,
                         "map row pair %zu: mystr %llu, std %llu\n",
                         k,
                         (unsigned long long)m,
                         (unsigned long long)s);
            ++bad;
        }
    }
    return bad;
}

int run_checks() {

    check_step("start");
    MyArena* a = mymem_arena_create(4u * MYMEM_MIB);
    if (a == NULL) {
        std::fprintf(stderr, "mystr_bench_test: %s\n", mymem_last_error());
        return 2;
    }
    int fails = 0;

    check_step("Builders.");
    // Builders.
    std::string ref;
    MyStrBuilder* b = mystr_builder_begin(a);
    char out[16];
    std::string text;
    for (long i = 0; i < 100; ++i) {
        piece_text(i, 8, out, &text);
        mystr_builder_add(b, text.data(), text.size());
        ref += text;
    }
    const MyStr* built = mystr_builder_end(b);
    if (!mystr_ok(built) || std::strcmp(mystr_cstr(built), ref.c_str()) != 0) {
        std::fprintf(stderr, "  builders disagree\n");
        ++fails;
    }
    mymem_arena_clear(a);

    check_step("Fmt, against the same expression the std side uses.");
    // Fmt, against the same expression the std side uses.
    const long v = 42;
    const long item = v % piece_max; //-V1064 (v is small on purpose)
    const MyStr* made = mystr_fmt(a, "item %ld;", item);
    const std::string fmt_ref = "item " + std::to_string(item) + ";";
    if (!mystr_ok(made) ||
        std::strcmp(mystr_cstr(made), fmt_ref.c_str()) != 0) {
        std::fprintf(stderr, "  fmt disagrees with std::to_string\n");
        ++fails;
    }
    mymem_arena_clear(a);

    MyStrBuilder* cb = mystr_builder_begin(a);
    mystr_builder_add(cb, "item ", 5);
    mystr_builder_add_int(cb, 42);
    mystr_builder_add_char(cb, ';');
    const MyStr* cat = mystr_builder_end(cb);
    if (!mystr_ok(cat) || std::strcmp(mystr_cstr(cat), "item 42;") != 0) {
        std::fprintf(stderr, "  concat disagrees with to_string\n");
        ++fails;
    }
    check_step("numbers");
    for (long i = 0; i < 2000; ++i) {
        mymem_arena_clear(a);
        const MyStr* n32 = mystr_from_i32(a, number32_for(i));
        const MyStr* u32s = mystr_from_u32(a, unumber32_for(i));
        if (!mystr_ok(n32) || !mystr_ok(u32s) ||
            std::to_string((int)number32_for(i)) != mystr_cstr(n32) ||
            std::to_string((unsigned)unumber32_for(i)) != mystr_cstr(u32s)) {
            std::fprintf(stderr,
                         "  from_i32/from_u32 disagree with to_string\n");
            ++fails;
            break;
        }
        const MyStr* num = mystr_from_i64(a, number_for(i));
        if (!mystr_ok(num) ||
            std::to_string(number_for(i)) != mystr_cstr(num)) {
            std::fprintf(stderr, "  from_i64 disagrees with to_string\n");
            ++fails;
            break;
        }
    }
    check_step("numbers: done");
    // The string functions: each against the std code its row times.
    {
        const long sizes[] = {8, 64};
        for (long sz : sizes) {
            Bench bench(sz, 300);
            int bad = 0;
            check_step("size");
            // Every set walked side by side with the std strings.
            const MyStr* s = mystr_first(bench.strs);
            const MyStr* p = NULL;
            const MyStr* is = mystr_first(bench.int_strs);
            const MyStr* us = mystr_first(bench.uint_strs);
            const MyStr* ds = mystr_first(bench.double_strs);
            const MyStr* ps = mystr_first(bench.padded_strs);
            const MyStr* csv_s = mystr_first(bench.csv_strs);
            for (std::size_t i = 0; i < 300; ++i) {
                const std::string& t = bench.pieces[i];
                bad += !mystr_ok(s) || mystr_sv(s) != t;
                const char* needles[] = {"xxy", "k", ":", "x", "xx", ""};
                check_step("needles");
                for (const char* nd : needles) {
                    const std::size_t f = t.find(nd);
                    const std::size_t r = t.rfind(nd);
                    const uint32_t want_f = f == std::string::npos
                                                ? MYSTR_NPOS
                                                : (uint32_t)f;
                    const uint32_t want_r = r == std::string::npos
                                                ? MYSTR_NPOS
                                                : (uint32_t)r;
                    bad += (uint32_t)mystr_find(s, nd).v != want_f;
                    bad += (uint32_t)mystr_rfind(s, nd).v != want_r;
                    bad += (int)mystr_contains(s, nd) !=
                           (int)(f != std::string::npos);
                    // count() returns uint32_t and caps at UINT32_MAX.
                    // Only for a needle with bytes: std_count's find loop
                    // never ends on "" (find("", at) is at). clang and GCC
                    // dropped the unused call; MSVC ran it and hung.
                    if (*nd != '\0') {
                        const std::size_t have = std_count(t, nd);
                        const uint32_t expected = have > UINT32_MAX
                                                      ? UINT32_MAX
                                                      : (uint32_t)have;
                        bad += (uint32_t)mystr_count(s, nd) != expected;
                    }
                    bad += (int)mystr_starts_with(s, nd) !=
                           (int)(t.rfind(nd, 0) == 0);
                }
                bad += mystr_find_any(s, ":;").v !=
                       (uint32_t)t.find_first_of(":;");
                bad += mystr_rfind_char(s, ':').v != (uint32_t)t.rfind(':');
                if (i > 0) {
                    const std::string& u = bench.pieces[i - 1];
                    bad += (mystr_cmp(p, s) < 0) != (u.compare(t) < 0);
                    bad += mystr_eq_cstr(p, t.c_str()) != (u == t ? 1u : 0u);
                }
                const MyStr* up = mystr_to_upper(a, s);
                std::string want = t;
                check_step("want");
                for (char& c : want) {
                    c = (char)upper_ascii((unsigned char)c);
                }
                bad += !mystr_ok(up) || want != mystr_sv(up);
                bad += !mystr_eq_nocase(up, s);
                bad += mystr_cmp_nocase(up, s) != 0;
                int64_t iv = 0;
                uint64_t uv = 0;
                double dv = 0;
                bad += !mystr_to_i64(is, &iv) ||
                       iv != std::stoll(bench.ints[i]);
                bad += !mystr_to_u64(us, &uv) ||
                       uv != std::stoull(bench.uints[i]);
                bad += !mystr_to_double(ds, &dv) ||                  //-V550
                       dv != std::stod(bench.doubles[i]);            //-V550
                bad += !mystr_view_to_double(&bench.double_views[i], //-V550
                                             &dv) ||                 //-V550
                       dv != std::stod(bench.doubles[i]);            //-V550
#ifdef HAVE_STRING_VIEW
                const MyStrView tr = mystr_trim(ps);
                const std::string_view tv = std_trim(
                    bench.padded[i], true, true);
                bad += std::string_view((const char*)tr.data, tr.len) != tv;
#endif
                uint32_t count = 0;
                MyStrView* parts = mystr_split(a, csv_s, ",", &count);
                std::vector<std::string_view> want_parts;
                check_step("block 3719");
                {
                    const std::string_view cs = bench.csv[i];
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
                check_step("k loop");
                for (uint32_t k = 0;
                     parts != NULL && k < count && k < want_parts.size();
                     ++k) {
                    bad += std::string_view((const char*)parts[k].data,
                                            parts[k].len) != want_parts[k];
                }
                check_step("batch A");
#ifdef HAVE_STRING_VIEW
                // Batch A, each against the std code its row times.
                const auto same = [](const MyStr* m, const std::string& w) {
                    return m != NULL && mystr_sv(m) == w;
                };
                const auto sv = [](MyStrView vd) {
                    return std::string_view((const char*)vd.data, vd.len);
                };
                check_step("C++ wrapper");
                // The C++ wrapper, on each set, against the same std code.
                {
                    // MyArena is opaque here: the wrapper makes one.
                    mymem::Arena sub_arena(4u * MYMEM_KIB);
                    MyArena* sa = sub_arena.get();
                    const mystr::Str cs = bench.strs_at[i];
                    const mystr::Str cis = bench.int_strs_at[i];
                    const mystr::Str cus = bench.uint_strs_at[i];
                    const mystr::Str cds = bench.double_strs_at[i];
                    int64_t cv = 0;
                    uint64_t cuv = 0;
                    double cdv = 0;
                    bad += !cis.to_i64(&cv) || cv != std::stoll(bench.ints[i]);
                    bad += !cus.to_u64(&cuv) ||
                           cuv != std::stoull(bench.uints[i]);
                    bad += !cds.to_double(&cdv) ||             //-V550
                           cdv != std::stod(bench.doubles[i]); //-V550
                    for (const char* nd : needles) {
                        const std::size_t f = t.find(nd);
                        const std::size_t r = t.rfind(nd);
                        bad += cs.find(nd).offset() != (f == std::string::npos
                                                            ? MYSTR_NPOS
                                                            : (uint32_t)f);
                        bad += cs.find(nd).found() != (f != std::string::npos);
                        bad += cs.rfind(nd).offset() != (r == std::string::npos
                                                             ? MYSTR_NPOS
                                                             : (uint32_t)r);
                        bad += cs.find_char(nd[0]).found() !=
                               (t.find(nd[0]) != std::string::npos);
                        bad += cs.find_from(mystr::Pos(mystr_pos(1)), nd)
                                   .found() !=
                               (t.find(nd, 1) != std::string::npos);
                        bad += cs.contains(nd) !=
                               (t.find(nd) != std::string::npos);
                    }
                    bad += cs.find_any(":;").offset() !=
                           (uint32_t)t.find_first_of(":;");
                    bad += cs.rfind_any(":;").offset() !=
                           (uint32_t)t.find_last_of(":;");
                    if (i > 0) {
                        // p is the previous string: compare it as such.
                        bad += (mystr::Str(p).compare(cs) < 0) !=
                               (bench.pieces[i - 1].compare(t) < 0);
                        const std::string& u = bench.pieces[i - 1];
                        const mystr::Str cp = bench.strs_at[i - 1];
                        bad += (cp < cs) != (u < t);
                        bad += (cp <= cs) != (u <= t);
                        bad += (cp > cs) != (u > t);
                        bad += (cp >= cs) != (u >= t);
                        bad += (cp == cs) != (u == t);
                        bad += (cp != cs) != (u != t);
                    }
                    const mystr::View cvw = cs.view();
                    bad += sv(cvw) != std::string_view(t);
                    // padded_strs is a MyStr set, not a Str set: the class
                    // is made over each pointer.
                    const mystr::Str cps = bench.padded_strs_at[i];
                    bad += sv(cps.trim()) !=
                           std_trim(bench.padded[i], true, true);
                    bad += sv(cps.trim_left()) !=
                           std_trim(bench.padded[i], true, false);
                    bad += sv(cps.trim_right()) !=
                           std_trim(bench.padded[i], false, true);
                    const mystr::Str csub = cs.substr(
                        sa,
                        mystr::Pos(mystr_pos(2)),
                        (uint32_t)bench.piece_size / 2);
                    bad += !same(
                        csub, t.substr(2, (std::size_t)bench.piece_size / 2));
                }
                bad += !same(
                    mystr_replace_all(a, s, mystr_this("xx"), mystr_with("y")),
                    std_replace_all(t, "xx", "y"));
                bad += !same(
                    mystr_replace_all(a, s, mystr_this("k"), mystr_with("key")),
                    std_replace_all(t, "k", "key"));
                bad += !same(
                    mystr_replace_first(a, s, mystr_this(":"), mystr_with("=")),
                    std_replace_first(t, ":", "="));
                bad += !same(
                    mystr_replace_char(
                        a, s, mystr_this_char('x'), mystr_with_char('y')),
                    std_replace_char(t, 'x', 'y'));
                const char* seps[] = {":", "#", "x", "xx"};
                check_step("seps");
                for (const char* sep : seps) {
                    MyCut cc;
                    const std::string_view tv2 = t;
                    const uint32_t f = mystr_cut(s, sep, &cc);
                    bad += cut_sum(f, cc.before, cc.after) !=
                           std_cut_sum(tv2, tv2.find(sep), std::strlen(sep));
                    const uint32_t rf = mystr_rcut(s, sep, &cc);
                    bad += cut_sum(rf, cc.before, cc.after) !=
                           std_cut_sum(tv2, tv2.rfind(sep), std::strlen(sep));
                    bad += sv(mystr_trim_prefix(s, sep)) !=
                           std_trim_prefix(t, sep);
                    bad += sv(mystr_trim_suffix(s, sep)) !=
                           std_trim_suffix(t, sep);
                    bad += mystr_find_not_any(s, sep).v !=
                           (uint32_t)t.find_first_not_of(sep);
                    bad += mystr_rfind_any(s, sep).v !=
                           (uint32_t)t.find_last_of(sep);
                    bad += mystr_rfind_not_any(s, sep).v !=
                           (uint32_t)t.find_last_not_of(sep);
                }
                bad += sv(mystr_trim_chars(ps, " \n")) !=
                       std_trim_set(bench.padded[i], " \n");
                const char* folded[] = {":X", "XXY", "K", "Q", "XX", "XY"};
                check_step("folded");
                for (const char* nd : folded) {
                    bad += mystr_find_nocase(s, nd).v !=
                           (uint32_t)std_find_nocase(t, nd);
                    bad += mystr_starts_with_nocase(s, nd) !=
                           (uint32_t)std_starts_with_nocase(t, nd);
                    bad += mystr_ends_with_nocase(s, nd) !=
                           (uint32_t)std_ends_with_nocase(t, nd);
                }
                check_step("tails");
                // The rows time these needles: a hit (the pieces end in
                // "xx") and a miss.
                const char* const tails[] = {"XX", "XY"};
                for (const char* tail : tails) {
                    bad += mystr_ends_with_nocase(s, tail) !=
                           (uint32_t)std_ends_with_nocase(t, tail);
                }
                bad += mystr_rfind_any(s, ":;").v !=
                       (uint32_t)t.find_last_of(":;");
                check_step("block 3869");
                {
                    uint32_t wn = 0;
                    MyStrView* w = mystr_fields(a, bench.word_strs_at[i], &wn);
                    std::vector<std::string_view> want_w;
                    const std::string_view ws = bench.words[i];
                    for (std::size_t k = 0; k < ws.size();) {
                        while (k < ws.size() && std_is_space(ws[k])) {
                            ++k;
                        }
                        const std::size_t st = k;
                        while (k < ws.size() && !std_is_space(ws[k])) {
                            ++k;
                        }
                        if (k > st) {
                            want_w.push_back(ws.substr(st, k - st));
                        }
                    }
                    bad += w == NULL || wn != want_w.size();
                    for (uint32_t k = 0;
                         w != NULL && k < wn && k < want_w.size();
                         ++k) {
                        bad += sv(w[k]) != want_w[k];
                    }
                    uint32_t ln = 0;
                    MyStrView* l = mystr_lines(a, bench.line_strs_at[i], &ln);
                    std::vector<std::string_view> want_l;
                    const std::string_view ls = bench.lines[i];
                    for (std::size_t pos = 0; pos < ls.size();) {
                        std::size_t e = ls.find('\n', pos);
                        e = e == std::string_view::npos ? ls.size() : e;
                        want_l.push_back(ls.substr(pos, e - pos));
                        pos = e + 1;
                    }
                    bad += l == NULL || ln != want_l.size();
                    for (uint32_t k = 0;
                         l != NULL && k < ln && k < want_l.size();
                         ++k) {
                        bad += sv(l[k]) != want_l[k];
                    }
                    uint32_t pn = 0;
                    uint32_t in = 0;
                    MyStr** pstr = mystr_split_strs(a, csv_s, ",", &pn, 0);
                    MyStr** istr = mystr_split_strs(
                        a, csv_s, ",", &in, MYSTR_SPLIT_INTERN);
                    bad += pstr == NULL || istr == NULL ||
                           pn != want_parts.size() || in != want_parts.size();
                    for (uint32_t k = 0; pstr != NULL && istr != NULL &&
                                         k < pn && k < want_parts.size();
                         ++k) {
                        bad += mystr_sv(pstr[k]) != want_parts[k];
                        bad += mystr_sv(istr[k]) != want_parts[k];
                    }
                }
                check_step("batch B");
                // Batch B, each against the std code its row times.
                bad += mystr_utf8_valid(s) != (uint32_t)std_utf8_valid(t);
                bad += mystr_utf8_len(s) != (uint32_t)std_utf8_len(t);
                bad += !same(mystr_to_hex(a, s), std_to_hex(t));
                bad += !same(mystr_from_hex(a, bench.hex_strs_at[i]), t);
                bad += !same(mystr_escape_json(a, s), std_escape_json(t));
                bad += !same(mystr_escape_json(a, ps),
                             std_escape_json(bench.padded[i]));
                bad += !same(mystr_unescape_json(a, bench.json_strs_at[i]),
                             std_unescape_json(bench.jsons[i]));
                bad += std_unescape_json(bench.jsons[i]) != bench.padded[i];
                bad += !same(
                    mystr_pad_left(a, s, mystr_width((uint32_t)sz + 8), ' '),
                    std_pad_left(t, (std::size_t)sz + 8, ' '));
                bad += !same(mystr_repeat(a, s, 4), std_repeat(t, 4));
                if (i > 0) {
                    bad += mystr_cmp_natural(p, s) !=
                           std_cmp_natural(bench.pieces[i - 1], t);
                }
                check_step("batch C");
                // Batch C, each against the std code its row times.
                bad += !same(mystr_to_base64(a, s), std_to_base64(t));
                bad += !same(mystr_from_base64(a, bench.b64_strs_at[i]), t);
                bad += std_from_base64(bench.b64s[i]) != t;
                bad += !same(mystr_url_encode(a, s), std_url_encode(t));
                bad += !same(mystr_url_decode(a, bench.url_strs_at[i]), t);
                bad += std_url_decode(bench.urls[i]) != t;
                if (i > 0) {
                    bad += mystr_edit_distance(a, p, s) !=
                           std_edit_distance(bench.pieces[i - 1], t);
                }
                bad += !same(mystr_wrap(a, bench.word_strs_at[i], 20),
                             std_wrap(bench.words[i], 20));
                bad += !same(mystr_reverse(a, s),
                             std::string(t.rbegin(), t.rend()));
#endif
                p = s;
                s = mystr_next(bench.strs, s);
                is = mystr_next(bench.int_strs, is);
                us = mystr_next(bench.uint_strs, us);
                ds = mystr_next(bench.double_strs, ds);
                ps = mystr_next(bench.padded_strs, ps);
                csv_s = mystr_next(bench.csv_strs, csv_s);
            }
            bad += s != NULL; // the walk ends where the strings do
            check_step("join");
            // join, against the std loop.
            const MyStr* j = mystr_join(a, bench.join_parts, 8, ", ");
            std::string jw;
            for (std::size_t k = 0; k < 8; ++k) {
                jw += (k != 0 ? ", " : "") + bench.pieces[k];
            }
            bad += !mystr_ok(j) || jw != mystr_sv(j);
            check_step("map rows");
            bad += map_rows_agree(bench, 300);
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
    }
    mymem_arena_clear(a);

#ifdef HAVE_STRING_VIEW
    check_step("The text split by space: the same pieces, in the same order,");
    // The text split by space: the same pieces, in the same order, on both
    // sides, and one string per distinct word when interned.
    if (shakespeare_ok()) {
        const std::string& t = shakespeare_text();
        MyArena* big = mymem_arena_create(shakespeare_arena_bytes() * 2);
        if (big == NULL) {
            std::fprintf(stderr, "  no room for the text check\n");
            ++fails;
        } else {
            const MyStr* ms = shakespeare_load(big);
            std::vector<std::string> kept;
            (void)shake_pieces_std(t, kept);
            std::unordered_set<std::string> seen;
            (void)shake_interned_std(t, seen);
            uint32_t count = 0;
            uint32_t icount = 0;
            MyStr** plain = ms != NULL
                                ? mystr_split_strs(big, ms, " ", &count, 0)
                                : NULL;
            MyStr** uniq = ms != NULL
                               ? mystr_split_strs(
                                     big, ms, " ", &icount, MYSTR_SPLIT_INTERN)
                               : NULL;
            bool same = plain != NULL && uniq != NULL && count == kept.size() &&
                        icount == kept.size();
            std::unordered_set<const MyStr*> distinct;
            for (uint32_t k = 0; same && k < count; ++k) {
                same = mystr_len(plain[k]) == kept[k].size() && //-V522
                       std::memcmp(mystr_cstr(plain[k]),
                                   kept[k].data(),
                                   kept[k].size()) == 0 &&
                       mystr_eq(uniq[k], plain[k]) != 0; //-V522
                distinct.insert(uniq[k]);
            }
            if (!same || distinct.size() != seen.size()) {
                std::fprintf(stderr,
                             "  shakespeare split: mystr and std disagree\n");
                ++fails;
            }
            mymem_arena_destroy(big);
        }
        Bench bench(8, 1);
        fails += shake_results_differ(bench);
    }
#endif
    mymem_arena_destroy(a);
    return fails;
}

} // namespace

// True when `label` contains any of the `|`-separated pieces of `only`.
static bool label_has_any(const char* label, const char* only) {

    const char* piece = only;
    while (*piece != '\0') {
        const char* bar = std::strchr(piece, '|');
        const size_t n = bar != NULL ? (size_t)(bar - piece)
                                     : std::strlen(piece);
        if (n > 0 && std::string(label).find(std::string(piece, n)) !=
                         std::string::npos) {
            return true;
        }
        piece += n + (bar != NULL ? 1 : 0);
    }
    return false;
}

// The whole benchmark. Both programs' main() (at the end) call it.
int bench_main(int argc, char** argv) {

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

    bool checks = false;
    long reps = 50000;
    const char* only = NULL; // --only TEXT: just the rows whose label has it
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--checks") == 0) {
            checks = true;
        } else if (std::strcmp(argv[i], "--only") == 0 && i + 1 < argc) {
            only = argv[++i];
        } else if (std::strcmp(argv[i], "--quick") == 0) {
            reps /= 2;
        } else {
            reps = std::strtol(argv[i], (char**)NULL, 10);
            if (reps <= 0) {
                std::fprintf(stderr,
                             "usage: %s [--checks] [--quick] [--only "
                             "TEXT[|TEXT...]] [reps]\n",
                             argv[0]);
                return 2;
            }
        }
    }

    if (checks) {
        return run_checks();
    }

    const Row rows[] = {
        {"builder vs +=", appends_mystr, appends_std, 0},
        {"builder (reserved) vs += (reserved)",
         appends_reserved_mystr,
         appends_reserved_std,
         0},
        {"new vs std::string", news_mystr, news_std, 0},
        {"new vs std::string [Str]", news_cpp, news_std, 0},
        {"push_str vs string()", from_cstr_mystr, from_cstr_std, 0},
        {"fmt vs snprintf", fmt_mystr, snprintf_std, 0},
#ifdef HAVE_STD_FORMAT
        {"fmt vs std::format", fmt_mystr, format_std, 0},
#endif
        {"from_i64 vs to_string", to_string_mystr, to_string_std, 0},
        {"from_i32 vs to_string", to_string_i32_mystr, to_string_i32_std, 0},
        {"from_u32 vs to_string", to_string_u32_mystr, to_string_u32_std, 0},
        {"len vs size() (in cache)", len_mystr, len_std, 0},
        {"len vs size() (in cache) [Str]", len_cpp, len_std, 0},
        {"eq vs ==", eq_mystr, eq_std, 0},
        {"eq vs == [Str]", eq_cpp, eq_std, 0},
        {"cmp vs compare", cmp_mystr, cmp_std, 0},
        {"cmp vs compare [Str]", cmp_cpp, cmp_std, 0},
        {"cmp (operator<) vs compare [Str]", cmp_op_cpp, cmp_std, 0},
        {"hash vs std::hash", hash_mystr, hash_std, 0},
        {"hash vs std::hash [Str]", hash_cpp, hash_std, 0},
        {"sort (std::sort+cmp) vs std::sort", sort_inline_mystr, sort_std, 0},
        {"sort (mystr_sort) vs std::sort", sort_mystr, sort_std, 0},
        {"sort (qsort) vs std::sort", sort_qsort_mystr, sort_std, 0},
        {"sort_desc vs std::sort greater", sort_desc_mystr, sort_desc_std, 0},
        {"sort_by (custom cmp) vs std::sort(cmp)",
         sort_by_mystr,
         sort_by_std,
         0},
        {"intern vs std::unordered_set",
         intern_multi_mystr,
         intern_multi_std,
         0},
        {"read file vs std::string", readfile_mystr, readfile_std, 20},
#ifdef HAVE_STRING_VIEW
        {"shakespeare load+split (space) vs std::string",
         shake_load_split_mystr,
         shake_load_split_std,
         1},
        {"shakespeare load+split (space) vs std::string [Str]",
         shake_load_split_cpp,
         shake_load_split_std,
         1},
        {"shakespeare load+split interned vs unordered_set",
         shake_load_interned_mystr,
         shake_load_interned_std,
         1},
        {"shakespeare split to views (space) vs string_view find loop",
         shake_split_views_mystr,
         shake_split_views_std,
         1},
        {"shakespeare split only (space) vs find loop",
         shake_split_mystr,
         shake_split_std,
         1},
        {"shakespeare split only interned vs unordered_set",
         shake_split_interned_mystr,
         shake_split_interned_std,
         1},
#endif
        {"map insert vs unordered_map", map_insert_mystr, map_insert_std, 0},
        {"map find (hit, stored key) vs unordered_map find",
         map_find_hit_mystr,
         map_find_hit_std,
         0},
        {"map find (hit, bytes) vs unordered_map find",
         map_find_hit_view_mystr,
         map_find_hit_std,
         0},
        {"map find (miss) vs unordered_map find",
         map_find_miss_mystr,
         map_find_miss_std,
         0},
        {"map remove vs unordered_map erase",
         map_remove_mystr,
         map_remove_std,
         0},
        {"map iterate vs unordered_map iterate",
         map_iter_mystr,
         map_iter_std,
         0},
#ifdef HAVE_STRING_VIEW
        {"shakespeare map insert vs unordered_map",
         shake_map_insert_mystr,
         shake_map_insert_std,
         1},
        {"shakespeare map find (hit, stored key) vs unordered_map",
         shake_map_find_hit_mystr,
         shake_map_find_hit_std,
         1},
        {"shakespeare map find (hit, bytes) vs unordered_map",
         shake_map_find_hit_view_mystr,
         shake_map_find_hit_std,
         1},
        {"shakespeare map find (miss) vs unordered_map",
         shake_map_find_miss_mystr,
         shake_map_find_miss_std,
         1},
        {"shakespeare map iterate vs unordered_map",
         shake_map_iter_mystr,
         shake_map_iter_std,
         1},
#endif
        {"write file vs std::string", writefile_mystr, writefile_std, 20},
        {"find (hit) vs find", find_hit_mystr, find_hit_std, 0},
        {"ends_with (hit) vs ends_with [Str]",
         ends_with_hit_cpp,
         ends_with_hit_std,
         0},
        {"ends_with (miss) vs ends_with [Str]",
         ends_with_miss_cpp,
         ends_with_miss_std,
         0},
        {"find (hit) vs find [Str]", find_hit_cpp, find_hit_std, 0},
        {"find (miss) vs find", find_miss_mystr, find_miss_std, 0},
        {"find (miss) vs find [Str]", find_miss_cpp, find_miss_std, 0},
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
    // The plain rfind_any rows are with the string_view rows, below.
#ifdef HAVE_STRING_VIEW
        {"rfind_any (hit) vs find_last_of [Str]",
         rfind_any_hit_cpp,
         rfind_any_hit_std,
         0},
        {"rfind_any (miss) vs find_last_of [Str]",
         rfind_any_miss_cpp,
         rfind_any_miss_std,
         0},
#endif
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
        {"count (same find loop on mystr) vs find loop",
         count_loop_mystr,
         count_loop_std,
         0},
        {"eq_cstr vs == const char*", eq_cstr_mystr, eq_cstr_std, 0},
        {"eq_nocase vs std::equal", eq_nocase_mystr, eq_nocase_std, 0},
        {"cmp_nocase vs lexicographical_compare",
         cmp_nocase_mystr,
         cmp_nocase_std,
         0},
        {"cmp_natural vs digit-run compare",
         cmp_natural_mystr,
         cmp_natural_std,
         0},
        {"substr vs substr", substr_mystr, substr_std, 0},
        {"join vs reserve+append", join_mystr, join_std, 0},
        {"to_upper vs std::transform", to_upper_mystr, to_upper_std, 0},
        {"to_lower vs std::transform", to_lower_mystr, to_lower_std, 0},
        {"to_i64 vs stoll", to_i64_stoll_mystr, to_i64_stoll_std, 0},
        {"to_i64 vs stoll [Str]", to_i64_stoll_cpp, to_i64_stoll_std, 0},
        {"to_u64 vs stoull", to_u64_stoull_mystr, to_u64_stoull_std, 0},
        {"to_u64 vs stoull [Str]", to_u64_stoull_cpp, to_u64_stoull_std, 0},
        {"to_double vs stod", to_double_stod_mystr, to_double_stod_std, 0},
#ifdef HAVE_STRING_VIEW
        {"to_i64 vs from_chars",
         to_i64_from_chars_mystr,
         to_i64_from_chars_std,
         0},
        {"to_i64 vs from_chars [Str]",
         to_i64_from_chars_cpp,
         to_i64_from_chars_std,
         0},
        {"to_u64 vs from_chars",
         to_u64_from_chars_mystr,
         to_u64_from_chars_std,
         0},
        {"to_u64 vs from_chars [Str]",
         to_u64_from_chars_cpp,
         to_u64_from_chars_std,
         0},
        {"view_to_i64 vs from_chars", view_to_i64_mystr, view_to_i64_std, 0},
        {"view_to_u64 vs from_chars", view_to_u64_mystr, view_to_u64_std, 0},
#ifdef HAVE_FROM_CHARS_DOUBLE
        {"to_double vs from_chars",
         to_double_from_chars_mystr,
         to_double_from_chars_std,
         0},
        {"view_to_double vs from_chars",
         view_to_double_mystr,
         view_to_double_std,
         0},
#endif
        {"sub vs string_view::substr", sub_mystr, sub_std, 0},
        {"sub vs string_view::substr [Str]", sub_view_cpp, sub_std, 0},
        {"view_sub vs string_view::substr", view_sub_mystr, view_sub_std, 0},
        {"trim vs string_view trim", trim_mystr, trim_std, 0},
        {"trim (same find_first_not_of loop on mystr) vs string_view trim",
         trim_loop_mystr,
         trim_loop_std,
         0},
        {"trim vs string_view trim [Str]", trim_cpp, trim_std, 0},
        {"trim_left vs string_view trim", trim_left_mystr, trim_left_std, 0},
        {"trim_left vs string_view trim [Str]",
         trim_left_cpp,
         trim_left_std,
         0},
        {"trim_right vs string_view trim", trim_right_mystr, trim_right_std, 0},
        {"trim_right vs string_view trim [Str]",
         trim_right_cpp,
         trim_right_std,
         0},
        {"view_trim vs string_view trim", view_trim_mystr, view_trim_std, 0},
        {"from_view vs string(string_view)", from_view_mystr, from_view_std, 0},
        {"intern_view vs unordered_set", intern_view_mystr, intern_view_std, 0},
        {"split vs string_view split", split_mystr, split_std, 0},
        {"split_next vs find loop", split_next_mystr, split_next_std, 0},
        {"replace_all (shrink) vs find/append",
         replace_all_shrink_mystr,
         replace_all_shrink_std,
         0},
        {"replace_all (grow) vs find/append",
         replace_all_grow_mystr,
         replace_all_grow_std,
         0},
        {"replace_first vs find/replace",
         replace_first_mystr,
         replace_first_std,
         0},
        {"replace_char vs std::replace",
         replace_char_mystr,
         replace_char_std,
         0},
        {"cut (hit) vs find + views", cut_hit_mystr, cut_hit_std, 0},
        {"cut (miss) vs find + views", cut_miss_mystr, cut_miss_std, 0},
        {"rcut (hit) vs rfind + views", rcut_hit_mystr, rcut_hit_std, 0},
        {"rcut (miss) vs rfind + views", rcut_miss_mystr, rcut_miss_std, 0},
        {"fields vs string_view loop", fields_mystr, fields_std, 0},
        {"lines vs string_view loop", lines_mystr, lines_std, 0},
        {"trim_prefix (hit) vs compare",
         trim_prefix_hit_mystr,
         trim_prefix_hit_std,
         0},
        {"trim_prefix (miss) vs compare",
         trim_prefix_miss_mystr,
         trim_prefix_miss_std,
         0},
        {"trim_suffix (hit) vs compare",
         trim_suffix_hit_mystr,
         trim_suffix_hit_std,
         0},
        {"trim_suffix (miss) vs compare",
         trim_suffix_miss_mystr,
         trim_suffix_miss_std,
         0},
        {"trim_chars vs find_first/last_not_of",
         trim_chars_mystr,
         trim_chars_std,
         0},
        {"find_not_any (hit) vs find_first_not_of",
         find_not_any_hit_mystr,
         find_not_any_hit_std,
         0},
        {"find_not_any (miss) vs find_first_not_of",
         find_not_any_miss_mystr,
         find_not_any_miss_std,
         0},
        {"rfind_any (hit) vs find_last_of",
         rfind_any_hit_mystr,
         rfind_any_hit_std,
         0},
        {"rfind_any (miss) vs find_last_of",
         rfind_any_miss_mystr,
         rfind_any_miss_std,
         0},
        {"rfind_not_any (hit) vs find_last_not_of",
         rfind_not_any_hit_mystr,
         rfind_not_any_hit_std,
         0},
        {"rfind_not_any (miss) vs find_last_not_of",
         rfind_not_any_miss_mystr,
         rfind_not_any_miss_std,
         0},
        {"find_nocase (hit) vs std::search",
         find_nocase_hit_mystr,
         find_nocase_hit_std,
         0},
        {"find_nocase (miss) vs std::search",
         find_nocase_miss_mystr,
         find_nocase_miss_std,
         0},
        {"starts_with_nocase (hit) vs std::equal",
         starts_with_nocase_hit_mystr,
         starts_with_nocase_hit_std,
         0},
        {"starts_with_nocase (miss) vs std::equal",
         starts_with_nocase_miss_mystr,
         starts_with_nocase_miss_std,
         0},
        {"ends_with_nocase (hit) vs std::equal",
         ends_with_nocase_hit_mystr,
         ends_with_nocase_hit_std,
         0},
        {"ends_with_nocase (miss) vs std::equal",
         ends_with_nocase_miss_mystr,
         ends_with_nocase_miss_std,
         0},
        {"split_strs vs vector<string>", split_strs_mystr, split_strs_std, 0},
        {"split_strs intern vs unordered_set",
         split_strs_intern_mystr,
         split_strs_intern_std,
         0},
        {"reverse vs string(rbegin, rend)", reverse_mystr, reverse_std, 0},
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
    uint64_t sink = 0; // the sum of all the work, so nothing is optimised away
    const Clock clock;
    make_big_file(); // the binary file the whole-file rows read and write
    std::printf("string functions vs std::string, ns per call, %ld calls, "
                "best of %d\n",
                reps,
                tries);
    for (std::size_t sz = 0; sz < sizeof sizes / sizeof sizes[0]; ++sz) {
        Bench bench(sizes[sz].bytes, reps);
        // A filter that skips a size names no rows and only confuses: every
        // size is timed for the named rows.
        std::printf("\n--- pieces of %ld bytes (%s) ---\n",
                    sizes[sz].bytes,
                    sizes[sz].label);
        std::printf(
            "%-24s %12s %12s %10s\n", "operation", "mystr", "std", "speedup");
        for (std::size_t r = 0; r < nrow; ++r) {
            if (only != NULL && !label_has_any(rows[r].label, only)) {
                continue;
            }
            const bool file_row = std::strncmp(
                                      rows[r].label, "shakespeare", 11) == 0;
#ifdef HAVE_STRING_VIEW
            const bool no_file = !shakespeare_ok();
#else
            const bool no_file = true; // the file rows need C++17
#endif
            if (file_row && (sz != 0 || no_file)) {
                continue; // one size is enough: the file is the same
            }
            const long calls = rows[r].calls != 0 ? rows[r].calls : reps;
            const uint64_t before = sink;
            double m = 0;
            double s = 0;
            // Interleaved for every row, the file rows (one call a run, each
            // tens of ms) and the rest alike (see ns_per_unit_paired): timing
            // all the mystr runs and then all the std runs lets any drift over
            // the row (a frequency step, the input warming in cache) land on
            // one side. A pair per run puts both sides under the same
            // conditions, which is what makes a 5% difference mean something.
            ns_per_unit_paired(
                clock,
                [&] { return rows[r].mystr(bench, calls); },
                [&] { return rows[r].std_side(bench, calls); },
                calls,
                tries,
                &m,
                &s,
                &sink);
            std::printf("%-24s %12.1f %12.1f %9.2fx\n",
                        rows[r].label,
                        m,
                        s,
                        m > 0 ? s / m : 0.0);
            // The sub-nanosecond truth behind a 1.0 ns row: one decimal
            // cannot show a 4% difference, and rounding makes a tie look
            // like a loss.
            if (m < 2.0 && s < 2.0) {
                std::printf("%-24s %12.3f %12.3f %9.3fx\n",
                            "(ns, 3 dp)",
                            m,
                            s,
                            m > 0 ? s / m : 0.0);
            }
            // Each row as it lands: piped (to a log or tee) stdout is fully
            // buffered, so without this nothing shows until the program exits.
            std::fflush(stdout);
            if (file_row &&
                rows[r].mystr(bench, 1) != rows[r].std_side(bench, 1)) {
                std::fprintf(
                    stderr, "  %s: the two sides disagree\n", rows[r].label);
                ++fails;
            }
            if (rows[r].mystr(bench, calls) == 0 ||
                rows[r].std_side(bench, calls) == 0 || sink == before) {
                std::fprintf(
                    stderr, "  %s: a side produced no result\n", rows[r].label);
                ++fails;
            }
        }
    }
    std::printf("\n(sink %llu)\n", (unsigned long long)sink);
    std::remove(big_file());
    std::remove(out_file());
    return fails;
}

#if defined(MYSTR_STR_VS_STD)
// str_vs_std_bench: mystr::Str against std::string, on its own: this
// harness, built a second time (CMake defines MYSTR_STR_VS_STD), restricted
// to the rows labelled [Str] and the shakespeare rows. A separate program so
// it can run alone, pinned to its own core (the convention: this one on core
// 2, every other test and bench on cores 0 and 1), while the rest run at the
// same time. Same arguments as mystr_bench_test (--checks, --quick, calls);
// --checks runs every check.
int main(int argc, char** argv) {

    std::vector<char*> args(argv, argv + argc);
    static char only[] = "--only";
    static char label[] = "[Str]|shakespeare";
    bool checks = false;
    for (int i = 1; i < argc; ++i) {
        checks = checks || std::strcmp(argv[i], "--checks") == 0;
    }
    if (!checks) {
        args.push_back(only);
        args.push_back(label);
    }
    return bench_main((int)args.size(), args.data());
}
#else
int main(int argc, char** argv) { return bench_main(argc, argv); }
#endif
