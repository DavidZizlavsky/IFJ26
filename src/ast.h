/**
 * Project: IFJ26
 *
 * @file ast.h
 * @brief Abstract syntax tree (AST) definitions for parsed constructs.
 *
 * @author Daniel Forman
 */

#ifndef AST_H
#define AST_H

#include "token.h"
#include "types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

struct SymData;

/** @brief Kinds of nodes in the abstract syntax tree (literals, expressions, statements, declarations). */
typedef enum
{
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
    NODE_BREAK,
    NODE_CONTINUE,
    NODE_RETURN,
    NODE_BLOCK,
    NODE_PARAM,

    NODE_FUNC_DEF,
    NODE_PROGRAM
} NodeKind;

typedef struct AstNode AstNode;

/** @brief Growable list of child AST node pointers (for blocks, arguments, parameters, guards, etc.). */
typedef struct
{
    AstNode **items;
    size_t count;
    size_t cap;
} NodeList;

/** @brief Single node in the abstract syntax tree with node-specific payload in `as`. */
struct AstNode
{
    NodeKind kind;
    int line;
    Type *type;

    union {
        long long i;
        double d;
        char *s;
        bool b;

        struct
        {
            char *name;
            struct SymData *sym;
        } var;

        struct
        {
            TokenType op;
            AstNode *left;
            AstNode *right;
        } binop;

        struct
        {
            TokenType op;
            AstNode *operand;
        } unop;

        struct
        {
            char *name;
            AstNode *callee;
            NodeList args;
        } call;

        struct
        {
            AstNode *target;
            char *member_name;
            NodeList args;
            bool is_call;
        } member;

        struct
        {
            NodeList params;
            Type *ret_type;
            AstNode *body;
            char *cg_label;
        } lambda;

        struct
        {
            char *name;
            bool is_var;
            Type *declared;
            AstNode *init;
            struct SymData *sym;
        } var_def;

        struct
        {
            char *name;
            Type *type;
            struct SymData *sym;
        } param;

        struct
        {
            char *name;
            AstNode *value;
            struct SymData *sym;
        } assign;

        struct
        {
            AstNode *cond;
            AstNode *then_b;
            AstNode *else_b;
            bool is_expr;
        } if_stmt;

        struct
        {
            AstNode *cond;
            AstNode *body;
        } while_stmt;

        struct
        {
            char *iter_name;
            AstNode *iterable;
            AstNode *from;
            AstNode *to;
            AstNode *step;
            bool inclusive;
            NodeList guards;
            AstNode *body;
            struct SymData *sym;
        } for_stmt;

        struct
        {
            AstNode *value;
        } ret;

        NodeList block;
        NodeList program;

        struct
        {
            char *name;
            NodeList params;
            Type *ret_type;
            bool ret_explicit;
            bool is_main;
            AstNode *body;
            struct SymData *sym;
        } func;
    } as;
};

/**
 * @brief Allocates a new AST node of the given kind at the specified source line.
 *
 * @param kind Node kind to create.
 * @param line Source line number.
 * @return Newly allocated AST node pointer.
 */
AstNode *ast_new(NodeKind kind, int line);

/**
 * @brief Prepares an empty node list before pushing elements.
 *
 * @param l Node list to initialize.
 */
void nodelist_init(NodeList *l);

/**
 * @brief Appends a child node to the list, growing capacity when needed.
 *
 * @param l Target node list.
 * @param n AST node to append.
 * @return true on success, false if allocation fails.
 */
bool nodelist_push(NodeList *l, AstNode *n);

/**
 * @brief Frees the backing array of a node list (without freeing its nodes).
 *
 * @param l Node list to clean up.
 */
void nodelist_free(NodeList *l);

/**
 * @brief Recursively frees an AST subtree and its owned strings or child lists.
 *
 * @param n Root node of the subtree to free.
 */
void ast_free(AstNode *n);

/**
 * @brief Prints a readable representation of an AST subtree to a file stream.
 *
 * @param n AST node to print.
 * @param out Output stream (e.g. stdout or stderr).
 */
void ast_print(const AstNode *n, FILE *out);

#endif