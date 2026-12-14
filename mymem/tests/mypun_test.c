#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "mypun.h"

// The punning tests do the odd things on purpose (a size mismatch, a pun onto
// itself, a zero-size tail): PVS-Studio's warnings about them are expected.
//-V:PUN:575 //-V:PUN:569 //-V:PUN:549 //-V:PUN:501 //-V:PUN:1086
//-V:PUN_UNCHECKED:575 //-V:PUN_UNCHECKED:549 //-V:PUN_UNCHECKED:501
//-V:PUN_UNCHECKED:1086

/* Fixture types for the struct/union punning cases below. */
struct Vec2 {
    float x;
    float y;
};

struct PackedVec2 {
    uint32_t raw_x;
    uint32_t raw_y;
};

union OverlapTest {
    uint32_t large_val;
    unsigned short small_val;
};

/* Cases 4-6 deliberately pun mismatched sizes to prove the runtime behavior,
 * so PUN()'s size-mismatch warning is expected noise there. A diagnostic pragma
 * only governs the extent of its own statement -- a push/pop pair around
 * several statements does not span them -- so each call that legitimately
 * mismatches pushes the suppression, invokes PUN(), and pops it itself. A
 * mismatch anywhere else is unaffected. */
#if defined(__clang__)
#define PUN_MISMATCH_EXPECTED(call)                                            \
    do {                                                                       \
        _Pragma("clang diagnostic push")                                       \
            _Pragma("clang diagnostic ignored \"-Wconstant-conversion\"")      \
                call;                                                          \
        _Pragma("clang diagnostic pop")                                        \
    } while (0)
#elif defined(__GNUC__)
/* GCC reports the same mismatch as -Woverflow (char initialised with 256);
 * -Wconversion builds can also flag it, so both are muted for this call. */
#define PUN_MISMATCH_EXPECTED(call)                                            \
    do {                                                                       \
        _Pragma("GCC diagnostic push")                                         \
            _Pragma("GCC diagnostic ignored \"-Wpragmas\"")                    \
                _Pragma("GCC diagnostic ignored \"-Woverflow\"")               \
                    _Pragma("GCC diagnostic ignored \"-Wconversion\"") call;   \
        _Pragma("GCC diagnostic pop")                                          \
    } while (0)
#elif defined(_MSC_VER)
/* MSVC reports it as C4305 (truncation from 'int' to 'char'). Only that one
 * warning is disabled, and only for this call. */
#define PUN_MISMATCH_EXPECTED(call)                                            \
    do {                                                                       \
        __pragma(warning(push)) __pragma(warning(disable : 4305)) call;        \
        __pragma(warning(pop))                                                 \
    } while (0)
#else
#define PUN_MISMATCH_EXPECTED(call) call
#endif

int mypun_test_main(void) {

    /* 1. Same-size scalar punning (Zero warnings) */
    {
        float f = 3.14159265f;
        uint32_t bits = 0;
        float f_back = 0.0f;

        PUN(bits, f);
        PUN(f_back, bits);
        assert(f == f_back); //-V550
    }

    /* 2. Same-size struct punning (Zero warnings) */
    {
        struct Vec2 v = {1.0f, -2.0f};
        struct PackedVec2 pv = {0, 0};

        PUN(pv, v);
        assert(pv.raw_x == 0x3f800000U);
        assert(pv.raw_y == 0xc0000000U);
    }

    /* 3. Self-punning / identical variable (Zero warnings, overlap-safe) */
    {
        uint32_t x = 0xDEADBEEFU;
        PUN(x, x);
        assert(x == 0xDEADBEEFU);
    }

    /* 4. Overlapping union where dst > src (1 warning, copies min, zeros rest)
     */
    {
        union OverlapTest u;
        u.large_val = 0xFFFFFFFFU;
        u.small_val = 0x1234U;

        PUN_MISMATCH_EXPECTED(PUN(u.large_val, u.small_val));
        assert((u.large_val & 0xFFFFU) == 0x1234U);
        assert((u.large_val >> 16) == 0x0000U);
    }

    /* 5. Mismatched sizes: dst > src (1 warning, zero-fills trailing bytes) */
    {
        unsigned short src16 = 0xABCDU;
        uint32_t dst32 = 0xFFFFFFFFU;

        PUN_MISMATCH_EXPECTED(PUN(dst32, src16));
        assert((dst32 & 0xFFFFU) == 0xABCDU);
        assert((dst32 >> 16) == 0x0000U);
    }

    /* 6. Mismatched sizes: dst < src (1 warning, truncates safely) */
    {
        uint32_t src32 = 0x12345678U;
        uchar dst8 = 0xFFU;

        PUN_MISMATCH_EXPECTED(PUN(dst8, src32));
        assert(dst8 == 0x78U || dst8 == 0x12U);
    }

    /* 7. Intentional mismatch with PUN_UNCHECKED (Zero warnings) */
    {
        unsigned short src16 = 0x5678U;
        uint32_t dst32 = 0xFFFFFFFFU;

        PUN_UNCHECKED(dst32, src16); /* Silent */
        assert((dst32 & 0xFFFFU) == 0x5678U);
        assert((dst32 >> 16) == 0x0000U);
    }

    /* 8. Compile-time pointer/array/rvalue rejection tests
     *    Change #if 0 to #if 1 to verify compile errors on GCC / Clang /
     * clang-cl */
#if 0
    {
        int a = 1, b = 2;
        int *pa = &a, *pb = &b;
        char buf[4] = {0};

        PUN(pa, pb); /* ERROR: pointer rejected */
        PUN(a, pb);  /* ERROR: pointer rejected */
        PUN(a, buf); /* ERROR: decayed array rejected */
        PUN(a, 123); /* ERROR: rvalue has no address */
    }
#endif

    printf("All C89 PUN runtime assertions passed!\n");
    return 0;
}
