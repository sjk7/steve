// myarena_bounds.c - All of the arena's size arithmetic, in one place.
//
// Sizes and offsets are u32, but callers pass size_t (up to 64 bits), file
// headers hold u64 lengths, and alignment works on real addresses. Every
// check that could overflow or truncate lives here, as a pure function of
// its arguments, so tests/mymem_bounds_test.c can check it against an
// independent model with any values, including those near 2^32 and 2^64
// that no real arena could be set to cheaply.
#include "mymem_private.h"

// A bad alignment is a caller bug, but aborting on it hides the mistake in
// release builds: there the check below is compiled out and the padding is
// computed from a nonsense mask. Check it in every build instead, and let
// the caller report it like any other push that does not fit. Define this
// to 0 to restore the debug-only assert.
#ifndef MYMEM_ALIGN_CHECK
#define MYMEM_ALIGN_CHECK 1
#endif

int mymem_range_ok(u32 used, u64 offset, u64 size) {

    // Two checks, so that offset + size is never computed and cannot wrap.
    return size <= used && offset <= (u64)(used - (u32)size);
}

int mymem_room_for(u32 used, u32 capacity, u64 size) {

    assert(used <= capacity);
    return size <= (u64)(capacity - used);
}

int mymem_push_fits(uintptr_t base, u32 used, u32 capacity, u64 size, u64 count,
                    u32 align, u32* start, u32* bytes) {

    assert(used <= capacity);
#if MYMEM_ALIGN_CHECK
    if (align == 0 || (align & (align - 1)) != 0) {
        return 0;
    }
#else
    assert(align != 0 && (align & (align - 1)) == 0); // a power of two
#endif

    // size * count, refused if more than any arena holds. Dividing first
    // means the product is only computed when it fits in 32 bits.
    if (size != 0 && count > 0xFFFFFFFFu / size) {
        return 0;
    }
    const u32 total = (u32)(size * count);

    // Padding up to the next address that is a multiple of `align`. Worked
    // out from remainders only, so no address arithmetic can overflow
    // (unsigned wrap-around keeps remainders by powers of two intact).
    const u32 misalign = (u32)((base + used) & (uintptr_t)(align - 1));
    const u32 pad = misalign != 0 ? align - misalign : 0;

    const u32 free_bytes = capacity - used;
    if (pad > free_bytes || total > free_bytes - pad) {
        return 0;
    }
    *start = used + pad;
    *bytes = total;
    return 1;
}

u32 mymem_commit_target(u32 end, u32 capacity) {

    assert(end <= capacity);
    // In u64: rounding up near 2^32 would wrap a u32.
    const u64 target = ((u64)end + (MYMEM_COMMIT_STEP - 1)) /
                       MYMEM_COMMIT_STEP * MYMEM_COMMIT_STEP;
    return target > capacity ? capacity : (u32)target;
}
