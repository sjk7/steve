#include "mymem.h"
#include "mymem_private.h"

// Scratch arenas: SCRATCH_COUNT per thread, created on first use. Built on
// the temp API, so each use rolls back to where it began.
//
// Thread-local storage arrived only in C11 (_Thread_local); in C99 use
// each compiler's own spelling.
#if defined(_MSC_VER)
#define THREAD_LOCAL __declspec(thread)
#elif defined(__GNUC__) || defined(__clang__)
#define THREAD_LOCAL __thread
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define THREAD_LOCAL _Thread_local
#else
#error "mymem: no thread-local storage for scratch arenas on this compiler"
#endif

// Two are enough when a function that takes an arena for its result also
// needs scratch space: one of the two is never that result arena.
#define SCRATCH_COUNT 2
static THREAD_LOCAL MyArena* scratch[SCRATCH_COUNT];

static int in_list(const MyArena* arena, MyArena* const* list, int count) {

    for (int i = 0; i < count; ++i) {
        if (list[i] == arena) {
            return 1;
        }
    }
    return 0;
}

MyArenaTemp mymem_scratch_begin(MyArena* const* conflicts, int count) {

    assert(conflicts != NULL || count == 0);
    for (int i = 0; i < SCRATCH_COUNT; ++i) {
        if (scratch[i] == NULL) {
            scratch[i] = mymem_arena_create(MYMEM_SCRATCH_CAPACITY);
            if (scratch[i] == NULL) {
                break; // could not reserve the address space
            }
        }
        if (!in_list(scratch[i], conflicts, count)) {
            return mymem_arena_temp_begin(scratch[i]);
        }
    }
    // Every scratch arena is in `conflicts`, or one could not be created.
    MyArenaTemp none = {NULL, 0};
    return none;
}

void mymem_scratch_end(MyArenaTemp temp) {

    if (temp.arena != NULL) {
        mymem_arena_temp_end(temp);
    }
}

void mymem_scratch_release(void) {

    for (int i = 0; i < SCRATCH_COUNT; ++i) {
        mymem_arena_destroy(scratch[i]);
        scratch[i] = NULL;
    }
}
