/**
 * Project: IFJ26
 *
 * @file test_codegen.c
 * @brief Unit tests for IFJcode26 code generator
 *
 * AI: ChatGPT, prompt: "Jak si udělat testovací rozhraní pro codegen.c?"
 * @author Michal Hlúch
 */

#include <stdio.h>
#include <stdbool.h>
#include <string.h>

#include "test.h"
#include "codegen.h"
#include "ast.h"

/**
 * @brief Tests whether the generator correctly identifies
 * supported and unsupported AST node types.
 */
void test_is_supported(void)
{
    AstNode node = {0};

    node.kind = NODE_INT_LIT;
    CHECK(is_supported(&node));

    node.kind = NODE_DOUBLE_LIT;
    CHECK(is_supported(&node));

    node.kind = NODE_BOOL_LIT;
    CHECK(is_supported(&node));

    node.kind = NODE_UNIT_LIT;
    CHECK(is_supported(&node));

    node.kind = NODE_STRING_LIT;
    node.as.s = "Hello";
    CHECK(is_supported(&node));

    node.as.s = NULL;
    CHECK(!is_supported(&node));

    node.kind = NODE_VAR;
    CHECK(!is_supported(&node));

    CHECK(!is_supported(NULL));
}

/**
 * @brief Tests recognition of the built-in print function.
 */
void test_is_print(void)
{
    AstNode node = {0};
    node.kind = NODE_CALL;

    node.as.call.name = "print";
    CHECK(is_print(&node));

    node.as.call.name = "readInt";
    CHECK(!is_print(&node));

    node.as.call.name = "println";
    CHECK(!is_print(&node));

    node.kind = NODE_INT_LIT;
    CHECK(!is_print(&node));

    CHECK(!is_print(NULL));
}

/**
 * @brief Generates an IFJcode26 instruction and checks
 * whether its output matches the expected string.
 *
 * @param node AST node to generate instructions from.
 * @param expected Expected IFJcode26 output.
 */
void check_instruction(const AstNode *node, const char *expected)
{
    FILE *out = tmpfile();

    CHECK(out != NULL);

    if (out == NULL) {
        return;
    }

    GeneratorData data = {
        .out = out,
        .counter = 0
    };

    generate_instructions(&data, node);

    rewind(out);

    char actual[256] = {0};
    size_t length = fread(actual, 1, sizeof(actual) - 1, out);
    actual[length] = '\0';

    CHECK(strcmp(actual, expected) == 0);

    fclose(out);
}

/**
 * @brief Tests the generation of integer literals.
 */
void test_int_literal(void)
{
    AstNode node = {0};
    node.kind = NODE_INT_LIT;

    node.as.i = 42;
    check_instruction(&node, "PUSHS int@42\n");

    node.as.i = 0;
    check_instruction(&node, "PUSHS int@0\n");

    node.as.i = -123;
    check_instruction(&node, "PUSHS int@-123\n");
}

/**
 * @brief Tests the generation of double literals.
 */
void test_double_literal(void)
{
    AstNode node = {0};
    node.kind = NODE_DOUBLE_LIT;

    node.as.d = 2.5;
    check_instruction(&node, "PUSHS float@0x1.4p+1\n");

    node.as.d = 0.0;
    check_instruction(&node, "PUSHS float@0x0p+0\n");
}

/**
 * @brief Tests the generation of boolean literals.
 */
void test_bool_literal(void)
{
    AstNode node = {0};
    node.kind = NODE_BOOL_LIT;

    node.as.b = true;
    check_instruction(&node, "PUSHS bool@true\n");

    node.as.b = false;
    check_instruction(&node, "PUSHS bool@false\n");
}

/**
 * @brief Tests the generation of Unit literals.
 */
void test_unit_literal(void)
{
    AstNode node = {0};
    node.kind = NODE_UNIT_LIT;

    check_instruction(&node, "PUSHS nil@nil\n");
}

/**
 * @brief Runs all code generator unit tests.
 *
 * @return 0 if all tests pass, 1 otherwise.
 */
int main(void)
{
    test_is_supported();
    test_is_print();

    test_int_literal();
    test_double_literal();
    test_bool_literal();
    test_unit_literal();

    return TEST_RESULT();
}
