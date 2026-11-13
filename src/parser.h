/**
 * Project: IFJ26
 *
 * @file parser.h
 * @brief Recursive descent parser interface
 *
 * @author Daniel Forman
 */

#ifndef PARSER_H
#define PARSER_H

#include "ast.h"

AstNode *parse_program(void);

#endif // PARSER_H