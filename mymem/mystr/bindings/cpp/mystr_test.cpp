// mystr_test.cpp - mystr::Str and its members, each against the C function it
// wraps and against std::string, plus the null and edge rules the header
// promises. Static_assert cases cover what a compile can: conversion, size.
#include "mymem.hpp"
#include "mystr.hpp"
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace {

int failures = 0;
int checks = 0;

// MYSTR_TEST_TRACE=1 prints each check as it passes, so a crash says where.
void trace(int n, const char* cond) {

#ifdef _MSC_VER
    char* buf = NULL;
    std::size_t len = 0;
    if (_dupenv_s(&buf, &len, "MYSTR_TEST_TRACE") != 0 || buf == NULL) {
        return;
    }
    std::free(buf);
#else
    if (std::getenv("MYSTR_TEST_TRACE") == NULL) {
        return;
    }
#endif
    std::fprintf(stderr, "  ok %d: %s\n", n, cond);
}

#define EXPECT(cond)                                                           \
    do {                                                                       \
        ++checks;                                                              \
        const bool ok_ = (cond);                                               \
        trace(checks, #cond);                                                  \
        if (!ok_) {                                                            \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #cond);     \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

// The class adds nothing to the C values it wraps, and C code keeps taking
// them by their C types.
static_assert(sizeof(mystr::Str) == sizeof(const MyStr*), "Str is one pointer");
static_assert(std::is_trivially_copyable<mystr::View>::value, "View copies");
static_assert(alignof(mystr::Str) == alignof(const MyStr*), "Str is a pointer");
static_assert(sizeof(mystr::Pos) == sizeof(MyPos), "Pos is one word");
static_assert(sizeof(mystr::View) == sizeof(MyStrView), "View is two words");
static_assert(std::is_trivially_copyable<mystr::Str>::value, "copyable");
static_assert(std::is_trivially_destructible<mystr::Str>::value, "no dtor");
static_assert(std::is_trivially_copyable<mystr::Pos>::value, "copyable");
static_assert(std::is_trivially_copyable<mystr::View>::value, "copyable");
static_assert(std::is_convertible<mystr::Str, const MyStr*>::value, "C takes");
static_assert(std::is_convertible<const MyStr*, mystr::Str>::value, "C gives");
static_assert(std::is_convertible<MyInterned, mystr::Str>::value, "interned");
static_assert(std::is_convertible<mystr::Pos, MyPos>::value, "C takes");
static_assert(std::is_convertible<MyPos, mystr::Pos>::value, "C gives");
static_assert(std::is_convertible<mystr::View, MyStrView>::value, "C takes");
static_assert(std::is_convertible<MyStrView, mystr::View>::value, "C gives");

// Nothing here throws: every member of every class is noexcept, so a caller's
// own noexcept function can use them. Checked on a const object, which also
// proves each one is callable through a const reference (const-correct).
template <typename T> using Cr = const T&;
static_assert(std::is_nothrow_default_constructible<mystr::Str>::value, "");
static_assert(std::is_nothrow_copy_constructible<mystr::Str>::value, "");
static_assert(std::is_nothrow_copy_assignable<mystr::Str>::value, "");
static_assert(std::is_nothrow_constructible<mystr::Str, const MyStr*>::value,
              "");
static_assert(std::is_nothrow_constructible<mystr::Str, MyInterned>::value, "");
static_assert(std::is_nothrow_default_constructible<mystr::View>::value, "");
static_assert(std::is_nothrow_constructible<mystr::View, MyStrView>::value, "");
static_assert(std::is_nothrow_copy_constructible<mystr::View>::value, "");
static_assert(std::is_nothrow_default_constructible<mystr::Pos>::value, "");
static_assert(std::is_nothrow_constructible<mystr::Pos, MyPos>::value, "");
static_assert(std::is_nothrow_copy_constructible<mystr::Pos>::value, "");

// A const Str, View and Pos are enough for every reader; the types they hand
// back are const (a string is immutable once made).
static_assert(std::is_same<decltype(std::declval<Cr<mystr::Str>>().get()),
                           const MyStr*>::value,
              "get() is const MyStr*");
static_assert(std::is_same<decltype(std::declval<Cr<mystr::Str>>().c_str()),
                           const char*>::value,
              "c_str() is const char*");
static_assert(std::is_same<decltype(std::declval<Cr<mystr::View>>().data()),
                           const uchar*>::value,
              "data() is const uchar*");
static_assert(std::is_same<decltype(std::declval<Cr<mystr::View>>().begin()),
                           const uchar*>::value,
              "begin() is const uchar*");
static_assert(
    std::is_same<decltype(mystr::Str::empty_string()), const MyStr*>::value,
    "the failed string is const");

#define NX(expr) static_assert(noexcept(expr), "not noexcept: " #expr)
NX(std::declval<Cr<mystr::Str>>().get());
NX(std::declval<Cr<mystr::Str>>().ok());
NX(std::declval<Cr<mystr::Str>>().size());
NX(std::declval<Cr<mystr::Str>>().length());
NX(std::declval<Cr<mystr::Str>>().empty());
NX(std::declval<Cr<mystr::Str>>().c_str());
NX(std::declval<Cr<mystr::Str>>().hash());
NX(std::declval<Cr<mystr::Str>>().compare(mystr::Str()));
NX(std::declval<Cr<mystr::Str>>() == mystr::Str());
NX(std::declval<Cr<mystr::Str>>() != "x");
NX(std::declval<Cr<mystr::Str>>() < mystr::Str());
NX(std::declval<Cr<mystr::Str>>().find("x"));
NX(std::declval<Cr<mystr::Str>>().find_from(mystr::Pos(), "x"));
NX(std::declval<Cr<mystr::Str>>().rfind("x"));
NX(std::declval<Cr<mystr::Str>>().find_char('x'));
NX(std::declval<Cr<mystr::Str>>().rfind_char('x'));
NX(std::declval<Cr<mystr::Str>>().find_any("x"));
NX(std::declval<Cr<mystr::Str>>().rfind_any("x"));
NX(std::declval<Cr<mystr::Str>>().contains("x"));
NX(std::declval<Cr<mystr::Str>>().starts_with("x"));
NX(std::declval<Cr<mystr::Str>>().ends_with("x"));
NX(std::declval<Cr<mystr::Str>>().view());
NX(std::declval<Cr<mystr::Str>>().sub(mystr::Pos(), 1));
NX(std::declval<Cr<mystr::Str>>().trim());
NX(std::declval<Cr<mystr::Str>>().trim_left());
NX(std::declval<Cr<mystr::Str>>().trim_right());
NX(std::declval<Cr<mystr::Str>>().substr(nullptr, mystr::Pos(), 1));
NX(std::declval<Cr<mystr::Str>>().replace_all(nullptr, "a", "b"));
NX(std::declval<Cr<mystr::Str>>().to_i64(nullptr));
NX(std::declval<Cr<mystr::Str>>().to_u64(nullptr));
NX(std::declval<Cr<mystr::Str>>().to_double(nullptr));
NX(mystr::Str::make(nullptr, "x"));
NX(mystr::Str::make_n(nullptr, "x", 1));
NX(mystr::Str::make_exact(nullptr, "x", 1));
NX(mystr::Str::from_i64(nullptr, 1));
NX(mystr::Str::from_u64(nullptr, 1));
NX(mystr::Str::format(nullptr, "%d", 1));
NX(mystr::Str::empty_string());
NX(mystr::concat(nullptr, mystr::Str(), mystr::Str()));
NX(std::declval<Cr<mystr::View>>().data());
NX(std::declval<Cr<mystr::View>>().size());
NX(std::declval<Cr<mystr::View>>().length());
NX(std::declval<Cr<mystr::View>>().empty());
NX(std::declval<Cr<mystr::View>>().begin());
NX(std::declval<Cr<mystr::View>>().end());
NX(std::declval<Cr<mystr::View>>().substr(1));
NX(std::declval<Cr<mystr::View>>() == mystr::View());
NX(std::declval<Cr<mystr::View>>() != mystr::View());
NX(std::declval<Cr<mystr::View>>().compare(mystr::View()));
NX(std::declval<Cr<mystr::View>>() < mystr::View());
NX(std::declval<Cr<mystr::View>>().starts_with(mystr::View()));
NX(std::declval<Cr<mystr::View>>().ends_with(mystr::View()));
NX(std::declval<Cr<mystr::View>>().contains(mystr::View()));
NX(std::declval<Cr<mystr::View>>().find(mystr::View()));
NX(std::declval<Cr<mystr::View>>().make_copy(nullptr));
NX(static_cast<MyStrView>(std::declval<Cr<mystr::View>>()));
NX(std::declval<Cr<mystr::Pos>>().found());
NX(std::declval<Cr<mystr::Pos>>().none());
NX(std::declval<Cr<mystr::Pos>>().offset());
NX(std::declval<Cr<mystr::Pos>>() == mystr::Pos());
NX(std::declval<Cr<mystr::Pos>>() != mystr::Pos());
NX(static_cast<MyPos>(std::declval<Cr<mystr::Pos>>()));
#undef NX

std::string_view sv(mystr::View v) {

    return std::string_view((const char*)v.data(), v.size());
}

// One string, every member, against the C call and the std call it stands
// for. `t` is the same bytes as `s`.
void check_string(const mystr::Str s, const std::string& t) {

    EXPECT(s.ok());
    EXPECT(s.size() == mystr_len(s));
    EXPECT(s.length() == s.size()); // std::string's name, same read
    EXPECT(s.size() == t.size());
    EXPECT(s.empty() == t.empty());
    EXPECT(std::strcmp(s.c_str(), t.c_str()) == 0);

    // Comparing: the C calls, then the operators against std::string's.
    const mystr::Str u; // null: the empty string to these calls
    EXPECT(u.empty() && u.size() == 0 && u.length() == 0);
    EXPECT(!u.ok()); // never made: the empty string, not a value
    EXPECT(s == s && !(s != s));
    EXPECT(s.compare(s) == 0 && s <= s && s >= s);
    EXPECT((s == t.c_str()) == (t == t.c_str()));
    EXPECT((s != "not this string at all") == (t != "not this string at all"));

    // Searching: offsets are the C ones, and found() is npos's absence.
    const char* needles[] = {"a", "xx", "e", "zzz", "", " "};
    for (const char* nd : needles) {
        const mystr::Pos f = s.find(nd);
        const mystr::Pos r = s.rfind(nd);
        const std::size_t sf = t.find(nd);
        const std::size_t sr = t.rfind(nd);
        EXPECT(f.offset() == mystr_find(s, nd).v);
        EXPECT(r.offset() == mystr_rfind(s, nd).v);
        EXPECT(f.found() == (sf != std::string::npos));
        EXPECT(f.none() == (sf == std::string::npos));
        EXPECT(r.found() == (sr != std::string::npos));
        EXPECT((f == f) && !(f != f));
        EXPECT(s.contains(nd) == (sf != std::string::npos));
        if (*nd != '\0') {
            EXPECT(s.find_from(mystr::Pos(mystr_pos(1)), nd).found() ==
                   (t.find(nd, 1) != std::string::npos));
        }
    }
    for (char c = 'a'; c <= 'c'; ++c) {
        EXPECT(s.find_char(c).found() == (t.find(c) != std::string::npos));
        EXPECT(s.rfind_char(c).found() == (t.rfind(c) != std::string::npos));
        EXPECT(s.find_char(c).offset() == mystr_find_char(s, c).v);
    }
    EXPECT(s.find_any(" ").offset() == (uint32_t)t.find_first_of(" "));
    EXPECT(s.rfind_any(" ").offset() == (uint32_t)t.find_last_of(" "));
    // The C rules: every string starts and ends with the empty string, and
    // contains it.
    EXPECT(s.starts_with("") && s.ends_with("") && s.contains(""));
    // Prefixes and suffixes are C strings: the piece's own std::string ends
    // at its NUL, so a substring is compared through a separate C string.
    const char prefix[] = "the ";
    if (t == "the quick brown fox") {
        EXPECT(s.starts_with(prefix) && s.ends_with("fox"));
        EXPECT(!s.starts_with("fox") && !s.ends_with("the "));
    } else {
        EXPECT(!s.starts_with(prefix) && !s.ends_with("fox"));
    }

    // Views: the same bytes as the C view and a string_view.
    const mystr::View all = s.view();
    EXPECT(sv(all) == std::string_view(t));
    EXPECT(all.begin() == all.data() && all.end() == all.data() + all.size());
    EXPECT(all.empty() == t.empty());
    if (!t.empty()) {
        const mystr::View mid = s.sub(mystr::Pos(mystr_pos(0)), 1);
        EXPECT(mid.size() == 1 && sv(mid) == std::string_view(t).substr(0, 1));
        EXPECT(s.sub(mystr::Pos(mystr_pos(1)), 0).empty());
    }

    // Its hash is the C hash of the same bytes, and repeatable.
    EXPECT(s.hash() == mystr_hash(s));
    EXPECT(s.hash() == s.hash());
}

void check_numbers(MyArena* a) {

    const int64_t values[] = {
        0, 1, -1, 7, -7, 42, -42, 123456789, -123456789, INT64_MAX, INT64_MIN};
    for (int64_t v : values) {
        const mystr::Str s = mystr::Str::from_i64(a, v);
        EXPECT(s.ok());
        EXPECT(s == std::to_string(v).c_str());
        int64_t back = 0;
        EXPECT(s.to_i64(&back));
        EXPECT(back == v);
        // to_u64 refuses a negative and reads a positive.
        uint64_t ub = 0;
        EXPECT(s.to_u64(&ub) == (v >= 0));
        EXPECT(!(v >= 0) || ub == (uint64_t)v);
        mymem_arena_clear(a);
    }
    for (uint64_t v : {0ull, 1ull, 42ull, 18446744073709551615ull}) {
        const mystr::Str s = mystr::Str::from_u64(a, v);
        EXPECT(s.ok() && s == std::to_string(v).c_str());
        uint64_t back = 0;
        EXPECT(s.to_u64(&back) && back == v);
        mymem_arena_clear(a);
    }
    for (double v : {0.5, -1.25, 3.0, 1e10}) {
        const mystr::Str s = mystr::Str::format(a, "%.4f", v);
        EXPECT(s.ok());
        double back = 0;
        EXPECT(s.to_double(&back));
        EXPECT(back == std::stod(s.c_str()));
        mymem_arena_clear(a);
    }
    // A string that is not a whole number, or overflows, is refused, and the
    // output is left alone.
    const mystr::Str notnum = mystr::Str::make(a, "12x");
    int64_t keep = 99;
    EXPECT(!notnum.to_i64(&keep) && keep == 99);
    const mystr::Str space = mystr::Str::make(a, " 12");
    EXPECT(!space.to_i64(&keep) && keep == 99);
    const mystr::Str big = mystr::Str::make(a, "99999999999999999999");
    uint64_t ukeep = 99;
    EXPECT(!big.to_u64(&ukeep) && ukeep == 99);
    mymem_arena_clear(a);
}

void check_making(MyArena* a) {

    // make, make_n (a prefix, embedded NULs allowed), make_exact.
    EXPECT(mystr::Str::make(a, "hello") == "hello");
    // make_n stops at a NUL, as the C call does; make_exact copies the bytes
    // as given, NUL and all.
    const char with_nul[] = {'a', '\0', 'b'};
    const mystr::Str n = mystr::Str::make_n(a, with_nul, 3);
    EXPECT(n.ok() && n.size() == 1 && n == "a");
    const mystr::Str exact = mystr::Str::make_exact(a, with_nul, 3);
    EXPECT(exact.ok() && exact.size() == 3);
    EXPECT(sv(exact.view()) == std::string_view(with_nul, 3));
    EXPECT(mystr::Str::make_n(a, "hello", 2) == "he");
    EXPECT(mystr::Str::make_n(a, "hello", 0).empty());
    EXPECT(mystr::Str::make_exact(a, "hello world", 5) == "hello");
    mymem_arena_clear(a);

    // format, against the std::string the same expression makes.
    const int i = 7;
    EXPECT(mystr::Str::format(a, "item %d;", i) == "item 7;");
    EXPECT(mystr::Str::format(a, "%s-%d", "x", 3) == "x-3");
    mymem_arena_clear(a);

    // concat, including an empty side, which keeps the other's bytes.
    const mystr::Str x = mystr::Str::make(a, "abc");
    const mystr::Str y = mystr::Str::make(a, "def");
    EXPECT(mystr::concat(a, x, y) == "abcdef");
    EXPECT(mystr::concat(a, x, mystr::Str()) == "abc");
    EXPECT(mystr::concat(a, mystr::Str(), y) == "def");
    mymem_arena_clear(a);

    // substr and replace_all, each against std::string's own call.
    const std::string t = "Hello, World";
    const mystr::Str s = mystr::Str::make(a, t.c_str());
    const mystr::Str sub = s.substr(a, mystr::Pos(mystr_pos(7)), 5);
    EXPECT(std::string_view(sub.c_str(), sub.size()) == t.substr(7, 5));
    const mystr::Str rest = s.substr(a, mystr::Pos(mystr_pos(7)), 99);
    EXPECT(std::string_view(rest.c_str(), rest.size()) == t.substr(7));
    EXPECT(s.substr(a, mystr::Pos(mystr_pos(0)), 0).empty());
    EXPECT(s.replace_all(a, "l", "L") == "HeLLo, WorLd");
    EXPECT(s.replace_all(a, "zz", "y") == t.c_str());
    mymem_arena_clear(a);

    // An interned string comes back as a Str holding the same pointer.
    const MyInterned in = mystr_intern(a, "interned");
    const mystr::Str is = in;
    EXPECT(is == "interned" && is.get() == in.s);
    mymem_arena_clear(a);
}

void check_null(MyArena* a) {

    // The header's NULL rules: null is the empty string to the predicates
    // and searches, and size()/empty()/valid() answer without a string.
    const mystr::Str z;
    EXPECT(!z.ok() && z.get() == mystr::Str::empty_string() && z.get() != NULL);
    // A default Str is the empty string to every member.
    EXPECT(z.empty() && z.size() == 0 && z.length() == 0);
    EXPECT(!z.ok());
    EXPECT(std::strcmp(z.c_str(), "") == 0);
    EXPECT(z.find("x").none() && z.rfind("x").none());
    EXPECT(z.contains("") && z.starts_with("") && z.ends_with(""));
    const mystr::Str one = mystr::Str::make(a, "one");
    EXPECT(one != z && z != one && !(one == z));
    EXPECT(z.compare(one) < 0);
    EXPECT(z.view().empty());
    EXPECT(mystr::concat(a, z, one) == "one");
    EXPECT((z == "text") == (std::string() == "text"));

    // A make that does not fit is invalid, and says so.
    const mystr::Str none = mystr::Str::make_exact(a, "x", (std::size_t)-1);
    EXPECT(!none.ok());
}

// The failed string, as a Str holds it: one shared, empty, never-null string.
// A default Str, every kind of failed make, a NULL-free C failure and a full
// arena all hold the same pointer; ok() is the one way to tell; and every
// member reads it as the empty string without a branch on null.
void check_failed(MyArena* a) {

    const mystr::Pos zero(mystr_pos(0));
    const mystr::Str d;
    const MyStr* const failed = mystr::Str::empty_string();
    EXPECT(failed != NULL && !mystr_ok(failed));
    EXPECT(d.get() == failed && !d.ok());

    // Every way to fail is the same string, and is never null.
    const mystr::Str fails[] = {
        mystr::Str::make(NULL, "x"),
        mystr::Str::make(a, NULL),
        mystr::Str::make_n(a, NULL, 2),
        mystr::Str::make_exact(a, NULL, 2),
        mystr::Str::make_exact(a, "x", (std::size_t)-1),
        mystr::Str::from_i64(NULL, 1),
        mystr::Str::from_u64(NULL, 1),
        mystr::Str::format(NULL, "%d", 1),
        mystr::Str(mystr_from_hex(a, mystr_new(a, "zz"))),
        mystr::Str(mystr_from_base64(a, mystr_new(a, "!!!!"))),
        mystr::Str(mystr_substr(a, mystr_new(a, "abc"), mystr_pos(9), 1)),
        mystr::Str(MyInterned{failed}),
        mystr::Str(failed),
    };
    for (const mystr::Str& s : fails) {
        EXPECT(s.get() == failed && s.get() != NULL);
        EXPECT(!s.ok());
        EXPECT(s == d && !(s != d) && s.compare(d) == 0);
        EXPECT(s.size() == 0 && s.length() == 0 && s.empty());
        EXPECT(s.c_str() != NULL && s.c_str()[0] == '\0');
        EXPECT(std::strcmp(s.c_str(), "") == 0);
        EXPECT(s == "" && !(s == "x") && s != "x");
        EXPECT(s.hash() == mystr::Str::make(a, "").hash());
        EXPECT(s.find("").offset() == 0 && s.find("").found());
        EXPECT(s.find("x").none() && s.rfind("x").none());
        EXPECT(s.find_char('x').none() && s.rfind_char('x').none());
        EXPECT(s.find_any("xy").none() && s.rfind_any("xy").none());
        EXPECT(s.find_from(zero, "x").none());
        EXPECT(s.contains("") && !s.contains("x"));
        EXPECT(s.starts_with("") && !s.starts_with("x"));
        EXPECT(s.ends_with("") && !s.ends_with("x"));
        EXPECT(s.view().empty() && s.trim().empty());
        EXPECT(s.trim_left().empty() && s.trim_right().empty());
        EXPECT(s.sub(zero, 3).empty());
        int64_t i = 5;
        uint64_t u = 5;
        double x = 5;
        EXPECT(!s.to_i64(&i) && !s.to_u64(&u) && !s.to_double(&x));
    }

    // It is empty to the comparisons against real strings, in both orders.
    const mystr::Str real = mystr::Str::make(a, "real");
    const mystr::Str real_empty = mystr::Str::make(a, "");
    EXPECT(real.ok() && real_empty.ok() && real_empty.empty());
    EXPECT(real_empty.get() != failed);
    EXPECT(d == real_empty && real_empty == d); // same bytes, one ok, one not
    EXPECT(d != real && real != d);
    EXPECT(d < real && real > d && d <= real && real >= d);
    EXPECT(d.compare(real) < 0 && real.compare(d) > 0);

    // Making from it is a real make: it succeeds, and is not the failed one.
    const mystr::Str copy = mystr::Str::make(a, d.c_str());
    EXPECT(copy.ok() && copy.get() != failed && copy.empty());
    EXPECT(mystr::Str::make_exact(a, d.c_str(), d.size()).ok());
    EXPECT(mystr::concat(a, d, d).ok());
    EXPECT(mystr::concat(a, d, real) == "real" &&
           mystr::concat(a, real, d) == "real");
    EXPECT(d.replace_all(a, "a", "b").ok() && d.substr(a, zero, 1).ok());
    EXPECT(!real.substr(a, zero, 1).empty());
    EXPECT(!real.substr(a, mystr::Pos(mystr_pos(99)), 1)
                .ok()); // past the end: failed

    // A View of it is empty and a copy of that is a real string.
    const mystr::View v = d.view();
    EXPECT(v.size() == 0 && v.empty() && v.begin() == v.end());
    EXPECT(v == mystr::View() && v.starts_with(mystr::View()));
    EXPECT(v.make_copy(a).ok());

    // Copying and assigning one keeps it the failed one (a pointer copy), and
    // assigning a real string over it does not change the failed string.
    mystr::Str moved = real;
    EXPECT(moved.ok());
    moved = d;
    EXPECT(!moved.ok() && moved.get() == failed);
    moved = real;
    EXPECT(moved.ok() && failed != NULL && mystr_len(failed) == 0);

    // A full arena: every make in the class gives the failed string and none
    // of them is null.
    MyArena* full = mymem_arena_create(256);
    EXPECT(full != NULL);
    for (int n = 0; n < 1000 && mystr::Str::make(full, "fill fill fill").ok();
         ++n) {
    }
    const mystr::Str in_full[] = {
        mystr::Str::make(full, "x"),
        mystr::Str::make_n(full, "xy", 2),
        mystr::Str::make_exact(full, "xy", 2),
        mystr::Str::from_i64(full, 1),
        mystr::Str::from_u64(full, 1),
        mystr::Str::format(full, "%d", 1),
        real.substr(full, zero, 2),
        real.replace_all(full, "r", "R"),
        real.view().make_copy(full),
        mystr::concat(full, real, real),
    };
    for (const mystr::Str& s : in_full) {
        EXPECT(!s.ok() && s.get() == failed && s.empty());
    }
    EXPECT(mymem_arena_get_used(full) <= mymem_arena_get_capacity(full));
    mymem_arena_destroy(full);
    mymem_arena_clear(a);
}

// The ordinal predicates and the views over a set of strings, each against
// std::string's call, through the class.
void check_ordering(MyArena* a) {

    const char* words[] = {"", "a", "ab", "b", "aa", "A", "z9", "z10", "9"};
    const std::size_t n = sizeof words / sizeof words[0];
    std::vector<mystr::Str> docs;
    std::vector<std::string> refs;
    for (std::size_t i = 0; i < n; ++i) {
        docs.push_back(mystr::Str::make(a, words[i]));
        refs.emplace_back(words[i]);
    }
    int bad = 0;
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            const int c = docs[i].compare(docs[j]);
            const int w = refs[i].compare(refs[j]);
            bad += (c < 0) != (w < 0);
            bad += (c > 0) != (w > 0);
            bad += (docs[i] < docs[j]) != (refs[i] < refs[j]);
            bad += (docs[i] <= docs[j]) != (refs[i] <= refs[j]);
            bad += (docs[i] > docs[j]) != (refs[i] > refs[j]);
            bad += (docs[i] >= docs[j]) != (refs[i] >= refs[j]);
            bad += (docs[i] == docs[j]) != (refs[i] == refs[j]);
            bad += (docs[i] != docs[j]) != (refs[i] != refs[j]);
        }
    }
    EXPECT(bad == 0);
    mymem_arena_clear(a);

    // trims, against a string_view trim.
    const auto trim = [](std::string_view v, bool l, bool r) {
        std::size_t b = 0;
        std::size_t e = v.size();
        while (l && b < e && std::isspace((unsigned char)v[b])) {
            ++b;
        }
        while (r && b < e && std::isspace((unsigned char)v[e - 1])) {
            --e;
        }
        if (b == e) {
            return std::string_view();
        }
        return v.substr(b, e - b);
    };
    const char* padded[] = {"  hi  ", "", "   ", "x", "\t\n x \r\n", "no"};
    for (const char* p : padded) {
        const mystr::Str s = mystr::Str::make(a, p);
        const std::string_view v(p);
        EXPECT(sv(s.trim()) == trim(v, true, true));
        EXPECT(sv(s.trim_left()) == trim(v, true, false));
        EXPECT(sv(s.trim_right()) == trim(v, false, true));
        mymem_arena_clear(a);
    }
}

// A caller's bad pointers never fault through the class: each make with a
// null arena or a null text returns the empty Str with ok() false, and is
// empty, safe to read, and never a null pointer.
void check_bad_pointers(MyArena* a) {

    const mystr::Str made[] = {
        mystr::Str::make(NULL, "x"),
        mystr::Str::make(NULL, NULL),
        mystr::Str::make(a, NULL),
        mystr::Str::make_n(a, NULL, 3),
        mystr::Str::make_exact(a, NULL, 3),
        mystr::Str::from_i64(NULL, 5),
        mystr::Str::from_u64(NULL, 5),
        mystr::Str::format(NULL, "%d", 5),
        mystr::Str::format(a, NULL),
    };
    for (const mystr::Str& s : made) {
        EXPECT(!s.ok());
        EXPECT(s.size() == 0 && s.empty());
        EXPECT(s.get() == mystr::Str::empty_string() && s.get() != NULL);
        EXPECT(std::strcmp(s.c_str(), "") == 0);
        EXPECT(s.find("x").none() && !s.contains("x"));
        EXPECT(s == mystr::Str() && s.compare(s) == 0);
    }
    // Zero bytes needs no text, so this one really does succeed.
    const mystr::Str empty = mystr::Str::make_exact(a, NULL, 0);
    EXPECT(empty.ok() && empty.size() == 0);
    // A failed substr/replace_all is the same empty Str.
    const mystr::Str one = mystr::Str::make(a, "one");
    EXPECT(!one.substr(NULL, mystr::Pos(), 1).ok());
    EXPECT(!one.replace_all(NULL, "o", "0").ok());
    EXPECT(!one.replace_all(a, NULL, "0").ok());
    EXPECT(!one.replace_all(a, "o", NULL).ok());
}

// View::find and contains are the library's search over bytes, so they are
// checked against std::string_view::find: every needle length around the word
// and vector sizes, in strings of every length, with matches at every offset,
// and the edge cases (empty needle, needle longer than the view, no match).
void check_view_find(MyArena* a) {

    std::uint32_t seed = 12345;
    auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    for (int round = 0; round < 4000; ++round) {
        const std::size_t hn = next() % 80;
        std::string h(hn, 'a');
        for (char& c : h) {
            c = (char)('a' + next() % 3); // a small alphabet: many near-matches
        }
        std::size_t nn = next() % 12;
        std::string n(nn, 'a');
        for (char& c : n) {
            c = (char)('a' + next() % 3);
        }
        if ((round & 1) != 0 && hn >= nn && hn != 0) {
            n = h.substr(next() % (hn - nn + 1), nn); // one that is there
        }
        const mystr::Str hs = mystr::Str::make_exact(a, h.data(), h.size());
        const mystr::Str ns = mystr::Str::make_exact(a, n.data(), n.size());
        const mystr::View hv = hs.view();
        const mystr::View nv = ns.view();
        const std::size_t want = std::string_view(h).find(std::string_view(n));
        const mystr::Pos got = hv.find(nv);
        EXPECT(got.found() == (want != std::string_view::npos));
        if (want != std::string_view::npos) {
            EXPECT(got.offset() == want);
        }
        EXPECT(hv.contains(nv) == (want != std::string_view::npos));
        mymem_arena_clear(a);
    }
    // The edges, by hand.
    const mystr::Str abc = mystr::Str::make(a, "abcabc");
    EXPECT(abc.view().find(mystr::View()).offset() == 0); // empty is at 0
    EXPECT(mystr::View().find(mystr::View()).offset() == 0);
    EXPECT(mystr::View().find(abc.view()).none());
    EXPECT(!mystr::View().contains(abc.view()));
    EXPECT(mystr::View().contains(mystr::View()));
    EXPECT(abc.view().find(mystr::Str::make(a, "abcabcd").view()).none());
    EXPECT(abc.view().find(mystr::Str::make(a, "abcabc").view()).offset() == 0);
    EXPECT(abc.view().find(mystr::Str::make(a, "cabc").view()).offset() == 2);
    mymem_arena_clear(a);
}

// View: the members std::string_view has, each against it. A View has no
// c_str(), so the copy into an arena is the way to one, and that is checked.
void check_view(MyArena* a) {

    const std::string texts[] = {"the quick brown fox", "", "a", "  pad  "};
    for (const std::string& t : texts) {
        const mystr::Str s = mystr::Str::make_exact(a, t.data(), t.size());
        const mystr::View v = s.view();
        const std::string_view ref(t);
        EXPECT(v.size() == ref.size() && v.length() == ref.size());
        EXPECT(v.empty() == ref.empty());
        EXPECT(v.sv() == ref);
        EXPECT(v.end() - v.begin() == (std::ptrdiff_t)ref.size());

        // substr, half and all.
        EXPECT(v.substr((uint32_t)(ref.size() / 2)).sv() ==
               ref.substr(ref.size() / 2));
        EXPECT(v.substr(0, 1).sv() == ref.substr(0, 1));
        EXPECT(v.substr((uint32_t)ref.size()).empty());

        // Equality and order, over every pair.
        for (const std::string& u : texts) {
            const mystr::View w = mystr::Str::make_exact(a, u.data(), u.size())
                                      .view();
            const std::string_view refu(u);
            EXPECT(v.length() == v.size());
            EXPECT((v == w) == (ref == refu));
            EXPECT((v != w) == (ref != refu));
            EXPECT((v < w) == (ref < refu));
            EXPECT((v <= w) == (ref <= refu));
            EXPECT((v > w) == (ref > refu));
            EXPECT((v >= w) == (ref >= refu));
            EXPECT((v.compare(w) < 0) == (ref.compare(refu) < 0));
            // Prefix, suffix and containment against a string_view's own
            // rules (they are C++20 calls, so written out here).
            EXPECT(v.starts_with(w) ==
                   (refu.size() <= ref.size() &&
                    ref.compare(0, refu.size(), refu) == 0));
            EXPECT(v.ends_with(w) ==
                   (refu.size() <= ref.size() &&
                    ref.compare(ref.size() - refu.size(), refu.size(), refu) ==
                        0));
            EXPECT(v.contains(w) == (ref.find(refu) != std::string_view::npos));
        }
        mymem_arena_clear(a);
    }

    // make_copy is the terminated string a View cannot be: c_str() works, and
    // the bytes are the view's, embedded NUL and all.
    const char raw[] = "ab\0cd";
    const mystr::View tail = mystr::Str::make_exact(a, raw, 5).view();
    const mystr::Str copy = tail.make_copy(a);
    EXPECT(copy.ok() && copy.size() == 5);
    EXPECT(sv(copy.view()) == std::string_view(raw, 5));

    // The slice forms take the view itself: a trimmed view, and a number
    // read from one.
    const mystr::View padded = mystr::Str::make(a, "  12  ").view();
    EXPECT(padded.substr(2, 2).sv() == std::string_view("12"));
    const mystr::View num = mystr::Str::make(a, "-42").view();
    int64_t v64 = 0;
    const MyStrView num_c = num; // the C form, as any C call takes it
    EXPECT(mystr_slice_to_i64(&num_c, &v64) && v64 == -42);
    mymem_arena_clear(a);
}

} // namespace

int main() {

    MyArena* a = mymem_arena_create(1u << 16);
    if (a == NULL) {
        std::fprintf(stderr, "mystr_test: %s\n", mymem_last_error());
        return 2;
    }
    check_string(mystr::Str::make(a, "the quick brown fox"),
                 "the quick brown fox");
    check_string(mystr::Str::make(a, "a"), "a");
    check_string(mystr::Str::make(a, "has a space"), "has a space");
    mymem_arena_clear(a);
    check_numbers(a);
    check_making(a);
    check_null(a);
    check_failed(a);
    check_ordering(a);
    check_bad_pointers(a);
    check_view(a);
    check_view_find(a);
    mymem_arena_destroy(a);

    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
