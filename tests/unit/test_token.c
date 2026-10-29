/**
 * Project: IFJ26
 *
 * @file test_token.c
 * @brief Unit tests for tokens
 */
 
#include <string.h>
#include <stdlib.h>
#include "token.h"
#include "test.h"

// String should be freed
static void test_free_string_method_for_id(void)
{
    Token token;
    token.type = TOKEN_ID;
    token.value.s = malloc(5);

    // Fill in the value
    strcpy(token.value.s, "TEST");

    token_free_string(&token);
    CHECK(token.value.s == NULL);
}

// String should be freed
static void test_free_string_method_for_string_literal(void)
{
    Token token;
    token.type = TOKEN_STRING_LITERAL;
    token.value.s = malloc(4);

    // Fill in the value
    strcpy(token.value.s, "IDK");

    token_free_string(&token);
    CHECK(token.value.s == NULL);
}

// Int should stay the same
static void test_free_string_method_for_int_literal(void)
{
    Token token;
    token.type = TOKEN_INT_LITERAL;
    token.value.i = 67;

    token_free_string(&token);
    CHECK(token.value.i == 67);
}

// Double should stay the same
static void test_free_string_method_for_double_literal(void)
{
    Token token;
    token.type = TOKEN_DOUBLE_LITERAL;
    token.value.d = 67.8;

    token_free_string(&token);
    CHECK(token.value.d == 67.8);
}

// Check if all tokens have a name
static void test_token_get_type_name(void)
{
    TokenType type;
    for (int i = 0; i <= TOKEN_EOF; i++)
    {
        type = i;
        CHECK(strcmp(token_get_type_name(type), TOKEN_UNNAMED) != 0);
    }
}

int main(void)
{
    test_free_string_method_for_id();
    test_free_string_method_for_string_literal();
    test_free_string_method_for_int_literal();
    test_free_string_method_for_double_literal();
    test_token_get_type_name();
    return TEST_RESULT();
}
