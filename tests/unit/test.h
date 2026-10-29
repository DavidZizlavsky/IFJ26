/**
 * Project: IFJ26
 *
 * @file test.h
 * @brief Unit test header interface
 *
 * @note AI: Claude, prompt: "Jak si udělat testovací rozhraní pro dynstr?"
 */
 
#ifndef TEST_H
#define TEST_H
#include <stdio.h>
static int test_failures = 0;
static int test_successes = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            fprintf(stderr, "%s:%d: CHECK selhal: %s\n", __FILE__,         \
                    __LINE__, #cond);                                      \
            test_failures++;                                               \
        } else {                                                           \
            test_successes++;                                              \
        }                                                                  \
    } while (0)
#define TEST_RESULT()                                                           \
    (printf("%s: %s (%i/%i checks)\n", __FILE__, test_failures ? "FAIL" : "OK", \
        test_successes, test_successes + test_failures),                        \
     test_failures ? 1 : 0)
#endif
 