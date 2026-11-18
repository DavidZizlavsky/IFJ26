/**
 * Project: IFJ26
 *
 * @file error.h
 * @brief Exit on error function
 *
 * @author David Žižlavský
 */

#include "error.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static const char *get_error_code_name(ErrorCode code)
{
    switch (code)
    {
    case ERR_OK:
        return "OK";
    case ERR_LEX:
        return "LEX";
    case ERR_SYNTAX:
        return "SYNTAX";
    case ERR_SEM_UNDEF:
        return "SEM_UNDEF";
    case ERR_SEM_REDEF:
        return "SEM_REDEF";
    case ERR_SEM_ARGS:
        return "SEM_ARGS";
    case ERR_SEM_TYPE:
        return "SEM_TYPE";
    case ERR_SEM_IMMUT:
        return "SEM_IMMUT";
    case ERR_SEM_OTHER:
        return "SEM_OTHER";
    case ERR_INTERNAL:
        return "INTERNAL";
    }
    return NULL;
}

void error_exit(ErrorCode code, int line, const char *format, ...)
{
    if (line > 0)
        fprintf(stderr, "%s Error (line %i): ", get_error_code_name(code), line);
    else
        fprintf(stderr, "%s Error: ", get_error_code_name(code));

    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    fputc('\n', stderr);

    exit(code);
}