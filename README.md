# Steve's Libs

[![tests](https://github.com/sjk7/steve/actions/workflows/tests.yml/badge.svg?branch=main)](https://github.com/sjk7/steve/actions/workflows/tests.yml?query=branch%3Amain)

Two small libraries in C99 with C++ wrappers and no dependencies beyond the C standard library and the OS:

- **mymem**: arena allocators (push, pop, mark, temp, scratch).
- **mystr**: strings that live in an arena (`MyStr` in C, `mystr::Str` in C++).

The aim is fast, simple memory and strings, with no per-object frees and no locks. The goal is to [outperform](mymem/perf/README.md) `std::string` with `MyStr`, and every row is checked against it for speed on MSVC, clang-cl, clang and GCC on macOS, and GCC on Ubuntu (see `mymem/perf/`).

Latest from CI, updated on every push whose job ran on Intel x64 or the Apple M1 (the timings that count; AMD runners are skipped). They are kept on the [perf-latest release](https://github.com/sjk7/steve/releases/tag/perf-latest); each link downloads the page, and each page names its commit and CPU:

- **MSVC (VS 2026):** C API [md](https://github.com/sjk7/steve/releases/download/perf-latest/c_msvc.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/c_msvc.html), mystr::Str [md](https://github.com/sjk7/steve/releases/download/perf-latest/str_msvc.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/str_msvc.html)
- **clang-cl:** C API [md](https://github.com/sjk7/steve/releases/download/perf-latest/c_clangcli.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/c_clangcli.html), mystr::Str [md](https://github.com/sjk7/steve/releases/download/perf-latest/str_clangcli.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/str_clangcli.html)
- **clang on macOS (M1):** C API [md](https://github.com/sjk7/steve/releases/download/perf-latest/c_mac.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/c_mac.html), mystr::Str [md](https://github.com/sjk7/steve/releases/download/perf-latest/str_mac.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/str_mac.html)
- **GCC on Ubuntu:** C API [md](https://github.com/sjk7/steve/releases/download/perf-latest/c_gcc_linux.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/c_gcc_linux.html), mystr::Str [md](https://github.com/sjk7/steve/releases/download/perf-latest/str_gcc_linux.md) / [html](https://github.com/sjk7/steve/releases/download/perf-latest/str_gcc_linux.html)

Local runs (committed), per toolchain:

- **MSVC:** [C API](mymem/perf/c_msvc.md), [mystr::Str](mymem/perf/str_class.md)
- **clang-cl:** [C API](mymem/perf/c_clangcli.md), [mystr::Str](mymem/perf/str_class.md)
- **clang on macOS:** [C API](mymem/perf/c_mac.md), [mystr::Str](mymem/perf/str_mac.md)
- **GCC on macOS:** [C API](mymem/perf/c_gcc_mac.md), [mystr::Str](mymem/perf/str_gcc_mac.md)
- **GCC on Ubuntu** (x86-64, timed on a GitHub Actions runner): [C API](mymem/perf/c_gcc_linux.md), [mystr::Str](mymem/perf/str_gcc_linux.md)

String map (`mystr_map` vs `std::unordered_map`):

- **clang on macOS:** [map](mymem/perf/map_mac.md)

Static analysis: see [SAST Tools](#sast-tools).

## Arena (C)

```c
#include "mymem.h"

typedef struct Point {
    double x, y;
} Point;

int main(void) {
    MyArena* arena = mymem_arena_create(1u * MYMEM_MIB); /* 1 MiB */
    if (arena == NULL) {
        return 1;
    }

    /* Typed arrays, and strings, pushed into the arena. */
    Point* pts = MYMEM_PUSH_ARRAY(arena, Point, 3);
    int* counts = MYMEM_PUSH_ARRAY_ZERO(arena, int, 100);
    const char* path = mymem_arena_push_fmt(arena, "/etc/%s", "config.ini");

    /* Scratch work: everything pushed after the mark goes away at pop_to. */
    MyMark mark = mymem_arena_mark(arena);
    double* tmp = MYMEM_PUSH_ARRAY(arena, double, 4096);
    tmp[0] = 1.0;
    mymem_arena_pop_to(arena, mark);

    (void)pts;
    (void)counts;
    (void)path;

    mymem_arena_clear(arena);   /* reuse the memory */
    mymem_arena_destroy(arena); /* give it back */
    return 0;
}
```

## Arena (C++)

```cpp
#include "mymem.hpp"

struct Point {
    double x, y;
};

int main() {
    mymem::Arena arena(1u * MYMEM_MIB); // destroyed when it goes out of scope
    if (!arena.valid()) {
        return 1;
    }

    // Typed pushes: right size and alignment, no casts. nullptr if full.
    Point* pts = mymem::push<Point>(arena.get(), 3);
    int* counts = mymem::push_zero<int>(arena.get(), 100);
    char* name = mymem::push_str(arena.get(), "config.ini");
    if (pts == nullptr || counts == nullptr || name == nullptr) {
        return 1;
    }

    {
        mymem::Temp temp(arena.get()); // pushes inside this block ...
        double* tmp = mymem::push<double>(arena.get(), 4096);
        if (tmp != nullptr) {
            tmp[0] = 1.0;
        }
    } // ... are dropped here, even if an exception leaves the block

    {
        // This thread's scratch arena, kept out of the arena in use.
        mymem::Scratch scratch({arena.get()});
        if (scratch.valid()) {
            char* line = mymem::push_str(scratch.get(), "temporary");
            (void)line;
        }
    } // scratch memory dropped here

    return 0;
}
```

## MyStr (C)

```c
#include "mystr.h"

#include <stdio.h>

int main(void) {
    MyArena* arena = mymem_arena_create(64u * MYMEM_KIB);

    /* A failed make returns a shared empty "failed string", never NULL. */
    const MyStr* s = mystr_new(arena, "  Hello, World  ");
    if (!mystr_ok(s)) {
        return 1;
    }

    /* Search: a MyPos knows whether it found anything. */
    MyPos at = mystr_find(s, "World");
    if (mystr_pos_found(at)) {
        printf("found at %u\n", at.v);
    }
    printf("%s\n", mystr_contains(s, ", ") ? "has a comma" : "no comma");

    /* Views point into the string: no copy, so print them with %.*s. */
    MyStrView t = mystr_trim(s);
    printf("[%.*s]\n", (int)t.len, (const char*)t.data);

    /* Split at a separator: an array of views. */
    uint32_t n = 0;
    const MyStr* line = mystr_new(arena, "alice,30,London");
    MyStrView* fields = mystr_split(arena, line, ",", &n);
    for (uint32_t i = 0; fields != NULL && i < n; ++i) {
        printf("field %u: %.*s\n", i, (int)fields[i].len,
               (const char*)fields[i].data);
    }

    /* Numbers, both ways. */
    int64_t v = 0;
    const MyStr* num = mystr_from_i64(arena, -42);
    if (mystr_to_i64(num, &v)) {
        printf("%lld\n", (long long)v);
    }

    /* Replace, and build a string piece by piece. */
    const MyStr* r = mystr_replace_all(arena, s, mystr_this("l"), mystr_with("L"));
    MyStrBuilder* b = mystr_builder_begin(arena);
    mystr_builder_add_cstr(b, "item: ");
    mystr_builder_add_fmt(b, "%d", 42);
    const MyStr* built = mystr_builder_end(b);
    printf("%s | %s\n", mystr_cstr(r), mystr_cstr(built));

    /* Interning: one copy per distinct text, so equality is a pointer test. */
    MyInterned a1 = mystr_intern(arena, "content-type");
    MyInterned a2 = mystr_intern(arena, "content-type");
    printf("%s\n", mystr_interned_eq(a1, a2) ? "same" : "different");

    mymem_arena_destroy(arena);
    return 0;
}
```

## mystr::Str (C++)

```cpp
#include "mymem.hpp"
#include "mystr.hpp"

#include <cstdio>

int main() {
    mymem::Arena arena(64u * MYMEM_KIB);
    if (!arena.valid()) {
        return 1;
    }

    // A Str is one pointer; the arena owns the bytes.
    const mystr::Str s = mystr::Str::make(arena.get(), "Hello, World");
    if (!s.ok()) {
        return 1;
    }

    if (s == "Hello, World" && s.starts_with("Hello") && s.ends_with("World")) {
        std::printf("%zu bytes: %s\n", (std::size_t)s.size(), s.c_str());
    }

    // Search, then a view of what was found (no copy).
    const mystr::Pos at = s.find("World");
    if (at.found()) {
        const mystr::View w = s.sub(at, 5);
        std::printf("%.*s at %u\n", (int)w.size(), (const char*)w.data(),
                    (unsigned)at.offset());
    }

    // Compare as std::string does; trim and format.
    const mystr::Str hello = mystr::Str::make(arena.get(), "Hello");
    const mystr::View t = mystr::Str::make(arena.get(), "  hi  ").trim();
    const mystr::Str item = mystr::Str::format(arena.get(), "item %d;", 7);
    std::printf("%d %zu %s\n", hello < s ? 1 : 0, (std::size_t)t.size(),
                item.c_str());

    // Numbers.
    int64_t back = 0;
    const mystr::Str n = mystr::Str::from_i64(arena.get(), -42);
    if (n.to_i64(&back)) {
        std::printf("%lld\n", (long long)back);
    }
    return 0;
}
```

## SAST Tools

[PVS-Studio](https://pvs-studio.com/en/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source) - static code analyzer for Enterprise (C, C++, C#, Go, and Java) and Web (JS and TS) development.
