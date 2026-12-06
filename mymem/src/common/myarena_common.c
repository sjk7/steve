#include "mymem.h"
#include "mymem_private.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    return arena;
}

MyResult mymem_arena_renew(MyArena* arena, u32 new_size, bool keep_existing) {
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
    mymem_os_unmap(arena->data, arena->capacity_bytes);
    free(arena);
}

void mymem_arena_clear(MyArena* arena) {
    assert(arena != NULL);
    arena->used_bytes = 0;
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

// File format: magic, version (both u32, native byte order), then the
// arena's used bytes. Magic comes first so that a file that is not an arena
// at all is reported as such, not as a version mismatch.
#define HEADER_BYTES (2 * sizeof(u32))

// Neither helper closes `file`.
static int read_header(FILE* file, u32* magic, u32* version) {
    return fread(magic, sizeof(u32), 1, file) == 1 &&
           fread(version, sizeof(u32), 1, file) == 1;
}

static int write_header(FILE* file) {
    u32 magic = MYMEM_ARENA_MAGIC;
    u32 version = MYMEM_ARENA_VERSION;
    return fwrite(&magic, sizeof(u32), 1, file) == 1 &&
           fwrite(&version, sizeof(u32), 1, file) == 1;
}

MyResult mymem_arena_save(const MyArena* arena, const char* filename) {
    FILE* file;
    int err;

    assert(arena != NULL);
    assert(filename != NULL);

    // errno is cleared before each call so a stale value is never reported:
    // if a call fails without setting errno, the message omits strerror.
    errno = 0;
    file = fopen(filename, "wb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for writing", filename);
    }

    errno = 0;
    if (!write_header(file)) {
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

// Size of the data after the header, or -1 with errno set.
static long data_bytes_in(FILE* file) {
    long end;
    if (fseek(file, 0, SEEK_END) != 0) {
        return -1;
    }
    end = ftell(file);
    if (end < 0 || fseek(file, (long)HEADER_BYTES, SEEK_SET) != 0) {
        return -1;
    }
    return end - (long)HEADER_BYTES;
}

MyResult mymem_arena_load(MyArena* arena, const char* filename) {
    FILE* file;
    u32 magic = 0;
    u32 version = 0;
    long data_bytes;
    MyResult grown;
    int err;

    assert(arena != NULL);
    assert(filename != NULL);

    errno = 0;
    file = fopen(filename, "rb");
    if (file == NULL) {
        return fail(errno, "Failed to open '%s' for reading", filename);
    }

    errno = 0;
    if (!read_header(file, &magic, &version)) {
        // A real read error has an errno; a too-short file does not.
        err = ferror(file) ? errno : 0;
        fclose(file);
        return fail(err,
                    err ? "Failed to read header from '%s'"
                        : "'%s' is too short to be an arena file",
                    filename);
    }
    if (magic != MYMEM_ARENA_MAGIC) {
        fclose(file);
        return fail(0, "'%s' is not an arena file", filename);
    }
    if (version != MYMEM_ARENA_VERSION) {
        fclose(file);
        return fail(0,
                    "'%s' is arena format version %lu, expected %lu",
                    filename,
                    (unsigned long)version,
                    (unsigned long)MYMEM_ARENA_VERSION);
    }

    errno = 0;
    data_bytes = data_bytes_in(file);
    if (data_bytes < 0) {
        err = errno;
        fclose(file);
        return fail(err, "Failed to get the size of '%s'", filename);
    }
    if ((unsigned long)data_bytes > 0xFFFFFFFFUL) {
        fclose(file);
        return fail(0, "'%s' is too large for an arena", filename);
    }

    // The old contents are replaced, so nothing needs to survive a resize.
    // Grow the arena if the file does not fit; never shrink it.
    arena->used_bytes = 0;
    if ((u32)data_bytes > arena->capacity_bytes) {
        grown = mymem_arena_renew(arena, (u32)data_bytes, false);
        if (!grown.success) {
            fclose(file);
            return grown;
        }
    }

    // From here the arena is being overwritten, so on any failure it is
    // left empty rather than half-loaded.
    errno = 0;
    if (fread(arena->data, 1, (size_t)data_bytes, file) != (size_t)data_bytes) {
        err = ferror(file) ? errno : 0;
        fclose(file);
        return fail(err,
                    err ? "Failed to read arena data from '%s'"
                        : "'%s' changed size while it was being read",
                    filename);
    }

    errno = 0;
    if (fclose(file) != 0) {
        return fail(errno, "Failed to close '%s'", filename);
    }
    arena->used_bytes = (u32)data_bytes;
    return ok();
}
