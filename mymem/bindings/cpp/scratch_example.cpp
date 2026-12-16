// scratch_example.cpp - scratch arenas from C++: each mymem::Scratch ends its
// scope in its destructor, so working memory is freed however the scope is
// left, while results live in an arena that is returned or passed in.
#include "mymem.hpp"
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <cstdlib> // std::remove

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);              \
            return 1;                                                          \
        }                                                                      \
    } while (0)

namespace mymem {

// 1. Return an arena. The primes go into a new arena, returned by value
// (moved, never copied). The sieve is working memory on a scratch arena:
// the Scratch destructor frees it as the function returns.
static Arena primes_below(int limit) {

    Arena out(MYMEM_MIB);
    if (!out.valid()) {
        return out;
    }
    Scratch scratch; // `out` is brand new: it cannot be a scratch arena
    bool* composite = push<bool>(scratch.get(),
                                 static_cast<std::size_t>(limit));
    if (composite == nullptr) {
        return out;
    }
    std::memset(composite, 0, static_cast<std::size_t>(limit));
    for (int i = 2; i < limit; ++i) {
        if (composite[i]) {
            continue;
        }
        int* prime = push<int>(out.get());
        if (prime == nullptr) {
            break;
        }
        *prime = i;
        for (int j = i * i; j < limit; j += i) {
            composite[j] = true;
        }
    }
    return out;
}

// 2. Fill an arena the caller passes in. `out` may itself be a scratch
// arena (main passes one), so it is listed as a conflict: this function's
// scratch is then the other one, and ending it cannot free the result.
static int* squares_into(MyArena* out, int n) {

    Scratch scratch{out};
    if (!scratch.valid()) {
        return nullptr;
    }
    int* work = push<int>(scratch.get(), static_cast<std::size_t>(n));
    int* result = push<int>(out, static_cast<std::size_t>(n));
    if (work == nullptr || result == nullptr) {
        return nullptr;
    }
    for (int i = 0; i < n; ++i) {
        work[i] = i * i;
    }
    std::memcpy(result, work, sizeof(int) * static_cast<std::size_t>(n));
    return result;
}

// Runs the three examples; returns 0 if every check passes.
int run_scratch_example() {

    // 1. The returned arena owns the primes; the sieve is already gone.
    {
        Arena primes = primes_below(30);
        CHECK(primes.valid());
        const int* p = reinterpret_cast<const int*>(
            mymem_arena_get_data(primes.get()));
        const uint32_t count = mymem_arena_get_used(primes.get()) /
                               static_cast<uint32_t>(sizeof(int));
        std::printf("1. %u primes below 30:", count);
        for (uint32_t i = 0; i < count; ++i) {
            std::printf(" %d", p[i]);
        }
        std::printf("\n");
        CHECK(count == 10 && p[0] == 2 && p[9] == 29);
    } // primes destroyed here

    // 2. Results in a scratch arena of main's own, filled by a function
    // that also uses scratch memory.
    {
        Scratch outer;
        CHECK(outer.valid());
        const int* squares = squares_into(outer.get(), 5);
        CHECK(squares != nullptr);
        std::printf("2. squares: %d %d %d %d %d\n",
                    squares[0],
                    squares[1],
                    squares[2],
                    squares[3],
                    squares[4]);
        CHECK(squares[4] == 16); // still there after squares_into's scope
    } // outer's scratch memory freed here

    // 3. An exception leaves the scope early; the destructor still runs.
    MyArena* arena = nullptr;
    uint32_t used_before = 0;
    uint32_t used_inside = 0;
    try {
        Scratch scratch;
        CHECK(scratch.valid());
        arena = scratch.get();
        used_before = mymem_arena_get_used(arena);
        CHECK(push<char>(arena, 1000) != nullptr);
        used_inside = mymem_arena_get_used(arena);
        throw std::runtime_error("something went wrong");
    } catch (const std::exception& e) {
        std::printf("3. an exception thrown on purpose was caught\n"
                    "   ** AS EXPECTED **\n"
                    "   %s\n"
                    "   scratch used %u bytes, now %u\n\n",
                    e.what(),
                    used_inside,
                    mymem_arena_get_used(arena));
    }
    CHECK(mymem_arena_get_used(arena) == used_before);

    // 4. The checked conveniences: the arena's used bytes and save/load, a
    // temp scope on a named arena, and a saveable offset.
    {
        Arena a(64u * MYMEM_KIB);
        CHECK(a.valid());
        int* xs = push_zero<int>(a.get(), 3);
        CHECK(xs != nullptr && xs[0] == 0 && xs[2] == 0);
        const std::size_t used = a.used();
        CHECK(used == 3 * sizeof(int) && a.capacity() == 64u * MYMEM_KIB);
        const MyOffset at = a.offset_of(xs);
        CHECK(mymem_offset_valid(at) && a.at(at) == xs);
        {
            Temp t(a.get()); // everything pushed here goes at the end
            CHECK(push<char>(a.get(), 100) != nullptr);
            CHECK(a.used() == used + 100);
        }
        CHECK(a.used() == used);
        CHECK(a.save("cpp_example_arena.bin"));
        Arena b(64u * MYMEM_KIB);
        CHECK(b.valid() && b.load("cpp_example_arena.bin"));
        CHECK(b.used() == used);
        std::remove("cpp_example_arena.bin");
        std::printf("4. capacities, marks, temp scopes and save/load agree\n");
    }

    mymem_scratch_release(); // give this thread's scratch memory back
    std::printf("all checks passed\n");
    return 0;
}

} // namespace mymem

int main() { return mymem::run_scratch_example(); }
