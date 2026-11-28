/* SPDX-License-Identifier: MIT */
#ifndef NEXTOS_TEST_CHECK_H
#define NEXTOS_TEST_CHECK_H

#include <stdio.h>
#include <string.h>

/* Minimal assertion helpers shared by the host-side tests. */

static int check_failures;
static int check_total;

#define CHECK(cond) do {                                                   \
        ++check_total;                                                     \
        if (!(cond)) {                                                     \
            ++check_failures;                                              \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
        }                                                                  \
    } while (0)

#define CHECK_STR(actual, expected) do {                                   \
        ++check_total;                                                     \
        const char *a_ = (actual), *e_ = (expected);                       \
        if (strcmp(a_, e_) != 0) {                                         \
            ++check_failures;                                              \
            printf("FAIL %s:%d: got \"%s\", wanted \"%s\"\n",              \
                   __FILE__, __LINE__, a_, e_);                            \
        }                                                                  \
    } while (0)

#define CHECK_INT(actual, expected) do {                                   \
        ++check_total;                                                     \
        long long a_ = (long long)(actual), e_ = (long long)(expected);   \
        if (a_ != e_) {                                                    \
            ++check_failures;                                              \
            printf("FAIL %s:%d: %s = %lld, wanted %lld\n",                 \
                   __FILE__, __LINE__, #actual, a_, e_);                   \
        }                                                                  \
    } while (0)

static inline int check_report(const char *suite) {
    printf("%s: %d checks, %d failed\n", suite, check_total, check_failures);
    return check_failures ? 1 : 0;
}

#endif
