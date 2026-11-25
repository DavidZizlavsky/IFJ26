/**
 * Project: IFJ26
 *
 * @file test_semantic.c
 * @brief Unit tests for semantic analysis (types and symbols written into AST)
 *
 * @author Josef Jindra (xjindrj00)
 *
 * AI: Claude (Anthropic) - unit testy vznikaly postupne po jednotlivych
 * castech semantiky, konkretni prompty jsou vzdy nad jednotlivymi testy.
 * Zakladni zadani pro kostru souboru a helpery:
 * "Zaloz mi test_semantic.c ve stejnem stylu jako mame test_symtable.c
 * (posilam ast.h, types.h, symtable.h, semantic.h, dynstr.h a test.h).
 * Parser nepouzivej, nahore udelej kratke helpery na rucni slozeni AST pres
 * ast_new, str_dup a nodelist_push a pomocnou funkci na program s @main.
 * Chybove stavy netestuj (error_exit shodi proces) a na konci kazdeho testu
 * uvolni pamet pres semantic_free a ast_free (v main types_free_all) kvuli Valgrindu."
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

static AstNode *lit_bool(bool value)
{
    AstNode *n = ast_new(NODE_BOOL_LIT, 1);
    n->as.b = value;
    return n;
}

static AstNode *member(AstNode *target, const char *name)
{
    AstNode *n = ast_new(NODE_MEMBER, 1);
    n->as.member.target = target;
    n->as.member.member_name = str_dup(name);
    nodelist_init(&n->as.member.args);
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

static AstNode *if_stmt(AstNode *cond, AstNode *then_b, AstNode *else_b)
{
    AstNode *n = ast_new(NODE_IF, 1);
    n->as.if_stmt.cond = cond;
    n->as.if_stmt.then_b = then_b;
    n->as.if_stmt.else_b = else_b;
    return n;
}

/* if used as expression (CONTROL) */
static AstNode *if_expr(AstNode *cond, AstNode *then_b, AstNode *else_b)
{
    AstNode *n = if_stmt(cond, then_b, else_b);
    n->as.if_stmt.is_expr = true;
    return n;
}

static AstNode *while_stmt(AstNode *cond, AstNode *body)
{
    AstNode *n = ast_new(NODE_WHILE, 1);
    n->as.while_stmt.cond = cond;
    n->as.while_stmt.body = body;
    return n;
}

/* for loop over Int range 'for name <- from to to by step do body' (CONTROL) */
static AstNode *for_range(const char *name, AstNode *from, AstNode *to, AstNode *step, AstNode *body)
{
    AstNode *n = ast_new(NODE_FOR, 1);
    n->as.for_stmt.iter_name = str_dup(name);
    n->as.for_stmt.from = from;
    n->as.for_stmt.to = to;
    n->as.for_stmt.step = step;
    n->as.for_stmt.inclusive = true;
    nodelist_init(&n->as.for_stmt.guards);
    n->as.for_stmt.body = body;
    return n;
}

static AstNode *ret(AstNode *value)
{
    AstNode *n = ast_new(NODE_RETURN, 1);
    n->as.ret.value = value;
    return n;
}

static AstNode *lambda_int(const char *param_name, AstNode *body)
{
    AstNode *n = ast_new(NODE_LAMBDA, 1);
    nodelist_init(&n->as.lambda.params);
    AstNode *p = ast_new(NODE_PARAM, 1);
    p->as.param.name = str_dup(param_name);
    p->as.param.type = type_basic(TYPE_INT);
    nodelist_push(&n->as.lambda.params, p);
    n->as.lambda.body = body;
    return n;
}

/* function type (Int) => ret */
static Type *t_int_to(TypeKind ret)
{
    Type *params[1] = {type_basic(TYPE_INT)};
    return type_func(params, 1, type_basic(ret));
}

/* ---------- tests ---------- */

/*
 * AI prompt: "Pridej prvni test na promenne a zakladni vyrazy: val a = 1,
 * var b: Double = a (konverze Int -> Double), prirazeni b = 2.5, scitani a + b,
 * spojeni dvou stringu, unarni minus -a a porovnani a < b. Pres CHECK over
 * node->type, ukazatele sym, is_mutable a ze a, b maji ruzna id."
 */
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

/*
 * AI prompt: "Napis test na vysledne typy operatoru: Int*Int, Int/Double,
 * Double-Int, porovnani stringu (>=, !=), rovnost Int == Double, -Double
 * a vnoreny vyraz (1 + 2.5) * -3. Over i ze levy operand si necha typ Int."
 */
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

/*
 * AI prompt: "Pridej test na shadowing parametru: funkce foo(x: Int): Int,
 * kde uvnitr tela udelam lokalni val x = 5 a vratim x. Over ze parametr je
 * nemodifikovatelny a pouziti x odkazuje na lokalni promennou s jinym id."
 */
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

/*
 * AI prompt: "Napis test na registraci jednoradkove funkce bez navratoveho
 * typu def foo(a: Int, b: Double) = a. Over zaznam v TS (is_function, TYPE_FUNC,
 * pocet a typy parametru), odvozeny navratovy typ Int a sym u parametru a v tele."
 */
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
    CHECK(sym->type->ret->kind == TYPE_INT); /* inferred from body: a */

    CHECK(foo_body->type->kind == TYPE_INT);
    CHECK(foo_body->as.var.sym == a->as.param.sym);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helpery call a add_arg a test na volani funkci:
 * uzivatelska funkce foo(a: Int, b: Double): String definovana az za @main
 * (predani Int do Double), vestavene print se stringem i intem, readInt() + 1
 * ve vyrazu a toInt(2.5)."
 */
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

/*
 * AI prompt: "Dodelej helper if_stmt a test na rozsahy platnosti v if/else:
 * vnejsi val x = 1, v then zastineni val x = "text", v else cteni vnejsiho x
 * do y a za if zase pouziti vnejsiho x. Over typy, sym a ruzna id."
 */
/*
 * val x = 1
 * if x < 2 then
 *   val x = "text"      (shadows outer x only inside the branch)
 *   x
 * else
 *   val y = x
 * x                     (outer x again)
 */
static void test_if_scopes(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *outer = var_def("x", false, NULL, lit_int());
    AstNode *cond = binop(TOKEN_LESS_THAN, var("x"), lit_int());

    AstNode *then_b = block();
    AstNode *inner = var_def("x", false, NULL, lit_string());
    AstNode *use_inner = var("x");
    add(then_b, inner);
    add(then_b, use_inner);

    AstNode *else_b = block();
    AstNode *y = var_def("y", false, NULL, var("x"));
    add(else_b, y);

    AstNode *if_node = if_stmt(cond, then_b, else_b);
    AstNode *use_after = var("x");

    add(body, outer);
    add(body, if_node);
    add(body, use_after);

    semantic_analyze(prog);

    CHECK(cond->type->kind == TYPE_BOOL);
    CHECK(if_node->type->kind == TYPE_UNIT);

    CHECK(use_inner->as.var.sym == inner->as.var_def.sym);
    CHECK(use_inner->type->kind == TYPE_STRING);
    CHECK(inner->as.var_def.sym->id != outer->as.var_def.sym->id);

    CHECK(y->as.var_def.init->as.var.sym == outer->as.var_def.sym);
    CHECK(use_after->as.var.sym == outer->as.var_def.sym);
    CHECK(use_after->type->kind == TYPE_INT);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helper while_stmt a test na cyklus while (var i = 0;
 * while i < 3 do i = i + 1) a zkraceny jednoradkovy if bez else
 * (if i == 3 then print(i)). Over podminky, typ Unit a navazani sym pro i."
 */
/*
 * var i = 0
 * while i < 3 do
 *   i = i + 1
 * if i == 3 then print(i)      (one-line branch, no else - BOOLTHEN)
 */
static void test_while_and_short_if(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *i = var_def("i", true, NULL, lit_int());

    AstNode *loop_body = block();
    AstNode *inc = assign("i", binop(TOKEN_PLUS, var("i"), lit_int()));
    add(loop_body, inc);
    AstNode *loop = while_stmt(binop(TOKEN_LESS_THAN, var("i"), lit_int()), loop_body);

    AstNode *print_i = call("print");
    add_arg(print_i, var("i"));
    AstNode *short_if = if_stmt(binop(TOKEN_EQUAL, var("i"), lit_int()), print_i, NULL);

    add(body, i);
    add(body, loop);
    add(body, short_if);

    semantic_analyze(prog);

    CHECK(loop->type->kind == TYPE_UNIT);
    CHECK(loop->as.while_stmt.cond->type->kind == TYPE_BOOL);
    CHECK(inc->as.assign.sym == i->as.var_def.sym);
    CHECK(inc->as.assign.value->type->kind == TYPE_INT);

    CHECK(short_if->type->kind == TYPE_UNIT);
    CHECK(print_i->type->kind == TYPE_UNIT);
    CHECK(print_i->as.call.args.items[0]->as.var.sym == i->as.var_def.sym);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helper ret a test na prikaz return: funkce sign(x: Int): Int
 * s if/else kde obe vetve konci return, a funkce show(x: Int): Unit s prazdnym
 * return i return x. Over ze NODE_RETURN ma typ Unit a vyrazy maji spravne sym."
 */
/*
 * def sign(x: Int): Int =          def show(x: Int): Unit =
 *   if x < 0 then                    return       (no value, only in Unit)
 *     return 0                       return x     (value thrown away)
 *   else
 *     return x
 */
static void test_return_statement(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);
    add(body, lit_int());

    AstNode *then_b = block();
    AstNode *ret_zero = ret(lit_int());
    add(then_b, ret_zero);
    AstNode *else_b = block();
    AstNode *ret_x = ret(var("x"));
    add(else_b, ret_x);
    AstNode *sign_body = block();
    add(sign_body, if_stmt(binop(TOKEN_LESS_THAN, var("x"), lit_int()), then_b, else_b));
    AstNode *sign = func("sign", type_basic(TYPE_INT), false, sign_body);
    AstNode *sign_x = add_param(sign, "x", type_basic(TYPE_INT));
    add(prog, sign);

    AstNode *show_body = block();
    AstNode *ret_empty = ret(NULL);
    AstNode *ret_value = ret(var("x"));
    add(show_body, ret_empty);
    add(show_body, ret_value);
    AstNode *show = func("show", type_basic(TYPE_UNIT), false, show_body);
    AstNode *show_x = add_param(show, "x", type_basic(TYPE_INT));
    add(prog, show);

    semantic_analyze(prog);

    CHECK(ret_zero->type->kind == TYPE_UNIT);
    CHECK(ret_zero->as.ret.value->type->kind == TYPE_INT);
    CHECK(ret_x->type->kind == TYPE_UNIT);
    CHECK(ret_x->as.ret.value->as.var.sym == sign_x->as.param.sym);

    CHECK(ret_empty->type->kind == TYPE_UNIT);
    CHECK(ret_empty->as.ret.value == NULL);
    CHECK(ret_value->as.ret.value->type->kind == TYPE_INT);
    CHECK(ret_value->as.ret.value->as.var.sym == show_x->as.param.sym);

    CHECK(show_body->type->kind == TYPE_UNIT); /* block ends with return */

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Napis test na kontrolu vysledku tela funkce s uvedenym typem:
 * blok koncici Int u funkce vracejici Double (half), jednoradkova one(): Double = 1,
 * if / else if / else kde kazda vetev ma return (pick) a Unit funkce log koncici
 * kratkym if bez else."
 */
/*
 * def half(x: Int): Double =     def one(): Double = 1     def pick(x: Int): Int =
 *   val h = x                                                if x < 0 then
 *   h          (Int -> Double)                                 return 0
 *                                                            else if x == 0 then
 * def log(x: Int): Unit =                                      return 1
 *   if x < 0 then print(x)       (Unit may end with if)      else
 *                                                              return x
 */
static void test_body_result(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);
    AstNode *last_main = var_def("m", false, NULL, lit_int());
    add(body, last_main);

    /* result of the last statement of a block, Int accepted as Double */
    AstNode *half_body = block();
    add(half_body, var_def("h", false, NULL, var("x")));
    AstNode *use_h = var("h");
    add(half_body, use_h);
    AstNode *half = func("half", type_basic(TYPE_DOUBLE), false, half_body);
    add_param(half, "x", type_basic(TYPE_INT));
    add(prog, half);

    /* one-line body */
    AstNode *one_body = lit_int();
    add(prog, func("one", type_basic(TYPE_DOUBLE), false, one_body));

    /* if / else if / else, every branch returns */
    AstNode *b1 = block();
    add(b1, ret(lit_int()));
    AstNode *b2 = block();
    add(b2, ret(lit_int()));
    AstNode *b3 = block();
    add(b3, ret(var("x")));
    AstNode *inner_if = if_stmt(binop(TOKEN_EQUAL, var("x"), lit_int()), b2, b3);
    AstNode *pick_body = block();
    add(pick_body, if_stmt(binop(TOKEN_LESS_THAN, var("x"), lit_int()), b1, inner_if));
    AstNode *pick = func("pick", type_basic(TYPE_INT), false, pick_body);
    add_param(pick, "x", type_basic(TYPE_INT));
    add(prog, pick);

    /* Unit function may end with if without else */
    AstNode *print_x = call("print");
    add_arg(print_x, var("x"));
    AstNode *log_body = block();
    add(log_body, if_stmt(binop(TOKEN_LESS_THAN, var("x"), lit_int()), print_x, NULL));
    AstNode *log = func("log", type_basic(TYPE_UNIT), false, log_body);
    add_param(log, "x", type_basic(TYPE_INT));
    add(prog, log);

    semantic_analyze(prog);

    CHECK(half_body->type->kind == TYPE_INT); /* converted to Double by codegen */
    CHECK(half_body->type == use_h->type);
    CHECK(one_body->type->kind == TYPE_INT);
    CHECK(pick_body->type->kind == TYPE_UNIT); /* ends with if statement */
    CHECK(log_body->type->kind == TYPE_UNIT);
    CHECK(body->type->kind == TYPE_UNIT); /* @main ends with val definition */

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej test na 2. pruchod (graf volani): prima rekurze fact
 * a vzajemna rekurze even/odd s explicitnimi typy, plus volani funkce helper
 * definovane az na konci uvnitr while a v argumentu print. Over propojeni
 * callee na func.sym a ze se zkontrolovala vsechna tela."
 */
/*
 * Recursion is allowed when the return type is explicit, functions may be
 * called before their definition and every function body is checked once.
 *
 * def fact(n: Int): Int =             (direct recursion)
 *   if n < 2 then return 1 else return n * fact(n - 1)
 * def even(n: Int): Int = odd(n)      (mutual recursion)
 * def odd(n: Int): Int = even(n)
 * @main def run(): Unit =
 *   val f = fact(5)
 *   while f < 0 do print(helper(f))   (calls inside while and inside arguments)
 * def helper(x: Int): Int = x         (defined after its caller)
 */
static void test_call_graph_with_explicit_types(void)
{
    AstNode *prog = ast_new(NODE_PROGRAM, 1);
    nodelist_init(&prog->as.program);

    /* fact */
    AstNode *rec_call = call("fact");
    add_arg(rec_call, binop(TOKEN_MINUS, var("n"), lit_int()));
    AstNode *then_b = block();
    add(then_b, ret(lit_int()));
    AstNode *else_b = block();
    add(else_b, ret(binop(TOKEN_MUL, var("n"), rec_call)));
    AstNode *fact_body = block();
    add(fact_body, if_stmt(binop(TOKEN_LESS_THAN, var("n"), lit_int()), then_b, else_b));
    AstNode *fact = func("fact", type_basic(TYPE_INT), false, fact_body);
    add_param(fact, "n", type_basic(TYPE_INT));
    add(prog, fact);

    /* even, odd */
    AstNode *call_odd = call("odd");
    add_arg(call_odd, var("n"));
    AstNode *even = func("even", type_basic(TYPE_INT), false, call_odd);
    add_param(even, "n", type_basic(TYPE_INT));
    add(prog, even);
    AstNode *call_even = call("even");
    add_arg(call_even, var("n"));
    AstNode *odd = func("odd", type_basic(TYPE_INT), false, call_even);
    add_param(odd, "n", type_basic(TYPE_INT));
    add(prog, odd);

    /* run */
    AstNode *main_body = block();
    AstNode *call_fact = call("fact");
    add_arg(call_fact, lit_int());
    add(main_body, var_def("f", false, NULL, call_fact));
    AstNode *call_helper = call("helper");
    add_arg(call_helper, var("f"));
    AstNode *print_call = call("print");
    add_arg(print_call, call_helper);
    add(main_body, while_stmt(binop(TOKEN_LESS_THAN, var("f"), lit_int()), print_call));
    add(prog, func("run", type_basic(TYPE_UNIT), true, main_body));

    /* helper */
    AstNode *helper_body = var("x");
    AstNode *helper = func("helper", type_basic(TYPE_INT), false, helper_body);
    add_param(helper, "x", type_basic(TYPE_INT));
    add(prog, helper);

    semantic_analyze(prog);

    /* recursive calls resolved to the right functions */
    CHECK(rec_call->as.call.callee->as.var.sym == fact->as.func.sym);
    CHECK(rec_call->type->kind == TYPE_INT);
    CHECK(call_odd->as.call.callee->as.var.sym == odd->as.func.sym);
    CHECK(call_even->as.call.callee->as.var.sym == even->as.func.sym);

    /* calls nested in while and in arguments */
    CHECK(call_fact->type->kind == TYPE_INT);
    CHECK(call_helper->as.call.callee->as.var.sym == helper->as.func.sym);
    CHECK(call_helper->type->kind == TYPE_INT);
    CHECK(print_call->type->kind == TYPE_UNIT);

    /* every body was checked (types are set in all of them) */
    CHECK(fact_body->type != NULL);
    CHECK(call_odd->type != NULL && call_even->type != NULL);
    CHECK(main_body->type != NULL);
    CHECK(helper_body->type->kind == TYPE_INT);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Napis test na odvozovani navratoveho typu bez anotace:
 * twice() = once() * 2.0 definovana pred once() = 1, funkce koncici val (Unit),
 * funkce koncici if/else s Unit vetvemi (Unit) a @main bez typu (Unit,
 * ret_explicit == false)."
 */
/*
 * def twice() = once() * 2.0       (defined before the function it calls)
 * def once() = 1
 * def nothing(x: Int) =            (body ends with definition => Unit)
 *   val y = x
 * def report(x: Int) =             (if at the end, all branches Unit => Unit)
 *   if x < 0 then print(x) else print(0)
 * @main def run() =                (main without type => Unit)
 *   val t = twice()
 */
static void test_return_type_inference(void)
{
    AstNode *prog = ast_new(NODE_PROGRAM, 1);
    nodelist_init(&prog->as.program);

    AstNode *once_call = call("once");
    AstNode *twice = func("twice", NULL, false, binop(TOKEN_MUL, once_call, lit_double()));
    add(prog, twice);

    AstNode *once = func("once", NULL, false, lit_int());
    add(prog, once);

    AstNode *nothing_body = block();
    add(nothing_body, var_def("y", false, NULL, var("x")));
    AstNode *nothing = func("nothing", NULL, false, nothing_body);
    add_param(nothing, "x", type_basic(TYPE_INT));
    add(prog, nothing);

    AstNode *print_x = call("print");
    add_arg(print_x, var("x"));
    AstNode *print_0 = call("print");
    add_arg(print_0, lit_int());
    AstNode *report_body = block();
    add(report_body, if_stmt(binop(TOKEN_LESS_THAN, var("x"), lit_int()), print_x, print_0));
    AstNode *report = func("report", NULL, false, report_body);
    add_param(report, "x", type_basic(TYPE_INT));
    add(prog, report);

    AstNode *main_body = block();
    AstNode *t = var_def("t", false, NULL, call("twice"));
    add(main_body, t);
    AstNode *run = func("run", NULL, true, main_body);
    add(prog, run);

    semantic_analyze(prog);

    /* once is checked before twice, so twice already knows its type */
    CHECK(once->as.func.ret_type->kind == TYPE_INT);
    CHECK(once->as.func.sym->type->ret->kind == TYPE_INT);
    CHECK(once_call->type->kind == TYPE_INT);

    CHECK(twice->as.func.ret_type->kind == TYPE_DOUBLE);
    CHECK(t->as.var_def.sym->type->kind == TYPE_DOUBLE);

    CHECK(nothing->as.func.ret_type->kind == TYPE_UNIT);
    CHECK(report->as.func.ret_type->kind == TYPE_UNIT);

    CHECK(run->as.func.ret_type->kind == TYPE_UNIT);
    CHECK(!run->as.func.ret_explicit);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helper lit_bool a test pro rozsireni BOOLTHEN:
 * funkce isPositive(x: Int): Boolean, var ok: Boolean = true, readBoolean(),
 * logicky vyraz !ok && (r || isPositive(5)), if ok == false a while ok."
 */
/*
 * BOOLTHEN:
 * def isPositive(x: Int): Boolean = x > 0
 * @main def run(): Unit =
 *   var ok: Boolean = true
 *   val r = readBoolean()
 *   ok = !ok && (r || isPositive(5))
 *   if ok == false then print(ok)
 *   while ok do ok = false
 */
static void test_boolthen(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *pos = func("isPositive", type_basic(TYPE_BOOL), false, binop(TOKEN_GREATER_THAN, var("x"), lit_int()));
    add_param(pos, "x", type_basic(TYPE_INT));
    add(prog, pos);

    AstNode *true_lit = lit_bool(true);
    AstNode *ok = var_def("ok", true, type_basic(TYPE_BOOL), true_lit);
    AstNode *read = call("readBoolean");
    AstNode *r = var_def("r", false, NULL, read);

    AstNode *not_ok = unop(TOKEN_NOT, var("ok"));
    AstNode *pos_call = call("isPositive");
    add_arg(pos_call, lit_int());
    AstNode *or_expr = binop(TOKEN_OR, var("r"), pos_call);
    AstNode *and_expr = binop(TOKEN_AND, not_ok, or_expr);
    AstNode *ok_assign = assign("ok", and_expr);

    AstNode *eq = binop(TOKEN_EQUAL, var("ok"), lit_bool(false));
    AstNode *print_ok = call("print");
    add_arg(print_ok, var("ok"));
    AstNode *if_ok = if_stmt(eq, print_ok, NULL);

    AstNode *loop = while_stmt(var("ok"), assign("ok", lit_bool(false)));

    add(body, ok);
    add(body, r);
    add(body, ok_assign);
    add(body, if_ok);
    add(body, loop);

    semantic_analyze(prog);

    CHECK(true_lit->type->kind == TYPE_BOOL);
    CHECK(ok->as.var_def.sym->type->kind == TYPE_BOOL);
    CHECK(ok->as.var_def.sym->is_mutable);
    CHECK(read->type->kind == TYPE_BOOL);
    CHECK(r->as.var_def.sym->type->kind == TYPE_BOOL);

    CHECK(not_ok->type->kind == TYPE_BOOL);
    CHECK(or_expr->type->kind == TYPE_BOOL);
    CHECK(and_expr->type->kind == TYPE_BOOL);
    CHECK(pos_call->type->kind == TYPE_BOOL);
    CHECK(ok_assign->as.assign.sym == ok->as.var_def.sym);

    CHECK(eq->type->kind == TYPE_BOOL);
    CHECK(loop->as.while_stmt.cond->type->kind == TYPE_BOOL);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helper member a test na VALMEM: funkce word() = "text"
 * definovana pozdeji (odvozeni typu), volani word().length, .toString na Int
 * i Boolean a zretezeni 2.7.floor.toInt."
 */
/*
 * VALMEM:
 * def word() = "text"                   (defined after its caller, type inferred)
 * @main def run(): Unit =
 *   val n = word().length               (String.length -> Int)
 *   val s = n.toString                  (any.toString -> String)
 *   val k = 2.7.floor.toInt             (Double.floor -> Double, Double.toInt -> Int)
 *   print(true.toString)
 */
static void test_valmem(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *word_call = call("word");
    AstNode *len = member(word_call, "length");
    AstNode *n = var_def("n", false, NULL, len);

    AstNode *to_str = member(var("n"), "toString");
    AstNode *s = var_def("s", false, NULL, to_str);

    AstNode *floor = member(lit_double(), "floor");
    AstNode *to_int = member(floor, "toInt");
    AstNode *k = var_def("k", false, NULL, to_int);

    AstNode *bool_str = member(lit_bool(true), "toString");
    AstNode *print_b = call("print");
    add_arg(print_b, bool_str);

    add(body, n);
    add(body, s);
    add(body, k);
    add(body, print_b);

    add(prog, func("word", NULL, false, lit_string()));

    semantic_analyze(prog);

    CHECK(word_call->type->kind == TYPE_STRING);
    CHECK(len->type->kind == TYPE_INT);
    CHECK(n->as.var_def.sym->type->kind == TYPE_INT);

    CHECK(to_str->type->kind == TYPE_STRING);
    CHECK(to_str->as.member.target->type->kind == TYPE_INT);
    CHECK(s->as.var_def.sym->type->kind == TYPE_STRING);

    CHECK(floor->type->kind == TYPE_DOUBLE);
    CHECK(to_int->type->kind == TYPE_INT);
    CHECK(k->as.var_def.sym->type->kind == TYPE_INT);

    CHECK(bool_str->type->kind == TYPE_STRING);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helpery lambda_int a t_int_to a test pro LAMBDAS:
 * funkce apply(f: (Int) => Int, v: Int): Int, anonymni funkce (v: Int) => v > 0,
 * ulozeni pojmenovane funkce inc (definovane az za @main) do otypovane promenne
 * g: (Int) => Int a volani obou funkcnich hodnot."
 */
/*
 * LAMBDAS:
 * def apply(f: (Int) => Int, v: Int): Int = f(v)   (function as parameter)
 * @main def run(): Unit =
 *   val positive = (v: Int) => v > 0               (type inferred: (Int) => Boolean)
 *   val g: (Int) => Int = inc                      (named function to typed variable)
 *   val r = apply(g, 1)
 *   val b = positive(r)
 * def inc(x: Int) = x + 1                          (defined later, type inferred)
 */
static void test_lambdas(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *f_call = call("f");
    add_arg(f_call, var("v"));
    AstNode *apply = func("apply", type_basic(TYPE_INT), false, f_call);
    add_param(apply, "f", t_int_to(TYPE_INT));
    add_param(apply, "v", type_basic(TYPE_INT));
    add(prog, apply);

    AstNode *lam_body = binop(TOKEN_GREATER_THAN, var("v"), lit_int());
    AstNode *lam = lambda_int("v", lam_body);
    AstNode *positive = var_def("positive", false, NULL, lam);

    AstNode *inc_ref = var("inc");
    AstNode *g = var_def("g", false, t_int_to(TYPE_INT), inc_ref);

    AstNode *apply_call = call("apply");
    add_arg(apply_call, var("g"));
    add_arg(apply_call, lit_int());
    AstNode *r = var_def("r", false, NULL, apply_call);

    AstNode *pos_call = call("positive");
    add_arg(pos_call, var("r"));
    AstNode *b = var_def("b", false, NULL, pos_call);

    add(body, positive);
    add(body, g);
    add(body, r);
    add(body, b);

    AstNode *inc = func("inc", NULL, false, binop(TOKEN_PLUS, var("x"), lit_int()));
    add_param(inc, "x", type_basic(TYPE_INT));
    add(prog, inc);

    semantic_analyze(prog);

    /* lambda: parameter symbol, body type, type of the whole lambda */
    AstNode *lam_param = lam->as.lambda.params.items[0];
    CHECK(lam_param->as.param.sym != NULL);
    CHECK(lam_body->as.binop.left->as.var.sym == lam_param->as.param.sym);
    CHECK(lam->as.lambda.ret_type->kind == TYPE_BOOL);
    CHECK(lam->type->kind == TYPE_FUNC);
    CHECK(lam->type->param_count == 1);
    CHECK(positive->as.var_def.sym->type->ret->kind == TYPE_BOOL);

    /* named function stored to a typed variable, its type inferred before */
    CHECK(inc->as.func.ret_type->kind == TYPE_INT);
    CHECK(inc_ref->as.var.sym == inc->as.func.sym);

    /* calls of function values */
    CHECK(f_call->type->kind == TYPE_INT);
    CHECK(apply_call->type->kind == TYPE_INT);
    CHECK(pos_call->type->kind == TYPE_BOOL);
    CHECK(b->as.var_def.sym->type->kind == TYPE_BOOL);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helper if_expr a test pro CONTROL (if jako vyraz):
 * if ok then 1 else 2.5 (vysledek Double), retezec if / else if / else se stringy
 * a if-vyraz s blokem ve vetvi then (val t = 1; t)."
 */
/*
 * CONTROL - if expression:
 * val ok = true
 * val a = if ok then 1 else 2.5                          (Int and Double => Double)
 * val s = if ok then "x" else if !ok then "y" else "z"   (else if chain)
 * val b = if ok then                                     (block branch)
 *   val t = 1
 *   t
 * else
 *   3
 */
static void test_if_expression(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *ok = var_def("ok", false, NULL, lit_bool(true));

    AstNode *a_then = lit_int();
    AstNode *a_if = if_expr(var("ok"), a_then, lit_double());
    AstNode *a = var_def("a", false, NULL, a_if);

    AstNode *inner_if = if_expr(unop(TOKEN_NOT, var("ok")), lit_string(), lit_string());
    AstNode *s_if = if_expr(var("ok"), lit_string(), inner_if);
    AstNode *s = var_def("s", false, NULL, s_if);

    AstNode *then_b = block();
    AstNode *t = var_def("t", false, NULL, lit_int());
    AstNode *use_t = var("t");
    add(then_b, t);
    add(then_b, use_t);
    AstNode *b_if = if_expr(var("ok"), then_b, lit_int());
    AstNode *b = var_def("b", false, NULL, b_if);

    add(body, ok);
    add(body, a);
    add(body, s);
    add(body, b);

    semantic_analyze(prog);

    CHECK(a_then->type->kind == TYPE_INT);
    CHECK(a_if->type->kind == TYPE_DOUBLE);
    CHECK(a->as.var_def.sym->type->kind == TYPE_DOUBLE);

    CHECK(inner_if->type->kind == TYPE_STRING);
    CHECK(s_if->type->kind == TYPE_STRING);
    CHECK(s->as.var_def.sym->type->kind == TYPE_STRING);

    CHECK(then_b->type->kind == TYPE_INT);
    CHECK(use_t->as.var.sym == t->as.var_def.sym);
    CHECK(b_if->type->kind == TYPE_INT);
    CHECK(b->as.var_def.sym->type->kind == TYPE_INT);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej helper for_range a test pro cyklus for v CONTROL:
 * for i <- 1 to n by 2 if i != 3 do sum = sum + i a pak val i = "after"
 * za cyklem. Over for_stmt.sym (nemodifikovatelny Int), mez n z vnejsiho bloku,
 * iterator ve strazi i v tele a ze i za cyklem je nova promenna."
 */
/*
 * CONTROL - for loop:
 * val n = 10
 * var sum = 0
 * for i <- 1 to n by 2 if i != 3 do
 *   sum = sum + i
 * val i = "after"           (iterator is not visible after the loop)
 */
static void test_for_loop(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *n = var_def("n", false, NULL, lit_int());
    AstNode *sum = var_def("sum", true, NULL, lit_int());

    AstNode *to = var("n");
    AstNode *guard_i = var("i");
    AstNode *guard = binop(TOKEN_NOT_EQUAL, guard_i, lit_int());

    AstNode *loop_body = block();
    AstNode *body_i = var("i");
    AstNode *sum_assign = assign("sum", binop(TOKEN_PLUS, var("sum"), body_i));
    add(loop_body, sum_assign);

    AstNode *step = lit_int();
    step->as.i = 2;
    AstNode *loop = for_range("i", lit_int(), to, step, loop_body);
    nodelist_push(&loop->as.for_stmt.guards, guard);

    AstNode *after = var_def("i", false, NULL, lit_string());

    add(body, n);
    add(body, sum);
    add(body, loop);
    add(body, after);

    semantic_analyze(prog);

    /* iterator: new immutable Int symbol saved in for node (codegen) */
    SymData *iter = loop->as.for_stmt.sym;
    CHECK(iter != NULL);
    CHECK(iter->type->kind == TYPE_INT);
    CHECK(!iter->is_mutable);

    /* bounds are checked in outer block, iterator is used in guard and body */
    CHECK(to->as.var.sym == n->as.var_def.sym);
    CHECK(guard_i->as.var.sym == iter);
    CHECK(guard->type->kind == TYPE_BOOL);
    CHECK(body_i->as.var.sym == iter);
    CHECK(sum_assign->as.assign.sym == sum->as.var_def.sym);

    /* loop is a statement => Unit, 'i' after loop is a new variable */
    CHECK(loop->type->kind == TYPE_UNIT);
    CHECK(after->as.var_def.sym != iter);
    CHECK(after->as.var_def.sym->type->kind == TYPE_STRING);

    semantic_free();
    ast_free(prog);
}

/*
 * AI prompt: "Pridej test na edge case v CONTROL (if na konci tela funkce):
 * sgn(x: Int) s if / else if / else vracejicim Int a Double (over ze se oba if
 * oznaci is_expr = true a funkce odvodí Double) a show(x: Int) s Unit vetvemi
 * (zustava is_expr = false a vraci Unit)."
 */
/*
 * CONTROL - 'if' statement at the end of function body gives value of its branches:
 * def sgn(x: Int) =                 (return type inferred from branches)
 *   if x < 0 then 1
 *   else if x == 0 then 2
 *   else 2.5                        (Int and Double => Double)
 * def show(x: Int) =                (all branches Unit => stays 'if' statement)
 *   if x < 0 then print("a") else print("b")
 */
static void test_if_at_function_end(void)
{
    AstNode *body;
    AstNode *prog = program_with_main(&body);

    AstNode *inner = if_stmt(binop(TOKEN_EQUAL, var("x"), lit_int()), lit_int(), lit_double());
    AstNode *outer = if_stmt(binop(TOKEN_LESS_THAN, var("x"), lit_int()), lit_int(), inner);
    AstNode *sgn = func("sgn", NULL, false, outer);
    add_param(sgn, "x", type_basic(TYPE_INT));
    add(prog, sgn);

    AstNode *print_a = call("print");
    add_arg(print_a, lit_string());
    AstNode *print_b = call("print");
    add_arg(print_b, lit_string());
    AstNode *unit_if = if_stmt(binop(TOKEN_LESS_THAN, var("x"), lit_int()), print_a, print_b);
    AstNode *show = func("show", NULL, false, unit_if);
    add_param(show, "x", type_basic(TYPE_INT));
    add(prog, show);

    semantic_analyze(prog);

    /* trailing 'if' with value branches is now 'if' expression */
    CHECK(outer->as.if_stmt.is_expr);
    CHECK(inner->as.if_stmt.is_expr);
    CHECK(inner->type->kind == TYPE_DOUBLE);
    CHECK(outer->type->kind == TYPE_DOUBLE);
    CHECK(sgn->as.func.ret_type->kind == TYPE_DOUBLE);

    /* Unit branches => 'if' statement, function returns Unit */
    CHECK(!unit_if->as.if_stmt.is_expr);
    CHECK(show->as.func.ret_type->kind == TYPE_UNIT);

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
    test_if_scopes();
    test_while_and_short_if();
    test_return_statement();
    test_body_result();
    test_call_graph_with_explicit_types();
    test_return_type_inference();
    test_boolthen();
    test_valmem();
    test_lambdas();
    test_if_expression();
    test_for_loop();
    test_if_at_function_end();
    types_free_all();
    return TEST_RESULT();
}