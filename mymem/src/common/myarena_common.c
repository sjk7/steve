#include "mymem.h"
#include "mymem_private.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef MYMEM_ASAN
#include <sanitizer/asan_interface.h>
#endif

// Memory past used_bytes is "unused": callers must not touch it. In ASan
// builds it is poisoned, and every change to used_bytes goes through these
// helpers to keep the poisoning in step. Elsewhere they compile to nothing.
static void mark_used(uchar* p, u32 n) {
#ifdef MYMEM_ASAN
    ASAN_UNPOISON_MEMORY_REGION(p, n);
#else
    (void)p;
    (void)n;
#endif
}

static void mark_unused(uchar* p, u32 n) {
#ifdef MYMEM_ASAN
    ASAN_POISON_MEMORY_REGION(p, n);
#else
    (void)p;
    (void)n;
#endif
}

// Give back used bytes from `from` on that never held data: mark them
// unused without filling, so untouched pages are never forced into memory.
static void release(MyArena* arena, u32 from) {
    mark_unused(arena->data + from, arena->used_bytes - from);
    arena->used_bytes = from;
}

// Drop the used bytes from `from` on: overwrite them in debug builds (see
// MYMEM_FILL_DISCARDED), mark them unused, and shrink used_bytes to `from`.
static void discard(MyArena* arena, u32 from) {
    u32 n = arena->used_bytes - from;
#ifdef MYMEM_FILL_DISCARDED
    memset(arena->data + from, MYMEM_DISCARDED_BYTE, n);
#endif
    mark_unused(arena->data + from, n);
    arena->used_bytes = from;
}

// Every public function checks the arena it is given. Capacity is fixed at
// create, so used_bytes can never legitimately pass it.
#define ASSERT_ARENA(a)                                                        \
    assert((a) != NULL && (a)->used_bytes <= (a)->capacity_bytes)

// Holds the text of the most recent failed MyResult. Shared by every arena
// and not thread-safe: see MyResult in mytypes.h.
static char last_error_message[512] = {0};

// Build a failed MyResult. The message is printf-style `fmt`, followed by
// ": <strerror(err)>" when `err` is non-zero.
static MyResult fail(int err, const char* fmt, ...) {
    MyResult result = {0, last_error_message};
    va_list args;
    int len;

    va_start(args, fmt);
    len = vsnprintf(last_error_message, sizeof(last_error_message), fmt, args);
    va_end(args);

    if (err != 0 && len >= 0 && (size_t)len < sizeof(last_error_message)) {
        snprintf(last_error_message + len,
                 sizeof(last_error_message) - (size_t)len,
                 ": %s",
                 strerror(err));
    }
    return result;
}

static MyResult ok(void) {
    MyResult result = {1, ""};
    return result;
}

MyArena* mymem_arena_create(u32 size) {
    uchar* data;
    MyArena* arena = (MyArena*)malloc(sizeof(MyArena));
    if (arena == NULL) {
        return NULL;
    }
    data = mymem_os_map(size);
    if (data == NULL) {
        free(arena);
        return NULL;
    }
    // data and capacity_bytes are const: set once here, by copying in a
    // fully initialised struct, and never again (see struct MyArena).
    {
        MyArena init = {data, 0, size};
        memcpy(arena, &init, sizeof(init));
    }
    mark_unused(arena->data, size);
    return arena;
}

void mymem_arena_destroy(MyArena* arena) {
    if (arena == NULL) {
        return;
    }
    // Unpoison before unmapping: ASan would otherwise still treat the
    // addresses as poisoned if a later mapping reuses them.
    mark_used(arena->data, arena->capacity_bytes);
    mymem_os_unmap(arena->data, arena->capacity_bytes);
    free(arena);
}

void mymem_arena_clear(MyArena* arena) {
    ASSERT_ARENA(arena);
    discard(arena, 0);
}

u32 mymem_arena_get_capacity(const MyArena* arena) {
    ASSERT_ARENA(arena);
    return arena->capacity_bytes;
}

u32 mymem_arena_get_used(const MyArena* arena) {
    ASSERT_ARENA(arena);
    return arena->used_bytes;
}

uchar* mymem_arena_get_data(const MyArena* arena) {
    ASSERT_ARENA(arena);
    return arena->data;
}

MyResult mymem_arena_write(MyArena* arena, const void* data, u32 size) {
    u32 free_bytes;

    ASSERT_ARENA(arena);
    assert(data != NULL || size == 0);

    // used_bytes <= capacity_bytes always, so this cannot wrap.
    free_bytes = arena->capacity_bytes - arena->used_bytes;
    if (size > free_bytes) {
        return fail(0,
                    "Arena full: cannot write %lu bytes, %lu free",
                    (unsigned long)size,
                    (unsigned long)free_bytes);
    }
    if (size != 0) {
        mark_used(arena->data + arena->used_bytes, size);
        memcpy(arena->data + arena->used_bytes, data, size);
    }
    arena->used_bytes += size;
    return ok();
}

uchar* mymem_arena_read(const MyArena* arena, u32 offset, u32 size) {
    ASSERT_ARENA(arena);

    // Two checks, so that offset + size can never wrap around.
    if (size > arena->used_bytes || offset > arena->used_bytes - size) {
        return NULL;
    }
    return arena->data + offset;
}

MyResult mymem_arena_get(const MyArena* arena, u32 offset, void* dst,
                         size_t size) {
    ASSERT_ARENA(arena);
    assert(dst != NULL || size == 0);

    // Two checks, so that offset + size can never wrap around.
    if (size > arena->used_bytes || offset > arena->used_bytes - size) {
        return fail(0, "cannot get %lu bytes at offset %lu: only %lu bytes "
                       "are used",
                    (unsigned long)size, (unsigned long)offset,
                    (unsigned long)arena->used_bytes);
    }
    if (size != 0) {
        memcpy(dst, arena->data + offset, size);
    }
    return ok();
}

// Reserve `count` elements of `size` bytes at an `align`-aligned address,
// for the push functions. Returns NULL, changing nothing, if it does not fit
// or size * count is larger than any arena; on success sets *bytes to
// size * count.
static uchar* reserve(MyArena* arena, size_t size, size_t count, u32 align,
                      u32* bytes) {
    uintptr_t base;
    uintptr_t aligned;
    u32 start;
    u32 pad;

    ASSERT_ARENA(arena);
    assert(align != 0 && (align & (align - 1)) == 0); // a power of two

    // Checked in size_t, before any narrowing: no arena holds more than
    // 0xFFFFFFFF bytes, so anything larger cannot fit. Dividing, rather than
    // multiplying first, means size * count is never computed if it would
    // wrap.
    if (size != 0 && count > (size_t)0xFFFFFFFFu / size) {
        return NULL;
    }
    *bytes = (u32)(size * count);

    // Align the address, not just the offset, so alignments larger than
    // the mapping's own (a page) are still honoured.
    base = (uintptr_t)arena->data;
    aligned = (base + arena->used_bytes + (align - 1)) &
              ~(uintptr_t)(align - 1);
    if (aligned - base > arena->capacity_bytes) {
        return NULL;
    }
    start = (u32)(aligned - base);
    if (*bytes > arena->capacity_bytes - start) {
        return NULL;
    }

    // The bytes skipped to reach the alignment count as used, so they are
    // zeroed and opened up: save() writes every used byte, and ASan must not
    // see that as reading poisoned memory. Zeros also keep saved files the
    // same for the same contents.
    pad = start - arena->used_bytes;
    if (pad != 0) {
        mark_used(arena->data + arena->used_bytes, pad);
        memset(arena->data + arena->used_bytes, 0, pad);
    }
    mark_used(arena->data + start, *bytes);
    arena->used_bytes = start + *bytes;
    return arena->data + start;
}

void* mymem_arena_push(MyArena* arena, size_t size, size_t count, u32 align) {
    u32 bytes;
    uchar* p = reserve(arena, size, count, align, &bytes);
#ifdef MYMEM_FILL_FRESH
    if (p != NULL) {
        memset(p, MYMEM_FRESH_BYTE, bytes);
    }
#endif
    return p;
}

void* mymem_arena_push_zero(MyArena* arena, size_t size, size_t count,
                            u32 align) {
    u32 bytes;
    uchar* p = reserve(arena, size, count, align, &bytes);
    if (p != NULL) {
        memset(p, 0, bytes);
    }
    return p;
}

void* mymem_arena_push_copy(MyArena* arena, const void* src, size_t size,
                            size_t count, u32 align) {
    u32 bytes;
    uchar* p;

    assert(src != NULL || size == 0 || count == 0);
    p = reserve(arena, size, count, align, &bytes);
    if (p != NULL && bytes != 0) {
        memcpy(p, src, bytes);
    }
    return p;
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
// does not limit arena size, even though arenas are u32-sized today.
#define HEADER_BYTES 16

static void put_le(uchar* out, u64 value, int n_bytes) {
    int i;
    for (i = 0; i < n_bytes; ++i) {
        out[i] = (uchar)(value >> (8 * i));
    }
}

static u64 get_le(const uchar* in, int n_bytes) {
    u64 value = 0;
    int i;
    for (i = n_bytes - 1; i >= 0; --i) {
        value = (value << 8) | in[i];
    }
    return value;
}

MyResult mymem_arena_save(const MyArena* arena, const char* filename) {
    uchar header[HEADER_BYTES];
    FILE* file;
    int err;

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    put_le(header + 0, MYMEM_ARENA_MAGIC, 4);
    put_le(header + 4, MYMEM_ARENA_VERSION, 4);
    put_le(header + 8, arena->used_bytes, 8);

    // errno is cleared before each call so a stale value is never reported:
    // if a call fails without setting errno, the message omits strerror.
    errno = 0;
    file = fopen(filename, "wb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for writing", filename);
    }

    errno = 0;
    if (fwrite(header, 1, HEADER_BYTES, file) != HEADER_BYTES) {
        err = errno; // save before fclose can change it
        fclose(file);
        return fail(err, "Failed to write header to '%s'", filename);
    }

    errno = 0;
    if (fwrite(arena->data, 1, arena->used_bytes, file) != arena->used_bytes) {
        err = errno;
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
                                u64* length) {
    uchar header[HEADER_BYTES];
    u32 magic;
    u32 version;
    int err;

    errno = 0;
    *file = fopen(filename, "rb");
    if (*file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    errno = 0;
    if (fread(header, 1, HEADER_BYTES, *file) != HEADER_BYTES) {
        // A real read error has an errno; a too-short file does not.
        err = ferror(*file) ? errno : 0;
        fclose(*file);
        return fail(err,
                    err ? "Failed to read header from '%s'"
                        : "'%s' is too short to be an arena file",
                    filename);
    }
    magic = (u32)get_le(header + 0, 4);
    version = (u32)get_le(header + 4, 4);
    *length = get_le(header + 8, 8);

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
                                  const char* filename, u64 length,
                                  u32* offset) {
    u32 start = arena->used_bytes;
    u32 free_bytes = arena->capacity_bytes - start;
    int err;

    if (length > free_bytes) {
        fclose(file);
        return fail(0,
                    "'%s' does not fit: it holds %.0f bytes, the arena has "
                    "%lu free",
                    filename,
                    (double)length,
                    (unsigned long)free_bytes);
    }

    // Claim the bytes before reading into them, so that any failure below
    // is undone by one discard().
    mark_used(arena->data + start, (u32)length);
    arena->used_bytes = start + (u32)length;

    errno = 0;
    if (fread(arena->data + start, 1, (size_t)length, file) != (size_t)length) {
        err = ferror(file) ? errno : 0;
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
        err = errno;
        discard(arena, start);
        return fail(err, "Failed to close '%s'", filename);
    }

    if (offset != NULL) {
        *offset = start;
    }
    return ok();
}

MyResult mymem_arena_load(MyArena* arena, const char* filename) {
    FILE* file = NULL;
    u64 length = 0;
    MyResult r;

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    r = open_arena_file(filename, &file, &length);
    if (!r.success) {
        return r; // arena unchanged
    }
    // Check the fit before discarding anything, so a file that is too big
    // leaves the arena unchanged.
    if (length > arena->capacity_bytes) {
        fclose(file);
        return fail(0,
                    "'%s' does not fit: it holds %.0f bytes, the arena's "
                    "capacity is %lu",
                    filename,
                    (double)length,
                    (unsigned long)arena->capacity_bytes);
    }
    // Replace the contents: from here, a failure leaves the arena empty.
    discard(arena, 0);
    return append_arena_data(arena, file, filename, length, NULL);
}

MyResult mymem_arena_append_file(MyArena* arena, const char* filename,
                                 u32* offset) {
    FILE* file = NULL;
    u64 length = 0;
    MyResult r;

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    r = open_arena_file(filename, &file, &length);
    if (!r.success) {
        return r;
    }
    return append_arena_data(arena, file, filename, length, offset);
}

MyResult mymem_arena_append_raw_file(MyArena* arena, const char* filename,
                                     u32* offset) {
    u32 start;
    u32 free_bytes;
    FILE* file;
    size_t got;
    int err;

    ASSERT_ARENA(arena);
    assert(filename != NULL);

    errno = 0;
    file = fopen(filename, "rb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    // The arena never grows, so read at most its free space, then check
    // that nothing is left. This needs no file size up front (ftell cannot
    // report sizes over 2 GiB on Windows).
    start = arena->used_bytes;
    free_bytes = arena->capacity_bytes - start;
    mark_used(arena->data + start, free_bytes);
    arena->used_bytes = arena->capacity_bytes; // claimed, so discard() undoes

    errno = 0;
    got = fread(arena->data + start, 1, free_bytes, file);
    err = errno;
    // Give back what fread did not fill (it never held data: no fill), so
    // a failure below only overwrites the bytes actually read.
    release(arena, start + (u32)got);
    if (ferror(file)) {
        discard(arena, start);
        fclose(file);
        return fail(err, "Failed to read '%s'", filename);
    }
    if (got == free_bytes && fgetc(file) != EOF) {
        discard(arena, start);
        fclose(file);
        return fail(0,
                    "'%s' does not fit in the arena's %lu free bytes",
                    filename,
                    (unsigned long)free_bytes);
    }
    errno = 0;
    if (fclose(file) != 0) {
        err = errno;
        discard(arena, start);
        return fail(err, "Failed to close '%s'", filename);
    }
    if (offset != NULL) {
        *offset = start;
    }
    return ok();
}
