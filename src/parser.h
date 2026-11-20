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
#include "scanner.h"

AstNode *parse_program(void);
Type *parse_type_external(Token *after);
void types_free_all(void);

#endif // PARSER_H