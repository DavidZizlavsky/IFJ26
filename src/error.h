/**
 * Project: IFJ26
 *
 * @file error.h
 * @brief Error codes and exit on error function
 *
 * @author David Žižlavský
 */

#ifndef ERROR_H
#define ERROR_H

typedef enum
{
    ERR_OK = 0,
    ERR_LEX = 1,
    ERR_SYNTAX = 2,
    ERR_SEM_UNDEF = 3,
    ERR_SEM_REDEF = 4,
    ERR_SEM_ARGS = 5,
    ERR_SEM_TYPE = 6,
    ERR_SEM_IMMUT = 7,
    ERR_SEM_OTHER = 10,
    ERR_INTERNAL = 99
} ErrorCode;

_Noreturn void error_exit(ErrorCode code, int line, const char *fmt, ...);

#endif