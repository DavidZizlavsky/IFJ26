/**
 * Project: IFJ26
 *
 * @file token.c
 * @brief Tokens from the scanner
 *
 * @author David Žižlavský
 */

#include "token.h"
#include <stdlib.h>

const char *token_get_type_name(TokenType type)
{
    switch (type)
    {
    // Special tokens
    case TOKEN_EOF:
        return "EOF";
    case TOKEN_EOL:
        return "EOL";
    case TOKEN_INDENT:
        return "INDENT";
    case TOKEN_DEDENT:
        return "DEDENT";

    // Identifiers and literals
    case TOKEN_ID:
        return "ID";
    case TOKEN_INT_LITERAL:
        return "INT_LITERAL";
    case TOKEN_DOUBLE_LITERAL:
        return "DOUBLE_LITERAL";
    case TOKEN_STRING_LITERAL:
        return "STRING_LITERAL";

    // Key words
    case TOKEN_KW_DEF:
        return "def";
    case TOKEN_KW_DO:
        return "do";
    case TOKEN_KW_DOUBLE:
        return "Double";
    case TOKEN_KW_ELSE:
        return "else";
    case TOKEN_KW_IF:
        return "if";
    case TOKEN_KW_IMPORT:
        return "import";
    case TOKEN_KW_INT:
        return "Int";
    case TOKEN_KW_RETURN:
        return "return";
    case TOKEN_KW_STRING:
        return "String";
    case TOKEN_KW_THEN:
        return "then";
    case TOKEN_KW_UNIT:
        return "Unit";
    case TOKEN_KW_VAL:
        return "val";
    case TOKEN_KW_VAR:
        return "var";
    case TOKEN_KW_WHILE:
        return "while";

    // Extensions
    case TOKEN_KW_BOOLEAN:
        return "Boolean";
    case TOKEN_KW_CASE:
        return "case";
    case TOKEN_KW_CLASS:
        return "class";
    case TOKEN_KW_EXTENSION:
        return "extension";
    case TOKEN_KW_FOR:
        return "for";
    case TOKEN_KW_LIST:
        return "List";
    case TOKEN_KW_MATCH:
        return "match";
    case TOKEN_KW_TYPE:
        return "type";
    case TOKEN_KW_TRUE:
        return "true";
    case TOKEN_KW_FALSE:
        return "false";

    // Logic operators
    case TOKEN_NOT:
        return "!";
    case TOKEN_AND:
        return "&&";
    case TOKEN_OR:
        return "||";

    // Comparison operators
    case TOKEN_EQUAL:
        return "==";
    case TOKEN_NOT_EQUAL:
        return "!=";
    case TOKEN_LESS_THAN:
        return "<";
    case TOKEN_LESS_OR_EQUAL:
        return "<=";
    case TOKEN_GREATER_THAN:
        return ">";
    case TOKEN_GREATER_OR_EQUAL:
        return ">=";

    // Math operators
    case TOKEN_PLUS:
        return "+";
    case TOKEN_MINUS:
        return "-";
    case TOKEN_MUL:
        return "*";
    case TOKEN_DIV:
        return "/";

    // Others
    case TOKEN_MAIN:
        return "@main";
    case TOKEN_ASSIGN:
        return "=";
    case TOKEN_SEMICOLON:
        return ";";
    case TOKEN_DOT:
        return ".";
    case TOKEN_COLON:
        return ":";
    case TOKEN_COMMA:
        return ",";
    case TOKEN_BRACKET_LEFT:
        return "(";
    case TOKEN_BRACKET_RIGHT:
        return ")";
    case TOKEN_LAMBDA_ARROW:
        return "=>";
    case TOKEN_ARROW_LEFT:
        return "<-";
    case TOKEN_UNDERSCORE:
        return "_";
    }

    return TOKEN_UNNAMED;
}

void token_free_string(Token *token)
{
    if (token->type == TOKEN_ID || token->type == TOKEN_STRING_LITERAL)
    {
        if (token->value.s == NULL)
            return;
        free(token->value.s);
        token->value.s = NULL;
    }
}