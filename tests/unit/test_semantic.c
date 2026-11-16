/**
 * Project: IFJ26
 *
 * @file test_semantic.c
 * @brief Unit tests for semantic analysis (types and symbols written into AST)
 *
 * AI: Claude (Anthropic), prompt: "Napiš mi unit testy pro dosavadní sémantiku
 * do test_semantic.c ve stejném stylu jako máme test_symtable.c (přikládám
 * hlavičkové soubory ast.h, types.h, symtable.h, semantic.h a test.h). Parser
 * zatím nepoužívej, udělej si nahoře malé helpery na ruční složení AST přes
 * ast_new a str_dup. V testech po zavolání semantic_analyze přes CHECK ověř,
 * že se do AST uzlů správně propisuje node->type a ukazatele sym (u var, var_def,
 * assign, param a func) + příznaky is_mutable a různá id. Dej tam testy na
 * proměnné a výrazy, typy operátorů (včetně Int -> Double a vnořených výrazů),
 * shadowing parametru funkce lokální proměnnou a registraci jednořádkové funkce.
 * Chybové stavy netestuj (error_exit ukončuje program) a nezapomeň na konci
 * uvolnit paměť (semantic_free, ast_free, types_free_all) kvůli Valgrindu."
 */

#include "ast.h"
#include "dynstr.h"
#include "semantic.h"
#include "symtable.h"
#include "test.h"
#include "types.h"
#include <stdio.h>
#include <string.h>

/* ---------- helpers for building AST by hand ---------- */

static AstNode *lit_int(void)
{
    return ast_new(NODE_INT_LIT, 1);
}

static AstNode *lit_double(void)
{
    return ast_new(NODE_DOUBLE_LIT, 1);
}

static AstNode *lit_string(void)
{
    AstNode *n = ast_new(NODE_STRING_LIT, 1);
    n->as.s = str_dup("text");
    return n;
}

static AstNode *var(const char *name)
{
    AstNode *n = ast_new(NODE_VAR, 1);
    n->as.var.name = str_dup(name);
    return n;
}

static AstNode *binop(TokenType op, AstNode *left, AstNode *right)
{
    AstNode *n = ast_new(NODE_BINOP, 1);
    n->as.binop.op = op;
    n->as.binop.left = left;
    n->as.binop.right = right;
    return n;
}

static AstNode *unop(TokenType op, AstNode *operand)
{
    AstNode *n = ast_new(NODE_UNOP, 1);
    n->as.unop.op = op;
    n->as.unop.operand = operand;
    return n;
}

static AstNode *var_def(const char *name, bool is_var, Type *declared, AstNode *init)
{
    AstNode *n = ast_new(NODE_VAR_DEF, 1);
    n->as.var_def.name = str_dup(name);
    n->as.var_def.is_var = is_var;
    n->as.var_def.declared = declared;
    n->as.var_def.init = init;
    return n;
}

static AstNode *assign(const char *name, AstNode *value)
{
    AstNode *n = ast_new(NODE_ASSIGN, 1);
    n->as.assign.name = str_dup(name);
    n->as.assign.value = value;
    return n;
}

static AstNode *block(void)
{
    AstNode *n = ast_new(NODE_BLOCK, 1);
    nodelist_init(&n->as.block);
    return n;
}

static void add(AstNode *list_owner, AstNode *item)
{
    NodeList *list = list_owner->kind == NODE_BLOCK ? &list_owner->as.block : &list_owner->as.program;
    nodelist_push(list, item);
}

static AstNode *func(const char *name, Type *ret, bool is_main, AstNode *body)
{
    AstNode *n = ast_new(NODE_FUNC_DEF, 1);
    nodelist_init(&n->as.func.params);
    n->as.func.name = str_dup(name);
    n->as.func.ret_type = ret;
    n->as.func.ret_explicit = ret != NULL;
    n->as.func.is_main = is_main;
    n->as.func.body = body;
    return n;
}

static AstNode *add_param(AstNode *f, const char *name, Type *type)
{
    AstNode *p = ast_new(NODE_PARAM, 1);
    p->as.param.name = str_dup(name);
    p->as.param.type = type;
    nodelist_push(&f->as.func.params, p);
    return p;
}

/* program with a single @main function, body is filled by the test */
static AstNode *program_with_main(AstNode **body)
{
    AstNode *p = ast_new(NODE_PROGRAM, 1);
    nodelist_init(&p->as.program);
    *body = block();
    add(p, func("run", type_basic(TYPE_UNIT), true, *body));
    return p;
}

/* call of a function by name, as the parser makes it (callee = NODE_VAR) */
static AstNode *call(const char *name)
{
    AstNode *n = ast_new(NODE_CALL, 1);
    n->as.call.callee = var(name);
    nodelist_init(&n->as.call.args);
    return n;
}

static void add_arg(AstNode *call_node, AstNode *arg)
{
    nodelist_push(&call_node->as.call.args, arg);
}

/* ---------- tests ---------- */

/* val a = 1; var b: Double = a; b = 2.5; val c = a + b; val s = "" + ""; val d = -a; a < b */
static void test_variables_and_expressions(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *a = var_def("a", false, NULL, lit_int());
    AstNode *b = var_def("b", true, type_basic(TYPE_DOUBLE), var("a"));
    AstNode *b_assign = assign("b", lit_double());
    AstNode *c = var_def("c", false, NULL, binop(TOKEN_PLUS, var("a"), var("b")));
    AstNode *s = var_def("s", false, NULL, binop(TOKEN_PLUS, lit_string(), lit_string()));
    AstNode *d = var_def("d", false, NULL, unop(TOKEN_MINUS, var("a")));
    AstNode *cmp = binop(TOKEN_LESS_THAN, var("a"), var("b"));
    add(body, a);
    add(body, b);
    add(body, b_assign);
    add(body, c);
    add(body, s);
    add(body, d);
    add(body, cmp);

    semantic_analyze(prog);

    CHECK(a->as.var_def.sym != NULL);
    CHECK(a->as.var_def.sym->type->kind == TYPE_INT);
    CHECK(!a->as.var_def.sym->is_mutable);
    CHECK(a->type->kind == TYPE_UNIT);

    CHECK(b->as.var_def.sym->type->kind == TYPE_DOUBLE);
    CHECK(b->as.var_def.sym->is_mutable);
    CHECK(b->as.var_def.init->type->kind == TYPE_INT);

    CHECK(b_assign->as.assign.sym == b->as.var_def.sym);
    CHECK(b_assign->type->kind == TYPE_UNIT);

    CHECK(c->as.var_def.sym->type->kind == TYPE_DOUBLE);
    CHECK(c->as.var_def.init->as.binop.left->as.var.sym == a->as.var_def.sym);
    CHECK(c->as.var_def.init->as.binop.right->as.var.sym == b->as.var_def.sym);

    CHECK(s->as.var_def.sym->type->kind == TYPE_STRING);
    CHECK(d->as.var_def.sym->type->kind == TYPE_INT);
    CHECK(cmp->type->kind == TYPE_BOOL);

    CHECK(a->as.var_def.sym->id != b->as.var_def.sym->id);

    semantic_free();
    ast_free(prog);
}

/* result types of operators, including the nested expression (1 + 2.5) * -3 */
static void test_operator_types(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *int_int = binop(TOKEN_MUL, lit_int(), lit_int());
    AstNode *int_double = binop(TOKEN_DIV, lit_int(), lit_double());
    AstNode *double_int = binop(TOKEN_MINUS, lit_double(), lit_int());
    AstNode *str_cmp = binop(TOKEN_GREATER_OR_EQUAL, lit_string(), lit_string());
    AstNode *num_eq = binop(TOKEN_EQUAL, lit_int(), lit_double());
    AstNode *str_neq = binop(TOKEN_NOT_EQUAL, lit_string(), lit_string());
    AstNode *neg_double = unop(TOKEN_MINUS, lit_double());

    AstNode *sum = binop(TOKEN_PLUS, lit_int(), lit_double());
    AstNode *neg = unop(TOKEN_MINUS, lit_int());
    AstNode *nested = binop(TOKEN_MUL, sum, neg);

    add(body, int_int);
    add(body, int_double);
    add(body, double_int);
    add(body, str_cmp);
    add(body, num_eq);
    add(body, str_neq);
    add(body, neg_double);
    add(body, nested);

    semantic_analyze(prog);

    CHECK(int_int->type->kind == TYPE_INT);
    CHECK(int_double->type->kind == TYPE_DOUBLE);
    CHECK(double_int->type->kind == TYPE_DOUBLE);
    CHECK(str_cmp->type->kind == TYPE_BOOL);
    CHECK(num_eq->type->kind == TYPE_BOOL);
    CHECK(str_neq->type->kind == TYPE_BOOL);
    CHECK(neg_double->type->kind == TYPE_DOUBLE);

    CHECK(sum->type->kind == TYPE_DOUBLE);
    CHECK(neg->type->kind == TYPE_INT);
    CHECK(nested->type->kind == TYPE_DOUBLE);
    CHECK(sum->as.binop.left->type->kind == TYPE_INT); /* operands keep own types */

    semantic_free();
    ast_free(prog);
}

/* def foo(x: Int): Int = val x = 5; x   (local variable shadows parameter) */
static void test_shadowing_parameter(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);
    add(body, lit_int());

    AstNode *foo_body = block();
    AstNode *foo = func("foo", type_basic(TYPE_INT), false, foo_body);
    AstNode *param = add_param(foo, "x", type_basic(TYPE_INT));
    AstNode *local = var_def("x", false, NULL, lit_int());
    AstNode *use = var("x");
    add(foo_body, local);
    add(foo_body, use);
    add(prog, foo);

    semantic_analyze(prog);

    CHECK(param->as.param.sym != NULL);
    CHECK(!param->as.param.sym->is_mutable);
    CHECK(param->as.param.sym->type->kind == TYPE_INT);
    CHECK(use->as.var.sym == local->as.var_def.sym);
    CHECK(use->as.var.sym != param->as.param.sym);
    CHECK(use->as.var.sym->id != param->as.param.sym->id);

    semantic_free();
    ast_free(prog);
}

/* def foo(a: Int, b: Double) = a   (one-line body, parameter used in it) */
static void test_function_registration(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);
    add(body, lit_int());

    AstNode *foo_body = var("a");
    AstNode *foo = func("foo", NULL, false, foo_body);
    AstNode *a = add_param(foo, "a", type_basic(TYPE_INT));
    add_param(foo, "b", type_basic(TYPE_DOUBLE));
    add(prog, foo);

    semantic_analyze(prog);

    SymData *sym = foo->as.func.sym;
    CHECK(sym != NULL);
    CHECK(sym->is_function);
    CHECK(sym->type->kind == TYPE_FUNC);
    CHECK(sym->type->param_count == 2);
    CHECK(sym->type->params[0]->kind == TYPE_INT);
    CHECK(sym->type->params[1]->kind == TYPE_DOUBLE);
    CHECK(sym->type->ret->kind == TYPE_UNKNOWN); /* inferred in pass 2 */

    CHECK(foo_body->type->kind == TYPE_INT);
    CHECK(foo_body->as.var.sym == a->as.param.sym);

    semantic_free();
    ast_free(prog);
}

/*
 * def foo(a: Int, b: Double): String = "text"   (defined after @main)
 * @main: val r = foo(1, 2); print(r); print(1); val n = readInt() + 1; toInt(2.5)
 */
static void test_function_calls(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *foo_call = call("foo");
    add_arg(foo_call, lit_int());
    add_arg(foo_call, lit_int()); /* Int -> Double */
    AstNode *r = var_def("r", false, NULL, foo_call);

    AstNode *print_str = call("print");
    add_arg(print_str, var("r"));
    AstNode *print_int = call("print");
    add_arg(print_int, lit_int());

    AstNode *read = call("readInt");
    AstNode *n = var_def("n", false, NULL, binop(TOKEN_PLUS, read, lit_int()));

    AstNode *to_int = call("toInt");
    add_arg(to_int, lit_double());

    add(body, r);
    add(body, print_str);
    add(body, print_int);
    add(body, n);
    add(body, to_int);

    AstNode *foo = func("foo", type_basic(TYPE_STRING), false, lit_string());
    add_param(foo, "a", type_basic(TYPE_INT));
    add_param(foo, "b", type_basic(TYPE_DOUBLE));
    add(prog, foo);

    semantic_analyze(prog);

    /* call of a user function defined later in the program */
    CHECK(foo_call->type->kind == TYPE_STRING);
    CHECK(foo_call->as.call.callee->as.var.sym == foo->as.func.sym);
    CHECK(foo_call->as.call.callee->type->kind == TYPE_FUNC);
    CHECK(foo_call->as.call.args.items[1]->type->kind == TYPE_INT);
    CHECK(r->as.var_def.sym->type->kind == TYPE_STRING);

    /* built-in functions, print accepts any type */
    CHECK(print_str->type->kind == TYPE_UNIT);
    CHECK(print_int->type->kind == TYPE_UNIT);
    CHECK(print_str->as.call.callee->as.var.sym != NULL);
    CHECK(print_str->as.call.callee->as.var.sym->is_function);

    /* call inside an expression */
    CHECK(read->type->kind == TYPE_INT);
    CHECK(n->as.var_def.sym->type->kind == TYPE_INT);

    CHECK(to_int->type->kind == TYPE_INT);

    semantic_free();
    ast_free(prog);
}

int main(void)
{
    test_variables_and_expressions();
    test_operator_types();
    test_shadowing_parameter();
    test_function_registration();
    test_function_calls();
    types_free_all();
    return TEST_RESULT();
}