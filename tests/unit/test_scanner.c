/**
 * Project: IFJ26
 *
 * @file scanner.c
 * @brief Scanner
 *
 * @author David Žižlavský
 * 
 * @note AI Claude: Make unit test interface for scanner
 */

#include <stdio.h>
#include "test.h"
#include "token.h"
#include "scanner.h"

static void expect_tokens(const char *path, const TokenType *expected, size_t count)
{
    FILE *f = fopen(path, "r");
    CHECK(f != NULL);
    if (f == NULL)
        return;

    scanner_init(f);
    for (size_t i = 0; i < count; i++)
    {
        Token t = scanner_next();
        if (t.type != expected[i])
            fprintf(stderr, "- %s: token %zu: expected %s, got %s\n", path, i,
                    token_get_type_name(expected[i]), token_get_type_name(t.type));
        CHECK(t.type == expected[i]);
        token_free_string(&t);
    }
    scanner_free();
    fclose(f);
}

#define EXPECT_TOKENS(path, ...)                                                \
    do {                                                                        \
        TokenType expected_[] = { __VA_ARGS__ };                                \
        expect_tokens(path, expected_, sizeof expected_ / sizeof expected_[0]); \
    } while (0)

int main(void)
{
    EXPECT_TOKENS(
        "tests/unit/input/scanner_eof.txt",
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_operators.txt", 
        TOKEN_PLUS, 
        TOKEN_MINUS, 
        TOKEN_MUL, 
        TOKEN_DIV, 
        TOKEN_NOT,
        TOKEN_NOT_EQUAL,
        TOKEN_OR,
        TOKEN_AND,
        TOKEN_GREATER_THAN,
        TOKEN_GREATER_OR_EQUAL,
        TOKEN_LESS_THAN,
        TOKEN_ARROW_LEFT,
        TOKEN_LESS_OR_EQUAL,
        TOKEN_ASSIGN,
        TOKEN_LAMBDA_ARROW,
        TOKEN_EQUAL,
        TOKEN_EOL,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_numbers.txt",
        TOKEN_INT_LITERAL,
        TOKEN_INT_LITERAL,
        TOKEN_INT_LITERAL,
        TOKEN_MINUS,
        TOKEN_INT_LITERAL,
        TOKEN_MINUS,
        TOKEN_INT_LITERAL,
        TOKEN_MINUS,
        TOKEN_INT_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_MINUS,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_DOUBLE_LITERAL,
        TOKEN_INT_LITERAL,
        TOKEN_EOL,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_strings.txt",
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_STRING_LITERAL,
        TOKEN_EOL,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_comments.txt",
        TOKEN_AND,
        TOKEN_EOL,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_indentation1.txt",
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_DEDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_indentation2.txt",
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_DEDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_DEDENT,
        TOKEN_DEDENT,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_indentation3.txt",
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_DEDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_INDENT,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_DEDENT,
        TOKEN_DEDENT,
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_comments_nested.txt",
        TOKEN_EOF
    );
    EXPECT_TOKENS(
        "tests/unit/input/scanner_comments_blocks.txt",
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_ID,
        TOKEN_EOL,
        TOKEN_EOF
    );
    return TEST_RESULT();
}