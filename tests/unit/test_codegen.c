/**
 * Project: IFJ26
 * @file test_codegen.c
 * @brief Independent unit tests for the current IFJcode26 generator.
 *
 * AI: ChatGPT, "Vytvoř pro codegen.c testovací rozhraní dle hlavičky test.h"
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <errno.h>
#include "test.h"
#include "ast.h"
#include "codegen.h"
#include "symtable.h"

/* Use real type objects: tests model a semantically analyzed AST. */
static AstNode int_lit(long long value) {
    AstNode n = {0}; n.kind = NODE_INT_LIT;
    n.type = type_basic(TYPE_INT); n.as.i = value; return n;
}
static AstNode double_lit(double value) {
    AstNode n = {0}; n.kind = NODE_DOUBLE_LIT;
    n.type = type_basic(TYPE_DOUBLE); n.as.d = value; return n;
}
static AstNode string_lit(char *value) {
    AstNode n = {0}; n.kind = NODE_STRING_LIT;
    n.type = type_basic(TYPE_STRING); n.as.s = value; return n;
}
static AstNode bool_lit(bool value) {
    AstNode n = {0}; n.kind = NODE_BOOL_LIT;
    n.type = type_basic(TYPE_BOOL); n.as.b = value; return n;
}
static AstNode unit_lit(void) {
    AstNode n = {0}; n.kind = NODE_UNIT_LIT;
    n.type = type_basic(TYPE_UNIT); return n;
}
static AstNode var(char *name, TypeKind kind) {
    AstNode n = {0}; n.kind = NODE_VAR;
    n.type = type_basic(kind); n.as.var.name = name; return n;
}
static AstNode binop(TokenType op, AstNode *left, AstNode *right, TypeKind result) {
    AstNode n = {0}; n.kind = NODE_BINOP;
    n.type = type_basic(result); n.as.binop.op = op;
    n.as.binop.left = left; n.as.binop.right = right; return n;
}
static AstNode print_call(AstNode *argument, AstNode **arguments) {
    AstNode n = {0}; n.kind = NODE_CALL;
    n.as.call.name = "print";
    arguments[0] = argument;
    n.as.call.args.items = arguments;
    n.as.call.args.count = 1;
    return n;
}
static AstNode unop(TokenType op, AstNode *operand, TypeKind result) {
    AstNode n = {0};
    n.kind = NODE_UNOP;
    n.type = type_basic(result);
    n.as.unop.op = op;
    n.as.unop.operand = operand;
    return n;
}
static AstNode if_stmt(AstNode *cond, AstNode *then_b, AstNode *else_b) {
    AstNode n = {0};
    n.kind = NODE_IF;
    n.as.if_stmt.cond = cond;
    n.as.if_stmt.then_b = then_b;
    n.as.if_stmt.else_b = else_b;
    n.as.if_stmt.is_expr = false;
    return n;
}
static AstNode while_stmt(AstNode *cond, AstNode *body) {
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
static bool matching_output(const char *actual, const char *expected) {
    while (*actual && *expected) {
        const char *a_end = strchr(actual, '\n');
        const char *e_end = strchr(expected, '\n');
        if (a_end == NULL || e_end == NULL) return false;
        size_t a_len = (size_t)(a_end - actual);
        size_t e_len = (size_t)(e_end - expected);
        const char prefix[] = "PUSHS float@";
        size_t p = sizeof(prefix) - 1;
        if (a_len >= p && e_len >= p &&
            strncmp(actual, prefix, p) == 0 &&
            strncmp(expected, prefix, p) == 0) {
            char *ae = NULL, *ee = NULL;
            errno = 0;
            double av = strtod(actual + p, &ae);
            double ev = strtod(expected + p, &ee);
            if (ae != a_end || ee != e_end || av != ev) return false;
        } else if (a_len != e_len || strncmp(actual, expected, a_len) != 0) {
            return false;
        }
        actual = a_end + 1;
        expected = e_end + 1;
    }
    return *actual == '\0' && *expected == '\0';
}

typedef enum { EMIT_EXPRESSION, EMIT_STATEMENT, EMIT_PROGRAM } EmitMode;

static void expect_code(EmitMode mode, AstNode *node, const char *expected) {
    FILE *file = tmpfile();
    CHECK(file != NULL);
    if (file == NULL) return;
    GeneratorData data = { .out = file, .counter = 0 };
    if (mode == EMIT_EXPRESSION) cg_generate_instructions(&data, node);
    else if (mode == EMIT_STATEMENT) cg_generate_statement(&data, node);
    else cg_generate(node, file);
    CHECK(fflush(file) == 0);
    long length = ftell(file);
    CHECK(length >= 0);
    if (length < 0) { fclose(file); return; }
    rewind(file);
    char *actual = malloc((size_t)length + 1);
    CHECK(actual != NULL);
    if (actual == NULL) { fclose(file); return; }
    size_t bytes = fread(actual, 1, (size_t)length, file);
    actual[bytes] = '\0';
    CHECK(bytes == (size_t)length);
    bool ok = matching_output(actual, expected);
    if (!ok) fprintf(stderr, "\nExpected:\n%s\nActual:\n%s\n", expected, actual);
    CHECK(ok);
    free(actual);
    fclose(file);
}

static void test_is_print(void) {
    AstNode n = {0}; n.kind = NODE_CALL;
    n.as.call.name = "print"; CHECK(cg_is_print(&n));
    n.as.call.name = "println"; CHECK(!cg_is_print(&n));
    n.as.call.name = NULL;
    AstNode callee = var("print", TYPE_FUNC);
    n.as.call.callee = &callee; CHECK(cg_is_print(&n));
    callee.as.var.name = "other"; CHECK(!cg_is_print(&n));
    CHECK(!cg_is_print(NULL));
}

static void test_literals(void) {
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

static void test_strings(void) {
    AstNode s = string_lit("Hello world");
    expect_code(EMIT_EXPRESSION, &s, "PUSHS string@Hello\\032world\n");
    s.as.s = "A\nB#C\\D";
    expect_code(EMIT_EXPRESSION, &s, "PUSHS string@A\\010B\\035C\\092D\n");
    s.as.s = "";
    expect_code(EMIT_EXPRESSION, &s, "PUSHS string@\n");
}

static void test_variables(void) {
    // Test AST includes the symbol data normally attached by semantic analysis.
    SymData x_symbol = {0};
    x_symbol.type = type_basic(TYPE_INT);

    AstNode value = int_lit(10);
    AstNode def = {0}; def.kind = NODE_VAR_DEF;
    def.as.var_def.name = "x";
    def.as.var_def.init = &value;
    def.as.var_def.sym = &x_symbol;
    expect_code(EMIT_STATEMENT, &def,
        "DEFVAR LF@$cg_x\nPUSHS int@10\nPOPS LF@$cg_x\n");

    AstNode x = var("x", TYPE_INT);
    x.as.var.sym = &x_symbol;
    expect_code(EMIT_EXPRESSION, &x, "PUSHS LF@$cg_x\n");

    AstNode replacement = int_lit(25);
    AstNode assign = {0}; assign.kind = NODE_ASSIGN;
    assign.as.assign.name = "x";
    assign.as.assign.value = &replacement;
    assign.as.assign.sym = &x_symbol;
    expect_code(EMIT_STATEMENT, &assign,
        "PUSHS int@25\nPOPS LF@$cg_x\n");

    AstNode *statements[] = { &def, &assign };
    AstNode block = {0}; block.kind = NODE_BLOCK;
    block.as.block.items = statements; block.as.block.count = 2;
    expect_code(EMIT_STATEMENT, &block,
        "DEFVAR LF@$cg_x\nPUSHS int@10\nPOPS LF@$cg_x\n"
        "PUSHS int@25\nPOPS LF@$cg_x\n");
}

static void test_variable_int_to_double(void) {
    // The variable's declared type controls conversion, not the initializer type.
    SymData d_symbol = {0};
    d_symbol.type = type_basic(TYPE_DOUBLE);

    AstNode initial = int_lit(7);
    AstNode def = {0}; def.kind = NODE_VAR_DEF;
    def.as.var_def.name = "d";
    def.as.var_def.init = &initial;
    def.as.var_def.sym = &d_symbol;
    expect_code(EMIT_STATEMENT, &def,
        "DEFVAR LF@$cg_d\nPUSHS int@7\nINT2FLOATS\nPOPS LF@$cg_d\n");

    AstNode replacement = int_lit(3);
    AstNode assign = {0}; assign.kind = NODE_ASSIGN;
    assign.as.assign.name = "d";
    assign.as.assign.value = &replacement;
    assign.as.assign.sym = &d_symbol;
    expect_code(EMIT_STATEMENT, &assign,
        "PUSHS int@3\nINT2FLOATS\nPOPS LF@$cg_d\n");
}

static void test_print(void) {
    AstNode *args[1];
    AstNode value = int_lit(42);
    AstNode call = print_call(&value, args);
    expect_code(EMIT_STATEMENT, &call,
        "PUSHS int@42\nPOPS GF@$cg_print\nWRITE GF@$cg_print\n");
    AstNode text = string_lit("Hello"); args[0] = &text;
    expect_code(EMIT_STATEMENT, &call,
        "PUSHS string@Hello\nPOPS GF@$cg_print\nWRITE GF@$cg_print\n");
    AstNode unit = unit_lit(); args[0] = &unit;
    expect_code(EMIT_STATEMENT, &call,
        "PUSHS nil@nil\nPOPS GF@$cg_discard\nWRITE string@()\n");
    AstNode unit_var = var("u", TYPE_UNIT); args[0] = &unit_var;
    expect_code(EMIT_STATEMENT, &call,
        "PUSHS LF@$cg_u\nPOPS GF@$cg_discard\nWRITE string@()\n");
}

static void test_numeric_binary(void) {
    AstNode a = int_lit(10), b = int_lit(3);
    const struct { TokenType op; const char *instruction; } cases[] = {
        {TOKEN_PLUS, "ADDS"}, {TOKEN_MINUS, "SUBS"},
        {TOKEN_MUL, "MULS"}, {TOKEN_DIV, "IDIVS"},
        {TOKEN_LESS_THAN, "LTS"}, {TOKEN_GREATER_THAN, "GTS"},
        {TOKEN_EQUAL, "EQS"}
    };
    char expected[256];
    for (size_t i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i) {
        AstNode n = binop(cases[i].op, &a, &b,
            i >= 4 ? TYPE_BOOL : TYPE_INT);
        snprintf(expected, sizeof(expected),
            "PUSHS int@10\nPUSHS int@3\n%s\n", cases[i].instruction);
        expect_code(EMIT_EXPRESSION, &n, expected);
    }
    const struct { TokenType op; const char *instr; } negated[] = {
        {TOKEN_LESS_OR_EQUAL, "GTS"},
        {TOKEN_GREATER_OR_EQUAL, "LTS"},
        {TOKEN_NOT_EQUAL, "EQS"}
    };
    for (size_t i = 0; i < sizeof(negated)/sizeof(negated[0]); ++i) {
        AstNode n = binop(negated[i].op, &a, &b, TYPE_BOOL);
        snprintf(expected, sizeof(expected),
            "PUSHS int@10\nPUSHS int@3\n%s\nNOTS\n", negated[i].instr);
        expect_code(EMIT_EXPRESSION, &n, expected);
    }
}

static void test_double_and_conversion(void) {
    AstNode d = double_lit(2.5), i = int_lit(10);
    AstNode n = binop(TOKEN_PLUS, &i, &d, TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS int@10\nINT2FLOATS\nPUSHS float@0x1.4p+1\nADDS\n");
    n = binop(TOKEN_PLUS, &d, &i, TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS float@0x1.4p+1\nPUSHS int@10\nINT2FLOATS\nADDS\n");
    AstNode d2 = double_lit(2.0);
    n = binop(TOKEN_DIV, &d, &d2, TYPE_DOUBLE);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS float@0x1.4p+1\nPUSHS float@0x1p+1\nDIVS\n");
}

static void test_string_binary(void) {
    AstNode a = string_lit("abc"), b = string_lit("xyz");
    AstNode n = binop(TOKEN_PLUS, &a, &b, TYPE_STRING);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS string@abc\nPUSHS string@xyz\n"
        "POPS LF@$cg_s_r\nPOPS LF@$cg_s_l\n"
        "CONCAT LF@$cg_s_l LF@$cg_s_l LF@$cg_s_r\nPUSHS LF@$cg_s_l\n");
    n = binop(TOKEN_LESS_THAN, &a, &b, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS string@abc\nPUSHS string@xyz\nLTS\n");
    n = binop(TOKEN_NOT_EQUAL, &a, &b, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS string@abc\nPUSHS string@xyz\nEQS\nNOTS\n");
}

static void test_bool_unit_binary(void) {
    AstNode t = bool_lit(true), f = bool_lit(false);
    AstNode n = binop(TOKEN_EQUAL, &t, &f, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS bool@true\nPUSHS bool@false\nEQS\n");
    AstNode a = unit_lit(), b = unit_lit();
    n = binop(TOKEN_NOT_EQUAL, &a, &b, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS nil@nil\nPUSHS nil@nil\nEQS\nNOTS\n");
}

static void test_short_circuit(void) {
    AstNode f = bool_lit(false), t = bool_lit(true);
    AstNode n = binop(TOKEN_AND, &f, &t, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS bool@false\nPUSHS bool@true\n"
        "JUMPIFNEQS $cg_short_0\n"
        "PUSHS bool@true\nJUMP $cg_end_0\n"
        "LABEL $cg_short_0\nPUSHS bool@false\nLABEL $cg_end_0\n");
    n = binop(TOKEN_OR, &f, &t, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS bool@false\nPUSHS bool@true\n"
        "JUMPIFEQS $cg_short_0\n"
        "PUSHS bool@true\nJUMP $cg_end_0\n"
        "LABEL $cg_short_0\nPUSHS bool@true\nLABEL $cg_end_0\n");
    /* A nested boolean operator must use a different label number. */
    AstNode inner = binop(TOKEN_OR, &f, &t, TYPE_BOOL);
    AstNode outer = binop(TOKEN_AND, &inner, &t, TYPE_BOOL);
    expect_code(EMIT_EXPRESSION, &outer,
        "PUSHS bool@false\nPUSHS bool@true\n"
        "JUMPIFEQS $cg_short_1\n"
        "PUSHS bool@true\nJUMP $cg_end_1\n"
        "LABEL $cg_short_1\nPUSHS bool@true\nLABEL $cg_end_1\n"
        "PUSHS bool@true\nJUMPIFNEQS $cg_short_0\n"
        "PUSHS bool@true\nJUMP $cg_end_0\n"
        "LABEL $cg_short_0\nPUSHS bool@false\nLABEL $cg_end_0\n");
}

static void test_nested_arithmetic(void) {
    AstNode a = int_lit(10), b = int_lit(5), c = int_lit(2);
    AstNode sum = binop(TOKEN_PLUS, &a, &b, TYPE_INT);
    AstNode product = binop(TOKEN_MUL, &sum, &c, TYPE_INT);
    expect_code(EMIT_EXPRESSION, &product,
        "PUSHS int@10\nPUSHS int@5\nADDS\nPUSHS int@2\nMULS\n");
}

static void test_whole_program(void) {
    AstNode hello = string_lit("Hello");
    AstNode *args[1];
    AstNode print = print_call(&hello, args);
    AstNode *statements[] = { &print };
    AstNode block = {0}; block.kind = NODE_BLOCK;
    block.as.block.items = statements; block.as.block.count = 1;
    AstNode function = {0}; function.kind = NODE_FUNC_DEF;
    function.as.func.name = "run"; function.as.func.is_main = true;
    function.as.func.ret_type = type_basic(TYPE_UNIT);
    function.as.func.ret_explicit = true;
    function.as.func.body = &block;
    AstNode *functions[] = { &function };
    AstNode program = {0}; program.kind = NODE_PROGRAM;
    program.as.program.items = functions; program.as.program.count = 1;
    expect_code(EMIT_PROGRAM, &program,
        ".IFJcode26\n"
        "DEFVAR GF@$cg_print\n"
        "DEFVAR GF@$cg_discard\n"
        "JUMP $cg_main\n"
        "LABEL $run\nPUSHFRAME\n"
        "DEFVAR LF@$cg_s_l\nDEFVAR LF@$cg_s_r\n"
        "PUSHS string@Hello\nPOPS GF@$cg_print\nWRITE GF@$cg_print\n"
        "PUSHS nil@nil\n"
        "POPFRAME\nRETURN\n"
        "LABEL $cg_main\nCREATEFRAME\nCALL $run\nEXIT int@0\n");
}

static void test_unary(void) {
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
        "PUSHS float@0x0p+0\n"
        "PUSHS float@0x1.4p+1\n"
        "SUBS\n");

    // Unary plus - integer
    n = unop(TOKEN_PLUS, &a, TYPE_INT);

    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS int@5\n");

    // Unary plus - double
    n = unop(TOKEN_PLUS, &d, TYPE_DOUBLE);

    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS float@0x1.4p+1\n");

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
    AstNode x = var("x", TYPE_INT);
    n = unop(TOKEN_MINUS, &x, TYPE_INT);

    expect_code(EMIT_EXPRESSION, &n,
        "PUSHS int@0\n"
        "PUSHS LF@$cg_x\n"
        "SUBS\n");
}

static void test_if(void) {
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
        "JUMPIFNEQS $cg_else_0\n"
        "PUSHS int@10\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_end_if_0\n"
        "LABEL $cg_else_0\n"
        "PUSHS int@20\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "LABEL $cg_end_if_0\n");

    // IF false with ELSE
    condition.as.b = false;

    expect_code(EMIT_STATEMENT, &n,
        "PUSHS bool@false\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_else_0\n"
        "PUSHS int@10\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_end_if_0\n"
        "LABEL $cg_else_0\n"
        "PUSHS int@20\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "LABEL $cg_end_if_0\n");

    // IF without ELSE
    condition.as.b = true;
    n.as.if_stmt.else_b = NULL;

    expect_code(EMIT_STATEMENT, &n,
        "PUSHS bool@true\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_else_0\n"
        "PUSHS int@10\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_end_if_0\n"
        "LABEL $cg_else_0\n"
        "LABEL $cg_end_if_0\n");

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
        "JUMPIFNEQS $cg_else_0\n"
        "PUSHS int@10\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_end_if_0\n"
        "LABEL $cg_else_0\n"
        "LABEL $cg_end_if_0\n");

    // Nested IF: unique labels
    AstNode inner_cond = bool_lit(false);
    AstNode inner = if_stmt(&inner_cond, &then_call, NULL);

    AstNode outer_cond = bool_lit(true);
    AstNode outer = if_stmt(&outer_cond, &inner, NULL);

    expect_code(EMIT_STATEMENT, &outer,
        "PUSHS bool@true\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_else_0\n"
        "PUSHS bool@false\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_else_1\n"
        "PUSHS int@10\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_end_if_1\n"
        "LABEL $cg_else_1\n"
        "LABEL $cg_end_if_1\n"
        "JUMP $cg_end_if_0\n"
        "LABEL $cg_else_0\n"
        "LABEL $cg_end_if_0\n");
}

static void test_while(void) {
    // WHILE true
    AstNode condition = bool_lit(true);
    AstNode value = int_lit(42);

    AstNode *args[1];
    AstNode body = print_call(&value, args);
    AstNode n = while_stmt(&condition, &body);

    expect_code(EMIT_STATEMENT, &n,
        "LABEL $cg_while_0\n"
        "PUSHS bool@true\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_end_while_0\n"
        "PUSHS int@42\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_while_0\n"
        "LABEL $cg_end_while_0\n");

    // WHILE false
    condition.as.b = false;

    expect_code(EMIT_STATEMENT, &n,
        "LABEL $cg_while_0\n"
        "PUSHS bool@false\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_end_while_0\n"
        "PUSHS int@42\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_while_0\n"
        "LABEL $cg_end_while_0\n");

    // WHILE x < 10
    AstNode x = var("x", TYPE_INT);
    AstNode limit = int_lit(10);
    AstNode comparison = binop(TOKEN_LESS_THAN, &x, &limit, TYPE_BOOL);

    n.as.while_stmt.cond = &comparison;

    expect_code(EMIT_STATEMENT, &n,
        "LABEL $cg_while_0\n"
        "PUSHS LF@$cg_x\n"
        "PUSHS int@10\n"
        "LTS\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_end_while_0\n"
        "PUSHS int@42\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_while_0\n"
        "LABEL $cg_end_while_0\n");

    // Nested WHILE loops
    AstNode inner_cond = bool_lit(false);
    AstNode inner = while_stmt(&inner_cond, &body);

    AstNode outer_cond = bool_lit(true);
    AstNode outer = while_stmt(&outer_cond, &inner);

    expect_code(EMIT_STATEMENT, &outer,
        "LABEL $cg_while_0\n"
        "PUSHS bool@true\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_end_while_0\n"
        "LABEL $cg_while_1\n"
        "PUSHS bool@false\n"
        "PUSHS bool@true\n"
        "JUMPIFNEQS $cg_end_while_1\n"
        "PUSHS int@42\n"
        "POPS GF@$cg_print\n"
        "WRITE GF@$cg_print\n"
        "JUMP $cg_while_1\n"
        "LABEL $cg_end_while_1\n"
        "JUMP $cg_while_0\n"
        "LABEL $cg_end_while_0\n");
}

int main(void) {
    test_is_print();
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
    return TEST_RESULT();
}
