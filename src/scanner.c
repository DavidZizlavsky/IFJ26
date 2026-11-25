/**
 * Project: IFJ26
 *
 * @file scanner.c
 * @brief Scanner
 *
 * @author David Žižlavský
 *
 * @note Code for indentation layer was co-writen by AI
 */

#include "scanner.h"
#include "dynstr.h"
#include "error.h"
#include "scanner_fsm.h"
#include "scanner_util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// File descriptor
static FILE *input;

// Line number
static int line;

// If next token is already scanned
static bool hasPeeked;

// Peeked token
static Token peeked;

// Maximum symbol stack count
#define SYMBOL_STACK_MAX 4

// Stack for read symbols
static int symbol_stack[SYMBOL_STACK_MAX];

// Count of symbols on the stack (unread characters are put there)
static int symbol_stack_count = 0;

// Dynamic string holding a lexeme
static DynStr lexeme;

// Maximum indent stack count
#define INDENT_STACK_MAX 64

// Stack for indentation layer
static int indent_stack[INDENT_STACK_MAX];

// Count of indentations on the stack
static int indent_stack_count;

// Number of indentation spaces for current line
static int line_indent;

// If the indentation is still being counted
static bool indent_scanning;

// If identation has any tabs in it
static bool indent_has_tab;

// If current line has atleast one token
static bool line_has_token;

// Current depth for brackets
static int bracket_depth;

// How many dedents are needed to return
static int dedents_left;

// Is token currently stashed?
static bool token_is_stashed;

// Stashed token
static Token token_stashed;

// At the end of comment block the line mustnt contain token
static bool line_must_end;

// If spaces of the multistatement line are being counted
static bool content_scanning;

// Number of spaces of the current multistatement line
static int content_indent;

// Next token is first on the current multistatement line
static bool content_check_pending;

static int read_char(void)
{
    int ch = symbol_stack_count > 0 ? symbol_stack[--symbol_stack_count] : getc(input);

    if (ch == '\n')
        line++;
    return ch;
}

static void unread_char(int ch)
{
    if (ch == '\n')
        line--;
    symbol_stack[symbol_stack_count++] = ch;
}

void scanner_init(FILE *stream)
{
    input = stream;
    line = 1;
    hasPeeked = false;
    symbol_stack_count = 0;
    indent_stack[0] = 0;
    indent_stack_count = 0;
    line_indent = 0;
    indent_scanning = true;
    indent_has_tab = false;
    line_has_token = false;
    content_scanning = false;
    content_indent = 0;
    content_check_pending = false;
    bracket_depth = 0;
    dedents_left = 0;
    token_is_stashed = false;
    line_must_end = false;
    if (!dstr_init(&lexeme))
        error_exit(ERR_INTERNAL, 0, "dstr_init failed in scanner_init");
}

// Returns correct token for token type (and data is parsed from lexeme variable)
static Token scanner_make_token(TokenType type, int line)
{
    Token token = {.type = type, .line = line};
    if (type == TOKEN_STRING_LITERAL)
    {
        DynStr string;
        if (!dstr_init(&string))
            error_exit(ERR_INTERNAL, line, "dstr_init failed in scanner_make_token");

        if (!dstr_append(&string, lexeme.data))
            error_exit(ERR_INTERNAL, line, "dstr_append failed in scanner_make_token");

        // Trim characters
        if (string.len > 2 && string.data[1] == '"')
        {
            // Multi string
            if (!dstr_pop_chars_from_beg(&string, 3))
                error_exit(ERR_INTERNAL, line, "dstr_pop_chars_from_beg failed in scanner_make_token");
            if (!dstr_pop_chars_from_end(&string, 3))
                error_exit(ERR_INTERNAL, line, "dstr_pop_chars_from_end failed in scanner_make_token");
            token.value.s = dstr_copy(&string);
        }
        else
        {
            // Default string
            if (!dstr_pop_chars_from_beg(&string, 1))
                error_exit(ERR_INTERNAL, line, "dstr_pop_chars_from_beg failed in scanner_make_token");
            if (!dstr_pop_chars_from_end(&string, 1))
                error_exit(ERR_INTERNAL, line, "dstr_pop_chars_from_end failed in scanner_make_token");
            DynStr decoded;
            if (!scanner_decode_string(string.data, &decoded))
                error_exit(ERR_LEX, line, "Invalid string escape sequence");
            token.value.s = dstr_copy(&decoded);
            dstr_free(&decoded);
        }

        dstr_free(&string);

        if (token.value.s == NULL)
            error_exit(ERR_INTERNAL, line, "dstr_copy failed failed in scanner_make_token");

        return token;
    }
    if (type == TOKEN_INT_LITERAL)
    {
        token.value.i = scanner_parse_int_literal(lexeme.data);
        return token;
    }
    if (type == TOKEN_DOUBLE_LITERAL)
    {
        token.value.d = scanner_parse_double_literal(lexeme.data);
        return token;
    }
    if (type == TOKEN_ID)
    {
        token.type = scanner_is_keyword(lexeme.data);
        if (token.type == TOKEN_ID)
        {
            token.value.s = dstr_copy(&lexeme);
            if (token.value.s == NULL)
                error_exit(ERR_INTERNAL, line, "dstr_copy failed in scanner_make_token");
        }
        return token;
    }
    return token;
}

// Builds correct token for ending in FsmState or ends program with error
static Token scanner_finish_token(FsmState state, int line)
{
    switch (state)
    {
    case FSM_NONE:
    case FSM_START:
    case FSM_INT_DECOR:
    case FSM_DOUBLE_BEG:
    case FSM_DOUBLE_DECOR:
    case FSM_DOUBLE_EXP_BEG:
    case FSM_DOUBLE_EXP_SIGN:
    case FSM_DOUBLE_EXP_DECOR:
    case FSM_STRING_BEG:
    case FSM_STRING:
    case FSM_STRING_ESC:
    case FSM_STRING_MULTI:
    case FSM_STRING_MULTI_END1:
    case FSM_STRING_MULTI_END2:
    case FSM_AT:
    case FSM_MAIN1:
    case FSM_MAIN2:
    case FSM_MAIN3:
    case FSM_COMMENT_LINE:
    case FSM_COMMENT_BLOCK:
    case FSM_COMMENT_BLOCK_END1:
    case FSM_COMMENT_BLOCK_END2:
    case FSM_VERTICAL_LINE:
    case FSM_AMPERSAND:
    case FSM_ERROR:
        error_exit(ERR_INTERNAL, line, "scanner_finish_token called for FSM state which is not final");
    case FSM_ID:
        return scanner_make_token(TOKEN_ID, line);
    case FSM_INT:
        return scanner_make_token(TOKEN_INT_LITERAL, line);
    case FSM_DOUBLE:
        return scanner_make_token(TOKEN_DOUBLE_LITERAL, line);
    case FSM_DOUBLE_END:
        return scanner_make_token(TOKEN_DOUBLE_LITERAL, line);
    case FSM_DOUBLE_EXP:
        return scanner_make_token(TOKEN_DOUBLE_LITERAL, line);
    case FSM_DOUBLE_EXP_END:
        return scanner_make_token(TOKEN_DOUBLE_LITERAL, line);
    case FSM_ZERO:
        return scanner_make_token(TOKEN_INT_LITERAL, line);
    case FSM_STRING_END:
        return scanner_make_token(TOKEN_STRING_LITERAL, line);
    case FSM_STRING_MULTI_BEG:
        return scanner_make_token(TOKEN_STRING_LITERAL, line);
    case FSM_STRING_MULTI_END3:
        return scanner_make_token(TOKEN_STRING_LITERAL, line);
    case FSM_MAIN4:
        return scanner_make_token(TOKEN_MAIN, line);
    case FSM_DOT:
        return scanner_make_token(TOKEN_DOT, line);
    case FSM_COLON:
        return scanner_make_token(TOKEN_COLON, line);
    case FSM_COMMA:
        return scanner_make_token(TOKEN_COMMA, line);
    case FSM_SEMICOLON:
        return scanner_make_token(TOKEN_SEMICOLON, line);
    case FSM_BRACKET_LEFT:
        return scanner_make_token(TOKEN_BRACKET_LEFT, line);
    case FSM_BRACKET_RIGHT:
        return scanner_make_token(TOKEN_BRACKET_RIGHT, line);
    case FSM_PLUS:
        return scanner_make_token(TOKEN_PLUS, line);
    case FSM_MINUS:
        return scanner_make_token(TOKEN_MINUS, line);
    case FSM_MUL:
        return scanner_make_token(TOKEN_MUL, line);
    case FSM_DIV:
        return scanner_make_token(TOKEN_DIV, line);
    case FSM_NOT:
        return scanner_make_token(TOKEN_NOT, line);
    case FSM_NOT_EQUAL:
        return scanner_make_token(TOKEN_NOT_EQUAL, line);
    case FSM_OR:
        return scanner_make_token(TOKEN_OR, line);
    case FSM_AND:
        return scanner_make_token(TOKEN_AND, line);
    case FSM_GREATER_THAN:
        return scanner_make_token(TOKEN_GREATER_THAN, line);
    case FSM_GREATER_OR_EQUAL:
        return scanner_make_token(TOKEN_GREATER_OR_EQUAL, line);
    case FSM_LESS_THAN:
        return scanner_make_token(TOKEN_LESS_THAN, line);
    case FSM_ARROW_LEFT:
        return scanner_make_token(TOKEN_ARROW_LEFT, line);
    case FSM_LESS_OR_EQUAL:
        return scanner_make_token(TOKEN_LESS_OR_EQUAL, line);
    case FSM_ASSIGN:
        return scanner_make_token(TOKEN_ASSIGN, line);
    case FSM_LAMBDA:
        return scanner_make_token(TOKEN_LAMBDA_ARROW, line);
    case FSM_EQUAL:
        return scanner_make_token(TOKEN_EQUAL, line);
    case FSM_ID_START:
        return scanner_make_token(TOKEN_UNDERSCORE, line);
    }

    error_exit(ERR_INTERNAL, line, "scanner_finish_token couldn't pick correct state");
}

static Token scan_token(void)
{
    FsmState state = FSM_START;
    dstr_clear(&lexeme);
    int start_line = line;
    int comment_depth = 0;
    bool is_slash_last_symbol = false;

    while (true)
    {
        int ch = read_char();
        if (state == FSM_START && ch == EOF)
        {
            if (line_has_token)
            {
                line_has_token = false;
                return scanner_make_token(TOKEN_EOL, start_line);
            }
            return scanner_make_token(TOKEN_EOF, start_line);
        }
        if (state == FSM_START && ch == '\n')
        {
            if (bracket_depth > 0)
            {
                content_scanning = true;
                content_indent = 0;
                content_check_pending = true;
                continue;
            }

            line_indent = 0;
            indent_has_tab = false;
            indent_scanning = true;
            start_line = line;
            line_must_end = false;

            if (line_has_token)
            {
                line_has_token = false;
                return scanner_make_token(TOKEN_EOL, line - 1);
            }

            line_has_token = false;
            continue;
        }

        FsmState next = fsm_next(state, ch);

        // Detect nested comment
        if (state == FSM_COMMENT_BLOCK)
        {
            if (is_slash_last_symbol && ch == '*')
            {
                comment_depth++;
                next = FSM_COMMENT_BLOCK;
                is_slash_last_symbol = false;
            }
            else
            {
                is_slash_last_symbol = ch == '/';
            }
        }
        else
        {
            is_slash_last_symbol = false;
        }

        // Unclosed nested comment
        if (next == FSM_COMMENT_BLOCK_END2 && comment_depth > 0)
        {
            comment_depth--;
            next = FSM_COMMENT_BLOCK;
        }

        if (next != FSM_START)
        {
            indent_scanning = false;
            content_scanning = false;
        }

        if (next == FSM_NONE)
        {
            unread_char(ch);

            if (state == FSM_COMMENT_BLOCK_END2 && bracket_depth == 0 && strchr(lexeme.data, '\n') != NULL)
            {
                // Block comment acts as EOL
                dstr_clear(&lexeme);
                state = FSM_START;
                line_must_end = true;
                if (line_has_token)
                {
                    line_has_token = false;
                    return scanner_make_token(TOKEN_EOL, line);
                }
                start_line = line;
                continue;
            }

            if (state == FSM_COMMENT_LINE || state == FSM_COMMENT_BLOCK_END2)
            {
                start_line = line;
                dstr_clear(&lexeme);
                state = FSM_START;
                continue;
            }

            if (state == FSM_DOUBLE_BEG)
            {
                unread_char('.');
                lexeme.data[--lexeme.len] = '\0';
                return scanner_finish_token(FSM_INT, start_line);
            }

            if (!fsm_is_final(state))
                error_exit(ERR_LEX, start_line, "Invalid token '%s'", lexeme.data);

            return scanner_finish_token(state, start_line);
        }

        if (state == FSM_START && next == FSM_START)
        {
            start_line = line;
            if (indent_scanning)
            {
                if (ch == ' ')
                    line_indent++;
                else if (ch == '\t')
                    indent_has_tab = true;
            }
            if (content_scanning)
            {
                if (ch == ' ')
                    content_indent++;
            }
            continue;
        }

        dstr_append_char(&lexeme, ch);
        state = next;
    }
}

static Token next_token(void)
{
    if (dedents_left > 0)
    {
        dedents_left--;
        return scanner_make_token(TOKEN_DEDENT, line);
    }
    if (token_is_stashed)
    {
        token_is_stashed = false;
        return token_stashed;
    }

    Token token = scan_token();

    if (token.type == TOKEN_EOF && indent_stack_count > 0)
    {
        // Close all open blocks
        dedents_left = indent_stack_count - 1;
        indent_stack_count = 0;
        token_is_stashed = true;
        token_stashed = token;
        return scanner_make_token(TOKEN_DEDENT, token.line);
    }

    if (token.type == TOKEN_EOL || token.type == TOKEN_EOF)
    {
        return token;
    }

    if (line_must_end)
    {
        error_exit(ERR_LEX, token.line, "Token after multi-line block comment");
    }

    if (content_check_pending)
    {
        content_check_pending = false;
        if (content_indent < line_indent)
            error_exit(ERR_LEX, token.line, "Wrong indentation on multiline statement");
    }

    if (token.type == TOKEN_BRACKET_LEFT)
    {
        bracket_depth++;
    }

    if (token.type == TOKEN_BRACKET_RIGHT && bracket_depth > 0)
    {
        bracket_depth--;
    }

    if (line_has_token)
    {
        return token;
    }

    line_has_token = true;
    if (indent_has_tab)
    {
        error_exit(ERR_LEX, token.line, "Tab found in indentation");
    }

    int top = indent_stack[indent_stack_count];
    if (line_indent > top)
    {
        if (indent_stack_count >= INDENT_STACK_MAX - 1)
            error_exit(ERR_INTERNAL, line, "Indent stack limit");
        indent_stack_count++;
        indent_stack[indent_stack_count] = line_indent;
        token_stashed = token;
        token_is_stashed = true;
        return scanner_make_token(TOKEN_INDENT, token.line);
    }
    else if (line_indent < top)
    {
        int count = 0;
        while (indent_stack_count > 0 && indent_stack[indent_stack_count] > line_indent)
        {
            indent_stack_count--;
            count++;
        }

        if (indent_stack[indent_stack_count] != line_indent)
        {
            error_exit(ERR_LEX, token.line, "Incorrect indentation");
        }

        dedents_left = count - 1;
        token_stashed = token;
        token_is_stashed = true;
        return scanner_make_token(TOKEN_DEDENT, token.line);
    }

    return token;
}

Token scanner_next(void)
{
    if (hasPeeked)
    {
        hasPeeked = false;
        return peeked;
    }
    return next_token();
}

Token scanner_peek(void)
{
    if (!hasPeeked)
    {
        peeked = next_token();
        hasPeeked = true;
    }
    return peeked;
}

void scanner_free(void)
{
    dstr_free(&lexeme);
}
