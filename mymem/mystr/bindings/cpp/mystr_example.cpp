// mystr_example.cpp - mystr::Str from C++: a value of one pointer over an
// arena's string, with the C functions as members and no cost for the class.
#include "mymem.hpp"
#include "mystr.hpp"
#include <cstdio>
#include <cstring>
#include <type_traits>

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);              \
            return 1;                                                          \
        }                                                                      \
    } while (0)

// Zero overhead, checked: a Str is the size and alignment of the MyStr* it
// holds, and is trivially copyable and destructible (so passing it copies no
// more than the pointer, and its destructor is no code at all).
static_assert(sizeof(mystr::Str) == sizeof(const MyStr*), "Str is one pointer");
static_assert(alignof(mystr::Str) == alignof(const MyStr*),
              "Str aligns as one");
static_assert(sizeof(mystr::Pos) == sizeof(MyPos), "Pos is one word");
static_assert(sizeof(mystr::View) == sizeof(MyStrView), "View is two words");
static_assert(std::is_trivially_copyable<mystr::Str>::value, "copyable");
static_assert(std::is_trivially_destructible<mystr::Str>::value,
              "no destructor");

namespace mymem {

static int run_mystr_example() {

    Arena a(64u * MYMEM_KIB);
    CHECK(a.valid());

    // Making, reading and comparing, as std::string does.
    const mystr::Str s = mystr::Str::make(a.get(), "Hello, World");
    CHECK(s.ok() && s.size() == 12);
    CHECK(std::strcmp(s.c_str(), "Hello, World") == 0);
    CHECK(s == "Hello, World");
    CHECK(s != "hello, world");
    const mystr::Str hello = mystr::Str::make(a.get(), "Hello");
    CHECK(hello.compare(s) < 0 && hello < s && s > hello);

    // Searching: Pos knows whether it found anything.
    const mystr::Pos at = s.find("World");
    CHECK(at.found() && at.offset() == 7);
    CHECK(s.find("xyz").none());
    CHECK(s.contains(", ") && s.starts_with("Hello") && s.ends_with("World"));

    // Views: no copy, and the range loop reads them as bytes.
    const mystr::View w = s.sub(at, 5);
    CHECK(w.size() == 5 && std::memcmp(w.data(), "World", 5) == 0);
    int bytes = 0;
    for (uchar c : w) {
        bytes += c != 0;
    }
    CHECK(bytes == 5);
    const mystr::View t = mystr::Str::make(a.get(), "  hi  ").trim();
    CHECK(t.size() == 2);

    // Numbers, both ways.
    const mystr::Str n = mystr::Str::from_i64(a.get(), -42);
    CHECK(n.ok() && n == "-42");
    int64_t back = 0;
    CHECK(n.to_i64(&back) && back == -42);

    // Format and concat, each in the arena.
    const mystr::Str f = mystr::Str::format(a.get(), "item %d;", 7);
    CHECK(f.ok() && f == "item 7;");
    const mystr::Str world = mystr::Str::make_exact(a.get(), "World", 5);
    const mystr::Str both = mystr::concat(a.get(), hello, world);
    CHECK(both.ok() && both == "HelloWorld" && both.size() == 10);

    // A C function takes a Str as it is.
    CHECK(mystr_len(s) == 12 && mystr_contains(s, "World"));

    std::printf("all checks passed\n");
    return 0;
}

} // namespace mymem

int main() { return mymem::run_mystr_example(); }
