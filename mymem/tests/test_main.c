/* test_main.c - Test driver: runs one named test, or all of them.
 *
 *   mymem_test [--quiet] [name]
 *
 *   mymem_test               run every test
 *   mymem_test <name>        run just that one (used by CTest)
 *   --quiet (or -q)          print nothing unless something unexpected
 *                            happens: a failed check, a mismatch, a
 *                            skipped check or a failed test
 *
 * Tests print what they expect (including deliberate failures, marked
 * ** AS EXPECTED **) on stdout, and anything unexpected on stderr. --quiet
 * sends stdout to the null device, so only the unexpected is left.
 */
#include "mytypes.h"

#include <stdio.h>
#include <string.h>
#ifdef _MSC_VER
#include <crtdbg.h>
#include <stdlib.h>
#endif

int mymem_test_main(void);
int mymem_write_read_test_main(void);
int mymem_save_load_test_main(void);
int mymem_append_test_main(void);
int mymem_push_test_main(void);
int mymem_get_test_main(void);
int mymem_pop_test_main(void);
int mymem_commit_test_main(void);
int mymem_string_test_main(void);
int mymem_slice_test_main(void);
int mystr_test_main(void);
int mystr_failure_test_main(void);
int mymem_scratch_test_main(void);
int mymem_failure_test_main(void);
int mymem_overflow_test_main(void);
int mymem_bounds_test_main(void);
int mypun_test_main(void);

struct TestEntry {
    const char* name;
    int (*fn)(void);
};

static const struct TestEntry tests[] = {
    {"mymem_test_main", mymem_test_main},
    {"mymem_write_read_test_main", mymem_write_read_test_main},
    {"mymem_save_load_test_main", mymem_save_load_test_main},
    {"mymem_append_test_main", mymem_append_test_main},
    {"mymem_push_test_main", mymem_push_test_main},
    {"mymem_get_test_main", mymem_get_test_main},
    {"mymem_pop_test_main", mymem_pop_test_main},
    {"mymem_commit_test_main", mymem_commit_test_main},
    {"mymem_string_test_main", mymem_string_test_main},
    {"mymem_slice_test_main", mymem_slice_test_main},
    {"mystr_test_main", mystr_test_main},
    {"mystr_failure_test_main", mystr_failure_test_main},
    {"mymem_scratch_test_main", mymem_scratch_test_main},
    {"mymem_failure_test_main", mymem_failure_test_main},
    {"mymem_overflow_test_main", mymem_overflow_test_main},
    {"mymem_bounds_test_main", mymem_bounds_test_main},
    {"mypun_test_main", mypun_test_main}};

#define TEST_COUNT (sizeof(tests) / sizeof(tests[0]))

int main(int argc, char** argv) {

    uint32_t failures = 0;

#ifdef _MSC_VER
    /* A failed assert or abort() in an MSVC build shows a dialog by default.
     * Under Wine (or in CI) nobody can click it, so the test hangs instead
     * of failing. Send the reports to stderr and just exit instead. */
    _set_error_mode(_OUT_TO_STDERR);
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif

    const char* name = NULL;
    for (int a = 1; a < argc; ++a) {
        if (strcmp(argv[a], "--quiet") == 0 || strcmp(argv[a], "-q") == 0) {
            fflush(stdout);
#ifdef _WIN32
            const char* null_device = "NUL";
#else
            const char* null_device = "/dev/null";
#endif
            if (freopen(null_device, "w", stdout) == NULL) {
                fprintf(stderr, "cannot open %s for --quiet\n", null_device);
                return 2;
            }
        } else if (name == NULL) {
            name = argv[a];
        } else {
            fprintf(stderr, "usage: %s [--quiet] [test name]\n", argv[0]);
            return 2;
        }
    }

    size_t i = 0;
    if (name == NULL) {
        for (i = 0; i < TEST_COUNT; ++i) {
            printf("[ RUN  ] %s\n", tests[i].name);
            fflush(stdout);
            if (tests[i].fn() != 0) {
                fprintf(stderr, "[ FAIL ] %s\n", tests[i].name);
                ++failures;
            } else {
                printf("[  OK  ] %s\n", tests[i].name);
            }
        }
        printf("%u of %u tests passed\n",
               (uint32_t)TEST_COUNT - failures,
               (uint32_t)TEST_COUNT);
        if (failures != 0) {
            fprintf(stderr,
                    "%u of %u tests FAILED\n",
                    failures,
                    (uint32_t)TEST_COUNT);
        }
        return failures ? 1 : 0;
    }

    for (i = 0; i < TEST_COUNT; ++i) {
        if (strcmp(name, tests[i].name) == 0) {
            return tests[i].fn();
        }
    }

    fprintf(stderr, "Unknown test '%s'. Available tests:\n", name);
    for (i = 0; i < TEST_COUNT; ++i) {
        fprintf(stderr, "  %s\n", tests[i].name);
    }
    return 2;
}
