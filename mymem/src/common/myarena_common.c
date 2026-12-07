#include "mymem.h"
#include "mymem_private.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <io.h> /* _commit */
#else
#include <unistd.h> /* fsync */
#endif
#ifdef MYMEM_ASAN
#include <sanitizer/asan_interface.h>
#endif

// Push buffered file data all the way to disk and close, so a returned success
// means the bytes are really written, not just queued in the OS cache. Returns
// 0 on success, else errno from the failing call.
static int finish_file(FILE* file) {

    if (fflush(file) != 0) {
        const int err = errno;
        fclose(file);
        return err;
    }
#ifdef _WIN32
    if (_commit(_fileno(file)) != 0) {
        const int err = errno;
        fclose(file);
        return err;
    }
#else
    if (fsync(fileno(file)) != 0) {
        const int err = errno;
        fclose(file);
        return err;
    }
#endif
    return fclose(file) != 0 ? errno : 0;
}

// Memory past used_bytes is "unused": callers must not touch it. In ASan
// builds it is poisoned, and every change to used_bytes goes through these
// helpers to keep the poisoning in step. Elsewhere they compile to nothing.
static void mark_used(uchar* p, uint32_t n) {

#ifdef MYMEM_ASAN
    ASAN_UNPOISON_MEMORY_REGION(p, n);
#else
    (void)p;
    (void)n;
#endif
}

static void mark_unused(uchar* p, uint32_t n) {

#ifdef MYMEM_ASAN
    ASAN_POISON_MEMORY_REGION(p, n);
#else
    (void)p;
    (void)n;
#endif
}

// Give back used bytes from `from` on that never held data: mark them
// unused without filling, so untouched pages are never forced into memory.
static void release(MyArena* arena, uint32_t from) {

    mark_unused(arena->data + from, arena->used_bytes - from);
    arena->used_bytes = from;
    if (from < arena->low_water) {
        arena->low_water = from;
    }
}

// Drop the used bytes from `from` on: overwrite them in debug builds (see
// MYMEM_FILL_DISCARDED), mark them unused, and shrink used_bytes to `from`.
static void discard(MyArena* arena, uint32_t from) {

    mymem_arena_discard_to(arena, from);
}

// Every public function checks the arena it is given. Capacity is fixed at
// create, and only committed memory can be used, so always
// used_bytes <= committed_bytes <= capacity_bytes.
#define ASSERT_ARENA(a)                                                        \
    assert((a) != NULL && (a)->used_bytes <= (a)->committed_bytes &&           \
           (a)->committed_bytes <= (a)->capacity_bytes)

// Make sure the first `end` bytes (end <= capacity) are committed. Commits
// whole MYMEM_COMMIT_STEPs, the last stopping at the capacity, and poisons
// the new memory for ASan like all unused space. Returns 0, changing
// nothing, if the OS refuses (out of memory or over the commit limit).
static int commit_to(MyArena* arena, uint32_t end) {

    const uint32_t old = arena->committed_bytes;
    if (end <= old) {
        return 1;
    }
    const uint32_t target = mymem_commit_target(end, arena->capacity_bytes);
    if (!mymem_os_commit(arena->data + old, target - old)) {
        return 0;
    }
    mark_unused(arena->data + old, target - old);
    arena->committed_bytes = target;
    return 1;
}

// The text of this thread's most recent failure: every failed MyResult's
// message points here, and mymem_last_error returns it. One per thread, so
// threads never overwrite each other's messages (see MyResult in mytypes.h).
static MYMEM_THREAD_LOCAL char last_error_message[512];

// The end of every message about a size or offset over MYMEM_MAX_SIZE.
#define TOO_LARGE ": uint32 max is the maximum size: 4294967295 bytes"

// Build a failed MyResult. The message is printf-style `fmt`, followed by
// ": <strerror(err)>" when `err` is non-zero.
static MYMEM_COLD MyResult fail(int err, const char* fmt, ...) {

    const MyResult result = {0, last_error_message, 0};
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt);
    const int len = vsnprintf(
        last_error_message, sizeof(last_error_message), fmt, args);
    va_end(args);

    if (err != 0 && len >= 0 && (size_t)len < sizeof(last_error_message)) {
        snprintf(last_error_message + len,
                 sizeof(last_error_message) - (size_t)len,
                 ": %s",
                 strerror(err));
    }
    return result;
}

// fail() for the other libraries built on the arena (mystr): the same
// thread-local message buffer, so mymem_last_error returns it too.
MYMEM_COLD MyResult mymem_fail(const char* fmt, ...) {

    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt);
    vsnprintf(last_error_message, sizeof(last_error_message), fmt, args);
    va_end(args);
    const MyResult result = {0, last_error_message, 0};
    return result;
}

// "N" followed by `one` or `many` (" byte" / " bytes"), exact for any uint64_t:
// MSVC's older C runtimes lack %llu, and going through a double would round
// sizes past 2^53. `buf` must hold at least TEXT_MAX chars. Returns buf, for
// use as a %s argument.
#define TEXT_MAX 48
// push_text() writes "N element(s) of S bytes": two TEXT_MAX strings and
// " of " between them, plus the terminator.
#define PUSH_TEXT_MAX (2 * TEXT_MAX + 4)
static const char* count_text(uint64_t n, const char* one, const char* many,
                              char* buf) {

    char digits[21]; // 2^64 - 1 has 20 digits
    const char* unit = n == 1 ? one : many;
    int i = 20;
    digits[i] = '\0';
    do {
        digits[--i] = (char)('0' + (int)(n % 10));
        n /= 10;
    } while (n != 0);
    snprintf(buf, TEXT_MAX, "%s%s", digits + i, unit);
    return buf;
}

// "1 byte" or "N bytes".
static const char* bytes_text(uint64_t n, char* buf) {

    return count_text(n, " byte", " bytes", buf);
}

// Just the number, for offsets and marks.
static const char* number_text(uint64_t n, char* buf) {

    return count_text(n, "", "", buf);
}

static MyResult ok(void) {

    const MyResult result = {1, "", 0};
    return result;
}

// A successful MyResult carrying a value: an offset or a count.
static MyResult ok_with(uint32_t value) {

    const MyResult result = {1, "", value};
    return result;
}

MyResult mymem_last_error(void) {

    const MyResult result = {
        last_error_message[0] == '\0' ? 1u : 0u, last_error_message, 0};
    return result;
}

// One id per arena, unique in practice for the life of the process (see
// MyArena). Two arenas can share a capacity or an address after one is
// destroyed; they never share an id, so a stale pointer is caught rather
// than trusted.
//
// No lock and no pthread: each thread numbers its own arenas. The high 16
// bits are a per-thread number (0 for the first thread to create one, then
// 1, 2, ... from an atomic counter shared by all threads); the low 16 bits
// count that thread's arenas, starting at 1 so 0 is never an id. An id
// repeats only after one thread makes 65535 arenas, or a 65536th thread
// appears. The counter is a single atomic add, so no mutex is ever taken.
static uint32_t next_thread_number;

static uint32_t claim_thread_number(void) {

#ifdef _MSC_VER
    const uint32_t mine = (uint32_t)_InterlockedIncrement(
                              (volatile long*)&next_thread_number) -
                          1u;
#else
    const uint32_t mine = __atomic_fetch_add(
        &next_thread_number, 1u, __ATOMIC_RELAXED);
#endif
    return mine & 0xFFFFu;
}

static uint32_t new_arena_id(void) {

    static MYMEM_THREAD_LOCAL uint32_t base; // this thread's high bits
    static MYMEM_THREAD_LOCAL uint32_t count;
    static MYMEM_THREAD_LOCAL uint32_t claimed;
    if (!claimed) {
        base = claim_thread_number() << 16;
        claimed = 1;
    }
    ++count;
    return base | (count & 0xFFFFu);
}

MyArena* mymem_arena_create(size_t size) {

    char text[TEXT_MAX];
    if ((uint64_t)size > MYMEM_MAX_SIZE) {
        fail(0,
             "cannot create an arena of %s" TOO_LARGE,
             bytes_text(size, text));
        return NULL;
    }
    if (size == 0) {
        fail(0,
             "cannot create an arena of 0 bytes: the size must be at "
             "least 1 byte");
        return NULL;
    }
    MyArena* arena = (MyArena*)malloc(sizeof(MyArena));
    if (arena == NULL) {
        fail(0, "Out of memory: cannot create an arena");
        return NULL;
    }
    // Address space only: memory is committed as the arena fills.
    uchar* data = mymem_os_reserve((uint32_t)size);
    if (data == NULL) {
        free(arena);
        fail(0,
             "cannot create an arena of %s: no address space for it",
             bytes_text(size, text));
        return NULL;
    }
    // data, capacity_bytes and id are const: set once here, by copying in a
    // fully initialised struct, and never again (see struct MyArena).
    {
        MyArena init = {
            data, 0, 0, (uint32_t)size, new_arena_id(), 0xFFFFFFFFu, 0, 0};
        memcpy(arena, &init, sizeof(init));
    }
    return arena;
}

uint32_t mymem_arena_id(const MyArena* arena) {

    ASSERT_ARENA(arena);
    return arena->id;
}

MyResult mymem_arena_offset_of(const MyArena* arena, const void* p) {

    ASSERT_ARENA(arena);
    const uintptr_t base = (uintptr_t)arena->data;
    const uintptr_t at = (uintptr_t)p;
    if (at < base || at > base + arena->used_bytes) {
        char have[TEXT_MAX];
        return fail(0,
                    "the pointer is not inside this arena: it uses %s",
                    bytes_text(arena->used_bytes, have));
    }
    return ok_with((uint32_t)(at - base));
}

const void* mymem_arena_at(const MyArena* arena, uint32_t offset) {

    ASSERT_ARENA(arena);
    if (offset > arena->used_bytes) {
        return NULL;
    }
    return arena->data + offset;
}

void mymem_arena_destroy(MyArena* arena) {

    if (arena == NULL) {
        return;
    }
    // Unpoison before releasing: ASan would otherwise still treat the
    // addresses as poisoned if a later mapping reuses them. Only committed
    // memory was ever poisoned.
    mark_used(arena->data, arena->committed_bytes);
    mymem_os_release(arena->data, arena->capacity_bytes);
    free(arena);
}

void mymem_arena_clear(MyArena* arena) {

    ASSERT_ARENA(arena);
    discard(arena, 0);
}

uint32_t mymem_arena_get_capacity(const MyArena* arena) {

    ASSERT_ARENA(arena);
    return arena->capacity_bytes;
}

uint32_t mymem_arena_get_used(const MyArena* arena) {

    ASSERT_ARENA(arena);
    return arena->used_bytes;
}

uint32_t mymem_arena_get_committed(const MyArena* arena) {

    ASSERT_ARENA(arena);
    return arena->committed_bytes;
}

MyResult mymem_arena_pop(MyArena* arena, size_t size) {

    ASSERT_ARENA(arena);
    char text[TEXT_MAX];
    char have[TEXT_MAX];
    if ((uint64_t)size > MYMEM_MAX_SIZE) {
        return fail(0, "cannot pop %s" TOO_LARGE, bytes_text(size, text));
    }
    if (size > arena->used_bytes) {
        return fail(0,
                    "cannot pop %s: the arena uses only %s",
                    bytes_text(size, text),
                    bytes_text(arena->used_bytes, have));
    }
    discard(arena, arena->used_bytes - (uint32_t)size);
    return ok();
}

MyResult mymem_arena_pop_to(MyArena* arena, size_t mark) {

    ASSERT_ARENA(arena);
    char text[TEXT_MAX];
    char have[TEXT_MAX];
    if ((uint64_t)mark > MYMEM_MAX_SIZE) {
        return fail(
            0, "cannot pop to mark %s" TOO_LARGE, number_text(mark, text));
    }
    if (mark > arena->used_bytes) {
        return fail(0,
                    "cannot pop to mark %s: the arena uses only %s",
                    number_text(mark, text),
                    bytes_text(arena->used_bytes, have));
    }
    discard(arena, (uint32_t)mark);
    return ok();
}

MyArenaTemp mymem_arena_temp_begin(MyArena* arena) {

    ASSERT_ARENA(arena);
    const MyArenaTemp temp = {arena, arena->used_bytes, arena->id};
    return temp;
}

void mymem_arena_temp_end(MyArenaTemp temp) {

    // A mark from another arena (or one loaded since) must not roll this
    // one back to a byte count that means something else there.
    assert(temp.arena == NULL || temp.id == temp.arena->id);
    // The mark came from temp_begin, so this fails only if scopes were
    // ended out of order (or the arena cleared in between): a bug.
    const MyResult r = mymem_arena_pop_to(temp.arena, temp.mark);
    assert(r.success);
    (void)r;
}

uchar* mymem_arena_get_data(const MyArena* arena) {

    ASSERT_ARENA(arena);
    return arena->data;
}

MyResult mymem_arena_reserve(MyArena* arena, size_t size) {

    ASSERT_ARENA(arena);
    char text[TEXT_MAX];
    if ((uint64_t)size > MYMEM_MAX_SIZE) {
        return fail(0, "cannot reserve %s" TOO_LARGE, bytes_text(size, text));
    }
    if (!mymem_room_for(arena->used_bytes, arena->capacity_bytes, size)) {
        return fail(0,
                    "Arena full: cannot reserve %s, %lu free",
                    bytes_text(size, text),
                    (unsigned long)(arena->capacity_bytes - arena->used_bytes));
    }
    // used_bytes does not move: the room is committed and left free.
    if (!commit_to(arena, arena->used_bytes + (uint32_t)size)) {
        return fail(
            0, "Out of memory: cannot commit %s more", bytes_text(size, text));
    }
    return ok();
}

MyResult mymem_arena_write(MyArena* arena, const void* data, size_t size) {

    ASSERT_ARENA(arena);
    assert(data != NULL || size == 0);

    char text[TEXT_MAX];
    if ((uint64_t)size > MYMEM_MAX_SIZE) {
        return fail(0, "cannot write %s" TOO_LARGE, bytes_text(size, text));
    }
    // used_bytes <= capacity_bytes always, so this cannot wrap.
    const uint32_t free_bytes = arena->capacity_bytes - arena->used_bytes;
    if (!mymem_room_for(arena->used_bytes, arena->capacity_bytes, size)) {
        return fail(0,
                    "Arena full: cannot write %s, %lu free",
                    bytes_text(size, text),
                    (unsigned long)free_bytes);
    }
    if (!commit_to(arena, arena->used_bytes + (uint32_t)size)) {
        return fail(
            0, "Out of memory: cannot commit %s more", bytes_text(size, text));
    }
    if (size != 0) {
        mark_used(arena->data + arena->used_bytes, (uint32_t)size);
        memcpy(arena->data + arena->used_bytes, data, size);
    }
    arena->used_bytes += (uint32_t)size;
    return ok();
}

// Check that `size` bytes at `offset` are used bytes of the arena, for read
// and get (`verb` names which in the message).
static MyResult check_range(const MyArena* arena, const char* verb,
                            size_t offset, size_t size) {

    if (mymem_range_ok(arena->used_bytes, offset, size)) {
        return ok();
    }
    char want[TEXT_MAX];
    char at[TEXT_MAX];
    char have[TEXT_MAX];
    if ((uint64_t)size > MYMEM_MAX_SIZE || (uint64_t)offset > MYMEM_MAX_SIZE) {
        return fail(0,
                    "cannot %s %s at offset %s" TOO_LARGE,
                    verb,
                    bytes_text(size, want),
                    number_text(offset, at));
    }
    return fail(0,
                "cannot %s %s at offset %s: the arena uses only %s",
                verb,
                bytes_text(size, want),
                number_text(offset, at),
                bytes_text(arena->used_bytes, have));
}

uchar* mymem_arena_read(const MyArena* arena, size_t offset, size_t size) {

    ASSERT_ARENA(arena);
    if (!check_range(arena, "read", offset, size).success) {
        return NULL;
    }
    return arena->data + offset;
}

MyResult mymem_arena_get(const MyArena* arena, size_t offset, void* dst,
                         size_t size) {

    ASSERT_ARENA(arena);
    assert(dst != NULL || size == 0);

    const MyResult r = check_range(arena, "get", offset, size);
    if (!r.success) {
        return r;
    }
    if (size != 0) {
        memcpy(dst, arena->data + offset, size);
    }
    return ok();
}

// What a push asked for, for messages: "N bytes" when size is 1, else
// "N elements of S bytes".
static const char* push_text(size_t size, size_t count, char* buf) {

    char n[TEXT_MAX];
    char each[TEXT_MAX];
    if (size == 1) {
        return bytes_text(count, buf);
    }
    snprintf(buf,
             PUSH_TEXT_MAX,
             "%s of %s",
             count_text(count, " element", " elements", n),
             bytes_text(size, each));
    return buf;
}

// Reserve `count` elements of `size` bytes at an `align`-aligned address,
// for the push functions. Returns NULL, changing nothing and setting the
// message for mymem_last_error, if `align` is not a power of two, if
// size * count is over MYMEM_MAX_SIZE, or if it does not fit in the free
// space; on success sets *bytes to size * count.
static uchar* reserve(MyArena* arena, size_t size, size_t count, size_t align,
                      uint32_t* bytes) {

    ASSERT_ARENA(arena);
    // All the size, overflow and alignment arithmetic is in
    // mymem_push_fits. The address is aligned, not just the offset, so
    // alignments larger than a page are still honoured.
    // align is size_t so that nothing is cut short on the way in: an
    // alignment over the limit fails here, before the uint32_t arithmetic.
    if ((uint64_t)align > MYMEM_MAX_SIZE) {
        char what[PUSH_TEXT_MAX];
        char at[TEXT_MAX];
        fail(0,
             "cannot push %s at alignment %s" TOO_LARGE,
             push_text(size, count, what),
             number_text(align, at));
        return NULL;
    }
    uint32_t start = 0;
    if (!mymem_push_fits((uintptr_t)arena->data,
                         arena->used_bytes,
                         arena->capacity_bytes,
                         size,
                         count,
                         (uint32_t)align,
                         &start,
                         bytes)) {
        char what[PUSH_TEXT_MAX];
        char free_text[TEXT_MAX];
        char pad_text[TEXT_MAX];
        push_text(size, count, what);
        if (align == 0 || (align & (align - 1)) != 0) {
            char align_text[TEXT_MAX];
            fail(0,
                 "cannot push %s: alignment %s is not a power of two",
                 what,
                 number_text(align, align_text));
            return NULL;
        }
        if (size != 0 && (uint64_t)count > MYMEM_MAX_SIZE / (uint64_t)size) {
            fail(0, "cannot push %s" TOO_LARGE, what);
            return NULL;
        }
        // What the push needs in total: the elements plus any padding to
        // reach the alignment. size * count was checked above, so it fits.
        const uint32_t free_bytes = arena->capacity_bytes - arena->used_bytes;
        const uint32_t misalign = (uint32_t)(((uintptr_t)arena->data +
                                              arena->used_bytes) &
                                             (uintptr_t)(align - 1));
        // align <= MYMEM_MAX_SIZE (checked above), so this cast is exact.
        const uint32_t pad = misalign != 0 ? (uint32_t)align - misalign : 0;
        const uint64_t wanted_bytes = (uint64_t)size * count;
        const uint64_t needed = wanted_bytes + pad;
        char need_text[TEXT_MAX];
        char wanted_text[TEXT_MAX];
        // "is" only for exactly one byte; every other count reads "are".
        const char* avail = free_bytes == 1 ? "is" : "are";
        // A larger arena helps only if this one is below the uint32_t limit; at
        // the limit there is no larger arena, so say what does apply.
        // (Avoid the phrase "uint32 max": a fit failure must not read as a
        // size-limit failure, which tests/mymem_bounds_test.c checks.)
        const char* advice =
            arena->capacity_bytes >= MYMEM_MAX_SIZE
                ? "the arena cannot be made any larger (uint32_t sizes have a "
                  "ceiling); pop or clear it to reclaim space, or split the "
                  "data across several arenas"
                : "create a larger arena";
        if (pad != 0) {
            fail(0,
                 "cannot push %s: aligned, it needs %s (%s plus %s of "
                 "padding), but only %s %s available; %s",
                 what,
                 bytes_text(needed, need_text),
                 bytes_text(wanted_bytes, wanted_text),
                 bytes_text(pad, pad_text),
                 bytes_text(free_bytes, free_text),
                 avail,
                 advice);
        } else {
            fail(0,
                 "cannot push %s: wanted %s, but only %s %s available; %s",
                 what,
                 bytes_text(needed, need_text),
                 bytes_text(free_bytes, free_text),
                 avail,
                 advice);
        }
        return NULL;
    }
    if (!commit_to(arena, start + *bytes)) {
        char text[TEXT_MAX];
        fail(0,
             "Out of memory: cannot commit %s more",
             bytes_text(*bytes, text));
        return NULL; // nothing changed
    }

    // The bytes skipped to reach the alignment count as used, so they are
    // zeroed and opened up: save() writes every used byte, and ASan must not
    // see that as reading poisoned memory. Zeros also keep saved files the
    // same for the same contents.
    const uint32_t pad = start - arena->used_bytes;
    if (pad != 0) {
        mark_used(arena->data + arena->used_bytes, pad);
        memset(arena->data + arena->used_bytes, 0, pad);
    }
    mark_used(arena->data + start, *bytes);
    arena->used_bytes = start + *bytes;
    return arena->data + start;
}

// Not inlined into callers: its failure path formats messages, and LTO
// would otherwise pull that (and its stack frame) into hot functions that
// only use the fast path. mymem_arena_push_fast covers the common case.
MYMEM_NOINLINE void* mymem_arena_push(MyArena* arena, size_t size, size_t count,
                                      size_t align) {

    uint32_t bytes = 0;
    uchar* p = reserve(arena, size, count, align, &bytes);
#ifdef MYMEM_FILL_FRESH
    if (p != NULL) {
        memset(p, MYMEM_FRESH_BYTE, bytes);
    }
#endif
    return p;
}

void* mymem_arena_push_zero(MyArena* arena, size_t size, size_t count,
                            size_t align) {

    uint32_t bytes = 0;
    uchar* p = reserve(arena, size, count, align, &bytes);
    if (p != NULL) {
        memset(p, 0, bytes);
    }
    return p;
}

void* mymem_arena_push_copy(MyArena* arena, const void* src, size_t size,
                            size_t count, size_t align) {

    assert(src != NULL || size == 0 || count == 0);
    uint32_t bytes = 0;
    uchar* p = reserve(arena, size, count, align, &bytes);
    if (p != NULL && bytes != 0) {
        memcpy(p, src, bytes);
    }
    return p;
}

char* mymem_arena_push_strn(MyArena* arena, const char* s, size_t n) {

    assert(s != NULL || n == 0);
    // Stop at a terminator within n, like strndup; memchr never reads past
    // the first match.
    const char* nul = n != 0 ? (const char*)memchr(s, '\0', n) : NULL;
    const size_t len = nul != NULL ? (size_t)(nul - s) : n;
    if ((uint64_t)len >= MYMEM_MAX_SIZE) {
        char text[TEXT_MAX];
        fail(0,
             "cannot push a string of %s and its NUL" TOO_LARGE,
             bytes_text(len, text));
        return NULL; // len + 1 bytes could never fit
    }
    uint32_t bytes = 0;
    char* p = (char*)reserve(arena, 1, len + 1, 1, &bytes);
    if (p == NULL) {
        return NULL;
    }
    if (len != 0) {
        memcpy(p, s, len);
    }
    p[len] = '\0';
    return p;
}

char* mymem_arena_push_str(MyArena* arena, const char* s) {

    assert(s != NULL);
    return mymem_arena_push_strn(arena, s, strlen(s));
}

char* mymem_arena_push_fmt(MyArena* arena, const char* fmt, ...) {

    ASSERT_ARENA(arena);
    assert(fmt != NULL);

    // Measure on a copy of the arguments, then format straight into the
    // arena with the originals.
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_start sets it
    va_list args;
    va_start(args, fmt);
    // NOLINTNEXTLINE(cppcoreguidelines-init-variables): va_copy sets it
    va_list measure;
    va_copy(measure, args);
    const int len = vsnprintf(NULL, 0, fmt, measure);
    va_end(measure);
    if (len < 0) {
        va_end(args);
        fail(0, "cannot format '%s': encoding error", fmt);
        return NULL;
    }
    uint32_t bytes = 0;
    char* p = (char*)reserve(arena, 1, (size_t)len + 1, 1, &bytes);
    if (p != NULL) {
        vsnprintf(p, (size_t)len + 1, fmt, args);
    }
    va_end(args);
    return p;
}

// --- Slices ---

// Put the view itself in the arena. The bytes it points at are not copied.
static MySlice* new_slice(MyArena* arena, const uchar* data, uint32_t len) {

    MySlice* slice = (MySlice*)mymem_arena_push(
        arena, sizeof(MySlice), 1, (uint32_t)MYMEM_ALIGNOF(void*));
    if (slice != NULL) {
        slice->data = data;
        slice->len = len;
    }
    return slice;
}

MySlice* mymem_slice_view(MyArena* arena, const void* data, size_t len) {

    ASSERT_ARENA(arena);
    assert(data != NULL || len == 0);
    char text[TEXT_MAX];
    if ((uint64_t)len > MYMEM_MAX_SIZE) {
        fail(0, "cannot slice %s" TOO_LARGE, bytes_text(len, text));
        return NULL;
    }
    return new_slice(arena, (const uchar*)data, (uint32_t)len);
}

MySlice* mymem_slice_at(MyArena* arena, size_t offset, size_t len) {

    ASSERT_ARENA(arena);
    if (!mymem_range_ok(arena->used_bytes, offset, len)) {
        char want[TEXT_MAX];
        char at[TEXT_MAX];
        char have[TEXT_MAX];
        if ((uint64_t)len > MYMEM_MAX_SIZE ||
            (uint64_t)offset > MYMEM_MAX_SIZE) {
            fail(0,
                 "cannot slice %s at offset %s" TOO_LARGE,
                 bytes_text(len, want),
                 number_text(offset, at));
        } else {
            fail(0,
                 "cannot slice %s at offset %s: the arena uses only %s",
                 bytes_text(len, want),
                 number_text(offset, at),
                 bytes_text(arena->used_bytes, have));
        }
        return NULL;
    }
    return new_slice(arena, arena->data + offset, (uint32_t)len);
}

MySlice* mymem_slice_str(MyArena* arena, const char* s) {

    ASSERT_ARENA(arena);
    assert(s != NULL);
    return mymem_slice_view(arena, s, strlen(s));
}

MySlice* mymem_slice_sub(MyArena* arena, const MySlice* slice, size_t start,
                         size_t len) {

    ASSERT_ARENA(arena);
    assert(slice != NULL);
    if (!mymem_range_ok(slice->len, start, len)) {
        char want[TEXT_MAX];
        char at[TEXT_MAX];
        char have[TEXT_MAX];
        if ((uint64_t)len > MYMEM_MAX_SIZE ||
            (uint64_t)start > MYMEM_MAX_SIZE) {
            fail(0,
                 "cannot slice %s at offset %s" TOO_LARGE,
                 bytes_text(len, want),
                 number_text(start, at));
        } else {
            fail(0,
                 "cannot slice %s at offset %s: the slice uses only %s",
                 bytes_text(len, want),
                 number_text(start, at),
                 bytes_text(slice->len, have));
        }
        return NULL;
    }
    return new_slice(arena, slice->data + start, (uint32_t)len);
}

const uchar* mymem_slice_data(const MySlice* slice) {

    assert(slice != NULL);
    return slice->data;
}

uint32_t mymem_slice_len(const MySlice* slice) {

    assert(slice != NULL);
    return slice->len;
}

int mymem_slice_eq(const MySlice* a, const MySlice* b) {

    assert(a != NULL && b != NULL);
    if (a->len != b->len) {
        return 0;
    }
    return a->len == 0 || memcmp(a->data, b->data, a->len) == 0;
}

int mymem_slice_cmp(const MySlice* a, const MySlice* b) {

    assert(a != NULL && b != NULL);
    const uint32_t n = a->len < b->len ? a->len : b->len;
    const int c = n != 0 ? memcmp(a->data, b->data, n) : 0;
    if (c != 0) {
        return c;
    }
    return a->len < b->len ? -1 : (a->len > b->len ? 1 : 0);
}

// File format, version 2. Every field is little-endian whatever the machine,
// so a file saved on one machine loads on any other:
//
//   offset  size  field
//        0     4  magic   MYMEM_ARENA_MAGIC
//        4     4  version MYMEM_ARENA_VERSION
//        8     8  length  number of data bytes that follow
//       16     -  data    the arena's used bytes
//
// Magic comes first so that a file that is not an arena at all is reported
// as such, not as a version mismatch. The length is 64-bit so the format
// does not limit arena size, even though arenas are uint32_t-sized today.
#define HEADER_BYTES 16

static void put_le(uchar* out, uint64_t value, int n_bytes) {

    for (int i = 0; i < n_bytes; ++i) {
        out[i] = (uchar)(value >> (8 * i));
    }
}

static uint64_t get_le(const uchar* in, int n_bytes) {

    uint64_t value = 0;
    for (int i = n_bytes - 1; i >= 0; --i) {
        value = (value << 8) | in[i];
    }
    return value;
}

MyResult mymem_arena_save(const MyArena* arena,
                          const char* MYMEM_RESTRICT filename) {

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    uchar header[HEADER_BYTES];
    put_le(header + 0, MYMEM_ARENA_MAGIC, 4);
    put_le(header + 4, MYMEM_ARENA_VERSION, 4);
    put_le(header + 8, arena->used_bytes, 8);

    // errno is cleared before each call so a stale value is never reported:
    // if a call fails without setting errno, the message omits strerror.
    errno = 0;
    FILE* file = fopen(filename, "wb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for writing", filename);
    }

    errno = 0;
    if (fwrite(header, 1, HEADER_BYTES, file) != HEADER_BYTES) {
        const int err = errno; // save before fclose can change it
        fclose(file);
        return fail(err, "Failed to write header to '%s'", filename);
    }

    errno = 0;
    if (fwrite(arena->data, 1, arena->used_bytes, file) != arena->used_bytes) {
        const int err = errno;
        fclose(file);
        return fail(err, "Failed to write arena data to '%s'", filename);
    }

    // fwrite only buffers: a full disk may first show up here.
    errno = 0;
    if (fclose(file) != 0) {
        return fail(errno, "Failed to close '%s'", filename);
    }
    return ok();
}

// Open an arena file and check its header. On success, `*file` is
// positioned at the data and `*length` is the data length from the header.
static MyResult open_arena_file(const char* filename, FILE** file,
                                uint64_t* length) {

    errno = 0;
    *file = fopen(filename, "rb");
    if (*file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    uchar header[HEADER_BYTES];
    errno = 0;
    if (fread(header, 1, HEADER_BYTES, *file) != HEADER_BYTES) {
        // A real read error has an errno; a too-short file does not.
        const int err = ferror(*file) ? errno : 0;
        fclose(*file);
        return fail(err,
                    err ? "Failed to read header from '%s'"
                        : "'%s' is too short to be an arena file",
                    filename);
    }
    const uint32_t magic = (uint32_t)get_le(header + 0, 4);
    const uint32_t version = (uint32_t)get_le(header + 4, 4);
    *length = get_le(header + 8, 8);

    if (magic == MYMEM_ARENA_MAGIC && version == MYMEM_ARENA_VERSION &&
        *length > MYMEM_MAX_SIZE) {
        char text[TEXT_MAX];
        fclose(*file);
        return fail(
            0, "'%s' holds %s" TOO_LARGE, filename, bytes_text(*length, text));
    }
    if (magic != MYMEM_ARENA_MAGIC) {
        fclose(*file);
        return fail(0, "'%s' is not an arena file", filename);
    }
    if (version != MYMEM_ARENA_VERSION) {
        fclose(*file);
        return fail(0,
                    "'%s' is arena format version %lu, expected %lu",
                    filename,
                    (unsigned long)version,
                    (unsigned long)MYMEM_ARENA_VERSION);
    }
    return ok();
}

// Append the `length` data bytes of an opened arena file, then close it.
// The arena never grows: if the data does not fit in the free space, this
// fails and the arena is unchanged. On any failure, used_bytes is as it was.
static MyResult append_arena_data(MyArena* arena, FILE* file,
                                  const char* filename, uint64_t length,
                                  uint32_t* offset) {

    const uint32_t start = arena->used_bytes;
    const uint32_t free_bytes = arena->capacity_bytes - start;
    char text[TEXT_MAX];

    if (!mymem_room_for(start, arena->capacity_bytes, length)) {
        fclose(file);
        return fail(0,
                    "'%s' does not fit: it holds %s, the arena has %lu free",
                    filename,
                    bytes_text(length, text),
                    (unsigned long)free_bytes);
    }

    if (!commit_to(arena, start + (uint32_t)length)) {
        fclose(file);
        return fail(0,
                    "Out of memory: cannot commit %s for '%s'",
                    bytes_text(length, text),
                    filename);
    }

    // Claim the bytes before reading into them, so that any failure below
    // is undone by one discard().
    mark_used(arena->data + start, (uint32_t)length);
    arena->used_bytes = start + (uint32_t)length;

    errno = 0;
    if (fread(arena->data + start, 1, (size_t)length, file) != (size_t)length) {
        const int err = ferror(file) ? errno : 0;
        discard(arena, start);
        fclose(file);
        return fail(err,
                    err ? "Failed to read arena data from '%s'"
                        : "'%s' is cut short: it has less data than its "
                          "header says",
                    filename);
    }
    if (fgetc(file) != EOF) {
        discard(arena, start);
        fclose(file);
        return fail(0, "'%s' has more data than its header says", filename);
    }
    errno = 0;
    if (fclose(file) != 0) {
        const int err = errno;
        discard(arena, start);
        return fail(err, "Failed to close '%s'", filename);
    }

    if (offset != NULL) {
        *offset = start;
    }
    return ok();
}

MyResult mymem_arena_load(MyArena* MYMEM_RESTRICT arena,
                          const char* MYMEM_RESTRICT filename) {

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    FILE* file = NULL;
    uint64_t length = 0;
    const MyResult r = open_arena_file(filename, &file, &length);
    if (!r.success) {
        return r; // arena unchanged
    }
    // Check the fit before discarding anything, so a file that is too big
    // leaves the arena unchanged.
    if (!mymem_room_for(0, arena->capacity_bytes, length)) {
        char text[TEXT_MAX];
        fclose(file);
        return fail(0,
                    "'%s' does not fit: it holds %s, the arena's capacity "
                    "is %lu",
                    filename,
                    bytes_text(length, text),
                    (unsigned long)arena->capacity_bytes);
    }
    // Replace the contents: from here, a failure leaves the arena empty.
    discard(arena, 0);
    const MyResult loaded = append_arena_data(
        arena, file, filename, length, NULL);
    if (loaded.success) {
        // The data now holds ids and pointers-as-offsets written under the
        // source arena's id (strings, intern tables). Change this arena's id
        // so nothing recorded under the old id can be mistaken for this
        // arena's own: `id` is const, so copy a fresh struct over it. This is
        // the one place it changes after create; mymem_arena_temp marks taken
        // before the load no longer match, which is right, since the data
        // they pointed at is gone.
        MyArena renewed = {arena->data,
                           arena->used_bytes,
                           arena->committed_bytes,
                           arena->capacity_bytes,
                           new_arena_id(),
                           0xFFFFFFFFu,
                           0,
                           0};
        memcpy((void*)arena, &renewed, sizeof(renewed));
    }
    return loaded;
}

MyResult mymem_arena_append_file(MyArena* arena, const char* filename,
                                 uint32_t* offset) {

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    FILE* file = NULL;
    uint64_t length = 0;
    const MyResult r = open_arena_file(filename, &file, &length);
    if (!r.success) {
        return r;
    }
    return append_arena_data(arena, file, filename, length, offset);
}

MyResult mymem_arena_append_raw_file(MyArena* arena, const char* filename,
                                     uint32_t* offset) {

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    errno = 0;
    FILE* file = fopen(filename, "rb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    // Read in MYMEM_COMMIT_STEP chunks, committing each just before it is
    // read, so only what the file needs is committed. This needs no file
    // size up front (ftell cannot report sizes over 2 GiB on Windows). The
    // arena never grows: once it is full, any byte left in the file is an
    // error.
    const uint32_t start = arena->used_bytes;
    uint32_t pos = start;
    for (;;) {
        if (pos == arena->capacity_bytes) {
            if (fgetc(file) != EOF) {
                char text[TEXT_MAX];
                discard(arena, start);
                fclose(file);
                return fail(0,
                            "'%s' does not fit: the arena has %s free",
                            filename,
                            bytes_text(arena->capacity_bytes - start, text));
            }
            break;
        }
        uint32_t chunk = arena->capacity_bytes - pos;
        if (chunk > MYMEM_COMMIT_STEP) {
            chunk = MYMEM_COMMIT_STEP;
        }
        if (!commit_to(arena, pos + chunk)) {
            discard(arena, start);
            fclose(file);
            return fail(0, "Out of memory while reading '%s'", filename);
        }
        // Claimed before reading, so discard() undoes any failure.
        mark_used(arena->data + pos, chunk);
        arena->used_bytes = pos + chunk;

        errno = 0;
        const size_t got = fread(arena->data + pos, 1, chunk, file);
        const int err = errno;
        // Give back what fread did not fill (it never held data: no fill).
        release(arena, pos + (uint32_t)got);
        pos += (uint32_t)got;
        if (ferror(file)) {
            discard(arena, start);
            fclose(file);
            return fail(err, "Failed to read '%s'", filename);
        }
        if (got < chunk) {
            break; // end of file
        }
    }

    errno = 0;
    if (fclose(file) != 0) {
        const int err = errno;
        discard(arena, start);
        return fail(err, "Failed to close '%s'", filename);
    }
    if (offset != NULL) {
        *offset = start;
    }
    return ok();
}

// The whole file, read straight in (a raw read of file contents, no arena
// header): the bytes land at the arena's current top, and *offset (if given)
// is where they start. A thin, clearly named front for the raw append used on
// its own, for "pull the whole file into the arena".
MyResult mymem_arena_read_file(MyArena* MYMEM_RESTRICT arena,
                               const char* MYMEM_RESTRICT filename,
                               uint32_t* MYMEM_RESTRICT offset) {

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    errno = 0;
    FILE* file = fopen(filename, "rb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    // Size the file, then take it in one go: one commit, one fread, no
    // chunk-by-chunk growing. (Seek-to-end is how the size is found; ftell's
    // long covers the 2 GiB a single arena can hold on 64-bit hosts, and a
    // larger file fails the fit check below anyway.)
    if (fseek(file, 0, SEEK_END) != 0) {
        const int err = errno;
        fclose(file);
        return fail(err, "Failed to seek in '%s'", filename);
    }
    const long end = ftell(file);
    if (end < 0 || fseek(file, 0, SEEK_SET) != 0) {
        const int err = errno;
        fclose(file);
        return fail(err, "Failed to seek in '%s'", filename);
    }
    const uint64_t length = (uint64_t)end;

    const uint32_t start = arena->used_bytes;
    if (!mymem_room_for(start, arena->capacity_bytes, length)) {
        char text[TEXT_MAX];
        fclose(file);
        return fail(0,
                    "'%s' does not fit: it holds %s, the arena has %lu free",
                    filename,
                    bytes_text(length, text),
                    (unsigned long)(arena->capacity_bytes - start));
    }
    if (!commit_to(arena, start + (uint32_t)length)) {
        char text[TEXT_MAX];
        fclose(file);
        return fail(0, "Out of memory reading '%s'", bytes_text(length, text));
    }
    mark_used(arena->data + start, (uint32_t)length);
    arena->used_bytes = start + (uint32_t)length;

    errno = 0;
    if (length != 0 &&
        fread(arena->data + start, 1, (size_t)length, file) != (size_t)length) {
        const int err = errno;
        discard(arena, start);
        fclose(file);
        return fail(err, "Failed to read '%s'", filename);
    }
    errno = 0;
    if (fclose(file) != 0) {
        const int err = errno;
        discard(arena, start);
        return fail(err, "Failed to close '%s'", filename);
    }
    if (offset != NULL) {
        *offset = start;
    }
    return ok();
}

// Write the arena's used bytes to `filename` exactly as they are: no header,
// the complement of mymem_arena_read_file / append_raw_file. Fails, writing
// nothing that can be trusted, if the file cannot be opened or written.
MyResult mymem_arena_write_file(const MyArena* arena,
                                const char* MYMEM_RESTRICT filename) {

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    errno = 0;
    FILE* file = fopen(filename, "wb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for writing", filename);
    }

    errno = 0;
    if (arena->used_bytes != 0 &&
        fwrite(arena->data, 1, arena->used_bytes, file) != arena->used_bytes) {
        const int err = errno;
        fclose(file);
        return fail(err, "Failed to write '%s'", filename);
    }

    // Flush to disk, not just the OS cache, so success means written.
    const int err = finish_file(file);
    if (err != 0) {
        return fail(err, "Failed to write '%s'", filename);
    }
    return ok();
}
