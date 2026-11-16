/**
 * Project: IFJ26
 *
 * @file scanner_util.h
 * @brief Scanner helper functions
 *
 * @author David Žižlavský
 */

#ifndef SCANNER_UTIL_H
#define SCANNER_UTIL_H

#include "scanner.h"
#include "dynstr.h"

/**
 * @brief Checks if string is a keyword
 * 
 * @note Input string must be trimmed
 * 
 * @param input Cleaned string that will be checked
 * @return Corresponding token type or TOKEN_ID if string is not keyword
 */
TokenType scanner_is_keyword(const char *input);

/**
 * @brief Parses string to INT literal
 * 
 * @note Input string must be trimmed and valid
 * 
 * @param input Cleaned string that will be parsed
 * @return Value of the literal
 */
long long scanner_parse_int_literal(const char *input);

/**
 * @brief Parses string to DOUBLE literal
 * 
 * @note Input string must be trimmed and valid
 * 
 * @param input Cleaned string that will be parsed
 * @return Value of the literal
 */
double scanner_parse_double_literal(const char *input);

/**
 * @brief Decodes string escaping
 * 
 * @note Input string must be trimmed and valid
 * 
 * @note DynStr* output parameter is initialized in this function
 * 
 * @param input Cleaned string that will be decoded
 * @param output Result will be outputted to this DynStr
 * @return True if decoding was successfull, false on escaping fail
 */
bool scanner_decode_string(const char *input, DynStr *output);

#endif