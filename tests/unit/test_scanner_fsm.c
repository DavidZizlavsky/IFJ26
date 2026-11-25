/**
 * Project: IFJ26
 *
 * @file test_scanner_fsm.c
 * @brief Unit tests for scanner FSM
 */

#include "scanner_fsm.h"
#include "test.h"
#include <stdio.h>

static FsmState test_run(const char *string)
{
    FsmState state = FSM_START;
    while (*string != '\0')
    {
        state = fsm_next(state, *string);
        if (state == FSM_NONE)
        {
            return FSM_NONE;
        }
        string++;
    }
    return state;
}

int main(void)
{
    // ID
    CHECK(test_run("abcd_123_456") == FSM_ID);
    CHECK(test_run("_a") == FSM_ID);
    CHECK(test_run("_") != FSM_ID);
    CHECK(test_run("_m_azAZ019__") == FSM_ID);
    // ZERO
    CHECK(test_run("0") == FSM_ZERO);
    CHECK(!fsm_is_final(test_run("0.")));
    // DOUBLE, INT, exponents
    CHECK(test_run("0.9") == FSM_DOUBLE);
    CHECK(test_run("1234567890") == FSM_INT);
    CHECK(test_run("987_654_321_000") == FSM_INT);
    CHECK(test_run("1_2_3") == FSM_INT);
    CHECK(!fsm_is_final(test_run("1_2_3_")));
    CHECK(!fsm_is_final(test_run("1e")));
    CHECK(!fsm_is_final(test_run("654e")));
    CHECK(!fsm_is_final(test_run("0e")));
    CHECK(fsm_is_final(test_run("0e+20")));
    CHECK(fsm_is_final(test_run("0e-90")));
    CHECK(fsm_is_final(test_run("0e0")));
    CHECK(fsm_is_final(test_run("0e1")));
    CHECK(fsm_is_final(test_run("0e+2")));
    CHECK(fsm_is_final(test_run("0e-4")));
    CHECK(fsm_is_final(test_run("1e0")));
    CHECK(fsm_is_final(test_run("2e1")));
    CHECK(fsm_is_final(test_run("3e+2")));
    CHECK(fsm_is_final(test_run("4e-4")));
    CHECK(fsm_is_final(test_run("4e-3_010_999")));
    CHECK(fsm_is_final(test_run("0e+2_300_000")));
    CHECK(!fsm_is_final(test_run("0e+2_300_000_")));
    CHECK(fsm_is_final(test_run("0.32d")));
    CHECK(fsm_is_final(test_run("0.67D")));
    CHECK(fsm_is_final(test_run("7.32d")));
    CHECK(fsm_is_final(test_run("7.67D")));
    // DOT
    CHECK(test_run(".") == FSM_DOT);
    CHECK(!fsm_is_final(test_run("..")));
    CHECK(!fsm_is_final(test_run(".aZ109")));
    // @main
    CHECK(!fsm_is_final(test_run("@")));
    CHECK(!fsm_is_final(test_run("@a")));
    CHECK(!fsm_is_final(test_run("@m")));
    CHECK(!fsm_is_final(test_run("@ma")));
    CHECK(!fsm_is_final(test_run("@mai")));
    CHECK(test_run("@main") == FSM_MAIN4);
    CHECK(!fsm_is_final(test_run("@main1234")));
    CHECK(!fsm_is_final(test_run("@maining")));
    // STRING
    CHECK(fsm_is_final(test_run("\"ab019 test \"")));
    CHECK(fsm_is_final(test_run("\" \\n\"")));
    CHECK(fsm_is_final(test_run("\"!_:?\\t\\r\\n\\\\\"")));
    CHECK(fsm_is_final(test_run("\"\"")));
    CHECK(test_run("\"unended string\\ntest") == FSM_STRING);
    CHECK(test_run("\"ended string test\"") == FSM_STRING_END);
    CHECK(!fsm_is_final(test_run("\"str with new line \n \"")));
    CHECK(fsm_is_final(test_run("\"str with tab \t \"")));
    CHECK(fsm_is_final(test_run("\"##-.,!ůú)¨)=+-ö\"")));
    // MULTI STRING
    CHECK(fsm_is_final(test_run("\"\"\" MULTI str \t test.,$§+-\\n \n \"\"\"")));
    CHECK(fsm_is_final(test_run("\"\"\" MULTI str end \"\"\"\"\"")));
    CHECK(!fsm_is_final(test_run("\"\"\" MULTI str missing end\"\"")));
    CHECK(!fsm_is_final(test_run("\"\"\" MULTI str missing end2")));
    // COMMENTS
    CHECK(fsm_is_final(test_run("//line comment 01987,.-!\"(/')")));
    CHECK(!fsm_is_final(test_run("//line break on new line\n")));
    CHECK(fsm_is_final(test_run("//line break on new line\ttab")));
    CHECK(fsm_is_final(test_run("/*tab\tnl\n\\\"\\m\n*/")));
    CHECK(fsm_is_final(test_run("/*tab\tnl\n\\\"\\m\n***/")));
    CHECK(!fsm_is_final(test_run("/*tab\tnl\n\\\"\\m\n***")));
    CHECK(fsm_is_final(test_run("/*block 1-line only*/")));
    CHECK(test_run("/*block 1-line only*******/") == FSM_COMMENT_BLOCK_END2);
    // LOGIC AND ARITMETIC OPERATORS
    CHECK(test_run("+") == FSM_PLUS);
    CHECK(test_run("-") == FSM_MINUS);
    CHECK(test_run("/") == FSM_DIV);
    CHECK(test_run("*") == FSM_MUL);
    CHECK(test_run("!") == FSM_NOT);
    CHECK(test_run("!=") == FSM_NOT_EQUAL);
    CHECK(test_run("||") == FSM_OR);
    CHECK(test_run("&&") == FSM_AND);
    CHECK(test_run(">") == FSM_GREATER_THAN);
    CHECK(test_run(">=") == FSM_GREATER_OR_EQUAL);
    CHECK(test_run("<") == FSM_LESS_THAN);
    CHECK(test_run("<-") == FSM_ARROW_LEFT);
    CHECK(test_run("<=") == FSM_LESS_OR_EQUAL);
    CHECK(test_run("=") == FSM_ASSIGN);
    CHECK(test_run("=>") == FSM_LAMBDA);
    CHECK(test_run("==") == FSM_EQUAL);
    CHECK(test_run("_") == FSM_ID_START);
    CHECK(!fsm_is_final(test_run("+ ")));
    CHECK(!fsm_is_final(test_run("- ")));
    CHECK(!fsm_is_final(test_run("/ ")));
    CHECK(!fsm_is_final(test_run("* ")));
    CHECK(!fsm_is_final(test_run("! ")));
    CHECK(!fsm_is_final(test_run("!= ")));
    CHECK(!fsm_is_final(test_run("|| ")));
    CHECK(!fsm_is_final(test_run("&& ")));
    CHECK(!fsm_is_final(test_run("> ")));
    CHECK(!fsm_is_final(test_run(">= ")));
    CHECK(!fsm_is_final(test_run("< ")));
    CHECK(!fsm_is_final(test_run("<- ")));
    CHECK(!fsm_is_final(test_run("<= ")));
    CHECK(!fsm_is_final(test_run("= ")));
    CHECK(!fsm_is_final(test_run("=> ")));
    CHECK(!fsm_is_final(test_run("== ")));
    CHECK(fsm_is_final(test_run("+")));
    CHECK(fsm_is_final(test_run("-")));
    CHECK(fsm_is_final(test_run("/")));
    CHECK(fsm_is_final(test_run("*")));
    CHECK(fsm_is_final(test_run("!")));
    CHECK(fsm_is_final(test_run("!=")));
    CHECK(fsm_is_final(test_run("||")));
    CHECK(fsm_is_final(test_run("&&")));
    CHECK(fsm_is_final(test_run(">")));
    CHECK(fsm_is_final(test_run(">=")));
    CHECK(fsm_is_final(test_run("<")));
    CHECK(fsm_is_final(test_run("<-")));
    CHECK(fsm_is_final(test_run("<=")));
    CHECK(fsm_is_final(test_run("=")));
    CHECK(fsm_is_final(test_run("=>")));
    CHECK(fsm_is_final(test_run("==")));
    CHECK(test_run("&") == FSM_AMPERSAND);
    CHECK(test_run("|") == FSM_VERTICAL_LINE);
    CHECK(!fsm_is_final(test_run("&")));
    CHECK(!fsm_is_final(test_run("|")));
    return TEST_RESULT();
}