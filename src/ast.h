/**
 * Project: IFJ26
 *
 * @file ast.h
 * @brief Abstract Syntax Tree 
 *
 * @author Daniel Forman
 */

#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "token.h"
#include "types.h"

typedef enum {
    NODE_INT_LIT,
    NODE_DOUBLE_LIT,
    NODE_STRING_LIT,
    NODE_UNIT_LIT,
    NODE_BOOL_LIT,
    NODE_VAR,
    NODE_BINOP,
    NODE_UNOP,
    NODE_CALL,
    NODE_MEMBER,
    NODE_LAMBDA,

    NODE_VAR_DEF,
    NODE_ASSIGN,
    NODE_IF,
    NODE_WHILE,
    NODE_FOR,
    NODE_RETURN,
    NODE_BLOCK,
    NODE_PARAM,

    NODE_FUNC_DEF,
    NODE_PROGRAM
} NodeKind;

typedef struct AstNode AstNode;

typedef struct {
    AstNode **items;
    size_t count;
    size_t cap;
} NodeList;

#endif // AST_H