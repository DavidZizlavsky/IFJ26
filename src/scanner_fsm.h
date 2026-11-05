/**
 * Project: IFJ26
 *
 * @file scanner_fsm.h
 * @brief Scanner finite state machine
 *
 * @author David Žižlavský
 */

#ifndef SCANNER_FSM_H
#define SCANNER_FSM_H

#include <stdbool.h>

/**
 * @brief Enum of all scanner FSM's states
 */
typedef enum {
    FSM_NONE = -1,
    FSM_START,
    FSM_ID_START,
    FSM_ID,
    FSM_INT,
    FSM_INT_DECOR,
    FSM_DOUBLE_BEG,
    FSM_DOUBLE,
    FSM_DOUBLE_DECOR,
    FSM_DOUBLE_END,
    FSM_DOUBLE_EXP_BEG,
    FSM_DOUBLE_EXP_SIGN,
    FSM_DOUBLE_EXP,
    FSM_DOUBLE_EXP_END,
    FSM_DOUBLE_EXP_DECOR,
    FSM_ZERO,
    FSM_STRING_BEG,
    FSM_STRING,
    FSM_STRING_ESC,
    FSM_STRING_END,
    FSM_STRING_MULTI_BEG,
    FSM_STRING_MULTI,
    FSM_STRING_MULTI_END1,
    FSM_STRING_MULTI_END2,
    FSM_STRING_MULTI_END3,
    FSM_AT,
    FSM_MAIN1,
    FSM_MAIN2,
    FSM_MAIN3,
    FSM_MAIN4,
    FSM_DOT,
    FSM_COLON,
    FSM_COMMA,
    FSM_SEMICOLON,
    FSM_BRACKET_LEFT,
    FSM_BRACKET_RIGHT,
    FSM_PLUS,
    FSM_MINUS,
    FSM_MUL,
    FSM_DIV,
    FSM_COMMENT_LINE,
    FSM_COMMENT_BLOCK,
    FSM_COMMENT_BLOCK_END1,
    FSM_COMMENT_BLOCK_END2,
    FSM_NOT,
    FSM_NOT_EQUAL,
    FSM_VERTICAL_LINE,
    FSM_OR,
    FSM_AMPERSAND,
    FSM_AND,
    FSM_GREATER_THAN,
    FSM_GREATER_OR_EQUAL,
    FSM_LESS_THAN,
    FSM_ARROW_LEFT,
    FSM_LESS_OR_EQUAL,
    FSM_ASSIGN,
    FSM_LAMBDA,
    FSM_EQUAL,
    FSM_ERROR
} FsmState;

/**
 * @brief Makes one step through FSM
 * 
 * @note Input parameter is of type int instead of char because of EOF
 * 
 * @param state Previous state in FSM
 * @param input Input to be processed
 * @return New state from FSM
 */
FsmState fsm_next(FsmState state, int input);

/**
 * @brief Checks if FSM's state is final
 * 
 * @param state State of FSM
 * @return True if it is final, false if not
 */
bool fsm_is_final(FsmState state);

#endif