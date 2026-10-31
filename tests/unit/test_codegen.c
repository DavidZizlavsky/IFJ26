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
#include <stdlib.h>

#include "test.h"
#include "codegen.h"
#include "ast.h"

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

    if (strcmp(actual, expected) != 0)
    {
        fprintf(stderr, "\nInstruction mismatch:\n");
        fprintf(stderr, "Expected: [%s]\n", expected);
        fprintf(stderr, "Actual:   [%s]\n", actual);
    }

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

    FILE *out = tmpfile();
    CHECK(out != NULL);

    if (out == NULL) return;

    GeneratorData data = {
        .out = out,
        .counter = 0
    };

    node.as.d = 2.5;
    generate_instructions(&data, &node);

    rewind(out);

    char actual[256] = {0};
    CHECK(fgets(actual, sizeof(actual), out) != NULL);

    const char *prefix = "PUSHS float@";
    size_t prefix_len = strlen(prefix);

    CHECK(strncmp(actual, prefix, prefix_len) == 0);

    char *end;
    double value = strtod(actual + prefix_len, &end);

    CHECK(end != actual + prefix_len);
    CHECK(strcmp(end, "\n") == 0);
    CHECK(value == 2.5);

    fclose(out);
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

void test_string_literal(void)
{
    AstNode node = {0};
    node.kind = NODE_STRING_LIT;

    node.as.s = "Hello";
    check_instruction(&node, "PUSHS string@Hello\n");

    node.as.s = "Ahoj svete";
    check_instruction(&node, "PUSHS string@Ahoj\\032svete\n");

    node.as.s = "Hello\nWorld";
    check_instruction(&node, "PUSHS string@Hello\\010World\n");

    node.as.s = "Hello#World";
    check_instruction(&node, "PUSHS string@Hello\\035World\n");

    node.as.s = "A\\B";
    check_instruction(&node, "PUSHS string@A\\092B\n");

    node.as.s = "";
    check_instruction(&node, "PUSHS string@\n");
}

void test_print_statement(void)
{
    AstNode literal = {0};
    literal.kind = NODE_INT_LIT;
    literal.as.i = 42;

    AstNode *args[] = {&literal};

    AstNode call = {0};
    call.kind = NODE_CALL;
    call.as.call.name = "print";
    call.as.call.args.items = args;
    call.as.call.args.count = 1;

    FILE *out = tmpfile();
    CHECK(out != NULL);
    if (out == NULL) return;

    GeneratorData data = {.out = out, .counter = 0};

    generate_statement(&data, &call);

    rewind(out);

    char actual[256] = {0};
    size_t len = fread(actual, 1, sizeof(actual) - 1, out);
    actual[len] = '\0';

    CHECK(strcmp(actual,
        "PUSHS int@42\n"
        "POPS GF@print\n"
        "WRITE GF@print\n") == 0);

    fclose(out);
}

void test_complete_program(void)
{
    // Literal: "Hello"
    AstNode literal = {0};
    literal.kind = NODE_STRING_LIT;
    literal.as.s = "Hello";

    // Call: print("Hello")
    AstNode *args[] = {&literal};

    AstNode call = {0};
    call.kind = NODE_CALL;
    call.as.call.name = "print";
    call.as.call.args.items = args;
    call.as.call.args.count = 1;

    // Function body
    AstNode *statements[] = {&call};

    AstNode block = {0};
    block.kind = NODE_BLOCK;
    block.as.block.items = statements;
    block.as.block.count = 1;

    // Main function
    AstNode func = {0};
    func.kind = NODE_FUNC_DEF;
    func.as.func.name = "run";
    func.as.func.is_main = true;
    func.as.func.body = &block;

    // Program
    AstNode *functions[] = {&func};

    AstNode program = {0};
    program.kind = NODE_PROGRAM;
    program.as.program.items = functions;
    program.as.program.count = 1;

    FILE *out = tmpfile();
    CHECK(out != NULL);

    if (out == NULL)
        return;

    cg_generate(&program, out);

    rewind(out);

    char actual[1024] = {0};
    size_t length = fread(actual, 1, sizeof(actual) - 1, out);
    actual[length] = '\0';

    const char *expected =
        ".IFJcode26\n"
        "DEFVAR GF@print\n"
        "JUMP main\n"
        "LABEL run\n"
        "PUSHFRAME\n"
        "PUSHS string@Hello\n"
        "POPS GF@print\n"
        "WRITE GF@print\n"
        "POPFRAME\n"
        "RETURN\n"
        "LABEL main\n"
        "CREATEFRAME\n"
        "CALL run\n"
        "EXIT int@0\n";

    if (strcmp(actual, expected) != 0)
    {
        fprintf(stderr,
                "Expected:\n%s\nActual:\n%s\n",
                expected, actual);
    }

    CHECK(strcmp(actual, expected) == 0);

    fclose(out);
}


/**
 * @brief Tests the generation of variable definitions.
 *
 * AI: ChatGPT, prompt: "Vytvor unit test pro NODE_VAR_DEF"
 */
void test_var_def_statement(void)
{
    // Test: val age = 20
    AstNode literal = {0};
    literal.kind = NODE_INT_LIT;
    literal.as.i = 20;

    AstNode var_def = {0};
    var_def.kind = NODE_VAR_DEF;
    var_def.as.var_def.name = "age";
    var_def.as.var_def.is_var = false;
    var_def.as.var_def.init = &literal;

    FILE *out = tmpfile();
    CHECK(out != NULL);

    if (out == NULL)
        return;

    GeneratorData data = {
        .out = out,
        .counter = 0
    };

    generate_statement(&data, &var_def);

    rewind(out);

    char actual[256] = {0};
    size_t length = fread(actual, 1, sizeof(actual) - 1, out);
    actual[length] = '\0';

    const char *expected =
        "DEFVAR LF@age\n"
        "PUSHS int@20\n"
        "POPS LF@age\n";

    CHECK(strcmp(actual, expected) == 0);

    fclose(out);

    // Test: var x = -5
    literal.as.i = -5;
    var_def.as.var_def.name = "x";
    var_def.as.var_def.is_var = true;

    out = tmpfile();
    CHECK(out != NULL);

    if (out == NULL)
        return;

    data.out = out;

    generate_statement(&data, &var_def);

    rewind(out);

    memset(actual, 0, sizeof(actual));
    length = fread(actual, 1, sizeof(actual) - 1, out);
    actual[length] = '\0';

    expected =
        "DEFVAR LF@x\n"
        "PUSHS int@-5\n"
        "POPS LF@x\n";

    CHECK(strcmp(actual, expected) == 0);

    fclose(out);
}


/**
 * @brief Runs all code generator unit tests.
 *
 * @return 0 if all tests pass, 1 otherwise.
 */
int main(void)
{
    test_is_print();

    test_int_literal();
    test_double_literal();
    test_bool_literal();
    test_unit_literal();
    test_string_literal();
    test_print_statement();
    test_complete_program();
    test_var_def_statement();

    return TEST_RESULT();
}
