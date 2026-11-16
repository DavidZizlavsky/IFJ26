/**
 * Project: IFJ26
 *
 * @file expr.c
 * @brief Precedence expression parser
 *
 * @author Daniel Forman
 */

#include "expr.h"
#include "error.h"
#include "scanner.h"
#include <stdbool.h>
#include <stdlib.h>

typedef enum
{
    S,
    R,
    E,
    X
} PrecAction;

#define PREC_TABLE_SIZE 6

static const PrecAction prec_table[PREC_TABLE_SIZE][PREC_TABLE_SIZE] = {{R, R, S, R, S, R}, {S, R, S, R, S, R},
                                                                        {S, S, S, E, S, X}, {R, R, X, R, X, R},
                                                                        {R, R, X, R, X, R}, {S, S, S, X, S, X}};

static int get_prec_index(TokenType type)
{
    switch (type)
    {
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

typedef enum
{
    ITEM_TOKEN,
    ITEM_AST,
    ITEM_SHIFT_MARK
} StackItemType;

typedef struct
{
    StackItemType type;
    union {
        Token token;
        AstNode *node;
    } data;
} StackItem;

#define MAX_STACK 512

typedef struct
{
    StackItem items[MAX_STACK];
    int top;
} PrecStack;

static void stack_init(PrecStack *s)
{
    s->top = -1;
}

static void stack_push(PrecStack *s, StackItem item)
{
    if (s->top >= MAX_STACK - 1)
    {
        error_exit(ERR_INTERNAL, 0, "Expr stack overflow");
    }
    s->items[++(s->top)] = item;
}

static StackItem stack_pop(PrecStack *s)
{
    if (s->top < 0)
    {
        error_exit(ERR_INTERNAL, 0, "Expr stack underflow");
    }
    return s->items[(s->top)--];
}

static int get_top_terminal_index(PrecStack *s, int *stack_pos)
{
    for (int i = s->top; i >= 0; i--)
    {
        if (s->items[i].type == ITEM_TOKEN)
        {
            if (stack_pos)
                *stack_pos = i;
            return get_prec_index(s->items[i].data.token.type);
        }
    }
    return -1;
}

AstNode *parse_expr(void)
{
    PrecStack stack;
    stack_init(&stack);

    bool done = false;

    while (!done)
    {
        Token next_t = scanner_peek();
        int input_idx = get_prec_index(next_t.type);

        int top_term_pos = 0;
        int top_idx = get_top_terminal_index(&stack, &top_term_pos);

        if (top_idx == -1 && input_idx == -1)
        {
            done = true;
            break;
        }

        int row = (top_idx == -1) ? (PREC_TABLE_SIZE - 1) : top_idx;
        int col = (input_idx == -1) ? (PREC_TABLE_SIZE - 1) : input_idx;

        PrecAction action = prec_table[row][col];

        if (action == S || action == E)
        {
            Token consumed = scanner_next();
            StackItem item = {.type = ITEM_TOKEN, .data.token = consumed};
            stack_push(&stack, item);
        }
        else if (action == R)
        {
            StackItem right = stack_pop(&stack);
            StackItem op = stack_pop(&stack);
            StackItem left = stack_pop(&stack);

            AstNode *node = NULL;
            if (op.type == ITEM_TOKEN && left.type == ITEM_AST && right.type == ITEM_AST)
            {
                node = ast_new(NODE_BINOP, op.data.token.line);
                node->as.binop.op = op.data.token.type;
                node->as.binop.left = left.data.node;
                node->as.binop.right = right.data.node;
            }
            else if (op.type == ITEM_TOKEN && op.data.token.type == TOKEN_BRACKET_RIGHT)
            {
                stack_pop(&stack);
                node = left.data.node;
            }
            else if (left.type == ITEM_TOKEN)
            {
                Token t = left.data.token;
                switch (t.type)
                {
                case TOKEN_INT_LITERAL:
                    node = ast_new(NODE_INT_LIT, t.line);
                    break;
                case TOKEN_DOUBLE_LITERAL:
                    node = ast_new(NODE_DOUBLE_LIT, t.line);
                    break;
                case TOKEN_STRING_LITERAL:
                    node = ast_new(NODE_STRING_LIT, t.line);
                    break;
                case TOKEN_KW_TRUE:
                case TOKEN_KW_FALSE:
                    node = ast_new(NODE_BOOL_LIT, t.line);
                    break;
                case TOKEN_ID:
                    node = ast_new(NODE_VAR, t.line);
                    break;
                default:
                    node = ast_new(NODE_INT_LIT, t.line);
                    break;
                }
            }

            StackItem res = {.type = ITEM_AST, .data.node = node};
            stack_push(&stack, res);
        }
        else
        {
            error_exit(ERR_SYNTAX, next_t.line, "Syntax error in expression");
        }
    }

    StackItem final_item = stack_pop(&stack);
    if (final_item.type != ITEM_AST)
    {
        error_exit(ERR_SYNTAX, 0, "Invalid expression result");
    }
    return final_item.data.node;
}