/**
 * Project: IFJ26
 *
 * @file test_parser.c
 * @author Daniel Forman
 * @brief Unit tests for top-down recursive descent parser (parser.c).
 *
 * AI: Gemini
 */

#include "ast.h"
#include "parser.h"
#include "scanner.h"
#include "test.h"
#include "types.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *make_source_stream(const char *src)
{
    FILE *f = tmpfile();
    CHECK(f != NULL);
    if (f == NULL)
    {
        return NULL;
    }
    if (strncmp(src, "import ", 7) != 0)
    {
        fputs("import ifj26.*\n", f);
    }
    fputs(src, f);
    rewind(f);
    return f;
}

static AstNode *parse_src(const char *src)
{
    FILE *orig_stdin = stdin;
    FILE *stream = make_source_stream(src);
    CHECK(stream != NULL);
    if (stream == NULL)
    {
        return NULL;
    }

    stdin = stream;
    scanner_init(stream);
    AstNode *root = parse_program();
    scanner_free();

    stdin = orig_stdin;
    fclose(stream);
    return root;
}

static void test_empty_and_eol_only(void)
{
    AstNode *p1 = parse_src("");
    CHECK(p1 != NULL);
    if (p1 != NULL)
    {
        CHECK(p1->kind == NODE_PROGRAM);
        CHECK(p1->as.program.count == 0);
        ast_free(p1);
    }

    AstNode *p2 = parse_src("\n\n   \n\n");
    CHECK(p2 != NULL);
    if (p2 != NULL)
    {
        CHECK(p2->kind == NODE_PROGRAM);
        CHECK(p2->as.program.count == 0);
        ast_free(p2);
    }
    types_free_all();
}

static void test_imports_before_functions(void)
{
    const char *src = "import ifj26.*\n"
                      "\n"
                      "def noop() : Unit =\n"
                      "    return\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }
    CHECK(prog->kind == NODE_PROGRAM);
    CHECK(prog->as.program.count == 1);
    CHECK(prog->as.program.items[0]->kind == NODE_FUNC_DEF);
    CHECK(strcmp(prog->as.program.items[0]->as.func.name, "noop") == 0);
    ast_free(prog);
    types_free_all();
}

static void test_main_and_multiple_functions(void)
{
    const char *src = "def helper(a : Int, b : Double) : Double =\n"
                      "    return a + b\n"
                      "\n"
                      "@main\n"
                      "def main() : Int =\n"
                      "    val x = helper(2, 3.5)\n"
                      "    return 0\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }
    CHECK(prog->as.program.count == 2);

    AstNode *f0 = prog->as.program.items[0];
    CHECK(f0->kind == NODE_FUNC_DEF);
    CHECK(f0->as.func.is_main == false);
    CHECK(strcmp(f0->as.func.name, "helper") == 0);
    CHECK(f0->as.func.params.count == 2);
    CHECK(f0->as.func.ret_explicit == true);
    CHECK(f0->as.func.ret_type != NULL);
    CHECK(f0->as.func.ret_type->kind == TYPE_DOUBLE);

    AstNode *p0 = f0->as.func.params.items[0];
    AstNode *p1 = f0->as.func.params.items[1];
    CHECK(p0->kind == NODE_PARAM);
    CHECK(strcmp(p0->as.param.name, "a") == 0);
    CHECK(p0->as.param.type->kind == TYPE_INT);
    CHECK(p1->kind == NODE_PARAM);
    CHECK(strcmp(p1->as.param.name, "b") == 0);
    CHECK(p1->as.param.type->kind == TYPE_DOUBLE);

    AstNode *f1 = prog->as.program.items[1];
    CHECK(f1->kind == NODE_FUNC_DEF);
    CHECK(f1->as.func.is_main == true);
    CHECK(strcmp(f1->as.func.name, "main") == 0);
    CHECK(f1->as.func.params.count == 0);
    CHECK(f1->as.func.ret_type->kind == TYPE_INT);

    ast_free(prog);
    types_free_all();
}

static void test_implicit_return_and_inline_stmt(void)
{
    const char *src = "def inc(x : Int) = x + 1\n"
                      "def flag() : Boolean = true\n"
                      "def label() : String = \"ok\"\n"
                      "def nothing() : Unit = ()\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }
    CHECK(prog->as.program.count == 4);

    AstNode *inc_fn = prog->as.program.items[0];
    CHECK(inc_fn->as.func.ret_explicit == false);
    CHECK(inc_fn->as.func.ret_type == NULL);
    CHECK(inc_fn->as.func.body != NULL);
    CHECK(inc_fn->as.func.body->kind == NODE_BINOP);

    AstNode *flag_fn = prog->as.program.items[1];
    CHECK(flag_fn->as.func.ret_explicit == true);
    CHECK(flag_fn->as.func.ret_type->kind == TYPE_BOOL);

    AstNode *label_fn = prog->as.program.items[2];
    CHECK(label_fn->as.func.ret_type->kind == TYPE_STRING);

    AstNode *nothing_fn = prog->as.program.items[3];
    CHECK(nothing_fn->as.func.ret_type->kind == TYPE_UNIT);

    ast_free(prog);
    types_free_all();
}

static void test_function_types_in_signatures(void)
{
    const char *src = "def unary_fn(cb : Int => Int) : Int => Int = cb\n"
                      "def multi_fn(op : (Int, String) => Boolean) : (Double) => Unit =\n"
                      "    return ()\n"
                      "def zero_fn(thunk : () => Int) : Int = thunk()\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }
    CHECK(prog->as.program.count == 3);

    AstNode *u_fn = prog->as.program.items[0];
    Type *cb_type = u_fn->as.func.params.items[0]->as.param.type;
    CHECK(cb_type != NULL);
    CHECK(cb_type->kind == TYPE_FUNC);
    CHECK(cb_type->param_count == 1);
    CHECK(cb_type->params[0]->kind == TYPE_INT);
    CHECK(cb_type->ret != NULL);
    CHECK(cb_type->ret->kind == TYPE_INT);

    Type *ret_fn_type = u_fn->as.func.ret_type;
    CHECK(ret_fn_type != NULL);
    CHECK(ret_fn_type->kind == TYPE_FUNC);
    CHECK(ret_fn_type->param_count == 1);
    CHECK(ret_fn_type->params[0]->kind == TYPE_INT);

    AstNode *m_fn = prog->as.program.items[1];
    Type *op_type = m_fn->as.func.params.items[0]->as.param.type;
    CHECK(op_type->kind == TYPE_FUNC);
    CHECK(op_type->param_count == 2);
    CHECK(op_type->params[0]->kind == TYPE_INT);
    CHECK(op_type->params[1]->kind == TYPE_STRING);
    CHECK(op_type->ret->kind == TYPE_BOOL);

    AstNode *z_fn = prog->as.program.items[2];
    Type *thunk_type = z_fn->as.func.params.items[0]->as.param.type;
    CHECK(thunk_type->kind == TYPE_FUNC);
    CHECK(thunk_type->param_count == 0);
    CHECK(thunk_type->ret->kind == TYPE_INT);

    ast_free(prog);
    types_free_all();
}

static void test_var_val_and_assignments(void)
{
    const char *src = "@main\n"
                      "def main() : Int =\n"
                      "    val c1 : Int = 1\n"
                      "    val c2 = 2\n"
                      "    var v1 : Int = 3\n"
                      "    var v2 = 4\n"
                      "    v1 = c1 + v2\n"
                      "    v2 = v1\n"
                      "    return v2\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }

    AstNode *body = prog->as.program.items[0]->as.func.body;
    CHECK(body->kind == NODE_BLOCK);
    CHECK(body->as.block.count == 7);

    AstNode *s0 = body->as.block.items[0];
    CHECK(s0->kind == NODE_VAR_DEF);
    CHECK(s0->as.var_def.is_var == false);
    CHECK(strcmp(s0->as.var_def.name, "c1") == 0);
    CHECK(s0->as.var_def.declared != NULL);
    CHECK(s0->as.var_def.declared->kind == TYPE_INT);

    AstNode *s1 = body->as.block.items[1];
    CHECK(s1->kind == NODE_VAR_DEF);
    CHECK(s1->as.var_def.is_var == false);
    CHECK(s1->as.var_def.declared == NULL);

    AstNode *s2 = body->as.block.items[2];
    CHECK(s2->kind == NODE_VAR_DEF);
    CHECK(s2->as.var_def.is_var == true);
    CHECK(s2->as.var_def.declared != NULL);
    CHECK(s2->as.var_def.declared->kind == TYPE_INT);

    AstNode *s3 = body->as.block.items[3];
    CHECK(s3->kind == NODE_VAR_DEF);
    CHECK(s3->as.var_def.is_var == true);
    CHECK(s3->as.var_def.declared == NULL);

    AstNode *s4 = body->as.block.items[4];
    CHECK(s4->kind == NODE_ASSIGN);
    CHECK(strcmp(s4->as.assign.name, "v1") == 0);

    AstNode *s6 = body->as.block.items[6];
    CHECK(s6->kind == NODE_RETURN);
    CHECK(s6->as.ret.value != NULL);

    ast_free(prog);
    types_free_all();
}

static void test_if_stmt_and_if_expr_blocks(void)
{
    /* Block inside if-expression followed by another statement (regression for DEDENT end). */
    const char *src = "@main\n"
                      "def abs_demo(x : Int) : Int =\n"
                      "    val abs2 = if x < 0 then\n"
                      "        0 - x\n"
                      "    else\n"
                      "        x\n"
                      "    if abs2 > 10 then\n"
                      "        return 10\n"
                      "    else if abs2 == 0 then\n"
                      "        return 0\n"
                      "    return abs2\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }

    AstNode *body = prog->as.program.items[0]->as.func.body;
    CHECK(body->kind == NODE_BLOCK);
    CHECK(body->as.block.count == 3);

    AstNode *val_abs2 = body->as.block.items[0];
    CHECK(val_abs2->kind == NODE_VAR_DEF);
    AstNode *if_e = val_abs2->as.var_def.init;
    CHECK(if_e != NULL);
    CHECK(if_e->kind == NODE_IF);
    CHECK(if_e->as.if_stmt.is_expr == true);
    CHECK(if_e->as.if_stmt.cond != NULL);
    CHECK(if_e->as.if_stmt.then_b != NULL);
    CHECK(if_e->as.if_stmt.then_b->kind == NODE_BLOCK);
    CHECK(if_e->as.if_stmt.else_b != NULL);
    CHECK(if_e->as.if_stmt.else_b->kind == NODE_BLOCK);

    AstNode *if_s = body->as.block.items[1];
    CHECK(if_s->kind == NODE_IF);
    CHECK(if_s->as.if_stmt.is_expr == false);
    CHECK(if_s->as.if_stmt.then_b->kind == NODE_BLOCK);
    CHECK(if_s->as.if_stmt.else_b != NULL);
    CHECK(if_s->as.if_stmt.else_b->kind == NODE_IF);

    AstNode *ret_s = body->as.block.items[2];
    CHECK(ret_s->kind == NODE_RETURN);

    ast_free(prog);
    types_free_all();
}

static void test_while_loops(void)
{
    const char *src = "@main\n"
                      "def countdown(n : Int) : Unit =\n"
                      "    while n > 0 do\n"
                      "        n = n - 1\n"
                      "    while false do n = 0\n"
                      "    return\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }

    AstNode *body = prog->as.program.items[0]->as.func.body;
    CHECK(body->kind == NODE_BLOCK);
    CHECK(body->as.block.count == 3);

    AstNode *w0 = body->as.block.items[0];
    CHECK(w0->kind == NODE_WHILE);
    CHECK(w0->as.while_stmt.cond != NULL);
    CHECK(w0->as.while_stmt.body != NULL);
    CHECK(w0->as.while_stmt.body->kind == NODE_BLOCK);

    AstNode *w1 = body->as.block.items[1];
    CHECK(w1->kind == NODE_WHILE);
    CHECK(w1->as.while_stmt.body->kind == NODE_ASSIGN);

    AstNode *r2 = body->as.block.items[2];
    CHECK(r2->kind == NODE_RETURN);
    CHECK(r2->as.ret.value == NULL);

    ast_free(prog);
    types_free_all();
}

static void test_for_loops_variants(void)
{
    const char *src = "@main\n"
                      "def loops() : Unit =\n"
                      "    for i <- 1 to 5 do\n"
                      "        val a = i\n"
                      "    for j <- 0 until 4 by 2 if j > 0 if j < 4 do\n"
                      "        val b = j\n"
                      "    for item <- items do\n"
                      "        val c = 1\n"
                      "    return\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }

    AstNode *body = prog->as.program.items[0]->as.func.body;
    CHECK(body->kind == NODE_BLOCK);
    CHECK(body->as.block.count == 4);

    AstNode *f0 = body->as.block.items[0];
    CHECK(f0->kind == NODE_FOR);
    CHECK(strcmp(f0->as.for_stmt.iter_name, "i") == 0);
    CHECK(f0->as.for_stmt.from != NULL);
    CHECK(f0->as.for_stmt.to != NULL);
    CHECK(f0->as.for_stmt.step == NULL);
    CHECK(f0->as.for_stmt.inclusive == true);
    CHECK(f0->as.for_stmt.guards.count == 0);

    AstNode *f1 = body->as.block.items[1];
    CHECK(f1->kind == NODE_FOR);
    CHECK(strcmp(f1->as.for_stmt.iter_name, "j") == 0);
    CHECK(f1->as.for_stmt.from != NULL);
    CHECK(f1->as.for_stmt.to != NULL);
    CHECK(f1->as.for_stmt.step != NULL);
    CHECK(f1->as.for_stmt.inclusive == false);
    CHECK(f1->as.for_stmt.guards.count == 2);

    AstNode *f2 = body->as.block.items[2];
    CHECK(f2->kind == NODE_FOR);
    CHECK(strcmp(f2->as.for_stmt.iter_name, "item") == 0);
    CHECK(f2->as.for_stmt.iterable != NULL);
    CHECK(f2->as.for_stmt.from == NULL);

    ast_free(prog);
    types_free_all();
}

static void test_semicolon_and_nested_blocks(void)
{
    const char *src = "@main\n"
                      "def nested() : Int =\n"
                      "    val x = 1; val y = 2\n"
                      "    if x < y then\n"
                      "        val z = x + y\n"
                      "        if z > 0 then\n"
                      "            return z\n"
                      "    return 0\n";

    AstNode *prog = parse_src(src);
    CHECK(prog != NULL);
    if (prog == NULL)
    {
        types_free_all();
        return;
    }

    AstNode *body = prog->as.program.items[0]->as.func.body;
    CHECK(body->kind == NODE_BLOCK);
    CHECK(body->as.block.count == 4);
    CHECK(body->as.block.items[0]->kind == NODE_VAR_DEF);
    CHECK(body->as.block.items[1]->kind == NODE_VAR_DEF);
    CHECK(body->as.block.items[2]->kind == NODE_IF);
    CHECK(body->as.block.items[3]->kind == NODE_RETURN);

    ast_free(prog);
    types_free_all();
}

static AstNode *parse_file_src(const char *path)
{
    FILE *orig_stdin = stdin;
    FILE *stream = fopen(path, "r");
    CHECK(stream != NULL);
    if (stream == NULL)
    {
        return NULL;
    }

    stdin = stream;
    scanner_init(stream);
    AstNode *root = parse_program();
    scanner_free();

    stdin = orig_stdin;
    fclose(stream);
    return root;
}

static void test_input_files(void)
{
    AstNode *p1 = parse_file_src("tests/unit/input/parser_funcs_and_vars.txt");
    CHECK(p1 != NULL);
    if (p1 != NULL)
    {
        CHECK(p1->kind == NODE_PROGRAM);
        CHECK(p1->as.program.count == 3);
        CHECK(strcmp(p1->as.program.items[0]->as.func.name, "add") == 0);
        CHECK(strcmp(p1->as.program.items[1]->as.func.name, "apply_op") == 0);
        CHECK(strcmp(p1->as.program.items[2]->as.func.name, "main") == 0);
        CHECK(p1->as.program.items[2]->as.func.is_main == true);
        ast_free(p1);
    }

    AstNode *p2 = parse_file_src("tests/unit/input/parser_if_and_loops.txt");
    CHECK(p2 != NULL);
    if (p2 != NULL)
    {
        CHECK(p2->kind == NODE_PROGRAM);
        CHECK(p2->as.program.count == 1);
        CHECK(p2->as.program.items[0]->as.func.body != NULL);
        CHECK(p2->as.program.items[0]->as.func.body->kind == NODE_BLOCK);
        CHECK(p2->as.program.items[0]->as.func.body->as.block.count == 6);
        ast_free(p2);
    }

    types_free_all();
}

int main(void)
{
    test_empty_and_eol_only();
    test_imports_before_functions();
    test_main_and_multiple_functions();
    test_implicit_return_and_inline_stmt();
    test_function_types_in_signatures();
    test_var_val_and_assignments();
    test_if_stmt_and_if_expr_blocks();
    test_while_loops();
    test_for_loops_variants();
    test_semicolon_and_nested_blocks();
    test_input_files();
    return TEST_RESULT();
}