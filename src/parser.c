/**
 * Project: IFJ26
 *
 * @file parser.c
 * @author Daniel Forman
 * @brief Recursive descent parser for top-level declarations and statements.
 */

#include "parser.h"
#include "error.h"
#include "expr.h"
#include "scanner.h"
#include <stdlib.h>
#include <string.h>

/** @brief Currently processed token fetched from the scanner. */
static Token current_token;

/**
 * @brief Advances to the next token from the lexical analyzer.
 */
static void next_tok(void)
{
    current_token = scanner_next();
}

/* Expression starts with current_token, after it current_token is the token behind the expression */
static AstNode *parse_expression(void)
{
    AstNode *expr = parse_expr_from(current_token);
    next_tok();
    return expr;
}

/**
 * @brief Skips any consecutive end-of-line (EOL) tokens.
 */
static void skip_eols(void)
{
    while (current_token.type == TOKEN_EOL)
    {
        next_tok();
    }
}

/**
 * @brief Consumes the current token if it matches the expected type.
 *
 * @param type Token type to check against the current token.
 * @return true if the token matched and was consumed, false otherwise.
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
 * @brief Consumes the current token if it is an identifier matching a contextual keyword.
 *
 * Used for Scala contextual keywords in the CONTROL extension (`to`, `until`, `by`)
 * that are tokenized as standard `TOKEN_ID` tokens.
 *
 * @param kw Expected string literal of the contextual keyword.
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
 * @brief Verifies that the current token matches the expected type and consumes it.
 *
 * Terminates the compiler with a syntax error if the token does not match.
 *
 * @param type Expected token type.
 * @param msg Error description shown when the token does not match.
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
 * @brief Checks for a valid statement terminator (EOL, semicolon, DEDENT, or EOF).
 *
 * Consumes EOL or semicolon tokens along with any trailing empty lines.
 * Exits with a syntax error if no valid statement delimiter is present.
 */
static void expect_stmt_end(void)
{
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON)
    {
        next_tok();
        skip_eols();
    }
    else if (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Missing EOL or semicolon");
    }
}

/* Forward declarations for mutually recursive parsing functions */
static AstNode *parse_stmt(void);
static AstNode *parse_block(void);

/**
 * @brief Parses a built-in data type keyword.
 *
 * @return Pointer to the corresponding Type structure.
 */
static Type *parse_type(void)
{
    Type *parsed_type = NULL;

    switch (current_token.type)
    {
    case TOKEN_KW_BOOLEAN:
        parsed_type = type_basic(TYPE_BOOL);
        next_tok();
        break;
    case TOKEN_KW_DOUBLE:
        parsed_type = type_basic(TYPE_DOUBLE);
        next_tok();
        break;
    case TOKEN_KW_INT:
        parsed_type = type_basic(TYPE_INT);
        next_tok();
        break;
    case TOKEN_KW_STRING:
        parsed_type = type_basic(TYPE_STRING);
        next_tok();
        break;
    case TOKEN_KW_UNIT:
        parsed_type = type_basic(TYPE_UNIT);
        next_tok();
        break;
    default:
        error_exit(ERR_SYNTAX, current_token.line, "Invalid type identifier");
    }

    return parsed_type;
}

/**
 * @brief Parses either an indented multi-line block or a single inline statement.
 *
 * If an EOL token is present, skips empty lines and parses an indented block;
 * otherwise parses a single statement on the current line.
 *
 * @return Pointer to the parsed block or statement AST node.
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
 * @brief Parses an indented block of statements enclosed between INDENT and DEDENT.
 *
 * @return Pointer to the newly allocated NODE_BLOCK AST node.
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

    expect(TOKEN_DEDENT, "dedent at block end");
    return block_node;
}

/**
 * @brief Parses a variable or constant declaration (`var` or `val`).
 *
 * Handles optional explicit type annotation (`: Type`) and mandatory initialization (`= expr`).
 *
 * @return Pointer to the newly created NODE_VAR_DEF AST node.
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
 * @brief Parses a conditional `if-then` statement with an optional `else` / `else if` branch.
 *
 * @return Pointer to the newly created NODE_IF AST node.
 */
static AstNode *parse_if(void)
{
    int if_line = current_token.line;
    expect(TOKEN_KW_IF, "'if'");

    AstNode *condition = parse_expression();
    expect(TOKEN_KW_THEN, "'then'");

    AstNode *then_branch = parse_block_or_stmt();
    AstNode *else_branch = NULL;

    skip_eols();
    if (accept(TOKEN_KW_ELSE))
    {
        if (current_token.type == TOKEN_KW_IF)
        {
            else_branch = parse_if();
        }
        else
        {
            else_branch = parse_block_or_stmt();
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
    if_node->as.if_stmt.is_expr = false;

    return if_node;
}

/**
 * @brief Parses a `while-do` loop statement.
 *
 * @return Pointer to the newly created NODE_WHILE AST node.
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
 * @brief Parses a `for` loop statement (CONTROL extension).
 *
 * Handles range iteration (`to` / `until`), optional step (`by`), and `if` guards.
 *
 * @return Pointer to the newly created NODE_FOR AST node.
 */
static AstNode *parse_for(void)
{
    int f_line = current_token.line;
    expect(TOKEN_KW_FOR, "'for'");

    if (current_token.type != TOKEN_ID)
    {
        error_exit(ERR_SYNTAX, current_token.line, "Loop variable name expected");
    }
    char *iter_name = current_token.value.s;
    next_tok();

    expect(TOKEN_ARROW_LEFT, "'<-' in for loop");

    AstNode *from_expr = parse_expression();

    bool inclusive_flag = true;
    if (accept_contextual_kw("to"))
    {
        inclusive_flag = true;
    }
    else if (accept_contextual_kw("until"))
    {
        inclusive_flag = false;
    }
    else
    {
        error_exit(ERR_SYNTAX, current_token.line, "Expected 'to' or 'until' in for loop");
    }

    AstNode *to_expr = parse_expression();

    AstNode *step_expr = NULL;
    if (accept_contextual_kw("by"))
    {
        step_expr = parse_expression();
    }

    AstNode *f_node = ast_new(NODE_FOR, f_line);
    if (!f_node)
    {
        error_exit(ERR_INTERNAL, f_line, "Malloc failed");
    }
    nodelist_init(&f_node->as.for_stmt.guards);

    while (accept(TOKEN_KW_IF))
    {
        AstNode *guard_cond = parse_expression();
        if (!nodelist_push(&f_node->as.for_stmt.guards, guard_cond))
        {
            error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
        }
    }

    expect(TOKEN_KW_DO, "'do' in for loop");
    AstNode *f_body = parse_block_or_stmt();

    f_node->as.for_stmt.iter_name = iter_name;
    f_node->as.for_stmt.iterable = NULL;
    f_node->as.for_stmt.from = from_expr;
    f_node->as.for_stmt.to = to_expr;
    f_node->as.for_stmt.step = step_expr;
    f_node->as.for_stmt.inclusive = inclusive_flag;
    f_node->as.for_stmt.body = f_body;
    f_node->as.for_stmt.sym = NULL;

    return f_node;
}

/**
 * @brief Parses a `return` statement with an optional return value expression.
 *
 * @return Pointer to the newly created NODE_RETURN AST node.
 */
static AstNode *parse_return(void)
{
    int ret_line = current_token.line;
    expect(TOKEN_KW_RETURN, "'return'");

    AstNode *ret_val = NULL;
    if (current_token.type != TOKEN_EOL && current_token.type != TOKEN_SEMICOLON &&
        current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF)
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
 * @brief Dispatches and parses a single statement inside a function or block.
 *
 * Distinguishes between variable definitions, control flow (`if`, `while`, `for`, `return`),
 * variable assignments (using 1-token lookahead via `scanner_peek()`), and standalone expressions.
 *
 * @return Pointer to the parsed statement AST node.
 */
static AstNode *parse_stmt(void)
{
    switch (current_token.type)
    {
    case TOKEN_KW_VAL:
    case TOKEN_KW_VAR:
        return parse_var_def();

    case TOKEN_KW_IF:
        return parse_if();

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
 * @brief Parses a single function parameter in the form `name : Type`.
 *
 * @return Pointer to the newly created NODE_PARAM AST node.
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
 * @brief Parses a function definition starting with `def`.
 *
 * Parses the function identifier, parameter list, optional return type annotation,
 * and the function body.
 *
 * @param is_main Indicates whether the function is preceded by the `@main` annotation.
 * @return Pointer to the newly created NODE_FUNC_DEF AST node.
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
 * @brief Main entry point of the syntax analyzer.
 *
 * Initializes the first token, skips leading imports, and parses all top-level
 * function definitions until EOF is reached. Call this function after `scanner_init()`.
 *
 * @return Pointer to the root NODE_PROGRAM AST node representing the entire source file.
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