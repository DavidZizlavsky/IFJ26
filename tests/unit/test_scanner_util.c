/**
 * Project: IFJ26
 *
 * @file test_scanner_util.c
 * @brief Unit tests for scanner util functions
 */

#include "scanner_util.h"
#include "test.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// True if the result is as expected
static bool test_compare_decoded(const char *string, const char *expected)
{
    DynStr dynstr;
    bool result = scanner_decode_string(string, &dynstr);
    if (result == true)
    {
        result = strcmp(dynstr.data, expected) == 0;
    }
    dstr_free(&dynstr);
    return result;
}

// True if the result is as expected
static bool test_compare_keyword(const char *string, TokenType expected)
{
    return scanner_is_keyword(string) == expected;
}

// True if the result is as expected
static bool test_compare_int_literal(const char *string, int expected)
{
    return scanner_parse_int_literal(string) == expected;
}

// True if the result is as expected
static bool test_compare_double_literal(const char *string, double expected)
{
    return scanner_parse_double_literal(string) == expected;
}

int main(void)
{
    // Test keywords
    CHECK(test_compare_keyword("def", TOKEN_KW_DEF));
    CHECK(!test_compare_keyword("Def", TOKEN_KW_DEF));
    CHECK(!test_compare_keyword("DEF", TOKEN_KW_DEF));
    CHECK(test_compare_keyword("do", TOKEN_KW_DO));
    CHECK(!test_compare_keyword("DO", TOKEN_KW_DO));
    CHECK(test_compare_keyword("Double", TOKEN_KW_DOUBLE));
    CHECK(!test_compare_keyword("double", TOKEN_KW_DOUBLE));
    CHECK(!test_compare_keyword("DOUBLE", TOKEN_KW_DOUBLE));
    CHECK(test_compare_keyword("else", TOKEN_KW_ELSE));
    CHECK(!test_compare_keyword("ELSE", TOKEN_KW_ELSE));
    CHECK(test_compare_keyword("if", TOKEN_KW_IF));
    CHECK(!test_compare_keyword("IF", TOKEN_KW_IF));
    CHECK(test_compare_keyword("import", TOKEN_KW_IMPORT));
    CHECK(!test_compare_keyword("IMPORT", TOKEN_KW_IMPORT));
    CHECK(!test_compare_keyword(" import", TOKEN_KW_IMPORT));
    CHECK(!test_compare_keyword("import ", TOKEN_KW_IMPORT));
    CHECK(!test_compare_keyword(" import ", TOKEN_KW_IMPORT));
    CHECK(test_compare_keyword("Int", TOKEN_KW_INT));
    CHECK(test_compare_keyword("return", TOKEN_KW_RETURN));
    CHECK(test_compare_keyword("String", TOKEN_KW_STRING));
    CHECK(!test_compare_keyword("string", TOKEN_KW_STRING));
    CHECK(test_compare_keyword("then", TOKEN_KW_THEN));
    CHECK(test_compare_keyword("Unit", TOKEN_KW_UNIT));
    CHECK(!test_compare_keyword("unit", TOKEN_KW_UNIT));
    CHECK(test_compare_keyword("val", TOKEN_KW_VAL));
    CHECK(test_compare_keyword("var", TOKEN_KW_VAR));
    CHECK(test_compare_keyword("while", TOKEN_KW_WHILE));
    CHECK(test_compare_keyword("Boolean", TOKEN_KW_BOOLEAN));
    CHECK(!test_compare_keyword("boolean", TOKEN_KW_BOOLEAN));
    CHECK(!test_compare_keyword("bool", TOKEN_KW_BOOLEAN));
    CHECK(test_compare_keyword("case", TOKEN_KW_CASE));
    CHECK(test_compare_keyword("class", TOKEN_KW_CLASS));
    CHECK(test_compare_keyword("extension", TOKEN_KW_EXTENSION));
    CHECK(test_compare_keyword("for", TOKEN_KW_FOR));
    CHECK(test_compare_keyword("List", TOKEN_KW_LIST));
    CHECK(test_compare_keyword("match", TOKEN_KW_MATCH));
    CHECK(test_compare_keyword("type", TOKEN_KW_TYPE));
    CHECK(test_compare_keyword("true", TOKEN_KW_TRUE));
    CHECK(test_compare_keyword("false", TOKEN_KW_FALSE));

    // Test string decoding
    CHECK(test_compare_decoded("test", "test"));
    CHECK(test_compare_decoded("123456", "123456"));
    CHECK(test_compare_decoded("123456.3", "123456.3"));
    CHECK(test_compare_decoded(" _ ", " _ "));
    CHECK(test_compare_decoded("", ""));
    CHECK(test_compare_decoded("\"", "\""));
    CHECK(!test_compare_decoded("\\", NULL));
    CHECK(!test_compare_decoded("\\lmnopq", NULL));
    CHECK(!test_compare_decoded("\\'", NULL));
    CHECK(test_compare_decoded("new line \\n", "new line \n"));
    CHECK(test_compare_decoded("tab \\t", "tab \t"));
    CHECK(test_compare_decoded("cr \\r", "cr \r"));
    CHECK(test_compare_decoded("backslash \\\\", "backslash \\"));
    CHECK(test_compare_decoded("parentheses \\\"", "parentheses \""));

    // INT Literals
    CHECK(test_compare_int_literal("0", 0));
    CHECK(test_compare_int_literal("9876", 9876));
    CHECK(test_compare_int_literal("123", 123));
    CHECK(test_compare_int_literal("-8123", -8123));
    CHECK(test_compare_int_literal("-9_1_2_3", -9123));

    // DOUBLE Literals
    CHECK(test_compare_double_literal("0", 0.0));
    CHECK(test_compare_double_literal("0.3", 0.3));
    CHECK(test_compare_double_literal("0.2", 0.2));
    CHECK(test_compare_double_literal("0.255", 0.255));
    CHECK(test_compare_double_literal("2.4", 2.4));
    CHECK(test_compare_double_literal("9123.4", 9123.4));
    CHECK(test_compare_double_literal("-8123.4", -8123.4));
    CHECK(test_compare_double_literal("-1e2", -1e2));
    CHECK(test_compare_double_literal("-1e+31", -1e+31));
    CHECK(test_compare_double_literal("1.5e+16", 1.5e+16));
    CHECK(test_compare_double_literal("-2.8e+8", -2.8e+8));
    CHECK(test_compare_double_literal("-99.9e-9", -99.9e-9));
    CHECK(test_compare_double_literal("-9_9.9e-9d", -99.9e-9));

    return TEST_RESULT();
}