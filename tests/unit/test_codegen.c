/**
 * Project: IFJ26
 *
 * @file test_codegen.c
 * @brief Independent unit tests for the current IFJcode26 generator.
 *
 * AI: ChatGPT, "Vytvoř pro codegen.c testovací rozhraní dle hlavičky test.h"
 */

#include "ast.h"
#include "codegen.h"
#include "symtable.h"
#include "test.h"
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Use real type objects: tests model a semantically analyzed AST. */
static AstNode int_lit(long long value)
{
    AstNode n = {0};
    n.kind = NODE_INT_LIT;
    n.type = type_basic(TYPE_INT);
    n.as.i = value;
    return n;
}
static AstNode double_lit(double value)
{
    AstNode n = {0};
    n.kind = NODE_DOUBLE_LIT;
    n.type = type_basic(TYPE_DOUBLE);
    n.as.d = value;
    return n;
}
static AstNode string_lit(char *value)
{
    AstNode n = {0};
    n.kind = NODE_STRING_LIT;
    n.type = type_basic(TYPE_STRING);
    n.as.s = value;
    return n;
}
static AstNode bool_lit(bool value)
{
    AstNode n = {0};
    n.kind = NODE_BOOL_LIT;
    n.type = type_basic(TYPE_BOOL);
    n.as.b = value;
    return n;
}
static AstNode unit_lit(void)
{
    AstNode n = {0};
    n.kind = NODE_UNIT_LIT;
    n.type = type_basic(TYPE_UNIT);
    return n;
}
static AstNode var(SymData *sym)
{
    AstNode n = {0};
    n.kind = NODE_VAR;
    n.type = sym->type;
    n.as.var.name = sym->name;
    n.as.var.sym = sym;
    return n;
}
static AstNode binop(TokenType op, AstNode *left, AstNode *right, TypeKind result)
{
    AstNode n = {0};
    n.kind = NODE_BINOP;
    n.type = type_basic(result);
    n.as.binop.op = op;
    n.as.binop.left = left;
    n.as.binop.right = right;
    return n;
}
static AstNode print_call(AstNode *argument, AstNode **arguments)
{
    AstNode n = {0};
    n.kind = NODE_CALL;
    n.as.call.name = "print";
    arguments[0] = argument;
    n.as.call.args.items = arguments;
    n.as.call.args.count = 1;
    return n;
}
static AstNode unop(TokenType op, AstNode *operand, TypeKind result)
{
    AstNode n = {0};
    n.kind = NODE_UNOP;
    n.type = type_basic(result);
    n.as.unop.op = op;
    n.as.unop.operand = operand;
    return n;
}
static AstNode if_stmt(AstNode *cond, AstNode *then_b, AstNode *else_b)
{
    AstNode n = {0};
    n.kind = NODE_IF;
    n.as.if_stmt.cond = cond;
    n.as.if_stmt.then_b = then_b;
    n.as.if_stmt.else_b = else_b;
    n.as.if_stmt.is_expr = false;
    return n;
}
static AstNode while_stmt(AstNode *cond, AstNode *body)
{
    AstNode n = {0};
    n.kind = NODE_WHILE;
    n.as.while_stmt.cond = cond;
    n.as.while_stmt.body = body;
    return n;
}

/*
 * Compare emitted instructions line by line.
 * A float instruction is checked numerically, because different C runtimes
 * produce different but equivalent hexadecimal spellings with fprintf("%a").
 * Other lines must match exactly.
 */
static bool matching_output(const char *actual, const char *expected)
{
    while (*actual && *expected)
    {
        const char *a_end = strchr(actual, '\n');
        const char *e_end = strchr(expected, '\n');
        if (a_end == NULL || e_end == NULL)
            return false;
        size_t a_len = (size_t)(a_end - actual);
        size_t e_len = (size_t)(e_end - expected);
        const char prefix[] = "PUSHS float@";
        size_t p = sizeof(prefix) - 1;
        if (a_len >= p && e_len >= p && strncmp(actual, prefix, p) == 0 && strncmp(expected, prefix, p) == 0)
        {
            char *ae = NULL, *ee = NULL;
            errno = 0;
            double av = strtod(actual + p, &ae);
            double ev = strtod(expected + p, &ee);
            if (ae != a_end || ee != e_end || av != ev)
                return false;
        }
        else if (a_len != e_len || strncmp(actual, expected, a_len) != 0)
        {
            return false;
        }
        actual = a_end + 1;
        expected = e_end + 1;
    }
    return *actual == '\0' && *expected == '\0';
}

typedef enum
{
    EMIT_EXPRESSION,
    EMIT_STATEMENT,
    EMIT_PROGRAM
} EmitMode;

/* Captures the real generator output. The node is a semantically typed AST. */
static char *capture_code(EmitMode mode, AstNode *node, const AstNode *current_func)
{
    FILE *file = tmpfile();
    CHECK(file != NULL);
    if (file == NULL)
        return NULL;
    GeneratorData data = {.out = file, .counter = 0, .current_func = current_func};
    if (mode == EMIT_EXPRESSION)
        cg_generate_instructions(&data, node);
    else if (mode == EMIT_STATEMENT)
        cg_generate_statement(&data, node);
    else
        cg_generate(node, file);
    CHECK(fflush(file) == 0);
    long length = ftell(file);
    CHECK(length >= 0);
    if (length < 0)
    {
        fclose(file);
        return NULL;
    }
    rewind(file);
    char *actual = malloc((size_t)length + 1);
    CHECK(actual != NULL);
    if (actual == NULL)
    {
        fclose(file);
        return NULL;
    }
    size_t bytes = fread(actual, 1, (size_t)length, file);
    actual[bytes] = '\0';
    CHECK(bytes == (size_t)length);
    fclose(file);
    return actual;
}

static void expect_code_for_function(EmitMode mode, AstNode *node, const AstNode *current_func, const char *expected)
{
    char *actual = capture_code(mode, node, current_func);
    if (actual == NULL)
        return;
    bool ok = matching_output(actual, expected);
    if (!ok)
        fprintf(stderr, "\nExpected:\n%s\nActual:\n%s\n", expected, actual);
    CHECK(ok);
    free(actual);
}

static void expect_code(EmitMode mode, AstNode *node, const char *expected)
{
    expect_code_for_function(mode, node, NULL, expected);
}

static AstNode builtin_call(char *name, AstNode **args, size_t count, TypeKind return_type)
{
    AstNode call = {0};
    call.kind = NODE_CALL;
    call.type = type_basic(return_type);
    call.as.call.name = name;
    call.as.call.args.items = args;
    call.as.call.args.count = count;
    return call;
}

/* A minimal valid program lets us test generated built-ins as real output. */
static char *capture_minimal_program(void)
{
    AstNode body = {0};
    body.kind = NODE_BLOCK;
    body.type = type_basic(TYPE_UNIT);
    AstNode function = {0};
    function.kind = NODE_FUNC_DEF;
    function.as.func.name = "run";
    function.as.func.is_main = true;
    function.as.func.ret_explicit = true;
    function.as.func.ret_type = type_basic(TYPE_UNIT);
    function.as.func.body = &body;
    AstNode *functions[] = {&function};
    AstNode program = {0};
    program.kind = NODE_PROGRAM;
    program.as.program.items = functions;
    program.as.program.count = 1;
    return capture_code(EMIT_PROGRAM, &program, NULL);
}

/* Requires a fragment to lie INSIDE the given generated built-in, not elsewhere. */
static void check_builtin_body(const char *whole, const char *function_name, const char *next_function_name,
                               const char *fragment)
{
    char begin_label[96], end_label[96];
    snprintf(begin_label, sizeof(begin_label), "LABEL $%s\n", function_name);
    snprintf(end_label, sizeof(end_label), "LABEL $%s\n", next_function_name);
    const char *begin = strstr(whole, begin_label);
    const char *end = strstr(whole, end_label);
    CHECK(begin != NULL);
    CHECK(end != NULL);
    if (begin == NULL || end == NULL)
        return;
    CHECK(begin < end);
    if (begin >= end)
        return;
    const char *found = strstr(begin, fragment);
    CHECK(found != NULL && found < end);
}

static size_t count_occurrences(const char *haystack, const char *needle)
{
    size_t count = 0, len = strlen(needle);
    const char *p = haystack;
    while ((p = strstr(p, needle)) != NULL)
    {
        ++count;
        p += len;
    }
    return count;
}

/* Detect duplicate LABEL declarations even among helper/internal labels. */
static void check_unique_labels(const char *output)
{
    const char *p = output;
    while ((p = strstr(p, "LABEL ")) != NULL)
    {
        if (p != output && p[-1] != '\n')
        {
            p += 6;
            continue;
        }
        const char *end = strchr(p, '\n');
        CHECK(end != NULL);
        if (end == NULL)
            return;
        size_t len = (size_t)(end - p);
        const char *q = end + 1;
        while ((q = strstr(q, "LABEL ")) != NULL)
        {
            if (q[-1] == '\n')
            {
                const char *q_end = strchr(q, '\n');
                if (q_end != NULL && (size_t)(q_end - q) == len && strncmp(q, p, len) == 0)
                {
                    fprintf(stderr, "Duplicate label: %.*s\n", (int)len, p);
                    CHECK(false);
                }
            }
            q += 6;
        }
        p = end + 1;
    }
}

/* All literal jump/call destinations in a generated program must exist. */
static bool label_exists(const char *output, const char *name, size_t length)
{
    const char *line = output;
    while (*line != '\0')
    {
        const char *end = strchr(line, '\n');
        if (end == NULL)
            break;
        if ((size_t)(end - line) == length + 6 && strncmp(line, "LABEL ", 6) == 0 &&
            strncmp(line + 6, name, length) == 0)
            return true;
        line = end + 1;
    }
    return false;
}

static void check_jump_targets(const char *output)
{
    const char *line = output;
    while (*line != '\0')
    {
        const char *end = strchr(line, '\n');
        if (end == NULL)
            break;
        const char *name = NULL;
        if (strncmp(line, "JUMP ", 5) == 0)
            name = line + 5;
        else if (strncmp(line, "JUMPIFEQ ", 9) == 0)
            name = line + 9;
        else if (strncmp(line, "JUMPIFNEQ ", 10) == 0)
            name = line + 10;
        else if (strncmp(line, "JUMPIFEQS ", 10) == 0)
            name = line + 10;
        else if (strncmp(line, "JUMPIFNEQS ", 11) == 0)
            name = line + 11;
        else if (strncmp(line, "CALL ", 5) == 0)
            name = line + 5;
        if (name != NULL && name < end && *name == '$')
        {
            const char *name_end = name;
            while (name_end < end && *name_end != ' ')
                ++name_end;
            bool found = label_exists(output, name, (size_t)(name_end - name));
            if (!found)
            {
                fprintf(stderr, "Undefined jump/call label: %.*s\n", (int)(name_end - name), name);
            }
            CHECK(found);
        }
        line = end + 1;
    }
}

static void test_literals(void)
{
    AstNode a = int_lit(42);
    expect_code(EMIT_EXPRESSION, &a, "PUSHS int@42\n");
    a.as.i = -123;
    expect_code(EMIT_EXPRESSION, &a, "PUSHS int@-123\n");
    AstNode d = double_lit(2.5);
    expect_code(EMIT_EXPRESSION, &d, "PUSHS float@0x1.4p+1\n");
    AstNode b = bool_lit(true);
    expect_code(EMIT_EXPRESSION, &b, "PUSHS bool@true\n");
    b.as.b = false;
    expect_code(EMIT_EXPRESSION, &b, "PUSHS bool@false\n");
    AstNode u = unit_lit();
    expect_code(EMIT_EXPRESSION, &u, "PUSHS nil@nil\n");
}

static void test_strings(void)
{
    AstNode s = string_lit("Hello world");
    expect_code(EMIT_EXPRESSION, &s, "PUSHS string@Hello\\032world\n");
    s.as.s = "A\nB#C\\D";
    expect_code(EMIT_EXPRESSION, &s, "PUSHS string@A\\010B\\035C\\092D\n");
    s.as.s = "";
    expect_code(EMIT_EXPRESSION, &s, "PUSHS string@\n");
}

static void test_variables(void)
{
    // Test AST includes the symbol data normally attached by semantic analysis.
    SymData x_symbol = {.name = "x", .type = type_basic(TYPE_INT), .id = 1};

    AstNode value = int_lit(10);
    AstNode def = {0};
    def.kind = NODE_VAR_DEF;
    def.as.var_def.name = "x";
    def.as.var_def.init = &value;
    def.as.var_def.sym = &x_symbol;
    expect_code(EMIT_STATEMENT, &def, "PUSHS int@10\nPOPS LF@$cg$x_1\n");

    AstNode x = var(&x_symbol);
    expect_code(EMIT_EXPRESSION, &x, "PUSHS LF@$cg$x_1\n");

    AstNode replacement = int_lit(25);
    AstNode assign = {0};
    assign.kind = NODE_ASSIGN;
    assign.as.assign.name = "x";
    assign.as.assign.value = &replacement;
    assign.as.assign.sym = &x_symbol;
    expect_code(EMIT_STATEMENT, &assign, "PUSHS int@25\nPOPS LF@$cg$x_1\n");

    AstNode *statements[] = {&def, &assign};
    AstNode block = {0};
    block.kind = NODE_BLOCK;
    block.as.block.items = statements;
    block.as.block.count = 2;
    expect_code(EMIT_STATEMENT, &block,
                "PUSHS int@10\nPOPS LF@$cg$x_1\n"
                "PUSHS int@25\nPOPS LF@$cg$x_1\n");

    AstNode function = {
        .kind = NODE_FUNC_DEF,
        .as.func =
            {
                .name = "run",
                .ret_type = type_basic(TYPE_UNIT),
                .ret_explicit = true,
                .is_main = true,
                .body = &block,
            },
    };
    AstNode *functions[] = {&function};
    AstNode program = {
        .kind = NODE_PROGRAM,
        .as.program = {.items = functions, .count = 1},
    };
    char *output = capture_code(EMIT_PROGRAM, &program, NULL);
    if (output != NULL)
    {
        CHECK(strstr(output, "LABEL $run\nPUSHFRAME\n"
                             "DEFVAR LF@$cg$x_1\n"
                             "PUSHS int@10\nPOPS LF@$cg$x_1\n"
                             "PUSHS int@25\nPOPS LF@$cg$x_1\n") != NULL);
        CHECK(count_occurrences(output, "DEFVAR LF@$cg$x_1\n") == 1);
        free(output);
    }
}

static void test_variable_int_to_double(void)
{
    // The variable's declared type controls conversion, not the initializer type.
    SymData d_symbol = {.name = "d", .type = type_basic(TYPE_DOUBLE), .id = 2};

    AstNode initial = int_lit(7);
    AstNode def = {0};
    def.kind = NODE_VAR_DEF;
    def.as.var_def.name = "d";
    def.as.var_def.init = &initial;
    def.as.var_def.sym = &d_symbol;
    expect_code(EMIT_STATEMENT, &def, "PUSHS int@7\nINT2FLOATS\nPOPS LF@$cg$d_2\n");

    AstNode replacement = int_lit(3);
    AstNode assign = {0};
    assign.kind = NODE_ASSIGN;
    assign.as.assign.name = "d";
    assign.as.assign.value = &replacement;
    assign.as.assign.sym = &d_symbol;
    expect_code(EMIT_STATEMENT, &assign, "PUSHS int@3\nINT2FLOATS\nPOPS LF@$cg$d_2\n");
}

static void test_print(void)
{
    AstNode *args[1];
    AstNode value = int_lit(42);
    AstNode call = print_call(&value, args);
    expect_code(EMIT_STATEMENT, &call, "PUSHS int@42\nPOPS GF@$cg$print\nWRITE GF@$cg$print\n");
    AstNode text = string_lit("Hello");
    args[0] = &text;
    expect_code(EMIT_STATEMENT, &call, "PUSHS string@Hello\nPOPS GF@$cg$print\nWRITE GF@$cg$print\n");
    AstNode unit = unit_lit();
    args[0] = &unit;
    expect_code(EMIT_STATEMENT, &call, "PUSHS nil@nil\nPOPS GF@$cg$discard\nWRITE string@()\n");
    SymData unit_symbol = {.name = "u", .type = type_basic(TYPE_UNIT), .id = 3};
    AstNode unit_var = var(&unit_symbol);
    args[0] = &unit_var;
    expect_code(EMIT_STATEMENT, &call, "PUSHS LF@$cg$u_3\nPOPS GF@$cg$discard\nWRITE string@()\n");
}

static void test_numeric_binary(void)
{
    AstNode a = int_lit(10), b = int_lit(3);
    const struct
    {
        TokenType op;
        const char *instruction;
    } cases[] = {{TOKEN_PLUS, "ADDS"},     {TOKEN_MINUS, "SUBS"},       {TOKEN_MUL, "MULS"}, {TOKEN_DIV, "IDIVS"},
                 {TOKEN_LESS_THAN, "LTS"}, {TOKEN_GREATER_THAN, "GTS"}, {TOKEN_EQUAL, "EQS"}};
    char expected[256];
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        AstNode n = binop(cases[i].op, &a, &b, i >= 4 ? TYPE_BOOL : TYPE_INT);
        snprintf(expected, sizeof(expected), "PUSHS int@10\nPUSHS int@3\n%s\n", cases[i].instruction);
        expect_code(EMIT_EXPRESSION, &n, expected);
    }
    const struct
    {
        TokenType op;
        const char *instr;
    } negated[] = {{TOKEN_LESS_OR_EQUAL, "GTS"}, {TOKEN_GREATER_OR_EQUAL, "LTS"}, {TOKEN_NOT_EQUAL, "EQS"}};
    for (size_t i = 0; i < sizeof(negated) / sizeof(negated[0]); ++i)
    {
        AstNode n = binop(negated[i].op, &a, &b, TYPE_BOOL);
        snprintf(expected, sizeof(expected), "PUSHS int@10\nPUSHS int@3\n%s\nNOTS\n", negated[i].instr);
        expect_code(EMIT_EXPRESSION, &n, expected);
    }
}

static void test_double_and_conversion(void)
{
    AstNode d = double_lit(2.5), i = int_lit(10);
    AstNode n = binop(TOKEN_PLUS, &i, &d, TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS int@10\nINT2FLOATS\nPUSHS float@0x1.4p+1\nADDS\n");
    n = binop(TOKEN_PLUS, &d, &i, TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS float@0x1.4p+1\nPUSHS int@10\nINT2FLOATS\nADDS\n");
    AstNode d2 = double_lit(2.0);
    n = binop(TOKEN_DIV, &d, &d2, TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS float@0x1.4p+1\nPUSHS float@0x1p+1\nDIVS\n");
}

static void test_string_binary(void)
{
    AstNode a = string_lit("abc"), b = string_lit("xyz");
    AstNode n = binop(TOKEN_PLUS, &a, &b, TYPE_STRING);
    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS string@abc\nPUSHS string@xyz\n"
                "POPS GF@$cg$str_right\nPOPS GF@$cg$str_left\n"
                "CONCAT GF@$cg$str_left GF@$cg$str_left GF@$cg$str_right\nPUSHS GF@$cg$str_left\n");
    n = binop(TOKEN_LESS_THAN, &a, &b, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS string@abc\nPUSHS string@xyz\nLTS\n");
    n = binop(TOKEN_NOT_EQUAL, &a, &b, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS string@abc\nPUSHS string@xyz\nEQS\nNOTS\n");
}

static void test_bool_unit_binary(void)
{
    AstNode t = bool_lit(true), f = bool_lit(false);
    AstNode n = binop(TOKEN_EQUAL, &t, &f, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS bool@true\nPUSHS bool@false\nEQS\n");
    AstNode a = unit_lit(), b = unit_lit();
    n = binop(TOKEN_NOT_EQUAL, &a, &b, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n, "PUSHS nil@nil\nPUSHS nil@nil\nEQS\nNOTS\n");
}

static void test_short_circuit(void)
{
    AstNode f = bool_lit(false), t = bool_lit(true);
    AstNode n = binop(TOKEN_AND, &f, &t, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS bool@false\nPUSHS bool@true\n"
                "JUMPIFNEQS $cg$short_0\n"
                "PUSHS bool@true\nJUMP $cg$end_0\n"
                "LABEL $cg$short_0\nPUSHS bool@false\nLABEL $cg$end_0\n");
    n = binop(TOKEN_OR, &f, &t, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS bool@false\nPUSHS bool@true\n"
                "JUMPIFEQS $cg$short_0\n"
                "PUSHS bool@true\nJUMP $cg$end_0\n"
                "LABEL $cg$short_0\nPUSHS bool@true\nLABEL $cg$end_0\n");
    /* A nested boolean operator must use a different label number. */
    AstNode inner = binop(TOKEN_OR, &f, &t, TYPE_BOOL);
    AstNode outer = binop(TOKEN_AND, &inner, &t, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &outer,
                "PUSHS bool@false\nPUSHS bool@true\n"
                "JUMPIFEQS $cg$short_1\n"
                "PUSHS bool@true\nJUMP $cg$end_1\n"
                "LABEL $cg$short_1\nPUSHS bool@true\nLABEL $cg$end_1\n"
                "PUSHS bool@true\nJUMPIFNEQS $cg$short_0\n"
                "PUSHS bool@true\nJUMP $cg$end_0\n"
                "LABEL $cg$short_0\nPUSHS bool@false\nLABEL $cg$end_0\n");
}

static void test_nested_arithmetic(void)
{
    AstNode a = int_lit(10), b = int_lit(5), c = int_lit(2);
    AstNode sum = binop(TOKEN_PLUS, &a, &b, TYPE_INT);
    AstNode product = binop(TOKEN_MUL, &sum, &c, TYPE_INT);
    expect_code(EMIT_EXPRESSION, &product, "PUSHS int@10\nPUSHS int@5\nADDS\nPUSHS int@2\nMULS\n");
}

static void test_whole_program(void)
{
    AstNode hello = string_lit("Hello");
    AstNode *args[1];
    AstNode print = print_call(&hello, args);
    AstNode *statements[] = {&print};
    AstNode block = {0};
    block.kind = NODE_BLOCK;
    block.as.block.items = statements;
    block.as.block.count = 1;
    AstNode function = {0};
    function.kind = NODE_FUNC_DEF;
    function.as.func.name = "main";
    function.as.func.is_main = true;
    function.as.func.ret_type = type_basic(TYPE_UNIT);
    function.as.func.ret_explicit = true;
    function.as.func.body = &block;
    AstNode *functions[] = {&function};
    AstNode program = {0};
    program.kind = NODE_PROGRAM;
    program.as.program.items = functions;
    program.as.program.count = 1;
    char *actual = capture_code(EMIT_PROGRAM, &program, NULL);
    if (actual == NULL)
        return;

    const char *prefix = ".IFJcode26\n"
                         "DEFVAR GF@$cg$print\n"
                         "DEFVAR GF@$cg$discard\n"
                         "DEFVAR GF@$cg$str_left\nDEFVAR GF@$cg$str_right\n"
                         "JUMP $cg$main\n"
                         "LABEL $main\nPUSHFRAME\n"
                         "PUSHS string@Hello\nPOPS GF@$cg$print\nWRITE GF@$cg$print\n"
                         "PUSHS nil@nil\nPOPFRAME\nRETURN\n";
    const char *epilogue = "LABEL $cg$main\nCREATEFRAME\nCALL $main\nEXIT int@0\n";
    CHECK(strncmp(actual, prefix, strlen(prefix)) == 0);
    CHECK(strlen(actual) >= strlen(epilogue));
    if (strlen(actual) >= strlen(epilogue))
    {
        CHECK(strcmp(actual + strlen(actual) - strlen(epilogue), epilogue) == 0);
    }
    /* The built-ins must be generated between user functions and entrypoint. */
    CHECK(strstr(actual, "LABEL $readLine\n") != NULL);
    CHECK(strstr(actual, "LABEL $subStr\n") != NULL);
    check_unique_labels(actual);
    check_jump_targets(actual);
    free(actual);
}

static void test_unary(void)
{
    // Unary minus - integer
    AstNode a = int_lit(5);
    AstNode n = unop(TOKEN_MINUS, &a, TYPE_INT);

    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS int@0\n"
                "PUSHS int@5\n"
                "SUBS\n");

    // Unary minus - double
    AstNode d = double_lit(2.5);
    n = unop(TOKEN_MINUS, &d, TYPE_DOUBLE);

    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS float@-0x1p+0\n"
                "PUSHS float@0x1.4p+1\n"
                "MULS\n");

    // Unary plus - integer
    n = unop(TOKEN_PLUS, &a, TYPE_INT);

    expect_code(EMIT_EXPRESSION, &n, "PUSHS int@5\n");

    // Unary plus - double
    n = unop(TOKEN_PLUS, &d, TYPE_DOUBLE);

    expect_code(EMIT_EXPRESSION, &n, "PUSHS float@0x1.4p+1\n");

    // Logical NOT - true
    AstNode t = bool_lit(true);
    n = unop(TOKEN_NOT, &t, TYPE_BOOL);

    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS bool@true\n"
                "NOTS\n");

    // Logical NOT - false
    AstNode f = bool_lit(false);
    n = unop(TOKEN_NOT, &f, TYPE_BOOL);

    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS bool@false\n"
                "NOTS\n");

    // Nested unary minus: -(-5)
    AstNode inner = unop(TOKEN_MINUS, &a, TYPE_INT);
    AstNode outer = unop(TOKEN_MINUS, &inner, TYPE_INT);

    expect_code(EMIT_EXPRESSION, &outer,
                "PUSHS int@0\n"
                "PUSHS int@0\n"
                "PUSHS int@5\n"
                "SUBS\n"
                "SUBS\n");

    // Nested logical NOT: !!true
    inner = unop(TOKEN_NOT, &t, TYPE_BOOL);
    outer = unop(TOKEN_NOT, &inner, TYPE_BOOL);

    expect_code(EMIT_EXPRESSION, &outer,
                "PUSHS bool@true\n"
                "NOTS\n"
                "NOTS\n");

    // Unary minus on variable: -x
    SymData x_symbol = {.name = "x", .type = type_basic(TYPE_INT), .id = 1};
    AstNode x = var(&x_symbol);
    n = unop(TOKEN_MINUS, &x, TYPE_INT);

    expect_code(EMIT_EXPRESSION, &n,
                "PUSHS int@0\n"
                "PUSHS LF@$cg$x_1\n"
                "SUBS\n");
}

static void test_if(void)
{
    // IF true with ELSE
    AstNode condition = bool_lit(true);
    AstNode then_value = int_lit(10);
    AstNode else_value = int_lit(20);

    AstNode *then_args[1];
    AstNode *else_args[1];

    AstNode then_call = print_call(&then_value, then_args);
    AstNode else_call = print_call(&else_value, else_args);

    AstNode n = if_stmt(&condition, &then_call, &else_call);

    expect_code(EMIT_STATEMENT, &n,
                "PUSHS bool@true\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$else_0\n"
                "PUSHS int@10\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\n"
                "PUSHS int@20\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "LABEL $cg$end_if_0\n");

    // IF false with ELSE
    condition.as.b = false;

    expect_code(EMIT_STATEMENT, &n,
                "PUSHS bool@false\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$else_0\n"
                "PUSHS int@10\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\n"
                "PUSHS int@20\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "LABEL $cg$end_if_0\n");

    // IF without ELSE
    condition.as.b = true;
    n.as.if_stmt.else_b = NULL;

    expect_code(EMIT_STATEMENT, &n,
                "PUSHS bool@true\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$else_0\n"
                "PUSHS int@10\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\n"
                "LABEL $cg$end_if_0\n");

    // IF with binary condition: 5 > 3
    AstNode a = int_lit(5);
    AstNode b = int_lit(3);
    AstNode comparison = binop(TOKEN_GREATER_THAN, &a, &b, TYPE_BOOL);

    n.as.if_stmt.cond = &comparison;

    expect_code(EMIT_STATEMENT, &n,
                "PUSHS int@5\n"
                "PUSHS int@3\n"
                "GTS\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$else_0\n"
                "PUSHS int@10\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\n"
                "LABEL $cg$end_if_0\n");

    // Nested IF: unique labels
    AstNode inner_cond = bool_lit(false);
    AstNode inner = if_stmt(&inner_cond, &then_call, NULL);

    AstNode outer_cond = bool_lit(true);
    AstNode outer = if_stmt(&outer_cond, &inner, NULL);

    expect_code(EMIT_STATEMENT, &outer,
                "PUSHS bool@true\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$else_0\n"
                "PUSHS bool@false\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$else_1\n"
                "PUSHS int@10\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$end_if_1\n"
                "LABEL $cg$else_1\n"
                "LABEL $cg$end_if_1\n"
                "JUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\n"
                "LABEL $cg$end_if_0\n");
}

static void test_while(void)
{
    // WHILE true
    AstNode condition = bool_lit(true);
    AstNode value = int_lit(42);

    AstNode *args[1];
    AstNode body = print_call(&value, args);
    AstNode n = while_stmt(&condition, &body);

    expect_code(EMIT_STATEMENT, &n,
                "LABEL $cg$while_0\n"
                "PUSHS bool@true\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$end_while_0\n"
                "PUSHS int@42\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$while_0\n"
                "LABEL $cg$end_while_0\n");

    // WHILE false
    condition.as.b = false;

    expect_code(EMIT_STATEMENT, &n,
                "LABEL $cg$while_0\n"
                "PUSHS bool@false\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$end_while_0\n"
                "PUSHS int@42\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$while_0\n"
                "LABEL $cg$end_while_0\n");

    // WHILE x < 10
    SymData x_symbol = {.name = "x", .type = type_basic(TYPE_INT), .id = 1};
    AstNode x = var(&x_symbol);
    AstNode limit = int_lit(10);
    AstNode comparison = binop(TOKEN_LESS_THAN, &x, &limit, TYPE_BOOL);

    n.as.while_stmt.cond = &comparison;

    expect_code(EMIT_STATEMENT, &n,
                "LABEL $cg$while_0\n"
                "PUSHS LF@$cg$x_1\n"
                "PUSHS int@10\n"
                "LTS\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$end_while_0\n"
                "PUSHS int@42\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$while_0\n"
                "LABEL $cg$end_while_0\n");

    // Nested WHILE loops
    AstNode inner_cond = bool_lit(false);
    AstNode inner = while_stmt(&inner_cond, &body);

    AstNode outer_cond = bool_lit(true);
    AstNode outer = while_stmt(&outer_cond, &inner);

    expect_code(EMIT_STATEMENT, &outer,
                "LABEL $cg$while_0\n"
                "PUSHS bool@true\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$end_while_0\n"
                "LABEL $cg$while_1\n"
                "PUSHS bool@false\n"
                "PUSHS bool@true\n"
                "JUMPIFNEQS $cg$end_while_1\n"
                "PUSHS int@42\n"
                "POPS GF@$cg$print\n"
                "WRITE GF@$cg$print\n"
                "JUMP $cg$while_1\n"
                "LABEL $cg$end_while_1\n"
                "JUMP $cg$while_0\n"
                "LABEL $cg$end_while_0\n");
}

/* Check the emitted built-in function bodies. */
static void test_builtin_function_definitions(void)
{
    char *output = capture_minimal_program();
    if (output == NULL)
        return;
    const char *names[] = {"readLine",  "readInt", "readDouble", "readBoolean", "toInt",
                           "strLength", "toStr",   "chr",        "ord",         "subStr"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i)
    {
        char declaration[96];
        snprintf(declaration, sizeof(declaration), "LABEL $%s\n", names[i]);
        CHECK(count_occurrences(output, declaration) == 1);
    }
    check_unique_labels(output);
    check_jump_targets(output);

    check_builtin_body(output, "readLine", "readInt", "READ LF@$cg$input string\n");
    check_builtin_body(output, "readLine", "readInt",
                       "JUMPIFNEQ $cg$readLine_ok LF@$cg$input nil@nil\n"
                       "MOVE LF@$cg$input string@\n");
    check_builtin_body(output, "readInt", "readDouble", "READ LF@$cg$input int\n");
    check_builtin_body(output, "readInt", "readDouble", "MOVE LF@$cg$input int@0\n");
    check_builtin_body(output, "readDouble", "readBoolean", "READ LF@$cg$input float\n");
    check_builtin_body(output, "readDouble", "readBoolean", "MOVE LF@$cg$input float@0x0p+0\n");
    check_builtin_body(output, "readBoolean", "toInt", "READ LF@$cg$input bool\n");
    check_builtin_body(output, "readBoolean", "toInt", "MOVE LF@$cg$input bool@false\n");
    check_builtin_body(output, "toInt", "strLength",
                       "PUSHS LF@$cg$value\n"
                       "FLOAT2INTS\n"
                       "POPS LF@$cg$result\n");
    check_builtin_body(output, "strLength", "toStr",
                       "POPS LF@$cg$value\n"
                       "STRLEN LF@$cg$result LF@$cg$value\n"
                       "PUSHS LF@$cg$result\n");
    check_builtin_body(output, "toStr", "chr",
                       "POPS LF@$cg$value\n"
                       "TYPE LF@$cg$type LF@$cg$value\n");
    check_builtin_body(output, "toStr", "chr", "INT2STR LF@$cg$result LF@$cg$value\n");
    check_builtin_body(output, "toStr", "chr", "FLOAT2STR LF@$cg$result LF@$cg$value\n");
    check_builtin_body(output, "toStr", "chr", "MOVE LF@$cg$result LF@$cg$value\n");
    check_builtin_body(output, "toStr", "chr", "MOVE LF@$cg$result string@true\n");
    check_builtin_body(output, "toStr", "chr", "MOVE LF@$cg$result string@false\n");
    check_builtin_body(output, "toStr", "chr", "MOVE LF@$cg$result string@()\n");
    check_builtin_body(output, "chr", "ord", "PUSHFRAME\nINT2CHARS\n");
    check_builtin_body(output, "ord", "subStr",
                       "POPS LF@$cg$index\n"
                       "POPS LF@$cg$value\n"
                       "STRLEN LF@$cg$len LF@$cg$value\n");
    check_builtin_body(output, "ord", "subStr", "LT LF@$cg$cond LF@$cg$index int@0\n");
    check_builtin_body(output, "ord", "subStr", "STRI2INT LF@$cg$result LF@$cg$value LF@$cg$index\n");
    check_builtin_body(output, "ord", "subStr", "MOVE LF@$cg$result int@-1\n");
    check_builtin_body(output, "subStr", "floor",
                       "POPS LF@$cg$end\n"
                       "POPS LF@$cg$start\n"
                       "POPS LF@$cg$value\n"
                       "STRLEN LF@$cg$len LF@$cg$value\n");
    check_builtin_body(output, "subStr", "floor", "JUMPIFEQ $cg$subStr_error LF@$cg$cond bool@true\n");
    check_builtin_body(output, "subStr", "floor",
                       "GETCHAR LF@$cg$char LF@$cg$value LF@$cg$index\n"
                       "CONCAT LF@$cg$result LF@$cg$result LF@$cg$char\n");
    check_builtin_body(output, "subStr", "floor",
                       "ADD LF@$cg$index LF@$cg$index int@1\n"
                       "JUMP $cg$subStr_loop\n");
    check_builtin_body(output, "subStr", "floor", "LABEL $cg$subStr_error\nEXIT int@40\n");
    check_builtin_body(output, "toInt", "strLength", "GT LF@$cg$cond LF@$cg$value float@0x1.fffffffc00000p+30\n");

    check_builtin_body(output, "toInt", "strLength", "LT LF@$cg$cond LF@$cg$value float@-0x1p+31\n");

    check_builtin_body(output, "toInt", "strLength", "MOVE LF@$cg$result int@2147483647\n");

    check_builtin_body(output, "toInt", "strLength", "MOVE LF@$cg$result int@-2147483648\n");
    free(output);
}

/* Test the actual NODE_CALL calling convention (argument order and stack result). */
static void test_builtin_calls(void)
{
    const char *zero_args[] = {"readLine", "readInt", "readDouble", "readBoolean"};
    for (size_t i = 0; i < sizeof(zero_args) / sizeof(zero_args[0]); ++i)
    {
        AstNode call = builtin_call((char *)zero_args[i], NULL, 0, TYPE_INT);
        char expected[96];
        snprintf(expected, sizeof(expected), "CREATEFRAME\nCALL $%s\n", zero_args[i]);
        expect_code(EMIT_EXPRESSION, &call, expected);
    }

    AstNode decimal = double_lit(3.5);
    AstNode *one_arg[] = {&decimal};
    AstNode to_int = builtin_call("toInt", one_arg, 1, TYPE_INT);
    expect_code(EMIT_EXPRESSION, &to_int,
                "PUSHS float@0x1.cp+1\nCREATEFRAME\n"
                "CALL $toInt\n");

    AstNode string = string_lit("ABC");
    one_arg[0] = &string;
    AstNode length = builtin_call("strLength", one_arg, 1, TYPE_INT);
    expect_code(EMIT_EXPRESSION, &length,
                "PUSHS string@ABC\nCREATEFRAME\n"
                "CALL $strLength\n");

    AstNode unit = unit_lit();
    one_arg[0] = &unit;
    AstNode to_str = builtin_call("toStr", one_arg, 1, TYPE_STRING);
    expect_code(EMIT_EXPRESSION, &to_str,
                "PUSHS nil@nil\nCREATEFRAME\n"
                "CALL $toStr\n");

    AstNode ascii = int_lit(65);
    one_arg[0] = &ascii;
    AstNode chr = builtin_call("chr", one_arg, 1, TYPE_STRING);
    expect_code(EMIT_EXPRESSION, &chr,
                "PUSHS int@65\nCREATEFRAME\n"
                "CALL $chr\n");

    AstNode index = int_lit(1);
    AstNode *two_args[] = {&string, &index};
    AstNode ord = builtin_call("ord", two_args, 2, TYPE_INT);
    expect_code(EMIT_EXPRESSION, &ord,
                "PUSHS string@ABC\nPUSHS int@1\nCREATEFRAME\n"
                ""
                "CALL $ord\n");

    AstNode ending = int_lit(3);
    AstNode *three_args[] = {&string, &index, &ending};
    AstNode sub_str = builtin_call("subStr", three_args, 3, TYPE_STRING);
    expect_code(EMIT_EXPRESSION, &sub_str,
                "PUSHS string@ABC\nPUSHS int@1\nPUSHS int@3\nCREATEFRAME\n"
                ""
                ""
                "CALL $subStr\n");

    /* Nested calls, including result remaining on stack for another call. */
    AstNode inner = builtin_call("readInt", NULL, 0, TYPE_INT);
    AstNode *outer_args[] = {&inner};
    AstNode outer = builtin_call("toStr", outer_args, 1, TYPE_STRING);
    expect_code(EMIT_EXPRESSION, &outer,
                "CREATEFRAME\nCALL $readInt\nCREATEFRAME\n"
                "CALL $toStr\n");

    /* Parser may store the function name in the callee NODE_VAR instead. */
    AstNode callee = {.kind = NODE_VAR, .as.var.name = "readInt"};
    AstNode read_from_callee = builtin_call(NULL, NULL, 0, TYPE_INT);
    read_from_callee.as.call.callee = &callee;
    expect_code(EMIT_EXPRESSION, &read_from_callee, "CREATEFRAME\nCALL $readInt\n");
}

/* Regression tests: a Float/Double target must receive INT2FLOATS exactly once. */
static void test_int_to_double_more_cases(void)
{
    SymData symbol = {.name = "d", .type = type_basic(TYPE_DOUBLE), .id = 2};
    AstNode decimal = double_lit(2.5);
    AstNode def = {0};
    def.kind = NODE_VAR_DEF;
    def.as.var_def.name = "d";
    def.as.var_def.sym = &symbol;
    def.as.var_def.init = &decimal;
    expect_code(EMIT_STATEMENT, &def, "PUSHS float@0x1.4p+1\nPOPS LF@$cg$d_2\n");

    AstNode assign = {0};
    assign.kind = NODE_ASSIGN;
    assign.as.assign.name = "d";
    assign.as.assign.sym = &symbol;
    assign.as.assign.value = &decimal;
    expect_code(EMIT_STATEMENT, &assign, "PUSHS float@0x1.4p+1\nPOPS LF@$cg$d_2\n");

    AstNode condition = bool_lit(true);
    AstNode integer = int_lit(10);
    AstNode expression = if_stmt(&condition, &integer, &decimal);
    expression.as.if_stmt.is_expr = true;
    expression.type = type_basic(TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &expression,
                "PUSHS bool@true\nPUSHS bool@true\nJUMPIFNEQS $cg$else_0\n"
                "PUSHS int@10\nINT2FLOATS\nJUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\nPUSHS float@0x1.4p+1\nLABEL $cg$end_if_0\n");

    expression.as.if_stmt.then_b = &decimal;
    expression.as.if_stmt.else_b = &integer;
    expect_code(EMIT_EXPRESSION, &expression,
                "PUSHS bool@true\nPUSHS bool@true\nJUMPIFNEQS $cg$else_0\n"
                "PUSHS float@0x1.4p+1\nJUMP $cg$end_if_0\n"
                "LABEL $cg$else_0\nPUSHS int@10\nINT2FLOATS\nLABEL $cg$end_if_0\n");

    AstNode function = {0};
    function.kind = NODE_FUNC_DEF;
    function.as.func.name = "convert";
    function.as.func.ret_type = type_basic(TYPE_DOUBLE);
    function.as.func.ret_explicit = true;
    AstNode ret = {0};
    ret.kind = NODE_RETURN;
    ret.as.ret.value = &integer;
    expect_code_for_function(EMIT_STATEMENT, &ret, &function, "PUSHS int@10\nINT2FLOATS\nPOPFRAME\nRETURN\n");

    AstNode unit_func = function;
    unit_func.as.func.ret_type = type_basic(TYPE_UNIT);
    expect_code_for_function(EMIT_STATEMENT, &ret, &unit_func,
                             "PUSHS int@10\nPOPS GF@$cg$discard\n"
                             "PUSHS nil@nil\nPOPFRAME\nRETURN\n");

    /* Implicit return: function body is an Int, declared return is Double. */
    function.as.func.body = &integer;
    function.as.func.is_main = true;
    AstNode *funcs[] = {&function};
    AstNode program = {0};
    program.kind = NODE_PROGRAM;
    program.as.program.items = funcs;
    program.as.program.count = 1;
    char *output = capture_code(EMIT_PROGRAM, &program, NULL);
    if (output != NULL)
    {
        CHECK(strstr(output, "LABEL $convert\nPUSHFRAME\n"
                             "PUSHS int@10\nINT2FLOATS\nPOPFRAME\nRETURN\n") != NULL);
        free(output);
    }
}

/* Inferred Unit return types should work as well as explicit Unit annotations. */
static void test_implicit_unit_function(void)
{
    AstNode cond = bool_lit(false);
    AstNode body = {0};
    body.kind = NODE_BLOCK;
    AstNode loop = while_stmt(&cond, &body);
    AstNode function = {0};
    function.kind = NODE_FUNC_DEF;
    function.as.func.name = "run";
    function.as.func.is_main = true;
    function.as.func.ret_explicit = false;
    function.as.func.ret_type = type_basic(TYPE_UNIT);
    function.as.func.body = &loop;
    AstNode *funcs[] = {&function};
    AstNode program = {0};
    program.kind = NODE_PROGRAM;
    program.as.program.items = funcs;
    program.as.program.count = 1;
    char *output = capture_code(EMIT_PROGRAM, &program, NULL);
    if (output != NULL)
    {
        CHECK(strstr(output, "LABEL $run\nPUSHFRAME\n"
                             "LABEL $cg$while_0\n") != NULL);
        CHECK(strstr(output, "LABEL $cg$end_while_0\n"
                             "PUSHS nil@nil\nPOPFRAME\nRETURN\n") != NULL);
        free(output);
    }
}

/**
 * @brief Tests VALMEM member access and chaining.
 */
static void test_valmem(void)
{
    // "Hello".length -> Int
    AstNode text = string_lit("Hello");

    AstNode length = {0};
    length.kind = NODE_MEMBER;
    length.type = type_basic(TYPE_INT);
    length.as.member.target = &text;
    length.as.member.member_name = "length";

    expect_code(EMIT_EXPRESSION, &length,
                "PUSHS string@Hello\n"
                "CREATEFRAME\n"
                "CALL $strLength\n");

    // (-2.5).floor -> Double
    AstNode number = double_lit(-2.5);

    AstNode floor_node = {0};
    floor_node.kind = NODE_MEMBER;
    floor_node.type = type_basic(TYPE_DOUBLE);
    floor_node.as.member.target = &number;
    floor_node.as.member.member_name = "floor";

    expect_code(EMIT_EXPRESSION, &floor_node,
                "PUSHS float@-0x1.4p+1\n"
                "CREATEFRAME\n"
                "CALL $floor\n");

    // (-2.5).floor.toInt -> Int
    AstNode to_int = {0};
    to_int.kind = NODE_MEMBER;
    to_int.type = type_basic(TYPE_INT);
    to_int.as.member.target = &floor_node;
    to_int.as.member.member_name = "toInt";

    expect_code(EMIT_EXPRESSION, &to_int,
                "PUSHS float@-0x1.4p+1\n"
                "CREATEFRAME\n"
                "CALL $floor\n"
                "CREATEFRAME\n"
                "CALL $toInt\n");

    // "Hello".length.toString -> String
    AstNode to_string = {0};
    to_string.kind = NODE_MEMBER;
    to_string.type = type_basic(TYPE_STRING);
    to_string.as.member.target = &length;
    to_string.as.member.member_name = "toString";

    expect_code(EMIT_EXPRESSION, &to_string,
                "PUSHS string@Hello\n"
                "CREATEFRAME\n"
                "CALL $strLength\n"
                "CREATEFRAME\n"
                "CALL $toStr\n");
}

static void test_for(void)
{
    SymData iter_sym = {.name = "i", .type = type_basic(TYPE_INT), .id = 11};
    AstNode iter = var(&iter_sym);
    AstNode from = int_lit(5);
    AstNode to = int_lit(1);
    AstNode step = int_lit(-2);
    AstNode skipped = int_lit(3);
    AstNode guard = binop(TOKEN_NOT_EQUAL, &iter, &skipped, TYPE_BOOL);
    AstNode *guards[] = {&guard};
    AstNode *print_args[1];
    AstNode body = print_call(&iter, print_args);

    AstNode loop = {
        .kind = NODE_FOR,
        .type = type_basic(TYPE_UNIT),
        .as.for_stmt =
            {
                .iter_name = "i",
                .from = &from,
                .to = &to,
                .step = &step,
                .inclusive = true,
                .guards = {.items = guards, .count = 1},
                .body = &body,
                .sym = &iter_sym,
            },
    };

    AstNode function = {
        .kind = NODE_FUNC_DEF,
        .as.func =
            {
                .name = "run",
                .is_main = true,
                .ret_explicit = true,
                .ret_type = type_basic(TYPE_UNIT),
                .body = &loop,
            },
    };

    AstNode *functions[] = {&function};
    AstNode program = {
        .kind = NODE_PROGRAM,
        .as.program = {.items = functions, .count = 1},
    };

    // for i <- 5 to 1 by -2, with a guard that skips 3.
    char *out = capture_code(EMIT_PROGRAM, &program, NULL);
    if (out == NULL)
        return;

    CHECK(strstr(out, "LABEL $run\nPUSHFRAME\n"
                      "DEFVAR LF@$cg$i_11\n"
                      "DEFVAR LF@$cg$for$end_11\n"
                      "DEFVAR LF@$cg$for$step_11\n"
                      "PUSHS int@5\nPOPS LF@$cg$i_11\n"
                      "PUSHS int@1\nPOPS LF@$cg$for$end_11\n"
                      "PUSHS int@-2\nPOPS LF@$cg$for$step_11\n"
                      "JUMPIFNEQ $cg$for_test_0 LF@$cg$for$step_11 int@0\n"
                      "EXIT int@40\n"
                      "LABEL $cg$for_test_0\n") != NULL);

    CHECK(strstr(out, "PUSHS LF@$cg$for$step_11\n"
                      "PUSHS int@0\nLTS\nPUSHS bool@true\n"
                      "JUMPIFEQS $cg$for_desc_0\n") != NULL);

    CHECK(strstr(out, "LABEL $cg$for_desc_0\n"
                      "PUSHS LF@$cg$i_11\nPUSHS LF@$cg$for$end_11\n"
                      "LTS\nPUSHS bool@true\nJUMPIFEQS $cg$for_done_0\n") != NULL);

    CHECK(strstr(out, "LABEL $cg$for_body_0\n"
                      "PUSHS LF@$cg$i_11\nPUSHS int@3\nEQS\nNOTS\n"
                      "PUSHS bool@true\nJUMPIFNEQS $cg$for_next_0\n"
                      "PUSHS LF@$cg$i_11\nPOPS GF@$cg$print\nWRITE GF@$cg$print\n"
                      "LABEL $cg$for_next_0\n"
                      "PUSHS LF@$cg$i_11\nPUSHS LF@$cg$for$step_11\n"
                      "ADDS\nPOPS LF@$cg$i_11\nJUMP $cg$for_test_0\n"
                      "LABEL $cg$for_done_0\n") != NULL);

    CHECK(count_occurrences(out, "DEFVAR LF@$cg$i_11\n") == 1);
    CHECK(count_occurrences(out, "DEFVAR LF@$cg$for$end_11\n") == 1);
    CHECK(count_occurrences(out, "DEFVAR LF@$cg$for$step_11\n") == 1);
    free(out);

    // for i <- 0 until 3, using the default step.
    from.as.i = 0;
    to.as.i = 3;
    loop.as.for_stmt.step = NULL;
    loop.as.for_stmt.inclusive = false;
    loop.as.for_stmt.guards = (NodeList){0};

    out = capture_code(EMIT_PROGRAM, &program, NULL);
    if (out == NULL)
        return;

    CHECK(strstr(out, "PUSHS int@3\nPOPS LF@$cg$for$end_11\n"
                      "PUSHS int@1\nPOPS LF@$cg$for$step_11\n") != NULL);

    CHECK(strstr(out, "JUMPIFEQS $cg$for_desc_0\n"
                      "PUSHS LF@$cg$i_11\nPUSHS LF@$cg$for$end_11\n"
                      "LTS\nPUSHS bool@false\nJUMPIFEQS $cg$for_done_0\n") != NULL);
    free(out);
}

/**
 * AI: ChatGPT, prompt "Odstranil jsem $cg prefix u uživatelských funkcí nechal ho pouze u mainu, zkontroluj zda není
 * někdě nějaká chyba a zároven oprav případné chyby v test_codegen a přidej test_lambdas"
 */
static void test_lambdas(void)
{
    Type *int_type = type_basic(TYPE_INT);
    Type *unit_type = type_basic(TYPE_UNIT);
    Type *sum_params[] = {int_type, int_type};
    Type sum_type = {
        .kind = TYPE_FUNC,
        .params = sum_params,
        .param_count = 2,
        .ret = int_type,
    };
    Type factory_type = {.kind = TYPE_FUNC, .ret = &sum_type};

    SymData a_sym = {.name = "a", .type = int_type, .id = 1};
    SymData b_sym = {.name = "b", .type = int_type, .id = 2};
    AstNode a_param = {
        .kind = NODE_PARAM,
        .type = int_type,
        .as.param = {.name = "a", .type = int_type, .sym = &a_sym},
    };
    AstNode b_param = {
        .kind = NODE_PARAM,
        .type = int_type,
        .as.param = {.name = "b", .type = int_type, .sym = &b_sym},
    };
    AstNode *params[] = {&a_param, &b_param};
    AstNode a = var(&a_sym);
    AstNode b = var(&b_sym);
    AstNode sum = binop(TOKEN_PLUS, &a, &b, TYPE_INT);

    // def makeAdder(): (Int, Int) => Int = (a: Int, b: Int) => a + b
    AstNode lambda = {
        .kind = NODE_LAMBDA,
        .type = &sum_type,
        .as.lambda = {.params = {.items = params, .count = 2}, .body = &sum},
    };
    AstNode make_adder = {
        .kind = NODE_FUNC_DEF,
        .type = &factory_type,
        .as.func =
            {
                .name = "makeAdder",
                .ret_explicit = true,
                .ret_type = &sum_type,
                .body = &lambda,
            },
    };

    // val call: () => (Int, Int) => Int = makeAdder
    SymData make_adder_sym = {
        .name = "makeAdder",
        .is_function = true,
        .type = &factory_type,
    };
    SymData factory_sym = {.name = "call", .type = &factory_type, .id = 0};
    AstNode make_adder_ref = var(&make_adder_sym);
    AstNode factory_def = {
        .kind = NODE_VAR_DEF,
        .type = unit_type,
        .as.var_def =
            {
                .name = "call",
                .declared = &factory_type,
                .init = &make_adder_ref,
                .sym = &factory_sym,
            },
    };

    // val f = call()
    SymData f_sym = {.name = "f", .type = &sum_type, .id = 4};
    AstNode factory_ref = var(&factory_sym);
    AstNode factory_call = {
        .kind = NODE_CALL,
        .type = &sum_type,
        .as.call.callee = &factory_ref,
    };
    AstNode f_def = {
        .kind = NODE_VAR_DEF,
        .type = unit_type,
        .as.var_def = {.name = "f", .init = &factory_call, .sym = &f_sym},
    };

    // print(f(10, 5))
    AstNode f_ref = var(&f_sym);
    AstNode ten = int_lit(10);
    AstNode five = int_lit(5);
    AstNode *sum_args[] = {&ten, &five};
    AstNode f_call = {
        .kind = NODE_CALL,
        .type = int_type,
        .as.call = {.callee = &f_ref, .args = {.items = sum_args, .count = 2}},
    };
    AstNode *print_args[1];
    AstNode print = print_call(&f_call, print_args);
    AstNode *statements[] = {&factory_def, &f_def, &print};
    AstNode body = {
        .kind = NODE_BLOCK,
        .type = unit_type,
        .as.block = {.items = statements, .count = 3},
    };
    AstNode run = {
        .kind = NODE_FUNC_DEF,
        .as.func =
            {
                .name = "run",
                .is_main = true,
                .ret_explicit = true,
                .ret_type = unit_type,
                .body = &body,
            },
    };
    AstNode *functions[] = {&make_adder, &run};
    AstNode program = {
        .kind = NODE_PROGRAM,
        .as.program = {.items = functions, .count = 2},
    };

    char *output = capture_code(EMIT_PROGRAM, &program, NULL);
    if (output == NULL)
        return;

    CHECK(strstr(output, "LABEL $makeAdder\nPUSHFRAME\n"
                         "JUMP $cg$lambda_end_0\nLABEL $cg$lambda_0\nPUSHFRAME\n"
                         "DEFVAR LF@$cg$a_1\nDEFVAR LF@$cg$b_2\n"
                         "POPS LF@$cg$b_2\nPOPS LF@$cg$a_1\n"
                         "PUSHS LF@$cg$a_1\nPUSHS LF@$cg$b_2\nADDS\nPOPFRAME\nRETURN\n"
                         "LABEL $cg$lambda_end_0\nPUSHS string@$cg$lambda_0\nPOPFRAME\nRETURN\n") != NULL);
    CHECK(strstr(output, "LABEL $run\nPUSHFRAME\n"
                         "DEFVAR LF@$cg$call_0\nDEFVAR LF@$cg$f_4\n"
                         "DEFVAR LF@$cg$call$0\nDEFVAR LF@$cg$call$1\n"
                         "PUSHS string@$makeAdder\nPOPS LF@$cg$call_0\n") != NULL);
    CHECK(count_occurrences(output, "DEFVAR LF@$cg$call_0\n") == 1);
    CHECK(strstr(output, "PUSHS LF@$cg$call_0\nPOPS LF@$cg$call$0\n"
                         "CREATEFRAME\nCALL LF@$cg$call$0\nPOPS LF@$cg$f_4\n") != NULL);
    CHECK(strstr(output, "PUSHS LF@$cg$f_4\nPOPS LF@$cg$call$1\n"
                         "PUSHS int@10\nPUSHS int@5\nCREATEFRAME\nCALL LF@$cg$call$1\n"
                         "POPS GF@$cg$print\nWRITE GF@$cg$print\n") != NULL);
    check_unique_labels(output);
    check_jump_targets(output);
    free(output);
}

int main(void)
{
    test_literals();
    test_strings();
    test_variables();
    test_variable_int_to_double();
    test_print();
    test_numeric_binary();
    test_double_and_conversion();
    test_string_binary();
    test_bool_unit_binary();
    test_short_circuit();
    test_nested_arithmetic();
    test_whole_program();
    test_unary();
    test_if();
    test_while();
    test_builtin_function_definitions();
    test_builtin_calls();
    test_int_to_double_more_cases();
    test_implicit_unit_function();
    test_valmem();
    test_for();
    test_lambdas();
    return TEST_RESULT();
}
