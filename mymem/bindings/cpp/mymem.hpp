#pragma once
// mymem.hpp - C++ wrapper for mymem arenas and scratch arenas (C++11).
//
// Only ownership is wrapped: an Arena destroys its arena, and a Scratch ends
// its scope, when they go out of scope, even when an exception leaves it.
// Everything else is the C API: pass get() to any mymem_ function.
#include "mymem.h"
#include <cstddef>
#include <initializer_list>
#include <type_traits>

namespace mymem {

// Push `count` uninitialised T. Arenas never run destructors, so T must not
// need one. Returns nullptr if it does not fit.
template <typename T> T* push(MyArena* arena, std::size_t count = 1) {

    static_assert(std::is_trivially_destructible<T>::value,
                  "arenas never run destructors");
    return static_cast<T*>(mymem_arena_push(
        arena, sizeof(T), mymem_count(count), mymem_align(alignof(T))));
}

// Owns an arena and destroys it in the destructor. Move-only: a function
// can build one and return it by value, so results need no global arena.
class Arena {
  public:
    // Check valid(): creation fails if the address space is not available.
    explicit Arena(std::size_t capacity)
        : arena(mymem_arena_create(capacity)) {}
    ~Arena() { mymem_arena_destroy(arena); }

    Arena(Arena&& other) noexcept : arena(other.arena) {

        other.arena = nullptr;
    }
    Arena& operator=(Arena&& other) noexcept {

        if (this != &other) {
            mymem_arena_destroy(arena);
            arena = other.arena;
            other.arena = nullptr;
        }
        return *this;
    }
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    bool valid() const { return arena != nullptr; }
    MyArena* get() const { return arena; }

  private:
    MyArena* arena;
};

// A scope on one of this thread's scratch arenas: everything pushed on it
// is dropped by the destructor. Not copyable or movable: it belongs to the
// scope that made it. Scopes nest; C++ destroys them in reverse order, as
// the scratch arenas need.
//
// List as conflicts any arena the caller is already using, such as the one
// a result goes into: the scratch arena is never one of them, so ending the
// scope cannot free the result.
class Scratch {
  public:
    Scratch() : temp(mymem_scratch_begin(nullptr, 0)) {}
    explicit Scratch(std::initializer_list<MyArena*> conflicts)
        : temp(mymem_scratch_begin(conflicts.begin(),
                                   static_cast<int>(conflicts.size()))) {}
    ~Scratch() { mymem_scratch_end(temp); }

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    // Check valid(): it fails if no scratch arena could be created, or if
    // both are in the conflicts.
    bool valid() const { return temp.arena != nullptr; }
    MyArena* get() const { return temp.arena; }

  private:
    MyArenaTemp temp;
};

} // namespace mymem
