#pragma once
// mystr.hpp - the mystr string, as a C++ value (C++11). Zero overhead.
//
// Str is the void* of the array it points into: one pointer, nothing else.
// It is a std::string_view's idea - a reference to bytes that someone else
// owns - with the library's functions as its members. Copying a Str copies a
// pointer; passing it takes one register; its destructor is trivial. It never
// allocates and never throws. A string *made* by the library lives in an
// arena, so making one is `Str::make(arena, ...)` and the arena owns it.
//
//   mystr::Str s = mystr::Str::make(arena, "Hello, World");
//   if (s.ends_with("World")) {
//       mystr::Pos at = s.find("W");            // at.found() is true
//       mystr::View v = s.sub(at, 5);           // "World", no copy
//       use(v);
//   }
//
// Every value converts to its C type (operator const MyStr* and the like),
// so a Str goes straight into any mystr_ function, and a C result comes back
// as one. A C make never returns NULL (a failed one is the failed string,
// which ok() reports), so a Str is never null; every member is noexcept.
#include "mymem.hpp"
#include "mystr.h"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstring>
#if __cplusplus >= 201703L || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
#include <string_view>
#define MYSTR_CPP_HAS_STRING_VIEW 1
#endif

namespace mystr {

class Str; // View::make_copy makes one

// A search result: the byte offset, or none. The C type is a register; this
// is the same register with the question asked for you.
class Pos {
  public:
    Pos() noexcept : p(mystr_pos_none()) {}
    // NOLINTNEXTLINE(google-explicit-constructor): a C result converts, by
    // design
    Pos(MyPos p) noexcept : p(p) {}

    bool found() const noexcept { return mystr_pos_found(p) != 0; }
    bool none() const noexcept { return !found(); }
    uint32_t offset() const noexcept { return p.v; }

    // NOLINTNEXTLINE(google-explicit-constructor): a C call takes it as is
    operator MyPos() const noexcept { return p; }

    friend bool operator==(Pos a, Pos b) noexcept { return a.p.v == b.p.v; }
    friend bool operator!=(Pos a, Pos b) noexcept { return a.p.v != b.p.v; }

  private:
    MyPos p;
};

// A view of bytes in a string: a pointer and a length, two registers. It
// owns nothing; valid while the string it came from is, as a std::string_view
// is. Range-for works: for (uchar c : v) ...
//
// Like std::string_view it has no c_str(): the bytes are not known to end in
// a NUL. make_copy(arena) gives the terminated Str; for a C call that takes
// a length, pass data() and size() ("%.*s"). Comparisons are memcmp over the
// bytes: the order mystr_cmp gives, with no NUL involved.
class View {
  public:
    View() noexcept : v{NULL, 0} {}
    // NOLINTNEXTLINE(google-explicit-constructor): a C result converts, by
    // design
    View(MyStrView v) noexcept : v(v) {}

    const uchar* data() const noexcept { return v.data; }
    // size() is the length, as std::string_view: one load. length() is the
    // std::string_view alias of it.
    uint32_t size() const noexcept { return v.len; }
    uint32_t length() const noexcept { return size(); }
    bool empty() const noexcept { return v.len == 0; }
    const uchar* begin() const noexcept { return v.data; }
    const uchar* end() const noexcept { return v.data + v.len; }

#ifdef MYSTR_CPP_HAS_STRING_VIEW
    // The bytes as a std::string_view (C++17): the same pointer and length,
    // no scan for a NUL.
    std::string_view sv() const noexcept {

        return std::string_view((const char*)(const void*)v.data, v.len);
    }
#endif

    // A view of this view, as std::string_view::substr: the empty view for a
    // start past the end, and MYSTR_TO_END for the rest (string_view's npos).
    View substr(uint32_t start, uint32_t len = MYSTR_TO_END) const noexcept {

        MyStrView out;
        if (start > v.len) {
            start = v.len;
        }
        const uint32_t room = v.len - start;
        out.data = v.data + start;
        out.len = len < room ? len : room;
        return View(out);
    }

    // Equality and order by bytes, as mystr_eq and mystr_cmp, so a View and a
    // Str compare alike.
    bool operator==(View o) const noexcept {

        return v.len == o.v.len &&
               (v.len == 0 ||
                std::memcmp(v.data, o.v.data, (std::size_t)v.len) == 0);
    }
    bool operator!=(View o) const noexcept { return !(*this == o); }
    int compare(View o) const noexcept {

        const uint32_t n = v.len < o.v.len ? v.len : o.v.len;
        const int r = n == 0 ? 0
                             : std::memcmp(v.data, o.v.data, (std::size_t)n);
        if (r != 0) {
            return r;
        }
        return (v.len > o.v.len) - (v.len < o.v.len);
    }
    bool operator<(View o) const noexcept { return compare(o) < 0; }
    bool operator<=(View o) const noexcept { return compare(o) <= 0; }
    bool operator>(View o) const noexcept { return compare(o) > 0; }
    bool operator>=(View o) const noexcept { return compare(o) >= 0; }

    // Prefix, suffix and containment, as a std::string_view's (C++20) and as
    // the C predicates read a MyStr.
    bool starts_with(View prefix) const noexcept {

        return prefix.v.len <= v.len &&
               (prefix.v.len == 0 ||
                std::memcmp(v.data, prefix.v.data, (std::size_t)prefix.v.len) ==
                    0);
    }
    bool ends_with(View suffix) const noexcept {

        return suffix.v.len <= v.len &&
               (suffix.v.len == 0 ||
                std::memcmp(v.data + (v.len - suffix.v.len),
                            suffix.v.data,
                            (std::size_t)suffix.v.len) == 0);
    }
    bool contains(View needle) const noexcept {

        if (needle.v.len == 0) {
            return true;
        }
        if (needle.v.len > v.len) {
            return false;
        }
        const char* hit = std::search((const char*)(const void*)v.data,
                                      (const char*)(const void*)v.data + v.len,
                                      (const char*)(const void*)needle.v.data,
                                      (const char*)(const void*)needle.v.data +
                                          needle.v.len);
        return hit != (const char*)(const void*)v.data + v.len;
    }

    // The view's bytes copied into an arena. Nothing here gives a c_str():
    // this copy is how a terminated string is made.
    Str make_copy(MyArena* arena) const noexcept;

    // NOLINTNEXTLINE(google-explicit-constructor): a C call takes it as is
    operator MyStrView() const noexcept { return v; }

  private:
    MyStrView v;
};

// A string: one pointer to a MyStr somebody's arena owns. A Str is never
// null: the default and a failed make both hold the one failed string (empty,
// shared, never written), so every member reads it and size() is one load
// with no branch, as std::string_view::size is. ok() is false only for it.
class Str {
  public:
    Str() noexcept : s(empty_string()) {}
    // NOLINTNEXTLINE(google-explicit-constructor): a C result converts, by
    // design. A C make never returns NULL (a failed one gives the failed
    // string, see mystr_ok), so there is no test here; a NULL from mystr_at
    // or mystr_first is checked by the caller first (asserted below).
    Str(const MyStr* p) noexcept : s(p) {

        assert(p != NULL && "mystr::Str: NULL MyStr");
    }
    // NOLINTNEXTLINE(google-explicit-constructor): the C interned form
    Str(MyInterned in) noexcept : s(in.s) {

        assert(in.s != NULL && "mystr::Str: NULL MyInterned");
    }
    // One load, no test.
    Str(const Str&) = default;
    Str& operator=(const Str&) = default;

    // NOLINTNEXTLINE(google-explicit-constructor): a C call takes it as is
    operator const MyStr*() const noexcept { return s; }

    // The string the C API takes. const, as a Str is immutable; a C call
    // that writes (none does) would need a cast, which is the point.
    const MyStr* get() const noexcept { return s; }
    // False only for the failed string: the make that built this did not fit,
    // or was given a bad argument.
    bool ok() const noexcept { return mystr_ok(s) != 0; }

    // Length and bytes: one inline load, exactly as std::string_view::size,
    // because s is never null. length() is std::string's name for it.
    uint32_t size() const noexcept { return mystr_len(s); }
    uint32_t length() const noexcept { return size(); }
    bool empty() const noexcept { return mystr_len(s) == 0; }
    const char* c_str() const noexcept { return mystr_cstr(s); }

    // The failed string every default or failed Str holds. Never null.
    static const MyStr* empty_string() noexcept {

        return (const MyStr*)(const void*)mystr_failed_storage_;
    }

    // Comparing. memcmp order for <, <=, >, >=; equality that checks length
    // first, as std::string's == does.
    bool operator==(Str o) const noexcept { return mystr_eq(s, o.s) != 0; }
    bool operator!=(Str o) const noexcept { return mystr_eq(s, o.s) == 0; }
    bool operator==(const char* t) const noexcept {

        return mystr_eq_cstr(s, t) != 0;
    }
    bool operator!=(const char* t) const noexcept {

        return mystr_eq_cstr(s, t) == 0;
    }
    int compare(Str o) const noexcept { return mystr_cmp(s, o.s); }
    bool operator<(Str o) const noexcept { return compare(o) < 0; }
    bool operator<=(Str o) const noexcept { return compare(o) <= 0; }
    bool operator>(Str o) const noexcept { return compare(o) > 0; }
    bool operator>=(Str o) const noexcept { return compare(o) >= 0; }

    uint64_t hash() const noexcept { return mystr_hash(s); }

    // Searching. Each returns a Pos, so `if (s.find(x))` does not compile:
    // ask found(). Pass a C string; mystr_cstr(other) searches for a MyStr.
    Pos find(const char* needle) const noexcept {

        return mystr_find(s, needle);
    }
    Pos find_from(Pos from, const char* needle) const noexcept {

        return mystr_find_from(s, from, needle);
    }
    Pos rfind(const char* needle) const noexcept {

        return mystr_rfind(s, needle);
    }
    Pos find_char(char c) const noexcept { return mystr_find_char(s, c); }
    Pos rfind_char(char c) const noexcept { return mystr_rfind_char(s, c); }
    Pos find_any(const char* set) const noexcept {

        return mystr_find_any(s, set);
    }
    Pos rfind_any(const char* set) const noexcept {

        return mystr_rfind_any(s, set);
    }
    bool contains(const char* needle) const noexcept {

        return mystr_contains(s, needle) != 0;
    }
    bool starts_with(const char* prefix) const noexcept {

        return mystr_starts_with(s, prefix) != 0;
    }
    bool ends_with(const char* suffix) const noexcept {

        return mystr_ends_with(s, suffix) != 0;
    }

    // Views: no copy, no allocation, no failure.
    View view() const noexcept { return View(mystr_slice(s)); }
    View sub(Pos start, uint32_t len) const noexcept {

        return View(mystr_sub(s, start, len));
    }
    View trim() const noexcept { return View(mystr_trim(s)); }
    View trim_left() const noexcept { return View(mystr_trim_left(s)); }
    View trim_right() const noexcept { return View(mystr_trim_right(s)); }

    // Making a string in `arena`. A null arena or a null text is a caller
    // bug: it asserts in a test build and, in a release build, gives the
    // empty Str (ok() false) instead of the fault the C call would take.
    // A full arena is the same: empty, ok() false, mymem_last_error() set.
    Str substr(MyArena* arena, Pos start, uint32_t len) const noexcept {

        if (!need_arena(arena)) {
            return Str();
        }
        return mystr_substr(arena, s, start, len);
    }
    Str replace_all(MyArena* arena, const char* from,
                    const char* to) const noexcept {

        if (!need_arena(arena) || !need_text(from) || !need_text(to)) {
            return Str();
        }
        return mystr_replace_all(arena, s, from, to);
    }

    static Str make(MyArena* arena, const char* text) noexcept {

        if (!need_arena(arena) || !need_text(text)) {
            return Str();
        }
        return mystr_new(arena, text);
    }
    static Str make_n(MyArena* arena, const char* text,
                      std::size_t n) noexcept {

        if (!need_arena(arena) || (n != 0 && !need_text(text))) {
            return Str();
        }
        return mystr_new_n(arena, text, n);
    }
    static Str make_exact(MyArena* arena, const char* text,
                          std::size_t n) noexcept {

        if (!need_arena(arena) || (n != 0 && !need_text(text))) {
            return Str();
        }
        return mystr_new_exact(arena, text, n);
    }
    static Str from_i64(MyArena* arena, int64_t v) noexcept {

        if (!need_arena(arena)) {
            return Str();
        }
        return mystr_from_i64(arena, v);
    }
    static Str from_u64(MyArena* arena, uint64_t v) noexcept {

        if (!need_arena(arena)) {
            return Str();
        }
        return mystr_from_u64(arena, v);
    }
    // A non-literal fmt is allowed, as in the C API (mystr_fmt carries the
    // same printf check): clang's -Wformat-security does not know that,
    // so the one call this header forwards is silenced here, not at the
    // callers.
    template <typename... Args>
    static Str format(MyArena* arena, const char* fmt, Args... args) noexcept {

        if (!need_arena(arena) || !need_text(fmt)) {
            return Str();
        }
        return mystr_fmt(arena, fmt, args...);
    }

  private:
    // A caller's pointers, checked once at the edge of the class: assert in
    // a test build, false in a release build so the make returns the empty
    // Str instead of faulting.
    static bool need_arena(const MyArena* arena) noexcept {

        assert(arena != NULL && "mystr::Str: null arena (make needs one)");
        return arena != NULL;
    }
    static bool need_text(const char* text) noexcept {

        assert(text != NULL && "mystr::Str: null text pointer");
        return text != NULL;
    }

  public:
    // Reading it back as a number: 1 if the whole string is one, else 0.
    bool to_i64(int64_t* out) const noexcept {

        return mystr_to_i64(s, out) != 0;
    }
    bool to_u64(uint64_t* out) const noexcept {

        return mystr_to_u64(s, out) != 0;
    }
    bool to_double(double* out) const noexcept {

        return mystr_to_double(s, out) != 0;
    }

  private:
    const MyStr* s;
};

inline Str View::make_copy(MyArena* arena) const noexcept {

    return Str::make_exact(
        arena, (const char*)(const void*)v.data, (std::size_t)v.len);
}

// Two Strs concatenated in `arena`, as std::string's +: one push, sized
// once. The arena is given, because a string lives in one.
inline Str concat(MyArena* arena, Str a, Str b) noexcept {

    MyStrPiece parts[2] = {{a.c_str(), a.empty() ? 0 : a.size()},
                           {b.c_str(), b.empty() ? 0 : b.size()}};
    return mystr_concat(arena, parts, 2);
}

} // namespace mystr
