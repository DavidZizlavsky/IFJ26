/**
 * Project: IFJ26
 *
 * @file expr.h
 * @brief Expression parser interface
 *
 * @author Daniel Forman
 */

#ifndef EXPR_H
#define EXPR_H

#include "ast.h"

AstNode *parse_expr(void);
AstNode *parse_expr_from(Token first);
Token expr_next_token(void);

#endif