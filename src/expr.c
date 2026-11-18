/**
 * Project: IFJ26
 *
 * @file expr.c
 * @author Daniel Forman
 * @brief Bottom-up precedence parser for expressions.
 */

#include "expr.h"
#include "error.h"
#include "parser.h"
#include "scanner.h"
#include <stdbool.h>
#include <stdlib.h>

/** @brief Precedence table action (Shift, Reduce, Equal, Error). */
typedef enum
{
    S,
    R,
    E,
    X
} PrecAction;

/** @brief Precedence table indices for operators and operands. */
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

// clang-format off
/** @brief 11x11 precedence table (rows = top terminal on stack, cols = input token). */
static const PrecAction prec_table[PREC_TABLE_SIZE][PREC_TABLE_SIZE] = {
    //        UNOP MUL ADD REL EQ  AND OR  (   )   i   $
    /*UNOP*/ {S,   R,  R,  R,  R,  R,  R,  S,  R,  S,  R},
    /*MUL */ {S,   R,  R,  R,  R,  R,  R,  S,  R,  S,  R},
    /*ADD */ {S,   S,  R,  R,  R,  R,  R,  S,  R,  S,  R},
    /*REL */ {S,   S,  S,  X,  R,  R,  R,  S,  R,  S,  R},
    /*EQ  */ {S,   S,  S,  S,  X,  R,  R,  S,  R,  S,  R},
    /*AND */ {S,   S,  S,  S,  S,  R,  R,  S,  R,  S,  R},
    /*OR  */ {S,   S,  S,  S,  S,  S,  R,  S,  R,  S,  R},
    /*(   */ {S,   S,  S,  S,  S,  S,  S,  S,  E,  S,  X},
    /*)   */ {X,   R,  R,  R,  R,  R,  R,  X,  R,  X,  R},
    /*i   */ {X,   R,  R,  R,  R,  R,  R,  X,  R,  X,  R},
    /*$   */ {S,   S,  S,  S,  S,  S,  S,  S,  X,  S,  X}
};
// clang-format on

/**
 * @brief Checks if the table index corresponds to a binary operator.
 *
 * @param idx Precedence table index.
 * @return true if binary operator, false otherwise.
 */
static bool is_binop_idx(int idx)
{
    return idx == IDX_MUL || idx == IDX_ADD || idx == IDX_REL || idx == IDX_EQ || idx == IDX_AND || idx == IDX_OR;
}

static bool has_first_tok = false;
static Token saved_first_tok;

/**
 * @brief Peeks at the next token without consuming it.
 *
 * @return Lookahead token.
 */
static Token peek_token(void)
{
    if (has_first_tok)
    {
        return saved_first_tok;
    }
    return scanner_peek();
}

/**
 * @brief Consumes and returns the next token from the buffer or scanner.
 *
 * @return Consumed token.
 */
static Token get_next_token(void)
{
    if (has_first_tok)
    {
        has_first_tok = false;
        return saved_first_tok;
    }
    return scanner_next();
}

/**
 * @brief Pushes a single token back into the local lookahead slot.
 *
 * @param t Token to unget.
 */
static void unget_token(Token t)
{
    saved_first_tok = t;
    has_first_tok = true;
}

/**
 * @brief Maps a token type to its precedence table index.
 *
 * @param type Token type to map.
 * @return Precedence table index, or -1 if not part of an expression.
 */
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

/** @brief Single item on the precedence parser stack. */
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

/** @brief Precedence parser stack. */
typedef struct
{
    StackItem items[MAX_STACK];
    int top;
} PrecStack;

/**
 * @brief Initializes an empty precedence stack.
 *
 * @param s Stack pointer.
 */
static void stack_init(PrecStack *s)
{
    s->top = -1;
}

/**
 * @brief Pushes an item onto the precedence stack.
 *
 * @param s Stack pointer.
 * @param item Item to push.
 */
static void stack_push(PrecStack *s, StackItem item)
{
    if (s->top >= MAX_STACK - 1)
    {
        error_exit(ERR_INTERNAL, 0, "Expr stack overflow");
    }
    s->items[++(s->top)] = item;
}

/**
 * @brief Pops the top item from the precedence stack.
 *
 * @param s Stack pointer.
 * @return Popped item.
 */
static StackItem stack_pop(PrecStack *s)
{
    if (s->top < 0)
    {
        error_exit(ERR_INTERNAL, 0, "Expr stack underflow");
    }
    return s->items[(s->top)--];
}

/**
 * @brief Inserts a shift mark ('<') at the specified stack position.
 *
 * @param s Stack pointer.
 * @param pos Target index in the stack array.
 */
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

/**
 * @brief Finds the topmost terminal token on the stack.
 *
 * @param s Stack pointer.
 * @param stack_pos Optional output pointer for the terminal's position.
 * @return Precedence table index of the top terminal, or -1 if none.
 */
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

/**
 * @brief Checks whether the top item on the stack is an operand.
 *
 * @param s Stack pointer.
 * @return true if top item is an AST node, ID, or closing parenthesis.
 */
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

/**
 * @brief Determines the precedence index for an input token, resolving unary vs. binary minus.
 *
 * @param t Input token.
 * @param s Current stack for context check.
 * @return Precedence table index.
 */
static int get_input_index(Token t, PrecStack *s)
{
    if (t.type == TOKEN_MINUS)
    {
        return has_operand_on_top(s) ? IDX_ADD : IDX_UNOP;
    }
    return get_prec_index(t.type);
}

/**
 * @brief Parses a comma-separated argument list up to ')'.
 *
 * @param args Destination node list for parsed arguments.
 */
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

/**
 * @brief Parses a direct function call starting with an identifier.
 *
 * @param id Function identifier token.
 * @return NODE_CALL AST node.
 */
static AstNode *parse_call(Token id)
{
    get_next_token();
    AstNode *call = ast_new(NODE_CALL, id.line);

    call->as.call.name = NULL;
    call->as.call.callee = ast_new(NODE_VAR, id.line);
    call->as.call.callee->as.var.name = id.value.s;

    nodelist_init(&call->as.call.args);
    parse_args(&call->as.call.args);
    return call;
}

/**
 * @brief Parses chained postfix operations (member access '.' and call '()').
 *
 * @param base Base operand AST node.
 * @return Resulting AST node after applying postfix operations.
 */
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

/**
 * @brief Wraps a literal or identifier token into an AST leaf node.
 *
 * @param t Operand token.
 * @return Newly allocated AST leaf node.
 */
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

/**
 * @brief Parses the '=>' arrow and body expression of a lambda literal.
 *
 * @param lam Partially constructed NODE_LAMBDA node with parameters filled.
 * @return Completed NODE_LAMBDA AST node.
 */
static AstNode *parse_lambda_tail(AstNode *lam)
{
    Token arrow = get_next_token();
    if (arrow.type != TOKEN_LAMBDA_ARROW)
    {
        error_exit(ERR_SYNTAX, arrow.line, "Expected '=>' in lambda");
    }
    lam->as.lambda.body = parse_expr();
    lam->as.lambda.ret_type = NULL;
    lam->as.lambda.cg_label = NULL;
    return lam;
}

/**
 * @brief Attempts to parse a lambda literal after an opening parenthesis '('.
 *
 * Backtracks via unget_token() and returns NULL if the parenthesized construct
 * is a regular sub-expression or unit literal rather than a lambda.
 *
 * @param open Consumed opening '(' token.
 * @return NODE_LAMBDA AST node if matched, or NULL on backtrack.
 */
static AstNode *try_parse_lambda(Token open)
{
    Token first = peek_token();

    if (first.type == TOKEN_BRACKET_RIGHT)
    {
        Token close = get_next_token();
        if (peek_token().type == TOKEN_LAMBDA_ARROW)
        {
            AstNode *lam = ast_new(NODE_LAMBDA, open.line);
            nodelist_init(&lam->as.lambda.params);
            return parse_lambda_tail(lam);
        }
        unget_token(close);
        return NULL;
    }

    if (first.type != TOKEN_ID)
    {
        return NULL;
    }

    Token id = get_next_token();
    if (peek_token().type != TOKEN_COLON)
    {
        unget_token(id);
        return NULL;
    }

    AstNode *lam = ast_new(NODE_LAMBDA, open.line);
    nodelist_init(&lam->as.lambda.params);

    while (true)
    {
        get_next_token();

        Token after;
        Type *type = parse_type_external(&after);
        unget_token(after);

        AstNode *p = ast_new(NODE_PARAM, id.line);
        p->as.param.name = id.value.s;
        p->as.param.type = type;
        p->as.param.sym = NULL;
        if (!nodelist_push(&lam->as.lambda.params, p))
        {
            error_exit(ERR_INTERNAL, id.line, "List allocation error");
        }

        Token sep = get_next_token();
        if (sep.type == TOKEN_BRACKET_RIGHT)
        {
            break;
        }
        if (sep.type != TOKEN_COMMA)
        {
            error_exit(ERR_SYNTAX, sep.line, "Expected ',' or ')' in lambda parameters");
        }
        id = get_next_token();
        if (id.type != TOKEN_ID || peek_token().type != TOKEN_COLON)
        {
            error_exit(ERR_SYNTAX, id.line, "Lambda parameter must be 'name : Type'");
        }
    }

    return parse_lambda_tail(lam);
}

/**
 * @brief Core precedence parsing loop for expressions.
 *
 * @return Root AST node of the parsed expression.
 */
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

            if (consumed.type == TOKEN_BRACKET_LEFT)
            {
                AstNode *lam = try_parse_lambda(consumed);
                if (lam != NULL)
                {
                    StackItem res = {.type = ITEM_AST, .idx = -1, .data.node = lam};
                    stack_push(&stack, res);
                    continue;
                }
            }

            if (consumed.type == TOKEN_ID && peek_token().type == TOKEN_BRACKET_LEFT)
            {
                AstNode *call = parse_postfix(parse_call(consumed));
                StackItem res = {.type = ITEM_AST, .idx = -1, .data.node = call};
                stack_push(&stack, res);
                continue;
            }

            if (consumed.type == TOKEN_BRACKET_LEFT && peek_token().type == TOKEN_BRACKET_RIGHT)
            {
                get_next_token();
                AstNode *unit = parse_postfix(ast_new(NODE_UNIT_LIT, consumed.line));
                StackItem res = {.type = ITEM_AST, .idx = -1, .data.node = unit};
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

            StackItem res = {.type = ITEM_AST, .idx = -1, .data.node = node};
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

/**
 * @brief Parses an expression from the current scanner stream.
 *
 * @return Root AST node of the parsed expression.
 */
AstNode *parse_expr(void)
{
    has_first_tok = false;
    return parse_expr_internal();
}

/**
 * @brief Parses an expression starting with an already-fetched first token.
 *
 * @param first Initial token of the expression.
 * @return Root AST node of the parsed expression.
 */
AstNode *parse_expr_from(Token first)
{
    saved_first_tok = first;
    has_first_tok = true;
    return parse_expr_internal();
}