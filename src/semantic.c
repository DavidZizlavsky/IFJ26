/**
 * Project: IFJ26
 *
 * @file semantic.c
 * @brief Semantic analysis functions
 *
 * @author Josef Jindra
 */

#include "semantic.h"
#include "ast.h"
#include "error.h"
#include "symtable.h"
#include <stdlib.h>
#include <string.h>

/**
 * Stack of symbol tables
 * bottom one is the one which holds the functions
 * top one is the analyzed function scope
 */
static ScopeStack *scopes = NULL;

/**
 * functions for pass 1 --------------------------------------------------------------------------------
 */

/*
 * Inserts one user function (into B0 main block)
 * Stores number and types of parameters + return type. (inspired ny IFJ 5. lect.)
 */
static void register_function(AstNode *func)
{
    const char *name = func->as.func.name;

    /* function overload is not allowed (redefinition = error 4) */
    if (scope_find_current(scopes, name) != NULL)
    {
        error_exit(ERR_SEM_REDEF, func->line, "function '%s' is already defined", name);
    }
    /* get count and types of formal params from header of the function */
    size_t param_count = func->as.func.params.count;
    Type **param_types = NULL;

    if (param_count > 0)
    {
        param_types = malloc(param_count * sizeof(Type *));
        if (!param_types)
        {
            error_exit(ERR_INTERNAL, func->line, "out of memory");
        }

        for (size_t i = 0; i < param_count; i++)
        {
            AstNode *param_node = func->as.func.params.items[i];
            param_types[i] = param_node->as.param.type;
        }
    }

    /* if return type isn´t in header, it will deduce it in pass 2 */
    Type *ret_type = func->as.func.ret_type;
    if (ret_type == NULL)
    {
        ret_type = type_basic(TYPE_UNKNOWN);
    }

    Type *fn_type = type_func(param_types, (int)param_count, ret_type);
    free(param_types);
    if (!fn_type)
    {
        error_exit(ERR_INTERNAL, func->line, "out of memory");
    }

    /*symbol data for TS */
    SymData data;
    memset(&data, 0, sizeof(SymData));
    data.is_function = true;
    data.type = fn_type;
    data.defined = true;
    data.is_mutable = false;

    if (!scope_insert(scopes, name, &data))
    {
        error_exit(ERR_INTERNAL, func->line, "out of memory");
    }

    /*pointer to TS item is saved in ASt node */
    func->as.func.sym = scope_find_current(scopes, name);
}

/*
 * Inserts one built-in function into main block (B0).
 * Stores count and types of params (max 3 if sub string) and return type.
 */
static void register_builtin(const char *name, TypeKind ret, int param_count, const TypeKind *kinds)
{
    Type *param_types[3]; /* subStr has max 3 params */

    for (int i = 0; i < param_count; i++)
    {
        param_types[i] = type_basic(kinds[i]);
    }

    Type *ret_type = type_basic(ret);
    Type *fn_type = type_func(param_types, param_count, ret_type);
    if (!fn_type)
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }

    SymData data;
    memset(&data, 0, sizeof(SymData));
    data.is_function = true;
    data.type = fn_type;
    data.defined = true;
    data.is_mutable = false;

    if (!scope_insert(scopes, name, &data))
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }
}

/*
 * Built-in functions (specification of IFJ).
 * TYPE_UNKNOWN is used for type 'Any' (print and toStr).
 */
static void register_builtins(void)
{
    /* Inp/Outp and conversion functions */
    TypeKind p_any[] = {TYPE_UNKNOWN};
    register_builtin("print", TYPE_UNIT, 1, p_any);
    register_builtin("readLine", TYPE_STRING, 0, NULL);
    register_builtin("readInt", TYPE_INT, 0, NULL);
    register_builtin("readDouble", TYPE_DOUBLE, 0, NULL);
    register_builtin("readBoolean", TYPE_BOOL, 0, NULL);
    register_builtin("toStr", TYPE_STRING, 1, p_any);

    TypeKind p_dbl[] = {TYPE_DOUBLE};
    register_builtin("toInt", TYPE_INT, 1, p_dbl);

    /* String functions */
    TypeKind p_str[] = {TYPE_STRING};
    register_builtin("strLength", TYPE_INT, 1, p_str);

    TypeKind p_substr[] = {TYPE_STRING, TYPE_INT, TYPE_INT};
    register_builtin("subStr", TYPE_STRING, 3, p_substr);

    TypeKind p_ord[] = {TYPE_STRING, TYPE_INT};
    register_builtin("ord", TYPE_INT, 2, p_ord);

    TypeKind p_chr[] = {TYPE_INT};
    register_builtin("chr", TYPE_STRING, 1, p_chr);
}

/*
 * Checks entry function @main rules (ifj specification):
 * - just one @main function in the program (missing = error 3, multiple = error 4)
 * - no parameters (error 5), ret type must be Unit (error 6)
 */
static void check_main(AstNode *program)
{
    AstNode *main_func = NULL;
    size_t func_count = program->as.program.count;

    for (size_t i = 0; i < func_count; i++)
    {
        AstNode *item = program->as.program.items[i];

        if (item->as.func.is_main)
        {
            if (main_func != NULL)
            {
                error_exit(ERR_SEM_REDEF, item->line, "more than one @main function");
            }
            main_func = item;
        }
    }

    if (main_func == NULL)
    {
        error_exit(ERR_SEM_UNDEF, 0, "missing @main function");
    }

    if (main_func->as.func.params.count > 0)
    {
        error_exit(ERR_SEM_ARGS, main_func->line, "@main function cannot have parameters");
    }

    /* if ret type is explicitly specified in header => must be Unit */
    Type *ret_type = main_func->as.func.ret_type;
    if (ret_type != NULL && ret_type->kind != TYPE_UNIT)
    {
        error_exit(ERR_SEM_TYPE, main_func->line, "@main function must return Unit");
    }
}

/*------------------------------------------------------------------------------------------------------
 * Pass 1 implementation: registering all function to main block for calling them
 * before their definition (also for recursion)
 */
void semantic_pass_register_funcs(AstNode *program)
{
    /* insert built-in functions into B0 first (so user cant redefine them) */
    register_builtins();
    size_t func_count = program->as.program.count;

    for (size_t i = 0; i < func_count; i++)
    {
        AstNode *item = program->as.program.items[i];
        register_function(item);
    }

    check_main(program);
}

/*------------------------------------------------------------------------------------------------------
 * Pass 2 functions
 */

/* Order of functions for pass 3 */
static AstNode **check_order = NULL;
static size_t check_order_count = 0;

/* Call graph represented as adjacency matrix: calls[i * func_count + j] */
static AstNode *graph_program = NULL;
static size_t func_count = 0;
static bool *calls = NULL;

/* Helper function: returns index of user function in program. If not found = -1 (built-in) */
static int find_func_index(const char *name)
{
    for (size_t i = 0; i < func_count; i++)
    {
        AstNode *item = graph_program->as.program.items[i];
        if (strcmp(item->as.func.name, name) == 0)
        {
            return (int)i;
        }
    }
    return -1;
}

static void collect_calls(AstNode *node, size_t caller_idx);

static void collect_calls_list(NodeList *list, size_t caller_idx)
{
    for (size_t i = 0; i < list->count; i++)
    {
        AstNode *item = list->items[i];
        collect_calls(item, caller_idx);
    }
}

/* Goes through AST subtree of function body, and marks called user functions in call graph */
static void collect_calls(AstNode *node, size_t caller_idx)
{
    if (!node)
    {
        return;
    }

    switch (node->kind)
    {
    case NODE_CALL: {
        AstNode *callee = node->as.call.callee;
        if (callee != NULL && callee->kind == NODE_VAR)
        {
            int callee_idx = find_func_index(callee->as.var.name);
            if (callee_idx >= 0)
            {
                calls[caller_idx * func_count + (size_t)callee_idx] = true;
            }
        }
        collect_calls(callee, caller_idx);
        collect_calls_list(&node->as.call.args, caller_idx);
        break;
    }

    case NODE_BLOCK:
        collect_calls_list(&node->as.block, caller_idx);
        break;

    case NODE_VAR_DEF:
        collect_calls(node->as.var_def.init, caller_idx);
        break;

    case NODE_ASSIGN:
        collect_calls(node->as.assign.value, caller_idx);
        break;

    case NODE_IF:
        collect_calls(node->as.if_stmt.cond, caller_idx);
        collect_calls(node->as.if_stmt.then_b, caller_idx);
        collect_calls(node->as.if_stmt.else_b, caller_idx);
        break;

    case NODE_WHILE:
        collect_calls(node->as.while_stmt.cond, caller_idx);
        collect_calls(node->as.while_stmt.body, caller_idx);
        break;

    case NODE_RETURN:
        collect_calls(node->as.ret.value, caller_idx);
        break;

    case NODE_BINOP:
        collect_calls(node->as.binop.left, caller_idx);
        collect_calls(node->as.binop.right, caller_idx);
        break;

    case NODE_UNOP:
        collect_calls(node->as.unop.operand, caller_idx);
        break;

    case NODE_MEMBER:
        collect_calls(node->as.member.target, caller_idx);
        collect_calls_list(&node->as.member.args, caller_idx);
        break;

    case NODE_VAR: {
        /* function used as value => add edge to call graph */
        const char *var_name = node->as.var.name;
        int func_idx = find_func_index(var_name);
        if (func_idx >= 0)
        {
            calls[caller_idx * func_count + (size_t)func_idx] = true;
        }
        break;
    }

    case NODE_LAMBDA:
        collect_calls(node->as.lambda.body, caller_idx);
        break;

    default:
        /* literals/identifiers cant call funct */
        break;
    }
}

/* DFS reachability in call graph: ´target´ is reachable ´from´ = true */
static bool can_reach(size_t from, size_t target, bool *visited)
{
    for (size_t j = 0; j < func_count; j++)
    {
        if (calls[from * func_count + j] && !visited[j])
        {
            if (j == target)
            {
                return true;
            }

            visited[j] = true;
            if (can_reach(j, target, visited))
            {
                return true;
            }
        }
    }
    return false;
}

/* Post-order DFS traversal: adds function to check_order after all callees */
static void build_check_order(size_t idx, bool *visited)
{
    if (visited[idx])
    {
        return;
    }
    visited[idx] = true;

    for (size_t j = 0; j < func_count; j++)
    {
        if (calls[idx * func_count + j])
        {
            build_check_order(j, visited);
        }
    }

    check_order[check_order_count] = graph_program->as.program.items[idx];
    check_order_count++;
}

/* --------------------------------------------------------------------------------------------------------------
 * Pass 2 implementation: builds call graph to check recursion and setup the order.
 * Recursive functions (direct/mutual) must have explicit return type (else => error 6).
 */
void semantic_pass_infer_types(AstNode *program)
{
    graph_program = program;
    func_count = program->as.program.count;

    calls = calloc(func_count * func_count + 1, sizeof(bool));
    bool *visited = calloc(func_count + 1, sizeof(bool));
    check_order = calloc(func_count + 1, sizeof(AstNode *));
    if (!calls || !visited || !check_order)
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }

    /* build call graph from function bodies */
    for (size_t i = 0; i < func_count; i++)
    {
        AstNode *item = program->as.program.items[i];
        collect_calls(item->as.func.body, i);
    }

    /* check direct/indirect recursion (cycle i to i) */
    for (size_t i = 0; i < func_count; i++)
    {
        AstNode *item = program->as.program.items[i];

        /* if return type is specified in header, recursion is allowed */
        if (item->as.func.ret_type == NULL)
        {
            memset(visited, 0, func_count * sizeof(bool));
            if (can_reach(i, i, visited))
            {
                error_exit(ERR_SEM_TYPE, item->line, "recursive function '%s' must have explicit return type",
                           item->as.func.name);
            }
        }
    }

    /* order functions so called functions are analyzed before their callers in pass 3 */
    memset(visited, 0, func_count * sizeof(bool));
    check_order_count = 0;
    for (size_t i = 0; i < func_count; i++)
    {
        build_check_order(i, visited);
    }

    free(visited);
    free(calls);
    calls = NULL;
}

/*
 * functions for pass 3. --------------------------------------------------------------------------------
 */

/* Function whose body is being checked right now */
static AstNode *current_func = NULL;

/* First symbol id in currently checked lambda (-1 outside lambda) */
static int lambda_first_id = -1;

/*
 * Sem. action for identifier in expression (E -> id => E.type := id.type).
 * Finds the variable or function (LAMBDAS EXT.), links the node to its symbol and returns its type.
 */
static Type *check_var(AstNode *node)
{
    const char *var_name = node->as.var.name;

    /* search from current block down to main block B0 */
    SymData *sym = scope_find(scopes, var_name);
    if (sym == NULL)
    {
        /* identifier not found in any block => error 3 */
        error_exit(ERR_SEM_UNDEF, node->line, "'%s' is not defined", var_name);
    }

    /* lambda cannot access outer local variables (no closures) */
    if (lambda_first_id >= 0)
    {
        if (!sym->is_function && sym->id < lambda_first_id)
        {
            error_exit(ERR_SEM_UNDEF, node->line, "cannot use outer local variable '%s' in lambda", var_name);
        }
    }

    node->as.var.sym = sym;
    return sym->type;
}

static void check_block(AstNode *body);

/*
 * Checks anonymous function '(p1: T1, p2: T2) => body' (IFJ26 spec 5.7).
 * Pushes parameter scope onto TS-stack and takes synthesized type of body
 * as return type; lambda_first_id blocks access to outer local variables.
 */
static Type *check_lambda(AstNode *node)
{
    AstNode *body = node->as.lambda.body;
    size_t param_count = node->as.lambda.params.count;

    /* save outer boundary in case of nested lambdas */
    int saved_first_id = lambda_first_id;
    lambda_first_id = symtable_peek_next_id();

    if (!scope_push(scopes))
    {
        error_exit(ERR_INTERNAL, node->line, "out of memory");
    }

    Type **param_types = NULL;
    if (param_count > 0)
    {
        param_types = malloc(param_count * sizeof(Type *));
        if (!param_types)
        {
            error_exit(ERR_INTERNAL, node->line, "out of memory");
        }
    }

    for (size_t i = 0; i < param_count; i++)
    {
        AstNode *param_node = node->as.lambda.params.items[i];
        const char *param_name = param_node->as.param.name;
        Type *param_type = param_node->as.param.type;

        /* duplicate parameter name => error 4 */
        if (scope_find_current(scopes, param_name) != NULL)
        {
            error_exit(ERR_SEM_REDEF, param_node->line, "parameter '%s' is already defined", param_name);
        }

        SymData data;
        memset(&data, 0, sizeof(SymData));
        data.is_function = false;
        data.type = param_type;
        data.defined = true;
        data.is_mutable = false;

        if (!scope_insert(scopes, param_name, &data))
        {
            error_exit(ERR_INTERNAL, param_node->line, "out of memory");
        }

        param_node->as.param.sym = scope_find_current(scopes, param_name);
        param_types[i] = param_type;
    }

    check_block(body);
    Type *ret_type = body->type;

    scope_pop(scopes);
    lambda_first_id = saved_first_id;

    if (ret_type->kind == TYPE_UNKNOWN)
    {
        error_exit(ERR_SEM_TYPE, node->line, "cannot infer return type of lambda");
    }
    node->as.lambda.ret_type = ret_type;

    Type *fn_type = type_func(param_types, (int)param_count, ret_type);
    free(param_types);
    if (!fn_type)
    {
        error_exit(ERR_INTERNAL, node->line, "out of memory");
    }

    return fn_type;
}

/*
 * Declared later in code, but initialization is needed beforehand
 * because of mutual recursion with CHECK unop and binop.
 */
static Type *check_expr(AstNode *node);

/* checks if type is number (Int or Double) */
static bool is_number(const Type *t)
{
    if (!t)
    {
        return false;
    }
    return t->kind == TYPE_INT || t->kind == TYPE_DOUBLE;
}

/*
 * Check type of unary operators (+, -).
 * Operand must be number, result keeps its type.
 */
static Type *check_unop(AstNode *node)
{
    Type *op_type = check_expr(node->as.unop.operand);
    TokenType op = node->as.unop.op;

    /* logical negation, requires Boolean operand (BOOLTHEN EXT.) */
    if (op == TOKEN_NOT)
    {
        if (op_type->kind != TYPE_BOOL)
        {
            error_exit(ERR_SEM_TYPE, node->line, "unary operator '!' requires Boolean operand");
        }
        return op_type;
    }

    if (op != TOKEN_PLUS && op != TOKEN_MINUS)
    {
        error_exit(ERR_INTERNAL, node->line, "unknown unary operator");
    }

    if (!is_number(op_type))
    {
        /* unary +/- only on numbers => error 6 */
        error_exit(ERR_SEM_TYPE, node->line, "unary operator requires Int or Double");
    }

    return op_type;
}

/*
 * Type check of binary operators (inspired by IFJ lect.: E -> E1 op E2).
 * Solves implicit conversion Int -> Double for mixed operands (int -> real).
 */
static Type *check_binop(AstNode *node)
{
    /* evaluate left (type of E1) and right (type ofE2) subtrees */
    Type *t1 = check_expr(node->as.binop.left);
    Type *t2 = check_expr(node->as.binop.right);
    TokenType op = node->as.binop.op;

    switch (op)
    {
    case TOKEN_PLUS:
        /* String + String concatenation */
        if (t1->kind == TYPE_STRING && t2->kind == TYPE_STRING)
        {
            return type_basic(TYPE_STRING);
        }
        /* not two strings = arithmetic plus */
        /* fall through */
    case TOKEN_MINUS:
    case TOKEN_MUL:
    case TOKEN_DIV:
        if (!is_number(t1) || !is_number(t2))
        {
            error_exit(ERR_SEM_TYPE, node->line, "arithmetic operator requires numeric operands");
        }

        /* if E1.type == E2.type then E.type := E1.type else E.type := Double */
        if (t1->kind == t2->kind)
        {
            return t1;
        }
        else
        {
            /* implicit conversion */
            return type_basic(TYPE_DOUBLE);
        }

    case TOKEN_LESS_THAN:
    case TOKEN_LESS_OR_EQUAL:
    case TOKEN_GREATER_THAN:
    case TOKEN_GREATER_OR_EQUAL:
        /* relational operators: both numbers or both Strings */
        if (is_number(t1) && is_number(t2))
        {
            return type_basic(TYPE_BOOL);
        }
        if (t1->kind == TYPE_STRING && t2->kind == TYPE_STRING)
        {
            return type_basic(TYPE_BOOL);
        }
        error_exit(ERR_SEM_TYPE, node->line, "invalid operand types for relational operator");
        return NULL;

    case TOKEN_EQUAL:
    case TOKEN_NOT_EQUAL:
        /* both op are number or same type */
        if ((is_number(t1) && is_number(t2)) || type_equal(t1, t2))
        {
            return type_basic(TYPE_BOOL);
        }
        error_exit(ERR_SEM_TYPE, node->line, "cannot compare incompatible types");
        return NULL;

    case TOKEN_AND:
    case TOKEN_OR:
        /* short-circuit logical op. require Boolean operands => error 6 */
        if (t1->kind != TYPE_BOOL || t2->kind != TYPE_BOOL)
        {
            error_exit(ERR_SEM_TYPE, node->line, "logical operators '&&' and '||' require Boolean operands");
        }
        return type_basic(TYPE_BOOL);

    default:
        error_exit(ERR_INTERNAL, node->line, "unknown binary operator");
        return NULL;
    }
}

/*
 * Check of calling functions (section 2.3):
 * - evaluates callee expression (function in B0 or variable with function type (LAMBDAS EXT.)
 * - checks count of arguments and its types, left -> right (mismatch = error 5)
 */
static Type *check_call(AstNode *node)
{
    AstNode *callee = node->as.call.callee;
    if (!callee)
    {
        error_exit(ERR_INTERNAL, node->line, "missing callee in function call");
    }

    /* find callee in TS and get its type (calee undefined = error 3) */
    Type *fn_type = check_expr(callee);
    if (fn_type->kind != TYPE_FUNC)
    {
        /* calling non-function variable => error 6 */
        error_exit(ERR_SEM_TYPE, node->line, "called expression is not a function");
    }

    /* argument count !=function signature in TS => error 5 */
    size_t arg_count = node->as.call.args.count;
    if (arg_count != (size_t)fn_type->param_count)
    {
        error_exit(ERR_SEM_ARGS, node->line, "wrong number of arguments in function call");
    }

    /* evaluating args and checking compatibility */
    for (size_t i = 0; i < arg_count; i++)
    {
        AstNode *arg_node = node->as.call.args.items[i];
        Type *arg_type = check_expr(arg_node);
        Type *param_type = fn_type->params[i];

        /* TYPE_UNKNOWN param of built-in functions can accept any type */
        if (param_type->kind != TYPE_UNKNOWN)
        {
            if (!type_assignable(param_type, arg_type))
            {
                error_exit(ERR_SEM_ARGS, node->line, "incompatible type of argument %zu", i + 1);
            }
        }
    }

    return fn_type->ret;
}

/*
 * Value members are accessed trough dot notation expr.id (section 5.4):
 * check target expression type, return result type of built-in member.
 */
static Type *check_member(AstNode *node)
{
    AstNode *target = node->as.member.target;
    const char *mem_name = node->as.member.member_name;

    Type *target_type = check_expr(target);

    /* value members dont have params, and are accessed without brackets */
    if (node->as.member.is_call)
    {
        error_exit(ERR_SEM_TYPE, node->line, "member '%s' cannot be called with brackets", mem_name);
    }

    /* .toString is supported on every value type -> String */
    if (strcmp(mem_name, "toString") == 0)
    {
        return type_basic(TYPE_STRING);
    }

    /* .toInt and .floor require Double target */
    if (strcmp(mem_name, "toInt") == 0)
    {
        if (target_type->kind != TYPE_DOUBLE)
        {
            error_exit(ERR_SEM_TYPE, node->line, "member 'toInt' can be used only on Double");
        }
        return type_basic(TYPE_INT);
    }

    if (strcmp(mem_name, "floor") == 0)
    {
        if (target_type->kind != TYPE_DOUBLE)
        {
            error_exit(ERR_SEM_TYPE, node->line, "member 'floor' can be used only on Double");
        }
        return type_basic(TYPE_DOUBLE);
    }

    /* .length requires String target -> Int */
    if (strcmp(mem_name, "length") == 0)
    {
        if (target_type->kind != TYPE_STRING)
        {
            error_exit(ERR_SEM_TYPE, node->line, "member 'length' can only be used on String");
        }
        return type_basic(TYPE_INT);
    }

    /* unknown member name => error 3 */
    error_exit(ERR_SEM_UNDEF, node->line, "undefined member '%s'", mem_name);
    return NULL;
}

/* Checks 'if' expression (IFJ lecture: if <cond> then <expr1> else <expr2>, spec 5.3) */
static Type *check_if_expr(AstNode *node)
{
    AstNode *cond = node->as.if_stmt.cond;
    AstNode *then_b = node->as.if_stmt.then_b;
    AstNode *else_b = node->as.if_stmt.else_b;

    /* 'else' branch is mandatory in 'if' expression => error 2 */
    if (else_b == NULL)
    {
        error_exit(ERR_SYNTAX, node->line, "'if' expression must have 'else' branch");
    }

    /* condition must be Boolean, otherwise error 6 */
    Type *cond_type = check_expr(cond);
    if (cond_type->kind != TYPE_BOOL)
    {
        error_exit(ERR_SEM_TYPE, node->line, "condition in 'if' must be Boolean");
    }

    check_block(then_b);
    check_block(else_b);

    /* synthesized type E.type from branches */
    Type *then_type = then_b->type;
    Type *else_type = else_b->type;

    if (type_equal(then_type, else_type))
    {
        return then_type;
    }
    else if (is_number(then_type) && is_number(else_type))
    {
        /* Int and Double => implicit conversion to Double */
        return type_basic(TYPE_DOUBLE);
    }
    else
    {
        error_exit(ERR_SEM_TYPE, node->line, "branches of 'if' expression have incompatible types");
    }

    return NULL;
}

/*
 * Type checking of expressions (synthetic attribute = E.type in AST).
 * After finding type of an expression it saves it into node.
 */
static Type *check_expr(AstNode *node)
{
    if (!node)
    {
        return NULL;
    }

    Type *expr_type = NULL;

    switch (node->kind)
    {
    case NODE_INT_LIT:
        expr_type = type_basic(TYPE_INT);
        break;
    case NODE_DOUBLE_LIT:
        expr_type = type_basic(TYPE_DOUBLE);
        break;
    case NODE_STRING_LIT:
        expr_type = type_basic(TYPE_STRING);
        break;
    case NODE_UNIT_LIT:
        expr_type = type_basic(TYPE_UNIT);
        break;
    case NODE_BOOL_LIT:
        expr_type = type_basic(TYPE_BOOL);
        break;
    case NODE_VAR:
        expr_type = check_var(node);
        break;
    case NODE_UNOP:
        expr_type = check_unop(node);
        break;
    case NODE_BINOP:
        expr_type = check_binop(node);
        break;
    case NODE_CALL:
        expr_type = check_call(node);
        break;
    case NODE_MEMBER:
        expr_type = check_member(node);
        break;
    case NODE_LAMBDA:
        expr_type = check_lambda(node);
        break;
    case NODE_IF:
        expr_type = check_if_expr(node);
        break;
    default:
        error_exit(ERR_INTERNAL, node->line, "unknown expression node");
    }

    node->type = expr_type;
    return expr_type;
}

/*
 * Var definition (val/var) in current block (section 2.2):
 * - check redefinition in current block (= error 4)
 * - evaluate initializer first (var is not visible inside own init)
 * - derives type if not specified. checks compatibility (= error 6)
 */
static void check_var_def(AstNode *node)
{
    const char *var_name = node->as.var_def.name;
    Type *decl_type = node->as.var_def.declared;

    AstNode *init_node = node->as.var_def.init;
    Type *init_type = check_expr(init_node);

    /* same definition in one block => error 4 (not in subblock) */
    if (scope_find_current(scopes, var_name) != NULL)
    {
        error_exit(ERR_SEM_REDEF, node->line, "variable '%s' is already defined in this block", var_name);
    }

    Type *var_type = NULL;
    if (decl_type == NULL)
    {
        /* named function cannot be assigned without explicit type => error 6 */
        if (init_node->kind == NODE_VAR && init_node->as.var.sym->is_function)
        {
            error_exit(ERR_SEM_TYPE, node->line, "variable initialized with function '%s' must have explicit type",
                       init_node->as.var.name);
        }

        /* no type => static type infer from initializer */
        if (init_type->kind == TYPE_UNKNOWN)
        {
            error_exit(ERR_SEM_TYPE, node->line, "cannot infer type of variable '%s'", var_name);
        }
        var_type = init_type;
    }
    else
    {
        /* explicit type annotation => check compatibility (including Int -> Double)
         * not compatible => error 6
         */
        if (!type_assignable(decl_type, init_type))
        {
            error_exit(ERR_SEM_TYPE, node->line, "incompatible type in initialization of '%s'", var_name);
        }
        var_type = decl_type;
    }

    SymData data;
    memset(&data, 0, sizeof(SymData));
    data.is_function = false;
    data.type = var_type;
    data.defined = true;
    data.is_mutable = node->as.var_def.is_var;

    if (!scope_insert(scopes, var_name, &data))
    {
        error_exit(ERR_INTERNAL, node->line, "out of memory");
    }

    node->as.var_def.sym = scope_find_current(scopes, var_name);
    node->type = type_basic(TYPE_UNIT);
}

/*
 * Assignment statement (id = expr) (section 2.2):
 * - left side must be already defined as mutable variable 'var' (error 3 / error 7)
 * - right side expression must have type compatible with variable type (error 6)
 */
static void check_assign(AstNode *node)
{
    const char *var_name = node->as.assign.name;

    SymData *sym = scope_find(scopes, var_name);
    if (sym == NULL)
    {
        error_exit(ERR_SEM_UNDEF, node->line, "variable '%s' is not defined", var_name);
    }

    if (sym->is_function || !sym->is_mutable)
    {
        error_exit(ERR_SEM_IMMUT, node->line, "cannot assign to immutable symbol '%s'", var_name);
    }

    Type *val_type = check_expr(node->as.assign.value);
    if (!type_assignable(sym->type, val_type))
    {
        error_exit(ERR_SEM_TYPE, node->line, "incompatible type in assignment to '%s'", var_name);
    }

    node->as.assign.sym = sym;
    node->type = type_basic(TYPE_UNIT);
}

/* Check 'if' statement (if <cond> then <stat1> else <stat2>) */
static void check_if(AstNode *node)
{
    AstNode *cond = node->as.if_stmt.cond;
    AstNode *then_b = node->as.if_stmt.then_b;
    AstNode *else_b = node->as.if_stmt.else_b;

    /* condition not boolean => error 6 */
    Type *cond_type = check_expr(cond);
    if (cond_type->kind != TYPE_BOOL)
    {
        error_exit(ERR_SEM_TYPE, node->line, "condition in 'if' must be Boolean");
    }

    /* each branch has its block scope */
    check_block(then_b);
    if (else_b != NULL)
    {
        check_block(else_b);
    }

    node->type = type_basic(TYPE_UNIT);
}

/* Checks 'while' loop ( while <cond> do <stat>) */
static void check_while(AstNode *node)
{
    AstNode *cond = node->as.while_stmt.cond;
    AstNode *body = node->as.while_stmt.body;

    /* condition not boolean => error 6 */
    Type *cond_type = check_expr(cond);
    if (cond_type->kind != TYPE_BOOL)
    {
        error_exit(ERR_SEM_TYPE, node->line, "condition in 'while' must be Boolean");
    }

    check_block(body);
    node->type = type_basic(TYPE_UNIT);
}

/* Checks 'return' statement, matches value type with function header */
static void check_return(AstNode *node)
{
    /* return is not allowed inside lambda => error 10 */
    if (lambda_first_id >= 0)
    {
        error_exit(ERR_SEM_OTHER, node->line, "'return' is not allowed in lambda");
    }

    AstNode *val_node = node->as.ret.value;
    Type *ret_type = current_func->as.func.ret_type;

    /* function that has 'return' must have explicit return type in header => error 6 */
    if (ret_type == NULL)
    {
        error_exit(ERR_SEM_TYPE, node->line, "function with 'return' must have explicit return type");
    }

    if (val_node == NULL)
    {
        /* just 'return' is allowed only in Unit functions */
        if (ret_type->kind != TYPE_UNIT)
        {
            error_exit(ERR_SEM_TYPE, node->line, "'return' without value is only allowed in Unit function");
        }
    }
    else
    {
        Type *val_type = check_expr(val_node);

        /* Unit function´s returned value is evaluated and deleted (spec 2.3) */
        if (ret_type->kind != TYPE_UNIT)
        {
            if (!type_assignable(ret_type, val_type))
            {
                error_exit(ERR_SEM_TYPE, node->line, "incompatible return value type");
            }
        }
    }

    node->type = type_basic(TYPE_UNIT);
}

/*
 * Checks one statement in a block.
 * Include single expressions such as last lines of functions as valid statement.
 */
static void check_stmt(AstNode *node)
{
    if (!node)
    {
        return;
    }

    switch (node->kind)
    {
    case NODE_VAR_DEF:
        check_var_def(node);
        break;
    case NODE_ASSIGN:
        check_assign(node);
        break;
    case NODE_IF:
        if (node->as.if_stmt.is_expr)
        {
            check_expr(node);
        }
        else
        {
            check_if(node);
        }
        break;
    case NODE_WHILE:
        check_while(node);
        break;
    case NODE_RETURN:
        check_return(node);
        break;
    default:
        check_expr(node);
        break;
    }
}

/*
 * Helper function for going through statements of a body (NODE_BLOCK / single expression).
 */
static void check_body_stmts(AstNode *body)
{
    if (!body)
    {
        return;
    }

    if (body->kind == NODE_BLOCK)
    {
        size_t stmt_count = body->as.block.count;
        for (size_t i = 0; i < stmt_count; i++)
        {
            AstNode *stmt = body->as.block.items[i];
            check_stmt(stmt);
        }

        /* block result = type of its last statement */
        if (stmt_count > 0)
        {
            AstNode *last_stmt = body->as.block.items[stmt_count - 1];
            body->type = last_stmt->type;
        }
        else
        {
            body->type = type_basic(TYPE_UNIT);
        }
    }
    else
    {
        /* one line function/branch body = one statement */
        check_stmt(body);
    }
}

/*
 * Enter new nested block (B2,... when  if / while), check its statements
 * and leaves the block (Pop).
 */
static void check_block(AstNode *body)
{
    if (!scope_push(scopes))
    {
        error_exit(ERR_INTERNAL, body->line, "out of memory");
    }

    check_body_stmts(body);

    scope_pop(scopes);
}

/* Helper function: all execution paths in body end with 'return' = return true*/
static bool ends_with_return(AstNode *body)
{
    if (!body)
    {
        /* missing 'else' branch in BOOLTHEN = does not return (acts like blank)*/
        return false;
    }

    AstNode *last_stmt = body;
    if (body->kind == NODE_BLOCK)
    {
        size_t stmt_count = body->as.block.count;
        if (stmt_count == 0)
        {
            return false;
        }
        last_stmt = body->as.block.items[stmt_count - 1];
    }

    if (last_stmt->kind == NODE_RETURN)
    {
        return true;
    }

    /* block ends with 'if' = both branches must end with 'return' (recursively) */
    if (last_stmt->kind == NODE_IF)
    {
        AstNode *then_b = last_stmt->as.if_stmt.then_b;
        AstNode *else_b = last_stmt->as.if_stmt.else_b;
        return ends_with_return(then_b) && ends_with_return(else_b);
    }

    return false;
}

/*
 * Checks if the synth. result type of function body (body->type)
 * is compatible with explicit return type in function header.
 */
static void check_body_result(AstNode *func)
{
    Type *ret_type = func->as.func.ret_type;

    /* functions without explicit return type, covered by pass 2 */
    if (ret_type == NULL)
    {
        return;
    }

    /* explicit Unit function = result value is thrown away (spec 2.1) */
    if (ret_type->kind == TYPE_UNIT)
    {
        return;
    }

    AstNode *body = func->as.func.body;

    /* all paths end with 'return' = types were already checked in check_return */
    if (ends_with_return(body))
    {
        return;
    }

    AstNode *last_stmt = body;
    if (body->kind == NODE_BLOCK)
    {
        size_t stmt_count = body->as.block.count;
        if (stmt_count > 0)
        {
            last_stmt = body->as.block.items[stmt_count - 1];
        }
    }

    /* non-Unit function can end with 'if', when all branches return => error 6 */
    if (last_stmt->kind == NODE_IF)
    {
        error_exit(ERR_SEM_TYPE, last_stmt->line, "function can end with 'if' only when all branches return");
    }

    if (!type_assignable(ret_type, body->type))
    {
        error_exit(ERR_SEM_TYPE, func->line, "result of function '%s' does not match its return type",
                   func->as.func.name);
    }
}

/* Helper function: returns true if branch (and nested 'if' at its end) has Unit result */
static bool is_branch_unit(AstNode *branch)
{
    if (!branch)
    {
        /* missing 'else' in BOOLTHEN acts as blank => type is Unit */
        return true;
    }

    AstNode *last_stmt = branch;
    if (branch->kind == NODE_BLOCK)
    {
        size_t stmt_count = branch->as.block.count;
        if (stmt_count > 0)
        {
            last_stmt = branch->as.block.items[stmt_count - 1];
        }
    }

    /* branch ends with another 'if' => check both branches recursively */
    if (last_stmt->kind == NODE_IF)
    {
        AstNode *then_b = last_stmt->as.if_stmt.then_b;
        AstNode *else_b = last_stmt->as.if_stmt.else_b;
        return is_branch_unit(then_b) && is_branch_unit(else_b);
    }

    return branch->type->kind == TYPE_UNIT;
}

/*
 * Deduces return type of function without explicit type in header from body->type
 * and updates its record in TS (B0).
 */
static void infer_return_type(AstNode *func)
{
    AstNode *body = func->as.func.body;
    Type *res_type = body->type;

    AstNode *last_stmt = body;
    if (body->kind == NODE_BLOCK)
    {
        size_t stmt_count = body->as.block.count;
        if (stmt_count > 0)
        {
            last_stmt = body->as.block.items[stmt_count - 1];
        }
    }

    /* function without return type ends with 'if' only if all branches are Unit (rule 3) */
    if (last_stmt->kind == NODE_IF)
    {
        if (!is_branch_unit(body))
        {
            error_exit(ERR_SEM_TYPE, func->line, "cannot infer return type of '%s' ('if' branches are not Unit)",
                       func->as.func.name);
        }
        res_type = type_basic(TYPE_UNIT);
    }

    if (res_type->kind == TYPE_UNKNOWN)
    {
        error_exit(ERR_SEM_TYPE, func->line, "cannot infer return type of function '%s'", func->as.func.name);
    }

    /* save deduced return type to AST node (codegen), to TS record in B0 */
    func->as.func.ret_type = res_type;
    func->as.func.sym->type->ret = res_type;

    /* entry function @main must return Unit => error 6 */
    if (func->as.func.is_main && res_type->kind != TYPE_UNIT)
    {
        error_exit(ERR_SEM_TYPE, func->line, "@main function must return Unit");
    }
}

/*
 * Checks function definition (via B1 on TS stack):
 * - inserts formal params as immutable local variables (bcs of IFJ26 spec 2.3)
 * - checks function body in its own nested block B2 (for shadowing params)
 */
static void check_function(AstNode *func)
{
    current_func = func;

    /* open block B1 for function parameters */
    if (!scope_push(scopes))
    {
        error_exit(ERR_INTERNAL, func->line, "out of memory");
    }

    size_t param_count = func->as.func.params.count;
    for (size_t i = 0; i < param_count; i++)
    {
        AstNode *param_node = func->as.func.params.items[i];
        const char *param_name = param_node->as.param.name;

        /* two parameters with the same name => error 4 */
        if (scope_find_current(scopes, param_name) != NULL)
        {
            error_exit(ERR_SEM_REDEF, param_node->line, "parameter '%s' is already defined", param_name);
        }

        /* symbol data for TS (params act as values => is_mutable = false) */
        SymData data;
        memset(&data, 0, sizeof(SymData));
        data.is_function = false;
        data.type = param_node->as.param.type;
        data.defined = true;
        data.is_mutable = false;

        if (!scope_insert(scopes, param_name, &data))
        {
            error_exit(ERR_INTERNAL, param_node->line, "out of memory");
        }

        param_node->as.param.sym = scope_find_current(scopes, param_name);
    }

    /* check function body in nested block B2 (shadowing params) */
    check_block(func->as.func.body);

    /* without explicit return type => deduce it now, else check against header */
    if (func->as.func.ret_type == NULL)
    {
        infer_return_type(func);
    }
    else
    {
        check_body_result(func);
    }

    /* leaves block B1*/
    scope_pop(scopes);
    current_func = NULL;
}

/*------------------------------------------------------------------------------------------------------------------
 * Pass 3 implementation: check bodies of functions (var declaration, types with Int->Double conversion)
 * Set type and symbol to AST. For functions without type = deduce type from funct body
 */
void semantic_pass_check_bodies(AstNode *program)
{
    (void)program;

    for (size_t i = 0; i < check_order_count; i++)
    {
        AstNode *item = check_order[i];
        check_function(item);
    }
}

void semantic_analyze(AstNode *program)
{
    if (!program)
    {
        return;
    }

    scopes = scope_init();
    if (!scopes)
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }

    /* open main block (B0) for global functions */
    if (!scope_push(scopes))
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }

    semantic_pass_register_funcs(program);
    semantic_pass_infer_types(program);
    semantic_pass_check_bodies(program);
}

void semantic_free(void)
{
    if (scopes != NULL)
    {
        scope_free(scopes);
        scopes = NULL;
    }
    free(check_order);
    check_order = NULL;
    check_order_count = 0;
}