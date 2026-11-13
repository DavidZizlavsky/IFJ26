/**
 * Project: IFJ26
 *
 * @file expr.c
 * @brief Precedence expression parser
 *
 * @author Daniel Forman
 */

#include "expr.h"
#include "scanner.h"
#include "error.h"
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum { S, R, E, X } PrecAction;

static int get_prec_index(TokenType type) {
    switch (type) {
        case TOKEN_PLUS:
        case TOKEN_MINUS:
            return 0;
        case TOKEN_MUL:
        case TOKEN_DIV:
            return 1;
        case TOKEN_BRACKET_LEFT:
            return 2;
        case TOKEN_BRACKET_RIGHT:
            return 3;
        case TOKEN_ID:
        case TOKEN_INT_LITERAL:
        case TOKEN_DOUBLE_LITERAL:
        case TOKEN_STRING_LITERAL:
        case TOKEN_KW_TRUE:
        case TOKEN_KW_FALSE:
            return 4;
        default:
            return -1;
    }
}

typedef enum {
    ITEM_TOKEN,
    ITEM_AST,
    ITEM_SHIFT_MARK
} StackItemType;

typedef struct {
    StackItemType type;
    union {
        Token token;
        AstNode *node;
    } data;
} StackItem;

AstNode *parse_expr(void) {
    (void)get_prec_index;
    return NULL;
}