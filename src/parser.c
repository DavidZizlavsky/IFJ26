/**
 * Project: IFJ26
 *
 * @file parser.c
 * @author Daniel Forman
 * @brief Recursive descent parser for IFJ26.
 */

#include "parser.h"
#include "error.h"
#include "expr.h"
#include "scanner.h"
#include <stdlib.h>
#include <string.h>

/** @brief Current token from scanner. */
static Token current_token;

/** @brief Previous token type (for DEDENT check after blocks). */
static TokenType prev_token_type = TOKEN_EOF;

/** @brief Nesting depth for inline if-then statements. */
static int inline_then_depth = 0;

/** @brief Current parentheses nesting depth. */
static int paren_depth = 0;

/** @brief Flag set when external if/lambda ends with a block DEDENT. */
static bool external_ended_dedent = false;

static AstNode *parse_stmt(void);
static AstNode *parse_block(void);
static AstNode *parse_if(bool is_expr);

/** @brief Loads next token and updates bracket depth and previous type. */
static void next_tok(void)
{
    if (current_token.type == TOKEN_BRACKET_LEFT)
    {
        paren_depth++;
    }
    else if (current_token.type == TOKEN_BRACKET_RIGHT && paren_depth > 0)
    {
        paren_depth--;
    }
    prev_token_type = current_token.type;
    current_token = scanner_next();
}

/**
 * @brief Parses an expression from current_token and moves past it.
 * @return Expression AST node.
 */
static AstNode *parse_expression(void)
{
    if (current_token.type == TOKEN_KW_IF)
    {
        return parse_if(true);
    }

    external_ended_dedent = false;
    AstNode *expr = parse_expr_from(current_token);

    prev_token_type = external_ended_dedent ? TOKEN_DEDENT : current_token.type;
    external_ended_dedent = false;
    current_token = expr_next_token();
    return expr;
}

/** @brief Skips EOL tokens. */
static void skip_eols(void)
{
    while (current_token.type == TOKEN_EOL)
    {
        next_tok();
    }
}

/** @brief Consumes current_token if it matches type. */
static bool accept(TokenType type)
{
    if (current_token.type == type)
    {
        next_tok();
        return true;
    }
    return false;
}

/** @brief Matches contextual keywords (to, until, by) sent as TOKEN_ID. */
static bool accept_contextual_kw(const char *kw)
{
    if (current_token.type == TOKEN_ID && current_token.value.s && strcmp(current_token.value.s, kw) == 0)
    {
        free(current_token.value.s);
        next_tok();
        return true;
    }
    return false;
}

/** @brief Requires current_token to have given type, otherwise exits with syntax error. */
static void expect(TokenType type, const char *msg)
{
    if (current_token.type != type)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Syntax error - expected: %s", msg);
    }
    next_tok();
}

/** @brief Checks end of statement (EOL, ';', DEDENT, EOF, or inline else). */
static void expect_stmt_end(void)
{
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON)
    {
        next_tok();
        skip_eols();
    }
    else if (current_token.type == TOKEN_KW_ELSE && inline_then_depth > 0)
    {
        /* inline if c then stmt else stmt */
    }
    else if (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF && prev_token_type != TOKEN_DEDENT)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Missing EOL or semicolon");
    }
}

/**
 * @brief Parses basic and function types.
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

/** @brief Parses either an indented block after EOL or a single statement. */
static AstNode *parse_block_or_stmt(void)
{
    if (current_token.type == TOKEN_EOL)
    {
        if (paren_depth > 0)
        {
            error_exit(ERR_SYNTAX, current_token.line, "Block not allowed inside parentheses");
        }
        skip_eols();
        return parse_block();
    }
    else
    {
        return parse_stmt();
    }
}

/**
 * @brief Parses an indented block (INDENT ... DEDENT).
 * @return NODE_BLOCK AST node.
 */
static AstNode *parse_block(void)
{
    if (paren_depth > 0)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Block not allowed inside parentheses");
    }

    int start_line = current_token.line;
    expect(TOKEN_INDENT, "indented block");

    AstNode *block_node = ast_new(NODE_BLOCK, start_line);
    if (!block_node)
    {
        error_exit(ERR_INTERNAL, start_line, "Malloc failed");
    }
    nodelist_init(&block_node->as.block);

    skip_eols();
    while (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
    {
        AstNode *statement = parse_stmt();
        if (!nodelist_push(&block_node->as.block, statement))
        {
            error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
        }
        skip_eols();
    }

    if (current_token.type != TOKEN_EOF)
    {
        expect(TOKEN_DEDENT, "dedent at block end");
    }
    return block_node;
}

/** @brief Parses initializer expression on the same line or indented next line. */
static AstNode *parse_init_expression(void)
{
    if (current_token.type != TOKEN_EOL)
    {
        return parse_expression();
    }
    skip_eols();
    bool has_indent = accept(TOKEN_INDENT);
    AstNode *init_expr = parse_expression();
    if (has_indent)
    {
        skip_eols();
        expect(TOKEN_DEDENT, "dedent after initializer");
    }
    return init_expr;
}

/**
 * @brief Parses val/var definition.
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
    AstNode *init_expr = parse_init_expression();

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
 * @brief Parses if-then-else as statement or expression.
 * @param is_expr true for if-expression, false for if-statement.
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
        if (paren_depth > 0)
        {
            error_exit(ERR_SYNTAX, current_token.line, "Block not allowed inside parentheses");
        }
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
    if (paren_depth == 0)
    {
        skip_eols();
    }
    if (accept(TOKEN_KW_ELSE))
    {
        if (current_token.type == TOKEN_KW_IF)
        {
            else_branch = parse_if(is_expr);
        }
        else if (current_token.type == TOKEN_EOL)
        {
            if (paren_depth > 0)
            {
                error_exit(ERR_SYNTAX, current_token.line, "Block not allowed inside parentheses");
            }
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
 * @brief Parses while loop.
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
 * @brief Parses for loop (range to/until/by or iterable + optional if guards).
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
 * @brief Parses return statement.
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
 * @brief Parses one statement.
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

            AstNode *a_val = parse_init_expression();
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
 * @brief Parses one parameter (name : Type).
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
 * @brief Parses function definition (def ...).
 * @param is_main true if marked with @main.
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
            if (current_token.type == TOKEN_EOL)
            {
                skip_eols();
                if (current_token.type == TOKEN_BRACKET_RIGHT)
                {
                    break;
                }
            }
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

/** @brief Checks the mandatory 'import ifj26.*' prolog. */
static void parse_prolog(void)
{
    if (current_token.type != TOKEN_KW_IMPORT)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Program must start with 'import ifj26.*'");
    }
    next_tok();

    if (current_token.type != TOKEN_ID || !current_token.value.s || strcmp(current_token.value.s, "ifj26") != 0)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Expected 'ifj26' in import");
    }
    free(current_token.value.s);
    next_tok();

    expect(TOKEN_DOT, "'.' in import");
    expect(TOKEN_MUL, "'*' in import");

    if (current_token.type != TOKEN_EOL && current_token.type != TOKEN_EOF)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Unexpected tokens after import");
    }
    skip_eols();
}

/**
 * @brief Parses prolog and top-level function definitions.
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

    parse_prolog();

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
 * @brief Parses if-expression when called from expr.c.
 * @param if_tok Already consumed 'if' token.
 * @param after Output for the next token after if-expression.
 * @return NODE_IF AST node.
 */
AstNode *parse_if_external(Token if_tok, Token *after)
{
    Token saved_tok = current_token;
    TokenType saved_prev = prev_token_type;
    int saved_paren = paren_depth;

    current_token = if_tok;
    paren_depth = 0;
    AstNode *if_node = parse_if(true);

    external_ended_dedent = (prev_token_type == TOKEN_DEDENT);
    *after = current_token;
    current_token = saved_tok;
    prev_token_type = saved_prev;
    paren_depth = saved_paren;
    return if_node;
}

/**
 * @brief Parses lambda when called from expr.c after '(' was read.
 * @param open Already consumed '(' token.
 * @param first_id First parameter ID token, or NULL for () =>.
 * @param after Output for the next token after lambda.
 * @return NODE_LAMBDA AST node.
 */
AstNode *parse_lambda_external(Token open, const Token *first_id, Token *after)
{
    Token saved_tok = current_token;
    TokenType saved_prev = prev_token_type;
    int saved_paren = paren_depth;

    AstNode *lam_node = ast_new(NODE_LAMBDA, open.line);
    if (!lam_node)
    {
        error_exit(ERR_INTERNAL, open.line, "Malloc failed");
    }
    nodelist_init(&lam_node->as.lambda.params);

    paren_depth = 0;
    next_tok();

    if (first_id)
    {
        Token p_id = *first_id;
        while (true)
        {
            expect(TOKEN_COLON, "':' in lambda parameter");
            Type *p_type = parse_type();

            AstNode *p_node = ast_new(NODE_PARAM, p_id.line);
            if (!p_node)
            {
                error_exit(ERR_INTERNAL, p_id.line, "Malloc failed");
            }
            p_node->as.param.name = p_id.value.s;
            p_node->as.param.type = p_type;
            p_node->as.param.sym = NULL;
            if (!nodelist_push(&lam_node->as.lambda.params, p_node))
            {
                error_exit(ERR_INTERNAL, p_id.line, "Alloc error");
            }

            if (!accept(TOKEN_COMMA))
            {
                break;
            }
            if (current_token.type != TOKEN_ID)
            {
                error_exit(ERR_SYNTAX, current_token.line, "Parameter name missing");
            }
            p_id = current_token;
            next_tok();
        }
        expect(TOKEN_BRACKET_RIGHT, "')' after lambda parameters");
    }

    expect(TOKEN_LAMBDA_ARROW, "'=>' in lambda");

    if (current_token.type == TOKEN_EOL)
    {
        skip_eols();
        lam_node->as.lambda.body = parse_block();
    }
    else
    {
        lam_node->as.lambda.body = parse_expression();
    }
    lam_node->as.lambda.ret_type = NULL;
    lam_node->as.lambda.cg_label = NULL;

    external_ended_dedent = (prev_token_type == TOKEN_DEDENT);
    *after = current_token;
    current_token = saved_tok;
    prev_token_type = saved_prev;
    paren_depth = saved_paren;
    return lam_node;
}