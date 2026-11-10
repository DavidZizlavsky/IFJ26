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

    expect_stmt_end();
    (void)accept;
    (void)expect;
    (void)parse_type;

    return prog;
}