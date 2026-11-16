/**
 * Project: IFJ26
 *
 * @file test.h
 * @brief Unit test header interface
 *
 * @note AI: Claude, prompt: "Jak si udělat testovací rozhraní pro dynstr?"
 *
 * @author David Žižlavský
 */

#ifndef TEST_H
#define TEST_H

#include <stdio.h>

static int test_failures = 0;
static int test_successes = 0;

#define TEST_NAME_WIDTH 40

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            char test_loc_[256];                                                                                       \
            snprintf(test_loc_, sizeof test_loc_, "- %s:%d:", __FILE__, __LINE__);                                     \
            fprintf(stderr, "%-*s CHECK failed: %s\n", TEST_NAME_WIDTH, test_loc_, #cond);                             \
            test_failures++;                                                                                           \
        }                                                                                                              \
        else                                                                                                           \
        {                                                                                                              \
            test_successes++;                                                                                          \
        }                                                                                                              \
    } while (0)
#define TEST_RESULT()                                                                                                  \
    (printf("%-*s %s (%i/%i checks)\n", TEST_NAME_WIDTH, __FILE__ ":", test_failures ? "FAIL" : "OK", test_successes,  \
            test_successes + test_failures),                                                                           \
     test_failures ? 1 : 0)
#endif