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
// as one: null stays null, and the header's NULL rules are unchanged.
#include "mymem.hpp"
#include "mystr.h"
#include <cstddef>

namespace mystr {

// A search result: the byte offset, or none. The C type is a register; this
// is the same register with the question asked for you.
class Pos {
  public:
    Pos() : p(mystr_pos_none()) {}
    // NOLINTNEXTLINE(google-explicit-constructor): a C result converts, by
    // design
    Pos(MyPos p) : p(p) {}

    bool found() const { return mystr_pos_found(p) != 0; }
    bool none() const { return !found(); }
    uint32_t offset() const { return p.v; }

    // NOLINTNEXTLINE(google-explicit-constructor): a C call takes it as is
    operator MyPos() const { return p; }

    friend bool operator==(Pos a, Pos b) { return a.p.v == b.p.v; }
    friend bool operator!=(Pos a, Pos b) { return a.p.v != b.p.v; }

  private:
    MyPos p;
};

// A view of bytes in a string: a pointer and a length, two registers. It
// owns nothing; valid while the string it came from is, as a std::string_view
// is. Range-for works: for (uchar c : v) ...
class View {
  public:
    View() : v{NULL, 0} {}
    // NOLINTNEXTLINE(google-explicit-constructor): a C result converts, by
    // design
    View(MyStrView v) : v(v) {}

    const uchar* data() const { return v.data; }
    uint32_t size() const { return v.len; }
    bool empty() const { return v.len == 0; }
    const uchar* begin() const { return v.data; }
    const uchar* end() const { return v.data + v.len; }

    // NOLINTNEXTLINE(google-explicit-constructor): a C call takes it as is
    operator MyStrView() const { return v; }

  private:
    MyStrView v;
};

// A string: one pointer to a MyStr somebody's arena owns. Null is the empty
// string for the predicates and searches, as in the C API, and an invalid()
// Str for size() and c_str(), which assert on it as the C macros do.
class Str {
  public:
    Str() : s(NULL) {}
    // NOLINTNEXTLINE(google-explicit-constructor): a C result converts, by
    // design
    Str(const MyStr* s) : s(s) {}
    // NOLINTNEXTLINE(google-explicit-constructor): the C interned form
    Str(MyInterned in) : s(in.s) {}

    // NOLINTNEXTLINE(google-explicit-constructor): a C call takes it as is
    operator const MyStr*() const { return s; }

    const MyStr* get() const { return s; }
    bool valid() const { return s != NULL; }

    // Length and bytes: the C in-place reads, no call. Null reads as 0, as
    // the C searches and compares read it as "": the C macros assert on NULL
    // in a test build, and a default Str is a common value to measure.
    uint32_t size() const { return s != NULL ? mystr_len(s) : 0u; }
    bool empty() const { return size() == 0; }
    const char* c_str() const { return mystr_cstr(s); }

    // Comparing. memcmp order for <, <=, >, >=; equality that checks length
    // first, as std::string's == does.
    bool operator==(Str o) const { return mystr_eq(s, o.s) != 0; }
    bool operator!=(Str o) const { return mystr_eq(s, o.s) == 0; }
    bool operator==(const char* t) const { return mystr_eq_cstr(s, t) != 0; }
    bool operator!=(const char* t) const { return mystr_eq_cstr(s, t) == 0; }
    // mystr_cmp needs two real strings, so a null side is the empty one here:
    // the class answers for a default Str instead of reading through NULL.
    int compare(Str o) const {

        if (s == NULL || o.s == NULL) {
            return (s != NULL) - (o.s != NULL); // null is the empty string
        }
        return mystr_cmp(s, o.s);
    }
    bool operator<(Str o) const { return compare(o) < 0; }
    bool operator<=(Str o) const { return compare(o) <= 0; }
    bool operator>(Str o) const { return compare(o) > 0; }
    bool operator>=(Str o) const { return compare(o) >= 0; }

    uint64_t hash() const { return mystr_hash(s); }

    // Searching. Each returns a Pos, so `if (s.find(x))` does not compile:
    // ask found(). Pass a C string; mystr_cstr(other) searches for a MyStr.
    Pos find(const char* needle) const { return mystr_find(s, needle); }
    Pos find_from(Pos from, const char* needle) const {

        return mystr_find_from(s, from, needle);
    }
    Pos rfind(const char* needle) const { return mystr_rfind(s, needle); }
    Pos find_char(char c) const { return mystr_find_char(s, c); }
    Pos rfind_char(char c) const { return mystr_rfind_char(s, c); }
    Pos find_any(const char* set) const { return mystr_find_any(s, set); }
    Pos rfind_any(const char* set) const { return mystr_rfind_any(s, set); }
    bool contains(const char* needle) const {

        return mystr_contains(s, needle) != 0;
    }
    bool starts_with(const char* prefix) const {

        return mystr_starts_with(s, prefix) != 0;
    }
    bool ends_with(const char* suffix) const {

        return mystr_ends_with(s, suffix) != 0;
    }

    // Views: no copy, no allocation, no failure. Null is the empty view, as
    // it is the empty string to the rest of the class.
    View view() const { return s != NULL ? View(mystr_slice(s)) : View(); }
    View sub(Pos start, uint32_t len) const {

        return s != NULL ? View(mystr_sub(s, start, len)) : View();
    }
    View trim() const { return s != NULL ? View(mystr_trim(s)) : View(); }
    View trim_left() const {

        return s != NULL ? View(mystr_trim_left(s)) : View();
    }
    View trim_right() const {

        return s != NULL ? View(mystr_trim_right(s)) : View();
    }

    // Strings made from this one, each in `arena` (invalid() if it does not
    // fit: check before size() or c_str()).
    Str substr(MyArena* arena, Pos start, uint32_t len) const {

        return mystr_substr(arena, s, start, len);
    }
    Str replace_all(MyArena* arena, const char* from, const char* to) const {

        return mystr_replace_all(arena, s, from, to);
    }

    // Making a string in `arena`, from a C string, a length, a number, or a
    // printf format.
    static Str make(MyArena* arena, const char* text) {

        return mystr_new(arena, text);
    }
    static Str make_n(MyArena* arena, const char* text, std::size_t n) {

        return mystr_new_n(arena, text, n);
    }
    static Str make_exact(MyArena* arena, const char* text, std::size_t n) {

        return mystr_new_exact(arena, text, n);
    }
    static Str from_i64(MyArena* arena, int64_t v) {

        return mystr_from_i64(arena, v);
    }
    static Str from_u64(MyArena* arena, uint64_t v) {

        return mystr_from_u64(arena, v);
    }
    template <typename... Args>
    static Str format(MyArena* arena, const char* fmt, Args... args) {

        return mystr_fmt(arena, fmt, args...);
    }

    // Reading it back as a number: 1 if the whole string is one, else 0.
    bool to_i64(int64_t* out) const { return mystr_to_i64(s, out) != 0; }
    bool to_u64(uint64_t* out) const { return mystr_to_u64(s, out) != 0; }
    bool to_double(double* out) const { return mystr_to_double(s, out) != 0; }

  private:
    const MyStr* s;
};

// Two Strs concatenated in `arena`, as std::string's +: one push, sized
// once. The arena is given, because a string lives in one.
inline Str concat(MyArena* arena, Str a, Str b) {

    MyStrPiece parts[2] = {{a.c_str(), a.empty() ? 0 : a.size()},
                           {b.c_str(), b.empty() ? 0 : b.size()}};
    return mystr_concat(arena, parts, 2);
}

} // namespace mystr
