/**
 * Project: IFJ26
 *
 * @file scanner.h
 * @brief Scanner
 *
 * @author David Žižlavský
 */

#ifndef SCANNER_H
#define SCANNER_H

#include "token.h"
#include <stdio.h>

/**
 * @brief Initializes the scanner interface
 *
 * @note Stream is not implicitly set to 'stdin' for simpler unit testing
 *
 * @param stream File descriptor for scanner
 */
void scanner_init(FILE *stream);

/**
 * @brief Returns next token and pops it from the input stream
 *
 * @return Token popped
 */
Token scanner_next(void);

/**
 * @brief Peeks the next token
 *
 * @return Token peeked
 */
Token scanner_peek(void);

/**
 * @brief Performs cleanup of the scanner interface
 */
void scanner_free(void);

#endif