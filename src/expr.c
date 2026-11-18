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

enum
{
    IDX_UNOP,
    IDX_MUL,
    IDX_ADD,
    IDX_REL,
    IDX_EQ,
    IDX_AND,
    IDX_OR,
    IDX_LPAR,
    IDX_RPAR,
    IDX_ID,
    IDX_END
};

#define PREC_TABLE_SIZE 11

static const PrecAction prec_table[PREC_TABLE_SIZE][PREC_TABLE_SIZE] = {
    {S, R, R, R, R, R, R, S, R, S, R}, {S, R, R, R, R, R, R, S, R, S, R}, {S, S, R, R, R, R, R, S, R, S, R},
    {S, S, S, X, R, R, R, S, R, S, R}, {S, S, S, S, X, R, R, S, R, S, R}, {S, S, S, S, S, R, R, S, R, S, R},
    {S, S, S, S, S, S, R, S, R, S, R}, {S, S, S, S, S, S, S, S, E, S, X}, {X, R, R, R, R, R, R, X, R, X, R},
    {X, R, R, R, R, R, R, X, R, X, R}, {S, S, S, S, S, S, S, S, X, S, X}};

static bool is_binop_idx(int idx)
{
    return idx == IDX_MUL || idx == IDX_ADD || idx == IDX_REL || idx == IDX_EQ || idx == IDX_AND || idx == IDX_OR;
}

static bool has_first_tok = false;
static Token saved_first_tok;

static Token peek_token(void)
{
    if (has_first_tok)
    {
        return saved_first_tok;
    }
    return scanner_peek();
}

static Token get_next_token(void)
{
    if (has_first_tok)
    {
        has_first_tok = false;
        return saved_first_tok;
    }
    return scanner_next();
}

static int get_prec_index(TokenType type)
{
    switch (type)
    {
    case TOKEN_NOT:
        return IDX_UNOP;
    case TOKEN_MUL:
    case TOKEN_DIV:
        return IDX_MUL;
    case TOKEN_PLUS:
    case TOKEN_MINUS:
        return IDX_ADD;
    case TOKEN_LESS_THAN:
    case TOKEN_LESS_OR_EQUAL:
    case TOKEN_GREATER_THAN:
    case TOKEN_GREATER_OR_EQUAL:
        return IDX_REL;
    case TOKEN_EQUAL:
    case TOKEN_NOT_EQUAL:
        return IDX_EQ;
    case TOKEN_AND:
        return IDX_AND;
    case TOKEN_OR:
        return IDX_OR;
    case TOKEN_BRACKET_LEFT:
        return IDX_LPAR;
    case TOKEN_BRACKET_RIGHT:
        return IDX_RPAR;
    case TOKEN_ID:
    case TOKEN_INT_LITERAL:
    case TOKEN_DOUBLE_LITERAL:
    case TOKEN_STRING_LITERAL:
    case TOKEN_KW_TRUE:
    case TOKEN_KW_FALSE:
        return IDX_ID;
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
    int idx;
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

static void stack_insert_mark(PrecStack *s, int pos)
{
    if (s->top >= MAX_STACK - 1)
    {
        error_exit(ERR_INTERNAL, 0, "Expr stack overflow");
    }
    for (int i = s->top; i >= pos; i--)
    {
        s->items[i + 1] = s->items[i];
    }
    s->items[pos].type = ITEM_SHIFT_MARK;
    s->items[pos].idx = -1;
    s->top++;
}

static int get_top_terminal_index(PrecStack *s, int *stack_pos)
{
    for (int i = s->top; i >= 0; i--)
    {
        if (s->items[i].type == ITEM_TOKEN)
        {
            if (stack_pos)
                *stack_pos = i;
            return s->items[i].idx;
        }
    }
    if (stack_pos)
        *stack_pos = -1;
    return -1;
}

static bool has_operand_on_top(PrecStack *s)
{
    if (s->top < 0)
    {
        return false;
    }
    StackItem top = s->items[s->top];
    if (top.type == ITEM_AST)
    {
        return true;
    }
    return top.type == ITEM_TOKEN && (top.idx == IDX_ID || top.idx == IDX_RPAR);
}

static int get_input_index(Token t, PrecStack *s)
{
    if (t.type == TOKEN_MINUS)
    {
        return has_operand_on_top(s) ? IDX_ADD : IDX_UNOP;
    }
    return get_prec_index(t.type);
}

static void parse_args(NodeList *args)
{
    if (peek_token().type == TOKEN_BRACKET_RIGHT)
    {
        get_next_token();
        return;
    }

    while (true)
    {
        AstNode *arg = parse_expr();
        if (!nodelist_push(args, arg))
        {
            error_exit(ERR_INTERNAL, 0, "List allocation error");
        }

        Token t = get_next_token();
        if (t.type == TOKEN_COMMA)
        {
            continue;
        }
        if (t.type == TOKEN_BRACKET_RIGHT)
        {
            return;
        }
        error_exit(ERR_SYNTAX, t.line, "Expected ',' or ')' in argument list");
    }
}

static AstNode *parse_call(Token id)
{
    get_next_token();
    AstNode *call = ast_new(NODE_CALL, id.line);
    call->as.call.name = id.value.s;
    call->as.call.callee = NULL;
    nodelist_init(&call->as.call.args);
    parse_args(&call->as.call.args);
    return call;
}

static AstNode *parse_postfix(AstNode *base)
{
    while (true)
    {
        Token t = peek_token();
        if (t.type == TOKEN_DOT)
        {
            get_next_token();
            Token name = get_next_token();
            if (name.type != TOKEN_ID)
            {
                error_exit(ERR_SYNTAX, name.line, "Member name expected after '.'");
            }

            AstNode *m = ast_new(NODE_MEMBER, name.line);
            m->as.member.target = base;
            m->as.member.member_name = name.value.s;
            m->as.member.is_call = false;
            nodelist_init(&m->as.member.args);

            if (peek_token().type == TOKEN_BRACKET_LEFT)
            {
                get_next_token();
                m->as.member.is_call = true;
                parse_args(&m->as.member.args);
            }
            base = m;
        }
        else if (t.type == TOKEN_BRACKET_LEFT)
        {
            get_next_token();
            AstNode *call = ast_new(NODE_CALL, t.line);
            call->as.call.name = NULL;
            call->as.call.callee = base;
            nodelist_init(&call->as.call.args);
            parse_args(&call->as.call.args);
            base = call;
        }
        else
        {
            return base;
        }
    }
}

static AstNode *make_leaf(Token t)
{
    AstNode *node = NULL;
    switch (t.type)
    {
    case TOKEN_INT_LITERAL:
        node = ast_new(NODE_INT_LIT, t.line);
        node->as.i = t.value.i;
        break;
    case TOKEN_DOUBLE_LITERAL:
        node = ast_new(NODE_DOUBLE_LIT, t.line);
        node->as.d = t.value.d;
        break;
    case TOKEN_STRING_LITERAL:
        node = ast_new(NODE_STRING_LIT, t.line);
        node->as.s = t.value.s;
        break;
    case TOKEN_KW_TRUE:
        node = ast_new(NODE_BOOL_LIT, t.line);
        node->as.b = true;
        break;
    case TOKEN_KW_FALSE:
        node = ast_new(NODE_BOOL_LIT, t.line);
        node->as.b = false;
        break;
    case TOKEN_ID:
        node = ast_new(NODE_VAR, t.line);
        node->as.var.name = t.value.s;
        node->as.var.sym = NULL;
        break;
    default:
        error_exit(ERR_SYNTAX, t.line, "Invalid operand in expression");
    }
    return node;
}

static AstNode *parse_expr_internal(void)
{
    PrecStack stack;
    stack_init(&stack);

    bool done = false;

    while (!done)
    {
        Token next_t = peek_token();
        int input_idx = get_input_index(next_t, &stack);

        if (has_operand_on_top(&stack) && (input_idx == IDX_ID || input_idx == IDX_LPAR || input_idx == IDX_UNOP))
        {
            input_idx = -1;
        }

        int top_term_pos = -1;
        int top_idx = get_top_terminal_index(&stack, &top_term_pos);

        if (top_idx == -1 && (input_idx == -1 || input_idx == IDX_RPAR))
        {
            done = true;
            break;
        }

        int row = (top_idx == -1) ? IDX_END : top_idx;
        int col = (input_idx == -1) ? IDX_END : input_idx;

        PrecAction action = prec_table[row][col];

        if (action == S)
        {
            Token consumed = get_next_token();

            if (consumed.type == TOKEN_ID && peek_token().type == TOKEN_BRACKET_LEFT)
            {
                AstNode *call = parse_postfix(parse_call(consumed));
                StackItem res = {.type = ITEM_AST, .data.node = call};
                stack_push(&stack, res);
                continue;
            }

            if (consumed.type == TOKEN_BRACKET_LEFT && peek_token().type == TOKEN_BRACKET_RIGHT)
            {
                get_next_token();
                AstNode *unit = parse_postfix(ast_new(NODE_UNIT_LIT, consumed.line));
                StackItem res = {.type = ITEM_AST, .data.node = unit};
                stack_push(&stack, res);
                continue;
            }

            stack_insert_mark(&stack, top_term_pos + 1);
            StackItem item = {.type = ITEM_TOKEN, .idx = input_idx, .data.token = consumed};
            stack_push(&stack, item);
        }
        else if (action == E)
        {
            Token consumed = get_next_token();
            StackItem item = {.type = ITEM_TOKEN, .idx = input_idx, .data.token = consumed};
            stack_push(&stack, item);
        }
        else if (action == R)
        {
            StackItem items[3];
            int count = 0;

            while (true)
            {
                if (stack.top < 0)
                {
                    error_exit(ERR_SYNTAX, next_t.line, "Syntax error in expression");
                }
                StackItem it = stack_pop(&stack);
                if (it.type == ITEM_SHIFT_MARK)
                {
                    break;
                }
                if (count >= 3)
                {
                    error_exit(ERR_SYNTAX, next_t.line, "Syntax error in expression");
                }
                items[count++] = it;
            }

            AstNode *node = NULL;

            if (count == 1 && items[0].type == ITEM_TOKEN && items[0].idx == IDX_ID)
            {
                node = parse_postfix(make_leaf(items[0].data.token));
            }
            else if (count == 2)
            {
                StackItem op = items[1];
                StackItem operand = items[0];
                if (op.type == ITEM_TOKEN && op.idx == IDX_UNOP && operand.type == ITEM_AST)
                {
                    node = ast_new(NODE_UNOP, op.data.token.line);
                    node->as.unop.op = op.data.token.type;
                    node->as.unop.operand = operand.data.node;
                }
            }
            else if (count == 3)
            {
                StackItem left = items[2];
                StackItem op = items[1];
                StackItem right = items[0];

                if (left.type == ITEM_TOKEN && left.data.token.type == TOKEN_BRACKET_LEFT && op.type == ITEM_AST &&
                    right.type == ITEM_TOKEN && right.data.token.type == TOKEN_BRACKET_RIGHT)
                {
                    node = parse_postfix(op.data.node);
                }
                else if (left.type == ITEM_AST && op.type == ITEM_TOKEN && right.type == ITEM_AST &&
                         is_binop_idx(op.idx))
                {
                    node = ast_new(NODE_BINOP, op.data.token.line);
                    node->as.binop.op = op.data.token.type;
                    node->as.binop.left = left.data.node;
                    node->as.binop.right = right.data.node;
                }
            }

            if (node == NULL)
            {
                error_exit(ERR_SYNTAX, next_t.line, "Syntax error in expression");
            }

            StackItem res = {.type = ITEM_AST, .data.node = node};
            stack_push(&stack, res);
        }
        else
        {
            error_exit(ERR_SYNTAX, next_t.line, "Syntax error in expression");
        }
    }

    if (stack.top != 0 || stack.items[0].type != ITEM_AST)
    {
        error_exit(ERR_SYNTAX, peek_token().line, "Invalid expression result");
    }
    return stack.items[0].data.node;
}

AstNode *parse_expr(void)
{
    has_first_tok = false;
    return parse_expr_internal();
}

AstNode *parse_expr_from(Token first)
{
    saved_first_tok = first;
    has_first_tok = true;
    return parse_expr_internal();
}