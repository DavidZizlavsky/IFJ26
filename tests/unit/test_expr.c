/**
 * Project: IFJ26
 *
 * @file test_expr.c
 * @author Daniel Forman
 * @brief Unit tests for bottom-up precedence expression parser (expr.c).
 *
 * AI: Gemini
 */

#include "ast.h"
#include "expr.h"
#include "parser.h"
#include "scanner.h"
#include "test.h"
#include "types.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *make_expr_stream(const char *src)
{
    FILE *f = tmpfile();
    CHECK(f != NULL);
    if (f == NULL)
    {
        return NULL;
    }
    fputs(src, f);
    rewind(f);
    return f;
}

static AstNode *parse_expr_src(const char *src)
{
    FILE *orig_stdin = stdin;
    FILE *stream = make_expr_stream(src);
    CHECK(stream != NULL);
    if (stream == NULL)
    {
        return NULL;
    }

    stdin = stream;
    scanner_init(stream);
    AstNode *node = parse_expr();
    scanner_free();

    stdin = orig_stdin;
    fclose(stream);
    return node;
}

static AstNode *parse_expr_from_first(const char *src)
{
    FILE *orig_stdin = stdin;
    FILE *stream = make_expr_stream(src);
    CHECK(stream != NULL);
    if (stream == NULL)
    {
        return NULL;
    }

    stdin = stream;
    scanner_init(stream);
    Token first = scanner_next();
    AstNode *node = parse_expr_from(first);
    scanner_free();

    stdin = orig_stdin;
    fclose(stream);
    return node;
}

static void test_literals_and_vars(void)
{
    AstNode *n_int = parse_expr_src("123\n");
    CHECK(n_int != NULL);
    if (n_int != NULL)
    {
        CHECK(n_int->kind == NODE_INT_LIT);
        CHECK(n_int->as.i == 123);
        ast_free(n_int);
    }

    AstNode *n_dbl = parse_expr_src("3.5\n");
    CHECK(n_dbl != NULL);
    if (n_dbl != NULL)
    {
        CHECK(n_dbl->kind == NODE_DOUBLE_LIT);
        CHECK(n_dbl->as.d > 3.49 && n_dbl->as.d < 3.51);
        ast_free(n_dbl);
    }

    AstNode *n_str = parse_expr_src("\"hello\"\n");
    CHECK(n_str != NULL);
    if (n_str != NULL)
    {
        CHECK(n_str->kind == NODE_STRING_LIT);
        CHECK(strcmp(n_str->as.s, "hello") == 0);
        ast_free(n_str);
    }

    AstNode *n_true = parse_expr_src("true\n");
    CHECK(n_true != NULL);
    if (n_true != NULL)
    {
        CHECK(n_true->kind == NODE_BOOL_LIT);
        CHECK(n_true->as.b == true);
        ast_free(n_true);
    }

    AstNode *n_false = parse_expr_src("false\n");
    CHECK(n_false != NULL);
    if (n_false != NULL)
    {
        CHECK(n_false->kind == NODE_BOOL_LIT);
        CHECK(n_false->as.b == false);
        ast_free(n_false);
    }

    AstNode *n_unit = parse_expr_src("()\n");
    CHECK(n_unit != NULL);
    if (n_unit != NULL)
    {
        CHECK(n_unit->kind == NODE_UNIT_LIT);
        ast_free(n_unit);
    }

    AstNode *n_var = parse_expr_src("count\n");
    CHECK(n_var != NULL);
    if (n_var != NULL)
    {
        CHECK(n_var->kind == NODE_VAR);
        CHECK(strcmp(n_var->as.var.name, "count") == 0);
        ast_free(n_var);
    }
}

static void test_arithmetic_precedence_and_associativity(void)
{
    /* 1 + 2 * 3 => 1 + (2 * 3) */
    AstNode *p1 = parse_expr_src("1 + 2 * 3\n");
    CHECK(p1 != NULL);
    if (p1 != NULL)
    {
        CHECK(p1->kind == NODE_BINOP);
        CHECK(p1->as.binop.op == TOKEN_PLUS);
        CHECK(p1->as.binop.left->kind == NODE_INT_LIT);
        CHECK(p1->as.binop.left->as.i == 1);

        AstNode *rhs = p1->as.binop.right;
        CHECK(rhs != NULL);
        CHECK(rhs->kind == NODE_BINOP);
        CHECK(rhs->as.binop.op == TOKEN_MUL);
        CHECK(rhs->as.binop.left->as.i == 2);
        CHECK(rhs->as.binop.right->as.i == 3);
        ast_free(p1);
    }

    /* 20 / 4 / 2 => (20 / 4) / 2 (left-associative) */
    AstNode *p2 = parse_expr_src("20 / 4 / 2\n");
    CHECK(p2 != NULL);
    if (p2 != NULL)
    {
        CHECK(p2->kind == NODE_BINOP);
        CHECK(p2->as.binop.op == TOKEN_DIV);
        CHECK(p2->as.binop.left->kind == NODE_BINOP);
        CHECK(p2->as.binop.left->as.binop.op == TOKEN_DIV);
        CHECK(p2->as.binop.left->as.binop.left->as.i == 20);
        CHECK(p2->as.binop.left->as.binop.right->as.i == 4);
        CHECK(p2->as.binop.right->as.i == 2);
        ast_free(p2);
    }

    /* 10 - 3 + 2 => (10 - 3) + 2 */
    AstNode *p3 = parse_expr_src("10 - 3 + 2\n");
    CHECK(p3 != NULL);
    if (p3 != NULL)
    {
        CHECK(p3->kind == NODE_BINOP);
        CHECK(p3->as.binop.op == TOKEN_PLUS);
        CHECK(p3->as.binop.left->kind == NODE_BINOP);
        CHECK(p3->as.binop.left->as.binop.op == TOKEN_MINUS);
        CHECK(p3->as.binop.right->as.i == 2);
        ast_free(p3);
    }

    /* (1 + 2) * (3 + 4) */
    AstNode *p4 = parse_expr_src("(1 + 2) * (3 + 4)\n");
    CHECK(p4 != NULL);
    if (p4 != NULL)
    {
        CHECK(p4->kind == NODE_BINOP);
        CHECK(p4->as.binop.op == TOKEN_MUL);
        CHECK(p4->as.binop.left->kind == NODE_BINOP);
        CHECK(p4->as.binop.left->as.binop.op == TOKEN_PLUS);
        CHECK(p4->as.binop.right->kind == NODE_BINOP);
        CHECK(p4->as.binop.right->as.binop.op == TOKEN_PLUS);
        ast_free(p4);
    }
}

static void test_unary_and_logical_precedence(void)
{
    /* -a * b => (-a) * b */
    AstNode *u1 = parse_expr_src("-a * b\n");
    CHECK(u1 != NULL);
    if (u1 != NULL)
    {
        CHECK(u1->kind == NODE_BINOP);
        CHECK(u1->as.binop.op == TOKEN_MUL);
        CHECK(u1->as.binop.left->kind == NODE_UNOP);
        CHECK(u1->as.binop.left->as.unop.op == TOKEN_MINUS);
        CHECK(strcmp(u1->as.binop.left->as.unop.operand->as.var.name, "a") == 0);
        CHECK(strcmp(u1->as.binop.right->as.var.name, "b") == 0);
        ast_free(u1);
    }

    /* x - -5 => x - (-5) (binary minus followed by unary minus) */
    AstNode *u2 = parse_expr_src("x - -5\n");
    CHECK(u2 != NULL);
    if (u2 != NULL)
    {
        CHECK(u2->kind == NODE_BINOP);
        CHECK(u2->as.binop.op == TOKEN_MINUS);
        CHECK(strcmp(u2->as.binop.left->as.var.name, "x") == 0);
        CHECK(u2->as.binop.right->kind == NODE_UNOP);
        CHECK(u2->as.binop.right->as.unop.op == TOKEN_MINUS);
        CHECK(u2->as.binop.right->as.unop.operand->as.i == 5);
        ast_free(u2);
    }

    /* !flag && other || done => ((!flag && other) || done) */
    AstNode *u3 = parse_expr_src("!flag && other || done\n");
    CHECK(u3 != NULL);
    if (u3 != NULL)
    {
        CHECK(u3->kind == NODE_BINOP);
        CHECK(u3->as.binop.op == TOKEN_OR);
        AstNode *and_node = u3->as.binop.left;
        CHECK(and_node != NULL);
        CHECK(and_node->kind == NODE_BINOP);
        CHECK(and_node->as.binop.op == TOKEN_AND);
        CHECK(and_node->as.binop.left->kind == NODE_UNOP);
        CHECK(and_node->as.binop.left->as.unop.op == TOKEN_NOT);
        ast_free(u3);
    }
}

static void test_relational_and_equality(void)
{
    /* a + b < c * d == ok */
    AstNode *r1 = parse_expr_src("a + b < c * d == ok\n");
    CHECK(r1 != NULL);
    if (r1 != NULL)
    {
        CHECK(r1->kind == NODE_BINOP);
        CHECK(r1->as.binop.op == TOKEN_EQUAL);
        CHECK(r1->as.binop.left->kind == NODE_BINOP);
        CHECK(r1->as.binop.left->as.binop.op == TOKEN_LESS_THAN);
        CHECK(r1->as.binop.left->as.binop.left->as.binop.op == TOKEN_PLUS);
        CHECK(r1->as.binop.left->as.binop.right->as.binop.op == TOKEN_MUL);
        CHECK(strcmp(r1->as.binop.right->as.var.name, "ok") == 0);
        ast_free(r1);
    }

    AstNode *r2 = parse_expr_src("x >= 0 && y != 1\n");
    CHECK(r2 != NULL);
    if (r2 != NULL)
    {
        CHECK(r2->kind == NODE_BINOP);
        CHECK(r2->as.binop.op == TOKEN_AND);
        CHECK(r2->as.binop.left->as.binop.op == TOKEN_GREATER_OR_EQUAL);
        CHECK(r2->as.binop.right->as.binop.op == TOKEN_NOT_EQUAL);
        ast_free(r2);
    }
}

static void test_calls_and_postfix_chains(void)
{
    /* foo() + bar(1, 2 + 3) */
    AstNode *c1 = parse_expr_src("foo() + bar(1, 2 + 3)\n");
    CHECK(c1 != NULL);
    if (c1 != NULL)
    {
        CHECK(c1->kind == NODE_BINOP);
        CHECK(c1->as.binop.op == TOKEN_PLUS);

        AstNode *lhs = c1->as.binop.left;
        CHECK(lhs->kind == NODE_CALL);
        CHECK(lhs->as.call.args.count == 0);

        AstNode *rhs = c1->as.binop.right;
        CHECK(rhs->kind == NODE_CALL);
        CHECK(rhs->as.call.args.count == 2);
        CHECK(rhs->as.call.args.items[0]->kind == NODE_INT_LIT);
        CHECK(rhs->as.call.args.items[1]->kind == NODE_BINOP);
        ast_free(c1);
    }

    /* Chained member / call: text.length.toString */
    AstNode *c2 = parse_expr_src("text.length.toString\n");
    CHECK(c2 != NULL);
    if (c2 != NULL)
    {
        CHECK(c2->kind == NODE_MEMBER);
        CHECK(strcmp(c2->as.member.member_name, "toString") == 0);
        CHECK(c2->as.member.is_call == false);

        AstNode *inner = c2->as.member.target;
        CHECK(inner != NULL);
        CHECK(inner->kind == NODE_MEMBER);
        CHECK(strcmp(inner->as.member.member_name, "length") == 0);
        CHECK(inner->as.member.target->kind == NODE_VAR);
        ast_free(c2);
    }

    /* Member call: obj.compute(10) */
    AstNode *c3 = parse_expr_src("obj.compute(10)\n");
    CHECK(c3 != NULL);
    if (c3 != NULL)
    {
        CHECK(c3->kind == NODE_MEMBER);
        CHECK(strcmp(c3->as.member.member_name, "compute") == 0);
        CHECK(c3->as.member.is_call == true);
        CHECK(c3->as.member.args.count == 1);
        ast_free(c3);
    }
}

static void test_lambdas_in_expressions(void)
{
    /* (n : Int) => n + 3 */
    AstNode *l1 = parse_expr_src("(n : Int) => n + 3\n");
    CHECK(l1 != NULL);
    if (l1 != NULL)
    {
        CHECK(l1->kind == NODE_LAMBDA);
        CHECK(l1->as.lambda.params.count == 1);
        CHECK(strcmp(l1->as.lambda.params.items[0]->as.param.name, "n") == 0);
        CHECK(l1->as.lambda.params.items[0]->as.param.type->kind == TYPE_INT);
        CHECK(l1->as.lambda.body != NULL);
        CHECK(l1->as.lambda.body->kind == NODE_BINOP);
        ast_free(l1);
    }

    /* (a : Int, b : Int) => a * b */
    AstNode *l2 = parse_expr_src("(a : Int, b : Int) => a * b\n");
    CHECK(l2 != NULL);
    if (l2 != NULL)
    {
        CHECK(l2->kind == NODE_LAMBDA);
        CHECK(l2->as.lambda.params.count == 2);
        CHECK(strcmp(l2->as.lambda.params.items[0]->as.param.name, "a") == 0);
        CHECK(strcmp(l2->as.lambda.params.items[1]->as.param.name, "b") == 0);
        ast_free(l2);
    }

    /* () => 42 */
    AstNode *l3 = parse_expr_src("() => 42\n");
    CHECK(l3 != NULL);
    if (l3 != NULL)
    {
        CHECK(l3->kind == NODE_LAMBDA);
        CHECK(l3->as.lambda.params.count == 0);
        CHECK(l3->as.lambda.body != NULL);
        CHECK(l3->as.lambda.body->kind == NODE_INT_LIT);
        CHECK(l3->as.lambda.body->as.i == 42);
        ast_free(l3);
    }
}

static void test_parse_expr_from_entry(void)
{
    AstNode *n = parse_expr_from_first("42 + 8\n");
    CHECK(n != NULL);
    if (n != NULL)
    {
        CHECK(n->kind == NODE_BINOP);
        CHECK(n->as.binop.op == TOKEN_PLUS);
        CHECK(n->as.binop.left->kind == NODE_INT_LIT);
        CHECK(n->as.binop.left->as.i == 42);
        CHECK(n->as.binop.right->kind == NODE_INT_LIT);
        CHECK(n->as.binop.right->as.i == 8);
        ast_free(n);
    }
}

int main(void)
{
    test_literals_and_vars();
    test_arithmetic_precedence_and_associativity();
    test_unary_and_logical_precedence();
    test_relational_and_equality();
    test_calls_and_postfix_chains();
    test_lambdas_in_expressions();
    test_parse_expr_from_entry();
    return TEST_RESULT();
}