/**
 * Project: IFJ26
 *
 * @file scanner_util.c
 * @brief Scanner helper functions
 *
 * @author David Žižlavský
 */

#include "scanner_util.h"
#include "error.h"
#include <stdlib.h>
#include <string.h>

TokenType scanner_is_keyword(const char *input)
{
    // Core keywords
    if (strcmp(input, "def") == 0)
        return TOKEN_KW_DEF;
    if (strcmp(input, "do") == 0)
        return TOKEN_KW_DO;
    if (strcmp(input, "Double") == 0)
        return TOKEN_KW_DOUBLE;
    if (strcmp(input, "else") == 0)
        return TOKEN_KW_ELSE;
    if (strcmp(input, "if") == 0)
        return TOKEN_KW_IF;
    if (strcmp(input, "import") == 0)
        return TOKEN_KW_IMPORT;
    if (strcmp(input, "Int") == 0)
        return TOKEN_KW_INT;
    if (strcmp(input, "return") == 0)
        return TOKEN_KW_RETURN;
    if (strcmp(input, "String") == 0)
        return TOKEN_KW_STRING;
    if (strcmp(input, "then") == 0)
        return TOKEN_KW_THEN;
    if (strcmp(input, "Unit") == 0)
        return TOKEN_KW_UNIT;
    if (strcmp(input, "val") == 0)
        return TOKEN_KW_VAL;
    if (strcmp(input, "var") == 0)
        return TOKEN_KW_VAR;
    if (strcmp(input, "while") == 0)
        return TOKEN_KW_WHILE;
    // Extensions
    if (strcmp(input, "Boolean") == 0)
        return TOKEN_KW_BOOLEAN;
    if (strcmp(input, "case") == 0)
        return TOKEN_KW_CASE;
    if (strcmp(input, "class") == 0)
        return TOKEN_KW_CLASS;
    if (strcmp(input, "extension") == 0)
        return TOKEN_KW_EXTENSION;
    if (strcmp(input, "for") == 0)
        return TOKEN_KW_FOR;
    if (strcmp(input, "List") == 0)
        return TOKEN_KW_LIST;
    if (strcmp(input, "match") == 0)
        return TOKEN_KW_MATCH;
    if (strcmp(input, "type") == 0)
        return TOKEN_KW_TYPE;
    if (strcmp(input, "true") == 0)
        return TOKEN_KW_TRUE;
    if (strcmp(input, "false") == 0)
        return TOKEN_KW_FALSE;
    // Return TOKEN_ID if it is not a keyword
    return TOKEN_ID;
}

static void scanner_strip_separators(char *input)
{
    size_t index = 0;
    for (size_t i = 0; i <= strlen(input); i++)
    {
        if (input[i] == '_' || input[i] == 'd' || input[i] == 'D')
        {
            continue;
        }
        if (index != i)
            input[index] = input[i];
        index++;
    }
}

long long scanner_parse_int_literal(const char *input)
{
    size_t input_length = strlen(input);
    if (input_length == 0)
        return 0;

    char *buffer = malloc(strlen(input) + 1);
    strcpy(buffer, input);
    scanner_strip_separators(buffer);
    long long result = strtoll(buffer, NULL, 10);
    free(buffer);

    return result;
}

double scanner_parse_double_literal(const char *input)
{
    size_t input_length = strlen(input);
    if (input_length == 0)
        return 0.0;

    char *buffer = malloc(strlen(input) + 1);
    strcpy(buffer, input);
    scanner_strip_separators(buffer);
    double result = strtod(buffer, NULL);
    free(buffer);

    return result;
}

bool scanner_decode_string(const char *input, DynStr *output)
{
    if (!dstr_init(output))
    {
        error_exit(ERR_INTERNAL, 0, "dstr_init failed for scanner string decoding");
    }

    while (*input != '\0')
    {
        char next = *input;
        if (next != '\\')
        {
            if (!dstr_append_char(output, next))
            {
                error_exit(ERR_INTERNAL, 0, "dstr_append_char failed for scanner string decoding");
            }
            input++;
            continue;
        }

        if (next == '\\')
        {
            input++;
            next = *input;

            char next_char = '\0';
            switch (next)
            {
            case '\\':
                next_char = '\\';
                break;
            case 'n':
                next_char = '\n';
                break;
            case 't':
                next_char = '\t';
                break;
            case 'r':
                next_char = '\r';
                break;
            case '"':
                next_char = '"';
                break;
            default:
                break;
            }

            if (next_char == '\0')
            {
                dstr_free(output);
                return false;
            }

            if (!dstr_append_char(output, next_char))
            {
                error_exit(ERR_INTERNAL, 0, "dstr_append_char failed for scanner string decoding");
            }
            input++;
        }
    }

    return true;
}