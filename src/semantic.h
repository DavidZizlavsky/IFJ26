/*
Project: Language Compiler for IFJ 2026
Author: Josef Jindra (xjindrj00)
        (doplntě se)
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

/* 2 - Infer return types for functions by dependencies */
void semantic_pass_infer_types(AstNode *program);

/* 3 - Type control, return rules control, handles errors 3-10 */
void semantic_pass_check_bodies(AstNode *program);

#endif /* SEMANTIC_H */