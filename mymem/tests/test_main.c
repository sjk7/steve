/* test_main.c - Test driver: runs one named test, or all of them.
 *
 *   mymem_test               run every test
 *   mymem_test <name>        run just that one (used by CTest)
 */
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
    {"mymem_scratch_test_main", mymem_scratch_test_main},
    {"mymem_failure_test_main", mymem_failure_test_main},
    {"mymem_overflow_test_main", mymem_overflow_test_main},
    {"mymem_bounds_test_main", mymem_bounds_test_main},
    {"mypun_test_main", mypun_test_main}};

#define TEST_COUNT (sizeof(tests) / sizeof(tests[0]))

int main(int argc, char** argv) {

    unsigned failures = 0;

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

    size_t i = 0;
    if (argc < 2) {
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
               (unsigned)TEST_COUNT - failures,
               (unsigned)TEST_COUNT);
        return failures ? 1 : 0;
    }

    for (i = 0; i < TEST_COUNT; ++i) {
        if (strcmp(argv[1], tests[i].name) == 0) {
            return tests[i].fn();
        }
    }

    fprintf(stderr, "Unknown test '%s'. Available tests:\n", argv[1]);
    for (i = 0; i < TEST_COUNT; ++i) {
        fprintf(stderr, "  %s\n", tests[i].name);
    }
    return 2;
}
