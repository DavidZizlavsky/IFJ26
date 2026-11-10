/**
 * Project: IFJ26
 *
 * @file parser.c
 * @author Daniel Forman
 */

#include "parser.h"
#include "scanner.h"
#include "error.h"
#include "expr.h"
#include <stdlib.h>
#include <string.h>

static Token cur_tok;

static void next_tok(void) {
    cur_tok = scanner_next();
}

static void skip_eols(void) {
    while (cur_tok.type == TOKEN_EOL) {
        next_tok();
    }
}

static bool accept(TokenType type) {
    if (cur_tok.type == type) {
        next_tok();
        return true;
    }
    return false;
}

static void expect(TokenType type, const char *msg) {
    if (cur_tok.type != type) {
        error_exit(ERR_SYNTAX, cur_tok.line, "Syntax error: expected %s", msg);
    }
    next_tok();
}

static void expect_stmt_end(void) {
    if (cur_tok.type == TOKEN_EOL || cur_tok.type == TOKEN_SEMICOLON) {
        next_tok();
        skip_eols();
    } else if (cur_tok.type != TOKEN_DEDENT && cur_tok.type != TOKEN_EOF) {
        error_exit(ERR_SYNTAX, cur_tok.line, "Expected end of line or statement");
    }
}

static AstNode *parse_stmt(void);
static AstNode *parse_block(void);

static Type *parse_type(void) {
    Type *t = NULL;

    switch (cur_tok.type) {
        case TOKEN_KW_INT:
            t = type_basic(TYPE_INT);
            next_tok();
            break;
        case TOKEN_KW_DOUBLE:
            t = type_basic(TYPE_DOUBLE);
            next_tok();
            break;
        case TOKEN_KW_STRING:
            t = type_basic(TYPE_STRING);
            next_tok();
            break;
        case TOKEN_KW_BOOLEAN:
            t = type_basic(TYPE_BOOL);
            next_tok();
            break;
        case TOKEN_KW_UNIT:
            t = type_basic(TYPE_UNIT);
            next_tok();
            break;
        default:
            error_exit(ERR_SYNTAX, cur_tok.line, "Expected type name");
    }

    return t;
}

static AstNode *parse_block_or_stmt(void) {
    if (cur_tok.type == TOKEN_EOL) {
        skip_eols();
        return parse_block();
    }
    return parse_stmt();
}

static AstNode *parse_block(void) {
    int line = cur_tok.line;
    expect(TOKEN_INDENT, "indented block");

    AstNode *block = ast_new(NODE_BLOCK, line);
    if (block == NULL) {
        error_exit(ERR_INTERNAL, line, "Memory allocation failed");
    }
    nodelist_init(&block->as.block);

    skip_eols();
    while (cur_tok.type != TOKEN_DEDENT && cur_tok.type != TOKEN_EOF) {
        AstNode *stmt = parse_stmt();
        if (!nodelist_push(&block->as.block, stmt)) {
            error_exit(ERR_INTERNAL, cur_tok.line, "Memory allocation failed");
        }
        skip_eols();
    }

    expect(TOKEN_DEDENT, "end of block (dedent)");
    return block;
}

static AstNode *parse_stmt(void) {
    AstNode *expr = parse_expr();
    expect_stmt_end();
    return expr;
}

static AstNode *parse_param(void) {
    int line = cur_tok.line;
    if (cur_tok.type != TOKEN_ID) {
        error_exit(ERR_SYNTAX, line, "Expected parameter name");
    }
    char *name = cur_tok.value.s;
    next_tok();

    expect(TOKEN_COLON, "':' after parameter name");
    Type *t = parse_type();

    AstNode *param = ast_new(NODE_PARAM, line);
    if (param == NULL) {
        error_exit(ERR_INTERNAL, line, "Memory allocation failed");
    }
    param->as.param.name = name;
    param->as.param.type = t;

    return param;
}

static AstNode *parse_func_def(bool is_main) {
    int line = cur_tok.line;
    expect(TOKEN_KW_DEF, "'def'");

    if (cur_tok.type != TOKEN_ID) {
        error_exit(ERR_SYNTAX, cur_tok.line, "Expected function name");
    }
    char *name = cur_tok.value.s;
    next_tok();

    AstNode *func = ast_new(NODE_FUNC_DEF, line);
    if (func == NULL) {
        error_exit(ERR_INTERNAL, line, "Memory allocation failed");
    }
    nodelist_init(&func->as.func.params);

    expect(TOKEN_BRACKET_LEFT, "'('");
    if (cur_tok.type != TOKEN_BRACKET_RIGHT) {
        AstNode *p = parse_param();
        if (!nodelist_push(&func->as.func.params, p)) {
            error_exit(ERR_INTERNAL, cur_tok.line, "Memory allocation failed");
        }
        while (accept(TOKEN_COMMA)) {
            p = parse_param();
            if (!nodelist_push(&func->as.func.params, p)) {
                error_exit(ERR_INTERNAL, cur_tok.line, "Memory allocation failed");
            }
        }
    }
    expect(TOKEN_BRACKET_RIGHT, "')'");

    Type *ret_type = NULL;
    bool ret_explicit = false;
    if (accept(TOKEN_COLON)) {
        ret_type = parse_type();
        ret_explicit = true;
    }

    expect(TOKEN_ASSIGN, "'=' in function definition");

    AstNode *body = parse_block_or_stmt();

    func->as.func.name = name;
    func->as.func.ret_type = ret_type;
    func->as.func.ret_explicit = ret_explicit;
    func->as.func.is_main = is_main;
    func->as.func.body = body;

    return func;
}

AstNode *parse_program(void) {
    next_tok();
    skip_eols();

    AstNode *prog = ast_new(NODE_PROGRAM, cur_tok.line);
    if (prog == NULL) {
        error_exit(ERR_INTERNAL, cur_tok.line, "Memory allocation failed");
    }
    nodelist_init(&prog->as.program);

    while (cur_tok.type == TOKEN_KW_IMPORT) {
        next_tok();
        while (cur_tok.type != TOKEN_EOL && cur_tok.type != TOKEN_EOF) {
            if (cur_tok.type == TOKEN_ID || cur_tok.type == TOKEN_STRING_LITERAL) {
                free(cur_tok.value.s);
            }
            next_tok();
        }
        skip_eols();
    }

    while (cur_tok.type != TOKEN_EOF) {
        bool is_main = false;
        if (accept(TOKEN_MAIN)) {
            is_main = true;
            skip_eols();
        }

        if (cur_tok.type == TOKEN_KW_DEF) {
            AstNode *fn = parse_func_def(is_main);
            if (!nodelist_push(&prog->as.program, fn)) {
                error_exit(ERR_INTERNAL, cur_tok.line, "Memory allocation failed");
            }
        } else {
            error_exit(ERR_SYNTAX, cur_tok.line, "Expected function definition");
        }
        skip_eols();
    }

    return prog;
}