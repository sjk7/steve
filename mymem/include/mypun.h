#pragma once

#include <string.h>

/* 1. Minimum size helper */
#define PUN_MIN_SIZE(a, b) (sizeof(a) < sizeof(b) ? sizeof(a) : sizeof(b))

/* 2. Pointer rejection (GCC, Clang, clang-cl; no-op on default MSVC C89) */
#if defined(__GNUC__) || defined(__clang__)
#define PUN_ASSERT_NOT_PTR(x, tag)                                                                 \
    typedef char pun_no_ptr_##tag[__extension__ __builtin_classify_type(x) != 5 ? 1 : -1];         \
    (void)sizeof(pun_no_ptr_##tag)
#else
#define PUN_ASSERT_NOT_PTR(x, tag)                                                                 \
    typedef char pun_no_ptr_##tag[1];                                                              \
    (void)sizeof(pun_no_ptr_##tag)
#endif

/* 3. Optional size-mismatch warning (define PUN_NO_SIZE_WARNING before #include to disable
 * globally) */
#ifdef PUN_NO_SIZE_WARNING
#define PUN_WARN_IF_DIFF_SIZE(dst, src) ((void)0)
#elif defined(__GNUC__) || defined(__clang__)
/* A GNU statement expression folds the comparison at compile time, so only
 * a genuine size mismatch warns -- a plain declaration would make both arms
 * of the ternary reachable and trip -Wconversion on same-size puns too. */
#define PUN_WARN_IF_DIFF_SIZE(dst, src)                                                            \
    __extension__({                                                                                \
        char pun_size_mismatch_warning = (sizeof(dst) == sizeof(src)) ? 0 : 256;                   \
        (void)pun_size_mismatch_warning;                                                           \
    })
#else
#define PUN_WARN_IF_DIFF_SIZE(dst, src)                                                            \
    do {                                                                                           \
        char pun_size_mismatch_warning = (sizeof(dst) == sizeof(src)) ? 0 : 256;                   \
        (void)pun_size_mismatch_warning;                                                           \
    } while (0)
#endif

/* 4. Shared internal implementation */
/* The second argument is token-pasted into a typedef name, so it must be a
 * fixed identifier -- passing dst/src would paste the user's expression. */
#define PUN_IMPL(dst, src, warn_expr)                                                              \
    do {                                                                                           \
        PUN_ASSERT_NOT_PTR(dst, a);                                                                \
        PUN_ASSERT_NOT_PTR(src, b);                                                                \
        warn_expr;                                                                                 \
        memmove(&(dst), &(src), PUN_MIN_SIZE(dst, src));                                           \
        if (sizeof(dst) > sizeof(src)) {                                                           \
            memset((unsigned char *)&(dst) + PUN_MIN_SIZE(dst, src),                               \
                   0,                                                                              \
                   sizeof(dst) > sizeof(src) ? sizeof(dst) - sizeof(src) : 0);                     \
        }                                                                                          \
    } while (0)

/* 5. Public macros:
 *    - PUN(dst, src):           Full safety + size-mismatch warning
 *    - PUN_UNCHECKED(dst, src): Full safety, suppresses size-mismatch warning for this call
 */
#define PUN(dst, src) PUN_IMPL(dst, src, PUN_WARN_IF_DIFF_SIZE(dst, src))
#define PUN_UNCHECKED(dst, src) PUN_IMPL(dst, src, ((void)0))
