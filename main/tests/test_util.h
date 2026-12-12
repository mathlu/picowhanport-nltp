/* Minimal assertion helpers for the host unit tests. */
#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <stdio.h>
#include <string.h>

static int test_failures;

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);   \
            test_failures++;                                                           \
        }                                                                              \
    } while (0)

#define CHECK_STR_EQ(actual, expected)                                                 \
    do {                                                                               \
        const char *a_ = (actual), *e_ = (expected);                                   \
        if (strcmp(a_, e_) != 0) {                                                     \
            fprintf(stderr, "%s:%d: CHECK_STR_EQ failed\n  actual:   %s\n  expected: %s\n", \
                    __FILE__, __LINE__, a_, e_);                                       \
            test_failures++;                                                           \
        }                                                                              \
    } while (0)

#define RUN_TEST(fn)                     \
    do {                                 \
        printf("  %s\n", #fn);           \
        fn();                            \
    } while (0)

#define TEST_RESULT()                                                        \
    (printf(test_failures ? "FAILED (%d)\n" : "OK\n", test_failures),        \
     test_failures ? 1 : 0)

#endif
