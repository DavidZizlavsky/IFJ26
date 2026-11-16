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

void error_exit(ErrorCode code, int line, const char *format, ...)
{
    if (line > 0)
        fprintf(stderr, "Error (line %i): ", line);
    else
        fprintf(stderr, "Error: ");

    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    fputc('\n', stderr);

    exit(code);
}