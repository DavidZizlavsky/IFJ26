/**
 * Project: IFJ26
 *
 * @file scanner.c
 * @brief Scanner
 *
 * @author David Žižlavský
 */

#include "scanner.h"
#include <stdio.h>
#include <stdbool.h>

// File descriptor
static FILE *input;

// Line number
static int line;

// If next token is already scanned
static bool hasPeeked;

// Peeked token
static Token peeked;

void scanner_init(FILE *stream)
{
    input = stream;
    line = 1;
    hasPeeked = false;
    fseek(input, 0, SEEK_SET);
}

static Token scan_token(void)
{
    // This is only for testing
    // TODO: continue here
    Token token;
    token.type = TOKEN_EOF;
    token.line = line;
    return token;
}

Token scanner_next(void)
{
    if (hasPeeked)
    {
        hasPeeked = false;
        return peeked;
    }
    return scan_token();
}

Token scanner_peek(void)
{
    if (!hasPeeked)
    {
        peeked = scan_token();
        hasPeeked = true;
    }
    return peeked;
}

void scanner_free(void)
{

}
