/**
 * Project: IFJ26
 *
 * @file parser.c
 * @author Daniel Forman
 * @brief Recursive descent parser for IFJ26 programs and statements.
 */

#include "parser.h"
#include "error.h"
#include "expr.h"
#include "scanner.h"
#include <stdlib.h>
#include <string.h>

/** @brief Current token read from the scanner. */
static Token current_token;

/** @brief Previous token type, used to detect when a statement ends right after a block DEDENT. */
static TokenType prev_token_type = TOKEN_EOF;

/** @brief >0 inside a single-line `if ... then stmt`, where `else` can end the statement. */
static int inline_then_depth = 0;

static AstNode *parse_stmt(void);
static AstNode *parse_block(void);
static AstNode *parse_if(bool is_expr);

/**
 * @brief Moves to the next token from the scanner and remembers the previous token type.
 */
static void next_tok(void)
{
    prev_token_type = current_token.type;
    current_token = scanner_next();
}

/**
 * @brief Parses an expression starting at current_token and moves to the token after it.
 *
 * @return AST node for the parsed expression.
 */
static AstNode *parse_expression(void)
{
    if (current_token.type == TOKEN_KW_IF)
    {
        return parse_if(true);
    }

    AstNode *expr = parse_expr_from(current_token);

    prev_token_type = current_token.type;
    current_token = expr_next_token();
    return expr;
}

/**
 * @brief Skips all consecutive end-of-line tokens.
 */
static void skip_eols(void)
{
    while (current_token.type == TOKEN_EOL)
    {
        next_tok();
    }
}

/**
 * @brief Consumes current_token if it matches the given type.
 *
 * @param type Token type to match.
 * @return true if matched and consumed, false otherwise.
 */
static bool accept(TokenType type)
{
    if (current_token.type == type)
    {
        next_tok();
        return true;
    }
    return false;
}

/**
 * @brief Matches a contextual keyword (like to, until, by) that the scanner returns as an ID.
 *
 * @param kw Expected keyword string.
 * @return true if matched and consumed, false otherwise.
 */
static bool accept_contextual_kw(const char *kw)
{
    if (current_token.type == TOKEN_ID && current_token.value.s != NULL && strcmp(current_token.value.s, kw) == 0)
    {
        free(current_token.value.s);
        next_tok();
        return true;
    }
    return false;
}

/**
 * @brief Checks that current_token has the expected type and consumes it, otherwise exits with syntax error.
 *
 * @param type Expected token type.
 * @param msg Text describing what was expected.
 */
static void expect(TokenType type, const char *msg)
{
    if (current_token.type != type)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Syntax error - expected: %s", msg);
    }
    next_tok();
}

/**
 * @brief Checks that a statement ends properly (EOL, ';', DEDENT, EOF, or inline 'else').
 */
static void expect_stmt_end(void)
{
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON)
    {
        next_tok();
        skip_eols();
    }
    else if (current_token.type == TOKEN_KW_ELSE && inline_then_depth > 0)
    {
        /* ok for inline `if c then stmt else stmt` */
    }
    else if (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF && prev_token_type != TOKEN_DEDENT)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Missing EOL or semicolon");
    }
}

/**
 * @brief Parses basic types and function types like (Int, Int) => Int.
 *
 * @return Parsed Type pointer.
 */
static Type *parse_type(void)
{
    if (current_token.type == TOKEN_BRACKET_LEFT)
    {
        int line = current_token.line;
        next_tok();

        Type **params = NULL;
        int count = 0;
        int cap = 0;

        if (current_token.type != TOKEN_BRACKET_RIGHT)
        {
            do
            {
                if (count == cap)
                {
                    cap = (cap == 0) ? 4 : cap * 2;
                    Type **tmp = realloc(params, (size_t)cap * sizeof(Type *));
                    if (!tmp)
                    {
                        free(params);
                        error_exit(ERR_INTERNAL, line, "Malloc failed");
                    }
                    params = tmp;
                }
                params[count++] = parse_type();
            } while (accept(TOKEN_COMMA));
        }
        expect(TOKEN_BRACKET_RIGHT, "')' in type");

        if (accept(TOKEN_LAMBDA_ARROW))
        {
            Type *ret = parse_type();
            Type *fn_type = type_func(params, count, ret);
            free(params);
            return fn_type;
        }

        if (count == 1)
        {
            Type *inner = params[0];
            free(params);
            return inner;
        }
        free(params);
        error_exit(ERR_SYNTAX, line, "Expected '=>' in function type");
    }

    Type *parsed_type = NULL;

    if (current_token.type == TOKEN_KW_BOOLEAN ||
        (current_token.type == TOKEN_ID && current_token.value.s && strcmp(current_token.value.s, "Boolean") == 0))
    {
        parsed_type = type_basic(TYPE_BOOL);
        if (current_token.type == TOKEN_ID)
        {
            free(current_token.value.s);
        }
        next_tok();
    }
    else if (current_token.type == TOKEN_KW_DOUBLE ||
             (current_token.type == TOKEN_ID && current_token.value.s && strcmp(current_token.value.s, "Double") == 0))
    {
        parsed_type = type_basic(TYPE_DOUBLE);
        if (current_token.type == TOKEN_ID)
        {
            free(current_token.value.s);
        }
        next_tok();
    }
    else if (current_token.type == TOKEN_KW_INT ||
             (current_token.type == TOKEN_ID && current_token.value.s && strcmp(current_token.value.s, "Int") == 0))
    {
        parsed_type = type_basic(TYPE_INT);
        if (current_token.type == TOKEN_ID)
        {
            free(current_token.value.s);
        }
        next_tok();
    }
    else if (current_token.type == TOKEN_KW_STRING ||
             (current_token.type == TOKEN_ID && current_token.value.s && strcmp(current_token.value.s, "String") == 0))
    {
        parsed_type = type_basic(TYPE_STRING);
        if (current_token.type == TOKEN_ID)
        {
            free(current_token.value.s);
        }
        next_tok();
    }
    else if (current_token.type == TOKEN_KW_UNIT ||
             (current_token.type == TOKEN_ID && current_token.value.s && strcmp(current_token.value.s, "Unit") == 0))
    {
        parsed_type = type_basic(TYPE_UNIT);
        if (current_token.type == TOKEN_ID)
        {
            free(current_token.value.s);
        }
        next_tok();
    }
    else
    {
        error_exit(ERR_SYNTAX, current_token.line, "Invalid type identifier");
    }

    if (accept(TOKEN_LAMBDA_ARROW))
    {
        Type **params = malloc(sizeof(Type *));
        if (!params)
        {
            error_exit(ERR_INTERNAL, current_token.line, "Malloc failed");
        }
        params[0] = parsed_type;
        Type *ret = parse_type();
        Type *fn_type = type_func(params, 1, ret);
        free(params);
        return fn_type;
    }

    return parsed_type;
}

/**
 * @brief Parses either an indented block (after EOL) or a single statement on the same line.
 *
 * @return Block or statement AST node.
 */
static AstNode *parse_block_or_stmt(void)
{
    if (current_token.type == TOKEN_EOL)
    {
        skip_eols();
        return parse_block();
    }
    else
    {
        return parse_stmt();
    }
}

/**
 * @brief Parses an indented block of statements (INDENT ... DEDENT).
 *
 * @return NODE_BLOCK AST node.
 */
static AstNode *parse_block(void)
{
    int start_line = current_token.line;
    expect(TOKEN_INDENT, "indented block");

    AstNode *block_node = ast_new(NODE_BLOCK, start_line);
    if (!block_node)
    {
        error_exit(ERR_INTERNAL, start_line, "Malloc failed for block");
    }
    nodelist_init(&block_node->as.block);

    skip_eols();
    while (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
    {
        AstNode *statement = parse_stmt();
        if (!nodelist_push(&block_node->as.block, statement))
        {
            error_exit(ERR_INTERNAL, current_token.line, "List allocation error");
        }
        skip_eols();
    }

    if (current_token.type != TOKEN_EOF)
    {
        expect(TOKEN_DEDENT, "dedent at block end");
    }
    return block_node;
}

/**
 * @brief Parses a `val` or `var` variable definition.
 *
 * @return NODE_VAR_DEF AST node.
 */
static AstNode *parse_var_def(void)
{
    int var_line = current_token.line;
    bool is_mutable = (current_token.type == TOKEN_KW_VAR);
    next_tok();

    if (current_token.type != TOKEN_ID)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Variable name expected");
    }
    char *v_name = current_token.value.s;
    next_tok();

    Type *decl_type = NULL;
    if (accept(TOKEN_COLON))
    {
        decl_type = parse_type();
    }

    expect(TOKEN_ASSIGN, "'=' in variable definition");
    AstNode *init_expr = parse_expression();

    AstNode *var_node = ast_new(NODE_VAR_DEF, var_line);
    if (!var_node)
    {
        error_exit(ERR_INTERNAL, var_line, "Malloc failed");
    }
    var_node->as.var_def.name = v_name;
    var_node->as.var_def.is_var = is_mutable;
    var_node->as.var_def.declared = decl_type;
    var_node->as.var_def.init = init_expr;

    expect_stmt_end();
    return var_node;
}

/**
 * @brief Parses `if ... then ... [else ...]`, either as a statement or an expression.
 *
 * @param is_expr true for an if-expression, false for an if-statement.
 * @return NODE_IF AST node.
 */
static AstNode *parse_if(bool is_expr)
{
    int if_line = current_token.line;
    expect(TOKEN_KW_IF, "'if'");

    AstNode *condition = parse_expression();
    expect(TOKEN_KW_THEN, "'then'");

    AstNode *then_branch = NULL;
    if (current_token.type == TOKEN_EOL)
    {
        skip_eols();
        then_branch = parse_block();
    }
    else if (is_expr)
    {
        then_branch = parse_expression();
    }
    else
    {
        inline_then_depth++;
        then_branch = parse_stmt();
        inline_then_depth--;
    }

    AstNode *else_branch = NULL;
    skip_eols();
    if (accept(TOKEN_KW_ELSE))
    {
        if (current_token.type == TOKEN_KW_IF)
        {
            else_branch = parse_if(is_expr);
        }
        else if (current_token.type == TOKEN_EOL)
        {
            skip_eols();
            else_branch = parse_block();
        }
        else
        {
            else_branch = is_expr ? parse_expression() : parse_stmt();
        }
    }

    AstNode *if_node = ast_new(NODE_IF, if_line);
    if (!if_node)
    {
        error_exit(ERR_INTERNAL, if_line, "Malloc failed");
    }
    if_node->as.if_stmt.cond = condition;
    if_node->as.if_stmt.then_b = then_branch;
    if_node->as.if_stmt.else_b = else_branch;
    if_node->as.if_stmt.is_expr = is_expr;

    return if_node;
}

/**
 * @brief Parses a `while ... do ...` loop.
 *
 * @return NODE_WHILE AST node.
 */
static AstNode *parse_while(void)
{
    int w_line = current_token.line;
    expect(TOKEN_KW_WHILE, "'while'");

    AstNode *w_cond = parse_expression();
    expect(TOKEN_KW_DO, "'do'");

    AstNode *w_body = parse_block_or_stmt();

    AstNode *w_node = ast_new(NODE_WHILE, w_line);
    if (!w_node)
    {
        error_exit(ERR_INTERNAL, w_line, "Malloc failed");
    }
    w_node->as.while_stmt.cond = w_cond;
    w_node->as.while_stmt.body = w_body;

    return w_node;
}

/**
 * @brief Parses a `for` loop with ranges (to/until/by) or iterable and optional guards.
 *
 * @return NODE_FOR AST node.
 */
static AstNode *parse_for(void)
{
    int f_line = current_token.line;
    expect(TOKEN_KW_FOR, "'for'");

    bool has_parens = accept(TOKEN_BRACKET_LEFT);
    skip_eols();
    bool has_indent = accept(TOKEN_INDENT);
    skip_eols();

    if (!has_parens && accept(TOKEN_BRACKET_LEFT))
    {
        has_parens = true;
        skip_eols();
    }

    char *iter_name = NULL;
    if (current_token.type == TOKEN_ID)
    {
        iter_name = current_token.value.s;
        next_tok();
    }
    else if (scanner_peek().type == TOKEN_ARROW_LEFT)
    {
        iter_name = malloc(2);
        if (!iter_name)
        {
            error_exit(ERR_INTERNAL, current_token.line, "Malloc failed");
        }
        iter_name[0] = '_';
        iter_name[1] = '\0';
        next_tok();
    }
    else
    {
        error_exit(ERR_SYNTAX, current_token.line, "Loop variable name expected");
    }

    expect(TOKEN_ARROW_LEFT, "'<-' in for loop");

    AstNode *first_expr = parse_expression();
    AstNode *iterable_expr = NULL;
    AstNode *from_expr = NULL;
    AstNode *to_expr = NULL;
    AstNode *step_expr = NULL;
    bool inclusive_flag = true;

    if (accept_contextual_kw("to"))
    {
        inclusive_flag = true;
        from_expr = first_expr;
        to_expr = parse_expression();
        if (accept_contextual_kw("by"))
        {
            step_expr = parse_expression();
        }
    }
    else if (accept_contextual_kw("until"))
    {
        inclusive_flag = false;
        from_expr = first_expr;
        to_expr = parse_expression();
        if (accept_contextual_kw("by"))
        {
            step_expr = parse_expression();
        }
    }
    else
    {
        iterable_expr = first_expr;
    }

    AstNode *f_node = ast_new(NODE_FOR, f_line);
    if (!f_node)
    {
        error_exit(ERR_INTERNAL, f_line, "Malloc failed");
    }
    nodelist_init(&f_node->as.for_stmt.guards);

    while (true)
    {
        skip_eols();
        if (accept(TOKEN_KW_IF))
        {
            AstNode *guard_cond = parse_expression();
            if (!nodelist_push(&f_node->as.for_stmt.guards, guard_cond))
            {
                error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
            }
        }
        else
        {
            break;
        }
    }

    skip_eols();
    if (has_indent)
    {
        accept(TOKEN_DEDENT);
        skip_eols();
    }
    if (has_parens)
    {
        expect(TOKEN_BRACKET_RIGHT, "')' in for loop");
        skip_eols();
    }
    if (has_indent)
    {
        accept(TOKEN_DEDENT);
        skip_eols();
    }

    expect(TOKEN_KW_DO, "'do' in for loop");
    AstNode *f_body = parse_block_or_stmt();

    f_node->as.for_stmt.iter_name = iter_name;
    f_node->as.for_stmt.iterable = iterable_expr;
    f_node->as.for_stmt.from = from_expr;
    f_node->as.for_stmt.to = to_expr;
    f_node->as.for_stmt.step = step_expr;
    f_node->as.for_stmt.inclusive = inclusive_flag;
    f_node->as.for_stmt.body = f_body;
    f_node->as.for_stmt.sym = NULL;

    return f_node;
}

/**
 * @brief Parses a `return` statement with an optional return value.
 *
 * @return NODE_RETURN AST node.
 */
static AstNode *parse_return(void)
{
    int ret_line = current_token.line;
    expect(TOKEN_KW_RETURN, "'return'");

    AstNode *ret_val = NULL;
    if (current_token.type != TOKEN_EOL && current_token.type != TOKEN_SEMICOLON &&
        current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF && current_token.type != TOKEN_KW_ELSE)
    {
        ret_val = parse_expression();
    }

    AstNode *r_node = ast_new(NODE_RETURN, ret_line);
    if (!r_node)
    {
        error_exit(ERR_INTERNAL, ret_line, "Malloc failed");
    }
    r_node->as.ret.value = ret_val;

    expect_stmt_end();
    return r_node;
}

/**
 * @brief Parses one statement (var/val, if, while, for, return, assignment, or expression).
 *
 * @return Statement AST node.
 */
static AstNode *parse_stmt(void)
{
    switch (current_token.type)
    {
    case TOKEN_KW_VAL:
    case TOKEN_KW_VAR:
        return parse_var_def();

    case TOKEN_KW_IF:
        return parse_if(false);

    case TOKEN_KW_WHILE:
        return parse_while();

    case TOKEN_KW_FOR:
        return parse_for();

    case TOKEN_KW_RETURN:
        return parse_return();

    case TOKEN_ID: {
        Token next_t = scanner_peek();
        if (next_t.type == TOKEN_ASSIGN)
        {
            int a_line = current_token.line;
            char *a_name = current_token.value.s;
            next_tok();
            next_tok();

            AstNode *a_val = parse_expression();
            AstNode *a_node = ast_new(NODE_ASSIGN, a_line);
            if (!a_node)
            {
                error_exit(ERR_INTERNAL, a_line, "Malloc failed");
            }
            a_node->as.assign.name = a_name;
            a_node->as.assign.value = a_val;

            expect_stmt_end();
            return a_node;
        }
        AstNode *expression = parse_expression();
        expect_stmt_end();
        return expression;
    }

    default: {
        AstNode *expression = parse_expression();
        expect_stmt_end();
        return expression;
    }
    }
}

/**
 * @brief Parses a single `name : Type` function parameter.
 *
 * @return NODE_PARAM AST node.
 */
static AstNode *parse_param(void)
{
    int param_line = current_token.line;
    if (current_token.type != TOKEN_ID)
    {
        error_exit(ERR_SYNTAX, param_line, "Parameter name missing");
    }

    char *param_name = current_token.value.s;
    next_tok();

    expect(TOKEN_COLON, "':'");
    Type *param_type = parse_type();

    AstNode *p_node = ast_new(NODE_PARAM, param_line);
    if (!p_node)
    {
        error_exit(ERR_INTERNAL, param_line, "Malloc failed");
    }

    p_node->as.param.name = param_name;
    p_node->as.param.type = param_type;

    return p_node;
}

/**
 * @brief Parses a `def` function definition, optionally marked with `@main`.
 *
 * @param is_main true if `@main` appeared right before `def`.
 * @return NODE_FUNC_DEF AST node.
 */
static AstNode *parse_func_def(bool is_main)
{
    int def_line = current_token.line;
    expect(TOKEN_KW_DEF, "'def'");

    if (current_token.type != TOKEN_ID)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Function name missing");
    }
    char *func_name = current_token.value.s;
    next_tok();

    AstNode *func_node = ast_new(NODE_FUNC_DEF, def_line);
    if (!func_node)
    {
        error_exit(ERR_INTERNAL, def_line, "Malloc failed");
    }
    nodelist_init(&func_node->as.func.params);

    expect(TOKEN_BRACKET_LEFT, "'('");
    if (current_token.type != TOKEN_BRACKET_RIGHT)
    {
        AstNode *first_param = parse_param();
        if (!nodelist_push(&func_node->as.func.params, first_param))
        {
            error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
        }

        while (accept(TOKEN_COMMA))
        {
            AstNode *next_param = parse_param();
            if (!nodelist_push(&func_node->as.func.params, next_param))
            {
                error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
            }
        }
    }
    expect(TOKEN_BRACKET_RIGHT, "')'");

    Type *returned_type = NULL;
    bool has_explicit_ret = false;

    if (accept(TOKEN_COLON))
    {
        returned_type = parse_type();
        has_explicit_ret = true;
    }

    expect(TOKEN_ASSIGN, "'='");

    AstNode *func_body = parse_block_or_stmt();

    func_node->as.func.name = func_name;
    func_node->as.func.ret_type = returned_type;
    func_node->as.func.ret_explicit = has_explicit_ret;
    func_node->as.func.is_main = is_main;
    func_node->as.func.body = func_body;

    return func_node;
}

/**
 * @brief Entry point: parses imports and top-level function definitions into an AST.
 *
 * @return Root NODE_PROGRAM AST node.
 */
AstNode *parse_program(void)
{
    next_tok();
    skip_eols();

    AstNode *root_node = ast_new(NODE_PROGRAM, current_token.line);
    if (!root_node)
    {
        error_exit(ERR_INTERNAL, current_token.line, "Malloc failed");
    }
    nodelist_init(&root_node->as.program);

    while (current_token.type == TOKEN_KW_IMPORT)
    {
        next_tok();
        while (current_token.type != TOKEN_EOL && current_token.type != TOKEN_EOF)
        {
            if (current_token.type == TOKEN_ID || current_token.type == TOKEN_STRING_LITERAL)
            {
                free(current_token.value.s);
            }
            next_tok();
        }
        skip_eols();
    }

    while (current_token.type != TOKEN_EOF)
    {
        bool main_flag = false;
        if (accept(TOKEN_MAIN))
        {
            main_flag = true;
            skip_eols();
        }

        if (current_token.type == TOKEN_KW_DEF)
        {
            AstNode *new_func = parse_func_def(main_flag);
            if (!nodelist_push(&root_node->as.program, new_func))
            {
                error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
            }
        }
        else
        {
            error_exit(ERR_SYNTAX, current_token.line, "Expected 'def'");
        }
        skip_eols();
    }

    return root_node;
}

/**
 * @brief Helper for expr.c to parse an `if` expression (saves and restores parser token state).
 *
 * @param if_tok Already consumed `if` token.
 * @param after Output for the first token right after the if-expression.
 * @return NODE_IF AST node marked as an expression.
 */
AstNode *parse_if_external(Token if_tok, Token *after)
{
    Token saved = current_token;
    TokenType saved_prev = prev_token_type;

    current_token = if_tok;
    AstNode *node = parse_if(true);

    *after = current_token;
    current_token = saved;
    prev_token_type = saved_prev;
    return node;
}

/**
 * @brief Helper for expr.c to parse a lambda after '(' (and optional first param ID) was already read.
 *
 * @param open Already consumed '(' token.
 * @param first_id Already consumed first parameter name, or NULL for `() =>`.
 * @param after Output for the first token right after the lambda.
 * @return NODE_LAMBDA AST node.
 */
AstNode *parse_lambda_external(Token open, const Token *first_id, Token *after)
{
    Token saved = current_token;
    TokenType saved_prev = prev_token_type;

    AstNode *lam = ast_new(NODE_LAMBDA, open.line);
    if (!lam)
    {
        error_exit(ERR_INTERNAL, open.line, "Malloc failed");
    }
    nodelist_init(&lam->as.lambda.params);

    next_tok();

    if (first_id != NULL)
    {
        Token id = *first_id;
        while (true)
        {
            expect(TOKEN_COLON, "':' after lambda parameter name");
            Type *type = parse_type();

            AstNode *p = ast_new(NODE_PARAM, id.line);
            if (!p)
            {
                error_exit(ERR_INTERNAL, id.line, "Malloc failed");
            }
            p->as.param.name = id.value.s;
            p->as.param.type = type;
            p->as.param.sym = NULL;
            if (!nodelist_push(&lam->as.lambda.params, p))
            {
                error_exit(ERR_INTERNAL, id.line, "List allocation error");
            }

            if (!accept(TOKEN_COMMA))
            {
                break;
            }
            if (current_token.type != TOKEN_ID)
            {
                error_exit(ERR_SYNTAX, current_token.line, "Lambda parameter name expected");
            }
            id = current_token;
            next_tok();
        }
        expect(TOKEN_BRACKET_RIGHT, "')' after lambda parameters");
    }

    expect(TOKEN_LAMBDA_ARROW, "'=>' in lambda");

    if (current_token.type == TOKEN_EOL)
    {
        skip_eols();
        lam->as.lambda.body = parse_block();
    }
    else
    {
        lam->as.lambda.body = parse_expression();
    }
    lam->as.lambda.ret_type = NULL;
    lam->as.lambda.cg_label = NULL;

    *after = current_token;
    current_token = saved;
    prev_token_type = saved_prev;
    return lam;
}