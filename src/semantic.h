/**
 * Project: IFJ26
 *
 * @file semantic.h
 * @brief Semantic analysis functions
 *
 * @author Josef Jindra
 */

#ifndef SEMANTIC_H
#define SEMANTIC_H

typedef struct AstNode AstNode;

/*
 * Main funct for AST analysys
 * Performs all passes, fills in types and links to the sym table.
 * Exits with error_exit on semantic error.
 */
void semantic_analyze(AstNode *program);

/*
 * Helper functions for individual semantic passes
 */

/* 1 - Register functions and check for 'main' function */
void semantic_pass_register_funcs(AstNode *program);

/* 2 - sets return types for functions by dependencies */
void semantic_pass_infer_types(AstNode *program);

/* 3 - type control, return rules control, handles errors 3-10 */
void semantic_pass_check_bodies(AstNode *program);

/* Frees symbol tables (Call after code generation). AST pointers stored in them */
void semantic_free(void);

#endif /* SEMANTIC_H */