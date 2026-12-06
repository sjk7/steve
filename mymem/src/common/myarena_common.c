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
    MyArena* arena = (MyArena*)malloc(sizeof(MyArena));
    if (arena == NULL) {
        return NULL;
    }
    arena->data = mymem_os_map(size);
    if (arena->data == NULL) {
        free(arena);
        return NULL;
    }
    arena->capacity_bytes = size;
    arena->used_bytes = 0;
    mark_unused(arena->data, size);
    return arena;
}

MyResult mymem_arena_resize(MyArena* arena, u32 new_size, bool keep_existing) {
    uchar* new_data;
    u32 keep;

    assert(arena != NULL);
    if (new_size == 0) {
        return fail(0, "Cannot resize an arena to 0 bytes");
    }

    errno = 0;
    new_data = mymem_os_map(new_size);
    if (new_data == NULL) {
        return fail(errno, "Failed to map %lu bytes", (unsigned long)new_size);
    }

    // Keep as much of the used data as fits, or none of it.
    keep = 0;
    if (keep_existing) {
        keep = arena->used_bytes < new_size ? arena->used_bytes : new_size;
        memcpy(new_data, arena->data, keep);
    }
    mark_unused(new_data + keep, new_size - keep);
    // Unpoison before unmapping: ASan would otherwise still treat the
    // addresses as poisoned if a later mapping reuses them.
    mark_used(arena->data, arena->capacity_bytes);
    mymem_os_unmap(arena->data, arena->capacity_bytes);

    arena->data = new_data;
    arena->capacity_bytes = new_size;
    arena->used_bytes = keep;
    return ok();
}

void mymem_arena_destroy(MyArena* arena) {
    if (arena == NULL) {
        return;
    }
    mark_used(arena->data, arena->capacity_bytes); // see mymem_arena_resize
    mymem_os_unmap(arena->data, arena->capacity_bytes);
    free(arena);
}

void mymem_arena_clear(MyArena* arena) {
    assert(arena != NULL);
    discard(arena, 0);
}

u32 mymem_arena_get_capacity(const MyArena* arena) {
    assert(arena != NULL);
    return arena->capacity_bytes;
}

u32 mymem_arena_get_used(const MyArena* arena) {
    assert(arena != NULL);
    return arena->used_bytes;
}

uchar* mymem_arena_get_data(const MyArena* arena) {
    assert(arena != NULL);
    return arena->data;
}

MyResult mymem_arena_write(MyArena* arena, const void* data, u32 size) {
    u32 free_bytes;

    assert(arena != NULL);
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
    assert(arena != NULL);

    // Two checks, so that offset + size can never wrap around.
    if (size > arena->used_bytes || offset > arena->used_bytes - size) {
        return NULL;
    }
    return arena->data + offset;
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

    assert(arena != NULL);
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

#define MAX_ARENA_BYTES 0xFFFFFFFFu

// Make room for `need` more bytes after the used ones, keeping the data.
// `exact` grows to just what is needed (the size is known up front);
// otherwise capacity at least doubles, so a run of small growths stays cheap.
static MyResult ensure_free(MyArena* arena, u32 need, bool exact) {
    u64 want;
    u64 doubled;

    if (need <= arena->capacity_bytes - arena->used_bytes) {
        return ok();
    }
    if (need > MAX_ARENA_BYTES - arena->used_bytes) {
        return fail(0,
                    "Arena limit: %lu more bytes on top of %lu used would "
                    "exceed %lu",
                    (unsigned long)need,
                    (unsigned long)arena->used_bytes,
                    (unsigned long)MAX_ARENA_BYTES);
    }
    want = (u64)arena->used_bytes + need;
    if (!exact) {
        doubled = (u64)arena->capacity_bytes * 2;
        if (doubled > want) {
            want = doubled < MAX_ARENA_BYTES ? doubled : MAX_ARENA_BYTES;
        }
    }
    return mymem_arena_resize(arena, (u32)want, true);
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
// On failure the arena's used bytes are as they were.
static MyResult append_arena_data(MyArena* arena, FILE* file,
                                  const char* filename, u64 length,
                                  u32* offset) {
    u32 start = arena->used_bytes;
    MyResult r;
    int err;

    if (length > MAX_ARENA_BYTES - start) {
        fclose(file);
        return fail(0,
                    "'%s' holds more data than an arena can take: %.0f "
                    "bytes on top of %lu used",
                    filename,
                    (double)length,
                    (unsigned long)start);
    }
    r = ensure_free(arena, (u32)length, true);
    if (!r.success) {
        fclose(file);
        return r;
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

    assert(arena != NULL);
    assert(filename != NULL);

    r = open_arena_file(filename, &file, &length);
    if (!r.success) {
        return r; // arena unchanged
    }
    if (length > MAX_ARENA_BYTES) {
        fclose(file);
        return fail(0,
                    "'%s' holds more data than an arena can take: %.0f bytes",
                    filename,
                    (double)length);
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

    assert(arena != NULL);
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
    FILE* file;
    size_t got;
    size_t room;
    MyResult r;
    int c;
    int err;

    assert(arena != NULL);
    assert(filename != NULL);

    errno = 0;
    file = fopen(filename, "rb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    // The size is not known up front (and ftell cannot report sizes over
    // 2 GiB on Windows), so read until end of file, growing as needed.
    // used_bytes advances as data arrives so that a resize keeps it; on
    // failure, discard() takes it back to `start`.
    start = arena->used_bytes;
    for (;;) {
        room = arena->capacity_bytes - arena->used_bytes;
        if (room == 0) {
            c = fgetc(file);
            if (c == EOF) {
                break; // exactly filled the arena
            }
            ungetc(c, file);
            if (arena->used_bytes == MAX_ARENA_BYTES) {
                discard(arena, start);
                fclose(file);
                return fail(0,
                            "'%s' is too large to append: it would take the "
                            "arena past %lu bytes",
                            filename,
                            (unsigned long)MAX_ARENA_BYTES);
            }
            r = ensure_free(arena, 1, false);
            if (!r.success) { // could not map more memory
                discard(arena, start);
                fclose(file);
                return r;
            }
            continue;
        }
        // Open up the free space for fread, then re-mark what it left.
        mark_used(arena->data + arena->used_bytes, (u32)room);
        errno = 0;
        got = fread(arena->data + arena->used_bytes, 1, room, file);
        arena->used_bytes += (u32)got;
        mark_unused(arena->data + arena->used_bytes, (u32)(room - got));
        if (got < room) {
            if (ferror(file)) {
                err = errno;
                discard(arena, start);
                fclose(file);
                return fail(err, "Failed to read '%s'", filename);
            }
            break; // end of file
        }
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
