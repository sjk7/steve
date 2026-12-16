// mystr_null_test.cpp - the C++ class given a NULL arena or a NULL text.
//
// In a Debug build the class asserts on these (a caller's bug, caught early).
// In a release build it returns the shared failed string instead of faulting.
// This file checks that release behaviour, so it is built with NDEBUG in every
// configuration (see CMakeLists.txt): the asserts are off and the Debug tests
// are free to run. Everything else lives in mystr_test.cpp, which never passes
// a NULL.
#include "mystr.hpp"
#include <cstdio>
#include <cstring>

namespace {

int checks = 0;
int failures = 0;

#define EXPECT(cond)                                                           \
    do {                                                                       \
        ++checks;                                                              \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "FAILED line %d: %s\n", __LINE__, #cond);     \
            ++failures;                                                        \
        }                                                                      \
    } while (0)

// Every way to fail with a NULL is the one shared failed string, never NULL.
void check_failed_nulls(MyArena* a) {

    const MyStr* const failed = mystr::Str::empty_string();
    const mystr::Str d;
    const mystr::Str fails[] = {
        mystr::Str::make(NULL, "x"),
        mystr::Str::make(a, NULL),
        mystr::Str::make_n(a, NULL, 2),
        mystr::Str::make_exact(a, NULL, 2),
        mystr::Str::from_i64(NULL, 1),
        mystr::Str::from_u64(NULL, 1),
        mystr::Str::format(NULL, "%d", 1),
    };
    for (const mystr::Str& s : fails) {
        EXPECT(s.get() == failed && s.get() != NULL);
        EXPECT(!s.ok());
        EXPECT(s == d && s.size() == 0 && s.empty());
        EXPECT(std::strcmp(s.c_str(), "") == 0);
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
        EXPECT(s == mystr::Str() && s.compare(mystr::Str()) == 0);
    }
    // Zero bytes needs no text, so this one really does succeed.
    const mystr::Str empty = mystr::Str::make_exact(a, NULL, 0);
    EXPECT(empty.ok() && empty.size() == 0);
    // A failed substr/replace_all is the same empty Str.
    const mystr::Str one = mystr::Str::make(a, "one");
    EXPECT(!one.substr(NULL, mystr::Pos(), 1).ok());
    EXPECT(!one.replace_all(NULL, mystr_this("o"), mystr_with("0")).ok());
    EXPECT(!one.replace_all(a, mystr_this(NULL), mystr_with("0")).ok());
    EXPECT(!one.replace_all(a, mystr_this("o"), mystr_with(NULL)).ok());
}

} // namespace

int main() {

    MyArena* a = mymem_arena_create(64u * MYMEM_KIB);
    if (a == NULL) {
        std::fprintf(stderr, "mystr_null_test: %s\n", mymem_last_error());
        return 2;
    }
    check_failed_nulls(a);
    check_bad_pointers(a);
    mymem_arena_destroy(a);

    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
