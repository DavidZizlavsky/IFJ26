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
AstNode *parse_if_external(Token if_tok, Token *after);
AstNode *parse_lambda_external(Token open, const Token *first_id, Token *after);

#endif // PARSER_H