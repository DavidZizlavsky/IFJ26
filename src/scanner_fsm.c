/**
 * Project: IFJ26
 *
 * @file scanner_fsm.c
 * @brief Scanner finite state machine
 *
 * @author David Žižlavský
 */

#include "scanner_fsm.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>

static bool fsm_is_str_escape_sym(int input)
{
    return input == '\\' || input == '"' || input == 'n'  || input == 'r' || input == 't';
}

static bool fsm_is_str_sym(int input)
{
    return input != '\n' && input != '"' && input != '\\' && input != EOF;
}

static bool fsm_is_str_m_sym(int input)
{
    return input != '"' && input != EOF;
}

static bool fsm_is_com_sym(int input)
{
    return input != '\n' && input != EOF;
}

static bool fsm_is_com_b_sym(int input)
{
    return input != '*' && input != '/' && input != EOF;
}

FsmState fsm_next(FsmState state, int input)
{
    switch (state)
    {
        case FSM_NONE:
            return FSM_NONE;
        case FSM_START:
            if (input == ' ' || input == '\t' || input == '\r') return FSM_START;
            if (isalpha(input)) return FSM_ID;
            if (input == '_') return FSM_ID_START;
            if (input == '<') return FSM_LESS_THAN;
            if (input == '>') return FSM_GREATER_THAN;
            if (input == '=') return FSM_ASSIGN;
            if (input == '&') return FSM_AMPERSAND;
            if (input == '|') return FSM_VERTICAL_LINE;
            if (input == '!') return FSM_NOT;
            if (input == '/') return FSM_DIV;
            if (input == '-') return FSM_MINUS;
            if (input == '*') return FSM_MUL;
            if (input == '+') return FSM_PLUS;
            if (input == ')') return FSM_BRACKET_RIGHT;
            if (input == '(') return FSM_BRACKET_LEFT;
            if (input == ';') return FSM_SEMICOLON;
            if (input == ',') return FSM_COMMA;
            if (input == ':') return FSM_COLON;
            if (input == '"') return FSM_STRING_BEG;
            if (input == '@') return FSM_AT;
            if (input == '.') return FSM_DOT;
            if (input == '0') return FSM_ZERO;
            if (input >= '1' && input <= '9') return FSM_INT;
            return FSM_NONE;
        case FSM_ID_START:
            if (isalnum(input) || input == '_') return FSM_ID;
            return FSM_NONE;
        case FSM_ID:
            if (isalnum(input) || input == '_') return FSM_ID;
            return FSM_NONE;
        case FSM_INT:
            if (isdigit(input)) return FSM_INT;
            if (input == 'e' || input == 'E') return FSM_DOUBLE_EXP_BEG;
            if (input == '_') return FSM_INT_DECOR;
            if (input == '.') return FSM_DOUBLE_BEG;
            return FSM_NONE;
        case FSM_INT_DECOR:
            if (input == '_') return FSM_INT_DECOR;
            if (isdigit(input)) return FSM_INT;
            return FSM_NONE;
        case FSM_DOUBLE_BEG:
            if (isdigit(input)) return FSM_DOUBLE;
            return FSM_NONE;
        case FSM_DOUBLE:
            if (isdigit(input)) return FSM_DOUBLE;
            if (input == 'd' || input == 'D') return FSM_DOUBLE_END;
            if (input == 'e' || input == 'E') return FSM_DOUBLE_EXP_BEG;
            if (input == '_') return FSM_DOUBLE_DECOR;
            return FSM_NONE;
        case FSM_DOUBLE_DECOR:
            if (input == '_') return FSM_DOUBLE_DECOR;
            if (isdigit(input)) return FSM_DOUBLE;
            return FSM_NONE;
        case FSM_DOUBLE_END:
            return FSM_NONE;
        case FSM_DOUBLE_EXP_BEG:
            if (isdigit(input)) return FSM_DOUBLE_EXP;
            if (input == '+' || input == '-') return FSM_DOUBLE_EXP_SIGN;
            return FSM_NONE;
        case FSM_DOUBLE_EXP_SIGN:
            if (isdigit(input)) return FSM_DOUBLE_EXP;
            return FSM_NONE;
        case FSM_DOUBLE_EXP:
            if (isdigit(input)) return FSM_DOUBLE_EXP;
            if (input == '_') return FSM_DOUBLE_EXP_DECOR;
            if (input == 'd' || input == 'D') return FSM_DOUBLE_EXP_END;
            return FSM_NONE;
        case FSM_DOUBLE_EXP_END:
            return FSM_NONE;
        case FSM_DOUBLE_EXP_DECOR:
            if (input == '_') return FSM_DOUBLE_EXP_DECOR;
            if (isdigit(input)) return FSM_DOUBLE_EXP;
            return FSM_NONE;
        case FSM_ZERO:
            if (input == '.') return FSM_DOUBLE_BEG;
            if (isdigit(input)) return FSM_ERROR;
            if (input == 'e' || input == 'E') return FSM_DOUBLE_EXP_BEG;
            return FSM_NONE;
        case FSM_STRING_BEG:
            if (input == '"') return FSM_STRING_MULTI_BEG;
            if (fsm_is_str_sym(input)) return FSM_STRING;
            if (input == '\\') return FSM_STRING_ESC;
            return FSM_NONE;
        case FSM_STRING:
            if (fsm_is_str_sym(input)) return FSM_STRING;
            if (input == '"') return FSM_STRING_END;
            if (input == '\\') return FSM_STRING_ESC;
            return FSM_NONE;
        case FSM_STRING_ESC:
            if (fsm_is_str_escape_sym(input)) return FSM_STRING;
            return FSM_NONE;
        case FSM_STRING_END:
            return FSM_NONE;
        case FSM_STRING_MULTI_BEG:
            if (input == '"') return FSM_STRING_MULTI;
            return FSM_NONE;
        case FSM_STRING_MULTI:
            if (fsm_is_str_m_sym(input)) return FSM_STRING_MULTI;
            if (input == '"') return FSM_STRING_MULTI_END1;
            return FSM_NONE;
        case FSM_STRING_MULTI_END1:
            if (fsm_is_str_m_sym(input)) return FSM_STRING_MULTI;
            if (input == '"') return FSM_STRING_MULTI_END2;
            return FSM_NONE;
        case FSM_STRING_MULTI_END2:
            if (fsm_is_str_m_sym(input)) return FSM_STRING_MULTI;
            if (input == '"') return FSM_STRING_MULTI_END3;
            return FSM_NONE;
        case FSM_STRING_MULTI_END3:
            if (input == '"') return FSM_STRING_MULTI_END3;
            return FSM_NONE;
        case FSM_AT:
            if (input == 'm') return FSM_MAIN1;
            return FSM_NONE;
        case FSM_MAIN1:
            if (input == 'a') return FSM_MAIN2;
            return FSM_NONE;
        case FSM_MAIN2:
            if (input == 'i') return FSM_MAIN3;
            return FSM_NONE;
        case FSM_MAIN3:
            if (input == 'n') return FSM_MAIN4;
            return FSM_NONE;
        case FSM_MAIN4:
            if (isalnum(input) || input == '_') return FSM_ERROR;
            return FSM_NONE;
        case FSM_DOT:
            if (isdigit(input)) return FSM_DOUBLE;
            return FSM_NONE;
        case FSM_COLON:
            return FSM_NONE;
        case FSM_COMMA:
            return FSM_NONE;
        case FSM_SEMICOLON:
            return FSM_NONE;
        case FSM_BRACKET_LEFT:
            return FSM_NONE;
        case FSM_BRACKET_RIGHT:
            return FSM_NONE;
        case FSM_PLUS:
            return FSM_NONE;
        case FSM_MINUS:
            return FSM_NONE;
        case FSM_MUL:
            return FSM_NONE;
        case FSM_DIV:
            if (input == '/') return FSM_COMMENT_LINE;
            if (input == '*') return FSM_COMMENT_BLOCK;
            return FSM_NONE;
        case FSM_COMMENT_LINE:
            if (fsm_is_com_sym(input)) return FSM_COMMENT_LINE;
            return FSM_NONE;
        case FSM_COMMENT_BLOCK:
            if (fsm_is_com_b_sym(input) || input == '/') return FSM_COMMENT_BLOCK;
            if (input == '*') return FSM_COMMENT_BLOCK_END1;
            return FSM_NONE;
        case FSM_COMMENT_BLOCK_END1:
            if (fsm_is_com_b_sym(input)) return FSM_COMMENT_BLOCK;
            if (input == '*') return FSM_COMMENT_BLOCK_END1;
            if (input == '/') return FSM_COMMENT_BLOCK_END2;
            return FSM_NONE;
        case FSM_COMMENT_BLOCK_END2:
            return FSM_NONE;
        case FSM_NOT:
            if (input == '=') return FSM_NOT_EQUAL;
            return FSM_NONE;
        case FSM_NOT_EQUAL:
            return FSM_NONE;
        case FSM_VERTICAL_LINE:
            if (input == '|') return FSM_OR;
            return FSM_NONE;
        case FSM_OR:
            return FSM_NONE;
        case FSM_AMPERSAND:
            if (input == '&') return FSM_AND;
            return FSM_NONE;
        case FSM_AND:
            return FSM_NONE;
        case FSM_GREATER_THAN:
            if (input == '=') return FSM_GREATER_OR_EQUAL;
            return FSM_NONE;
        case FSM_GREATER_OR_EQUAL:
            return FSM_NONE;
        case FSM_LESS_THAN:
            if (input == '-') return FSM_ARROW_LEFT;
            if (input == '=') return FSM_LESS_OR_EQUAL;
            return FSM_NONE;
        case FSM_ARROW_LEFT:
            return FSM_NONE;
        case FSM_LESS_OR_EQUAL:
            return FSM_NONE;
        case FSM_ASSIGN:
            if (input == '>') return FSM_LAMBDA;
            if (input == '=') return FSM_EQUAL;
            return FSM_NONE;
        case FSM_LAMBDA:
            return FSM_NONE;
        case FSM_EQUAL:
            return FSM_NONE;
        case FSM_ERROR:
            return FSM_NONE;
    }
    return FSM_NONE;
}

bool fsm_is_final(FsmState state)
{
    switch (state)
    {
        case FSM_NONE:
        case FSM_START:
        case FSM_ID_START:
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
        case FSM_COMMENT_BLOCK:
        case FSM_COMMENT_BLOCK_END1:
        case FSM_VERTICAL_LINE:
        case FSM_AMPERSAND:
        case FSM_ERROR:
            return false;
        case FSM_ID:
        case FSM_INT:
        case FSM_DOUBLE:
        case FSM_DOUBLE_END:
        case FSM_DOUBLE_EXP:
        case FSM_DOUBLE_EXP_END:
        case FSM_ZERO:
        case FSM_STRING_END:
        case FSM_STRING_MULTI_BEG:
        case FSM_STRING_MULTI_END3:
        case FSM_MAIN4:
        case FSM_DOT:
        case FSM_COLON:
        case FSM_COMMA:
        case FSM_SEMICOLON:
        case FSM_BRACKET_LEFT:
        case FSM_BRACKET_RIGHT:
        case FSM_PLUS:
        case FSM_MINUS:
        case FSM_MUL:
        case FSM_DIV:
        case FSM_COMMENT_LINE:
        case FSM_COMMENT_BLOCK_END2:
        case FSM_NOT:
        case FSM_NOT_EQUAL:
        case FSM_OR:
        case FSM_AND:
        case FSM_GREATER_THAN:
        case FSM_GREATER_OR_EQUAL:
        case FSM_LESS_THAN:
        case FSM_ARROW_LEFT:
        case FSM_LESS_OR_EQUAL:
        case FSM_ASSIGN:
        case FSM_LAMBDA:
        case FSM_EQUAL:
            return true;
    }
    return false;
}