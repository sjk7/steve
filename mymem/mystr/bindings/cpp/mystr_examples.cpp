// mystr_examples.cpp - mystr::Str by example: one small function per task,
// printed as it goes and checked as it goes. Run it as a test: it exits
// non-zero if any example stops holding.
//
// Every example is also the pattern to copy: an arena owns the bytes, a Str
// is the handle, a View is a borrowed range and never allocates, and Pos is a
// search result (found() or none(), never a null pointer).
#include "mymem.hpp"
#include "mystr.hpp"
#include <cstdio>
#include <cstring>
#include <string>

namespace examples {

inline const char* text(const char* s) { return s; }
inline const char* text(const std::string& s) { return s.c_str(); }

int failures = 0;

// One line per fact: a label and its text. The text is a C string, or a
// std::string through text() (the temporary lives to the end of the call).
#define SHOW(label, expr)                                                      \
    do {                                                                       \
        std::printf("  %-26s %s\n", label, text(expr));                        \
    } while (0)

#define EXAMPLE(name) std::printf("\n== %s\n", name)

// Make one arena for the whole program: every string below lives in it, and
// one clear() at the end of an example gives the room back.
const std::size_t kArenaBytes = 1u << 20;

void make_strings(MyArena* a) {

    EXAMPLE("making a string");

    // From a C string, from a length (a prefix, or bytes with a NUL in them),
    // and from bytes you know the length of.
    const mystr::Str hello = mystr::Str::make(a, "Hello, World");
    const mystr::Str prefix = mystr::Str::make_n(a, "Hello, World", 5);
    const mystr::Str exact = mystr::Str::make_exact(a, "Hello, World", 5);
    SHOW("make", hello.c_str());
    SHOW("make_n (first 5)", prefix.c_str());
    SHOW("make_exact (5)", exact.c_str());

    // Embedded NULs survive make_exact (make_n stops at the first one).
    const char raw[] = {'a', '\0', 'b'};
    const mystr::Str binary = mystr::Str::make_exact(a, raw, 3);
    SHOW("embedded NUL: size", std::to_string(binary.size()).c_str());

    // Numbers and printf-style formatting, the two most-used makers.
    SHOW("from_i64", mystr::Str::from_i64(a, -42).c_str());
    SHOW("from_u64", mystr::Str::from_u64(a, 18446744073709551615ull).c_str());
    SHOW("format", mystr::Str::format(a, "item %03d", 7).c_str());

    // A make that does not fit gives the empty string with ok() == false:
    // never a null, never a fault, and mymem_last_error() says why. Shown in
    // failed_make below, with an arena that has no room.
}

// The one thing a failed make needs: check ok() before trusting the bytes.
void failed_make(MyArena* a) {

    EXAMPLE("a make that does not fit");

    const mystr::Str small = mystr::Str::make_exact(
        a, "too long for what is left", 1u << 20);
    SHOW("ok()", small.ok() ? "true" : "false");
    SHOW("size()", std::to_string(small.size()).c_str());
    SHOW("c_str()", small.c_str());
    SHOW("mymem_last_error", mymem_last_error());
    // size() and c_str() are always safe: a failed make reads as "".
}

void reading_a_string(MyArena* a) {

    EXAMPLE("reading it");

    const mystr::Str s = mystr::Str::make(a, "Hello, World");
    SHOW("size()", std::to_string(s.size()).c_str());
    SHOW("length()", std::to_string(s.length()).c_str());
    SHOW("empty()", s.empty() ? "true" : "false");
    SHOW("c_str()", s.c_str());
    SHOW("ok()", s.ok() ? "true" : "false");

    // A default Str is the empty string: readable, never null.
    const mystr::Str empty;
    SHOW("default Str size()", std::to_string(empty.size()).c_str());
    SHOW("default Str ok()", empty.ok() ? "true" : "false");
}

void comparing(MyArena* a) {

    EXAMPLE("comparing");

    const mystr::Str apple = mystr::Str::make(a, "apple");
    const mystr::Str banana = mystr::Str::make(a, "banana");
    SHOW("apple == banana", apple == banana ? "true" : "false");
    SHOW("apple != banana", apple != banana ? "true" : "false");
    SHOW("apple < banana", apple < banana ? "true" : "false");
    SHOW("apple == \"apple\"", apple == "apple" ? "true" : "false");
    SHOW("compare < 0", apple.compare(banana) < 0 ? "true" : "false");

    // hash() is the C hash of the bytes: a stable key for a table you keep.
    SHOW("hash() == hash()", apple.hash() == apple.hash() ? "true" : "false");
}

void searching(MyArena* a) {

    EXAMPLE("searching");

    const mystr::Str s = mystr::Str::make(a, "the quick brown fox");

    // find/rfind return a Pos: ask found() (or offset()), never test it as a
    // bool. offset() is a byte index, as std::string::find's result is.
    const mystr::Pos at = s.find("quick");
    SHOW("find(\"quick\") found()", at.found() ? "true" : "false");
    SHOW("find(\"quick\") offset()", std::to_string(at.offset()).c_str());
    SHOW("find(\"zebra\") none()", s.find("zebra").none() ? "true" : "false");

    SHOW("find_from(0, \"o\")",
         std::to_string(s.find_from(mystr::Pos(mystr_pos(0)), "o").offset())
             .c_str());
    SHOW("rfind(\"o\")", std::to_string(s.rfind("o").offset()).c_str());
    SHOW("find_char(' ') hit",
         std::to_string(s.find_char(' ').offset()).c_str());
    SHOW("rfind_char(' ') ",
         std::to_string(s.rfind_char(' ').offset()).c_str());

    // find_any / rfind_any search for the first byte in a set.
    SHOW("find_any(\"qrb\")",
         std::to_string(s.find_any("qrb").offset()).c_str());
    SHOW("rfind_any(\"or\")",
         std::to_string(s.rfind_any("or").offset()).c_str());

    // contains/starts_with/ends_with answer a bool: no Pos to unwrap.
    SHOW("contains(\"brown\")", s.contains("brown") ? "true" : "false");
    SHOW("starts_with(\"the\")", s.starts_with("the") ? "true" : "false");
    SHOW("ends_with(\"fox\")", s.ends_with("fox") ? "true" : "false");
}

void views(MyArena* a) {

    EXAMPLE("views: no copy, no allocation");

    const mystr::Str s = mystr::Str::make(a, "  Hello, World  ");

    // sub() is a borrowed range: a pointer and a length into `s`.
    const mystr::View world = s.sub(s.find("World"), 5);
    SHOW("sub(find, 5) size()", std::to_string(world.size()).c_str());
    SHOW("sub(...) as text", std::string(world.begin(), world.end()).c_str());

    // trim() / trim_left() / trim_right() drop spaces without copying.
    const mystr::View trimmed = s.trim();
    SHOW("trim() size()", std::to_string(trimmed.size()).c_str());

    // Range-for works on a View, and so do the View predicates.
    const mystr::View needle = mystr::Str::make(a, "W").view();
    SHOW("view contains(\"W\")", trimmed.contains(needle) ? "true" : "false");

    // substr() copies into an arena: the result is a real Str with a NUL.
    const mystr::Str copy = s.substr(a, s.find("Hello"), 5);
    SHOW("substr(find, 5)", copy.c_str());

    // view_string()/make_copy() turn a View into a Str.
    const mystr::Str made = trimmed.make_copy(a);
    SHOW("View::make_copy", made.c_str());
}

void rewriting(MyArena* a) {

    EXAMPLE("making a new string from an old one");

    const mystr::Str s = mystr::Str::make(a, "one, two, two");
    SHOW("replace_all", s.replace_all(a, "two", "2").c_str());

    // The C API has the rest, in the same arena; pass a Str as the MyStr* it
    // converts to (operator const MyStr*).
    SHOW("mystr_to_upper", mystr::Str(mystr_to_upper(a, s)).c_str());
    SHOW("mystr_repeat", mystr::Str(mystr_repeat(a, s, 2)).c_str());
    SHOW("mystr_reverse", mystr::Str(mystr_reverse(a, s)).c_str());
    SHOW("mystr_pad_left", mystr::Str(mystr_pad_left(a, s, 20, '.')).c_str());
    SHOW("mystr_replace_first",
         mystr::Str(mystr_replace_first(a, s, "two", "2")).c_str());

    // join takes an array of MyStr pointers; a Str's get() is its MyStr*.
    const mystr::Str sep = mystr::Str::make(a, ", ");
    const mystr::Str word = mystr::Str::make(a, "xy");
    // join takes MyStr* pointers, not const ones.
    MyStr* const parts[3] = {const_cast<MyStr*>(word.get()),
                             const_cast<MyStr*>(word.get()),
                             const_cast<MyStr*>(word.get())};
    SHOW("mystr_join",
         mystr::Str(mystr_join(a, parts, 3, sep.c_str())).c_str());

    // split writes views into `s`: no copies, and they die with the arena.
    uint32_t count = 0;
    MyStrView* fields = mystr_split(a, s, ", ", &count);
    std::printf("  split -> %u fields:", count);
    for (uint32_t i = 0; i < count; ++i) {
        std::printf(" [%.*s]", (int)fields[i].len, (const char*)fields[i].data);
    }
    std::printf("\n");
}

void numbers(MyArena* a) {

    EXAMPLE("reading a number back");

    const mystr::Str number = mystr::Str::make(a, "-1234");
    int64_t i = 0;
    SHOW("to_i64", number.to_i64(&i) ? std::to_string(i).c_str() : "failed");

    const mystr::Str word = mystr::Str::make(a, "12x");
    int64_t bad = 0;
    SHOW("to_i64(\"12x\")", word.to_i64(&bad) ? "true" : "failed");

    const mystr::Str big = mystr::Str::make(a, "18446744073709551615");
    uint64_t u = 0;
    SHOW("to_u64", big.to_u64(&u) ? "true" : "failed");

    const mystr::Str real = mystr::Str::make(a, "-1.5");
    double d = 0;
    SHOW("to_double",
         real.to_double(&d) ? std::to_string(d).c_str() : "failed");
}

void bad_pointers(MyArena* a) {

    EXAMPLE("bad pointers come back as an empty Str, not a fault");

    const mystr::Str no_arena = mystr::Str::make(NULL, "x");
    SHOW("make(NULL, \"x\") ok()", no_arena.ok() ? "true" : "false");
    SHOW("  its c_str()", no_arena.c_str());

    const mystr::Str no_text = mystr::Str::make(a, NULL);
    SHOW("make(a, NULL) ok()", no_text.ok() ? "true" : "false");
}

// Small self-check, so running the examples is also a test.
void expect(bool cond, const char* what) {

    if (!cond) {
        std::printf("  FAILED: %s\n", what);
        ++failures;
    }
}

} // namespace examples

int main() {

    using namespace examples;

    MyArena* a = mymem_arena_create(kArenaBytes);
    if (a == NULL) {
        std::fprintf(stderr, "mystr_examples: %s\n", mymem_last_error());
        return 2;
    }

    make_strings(a);
    mymem_arena_clear(a);
    failed_make(a);
    mymem_arena_clear(a);
    reading_a_string(a);
    comparing(a);
    searching(a);
    views(a);
    rewriting(a);
    numbers(a);
    bad_pointers(a);
    mymem_arena_clear(a);

    // The examples' claims, checked.
    const mystr::Str s = mystr::Str::make(a, "the quick brown fox");
    expect(s.find("quick").offset() == 4, "find offset");
    expect(s.find("zebra").none(), "find miss is none");
    expect(!s.starts_with("fox") && s.ends_with("fox"), "prefix/suffix");
    expect(mystr::Str::make_exact(a, "ab\0cd", 5).size() == 5,
           "make_exact NUL");
    expect(!mystr::Str::make(NULL, "x").ok(), "null arena is not ok");
    expect(mystr::Str().empty(), "default Str is empty");

    mymem_arena_destroy(a);
    std::printf("\n%s\n",
                failures == 0 ? "all examples hold" : "examples failed");
    return failures == 0 ? 0 : 1;
}
