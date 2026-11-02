/**
 * Project: IFJ26
 *
 * @file test_dynstr.h
 * @brief Unit tests for dynamic strings
 *
 * AI: Claude (Anthropic), prompt: "Jak si udělat testovací rozhraní pro dynstr?"
 */
 
#include <string.h>
#include <stdlib.h>
#include "dynstr.h"
#include "test.h"
 
static void test_init_is_empty(void)
{
    DynStr s;
    CHECK(dstr_init(&s));
    CHECK(s.len == 0);
    CHECK(strcmp(s.data, "") == 0);
    dstr_free(&s);
}
 
static void test_append_grows(void)
{
    DynStr s;
    dstr_init(&s);
    for (int i = 0; i < 1000; i++)
        CHECK(dstr_append_char(&s, 'a'));
    CHECK(s.len == 1000);
    CHECK(s.data[1000] == '\0');
    dstr_free(&s);
}
 
static void test_clear_and_copy(void)
{
    DynStr s;
    dstr_init(&s);
    dstr_append(&s, "hello");
    char *copy = dstr_copy(&s);
    dstr_clear(&s);
    dstr_append(&s, "x");
    CHECK(strcmp(copy, "hello") == 0);
    CHECK(strcmp(s.data, "x") == 0);
    free(copy);
    dstr_free(&s);
}

static void test_pops(void)
{
    DynStr s;
    dstr_init(&s);
    dstr_append(&s, "###TEST###");
    CHECK(dstr_pop_chars_from_beg(&s, 3));
    CHECK(strcmp(s.data, "TEST###") == 0);
    CHECK(dstr_pop_chars_from_end(&s, 3));
    CHECK(strcmp(s.data, "TEST") == 0);
    CHECK(s.len == 4);
    CHECK(!dstr_pop_chars_from_beg(&s, 5));
    CHECK(!dstr_pop_chars_from_end(&s, 5));
    CHECK(!dstr_pop_chars_from_end(&s, 200));
    CHECK(dstr_pop_chars_from_end(&s, 4));
    CHECK(s.len == 0);
    CHECK(strcmp(s.data, "") == 0);
    dstr_free(&s);
}
 
int main(void)
{
    test_init_is_empty();
    test_append_grows();
    test_clear_and_copy();
    test_pops();
    return TEST_RESULT();
}
