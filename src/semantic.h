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

/**
 * @brief Main function for semantic analysis of AST
 *
 * @note Runs all passes, fills types and links to TS, exits on semantic error
 *
 * @param program Root AST node of the program
 */
void semantic_analyze(AstNode *program);

/**
 * @brief Pass 1: registers functions into main block B0 and checks entry function
 *
 * @param program Root AST node of the program
 */
void semantic_pass_register_funcs(AstNode *program);

/**
 * @brief Pass 2: checks recursion and orders functions by call dependencies
 *
 * @param program Root AST node of the program
 */
void semantic_pass_infer_types(AstNode *program);

/**
 * @brief Pass 3: checks function bodies, types and return rules (errors 3-10)
 *
 * @param program Root AST node of the program
 */
void semantic_pass_check_bodies(AstNode *program);

/**
 * @brief Frees all TS and helper data used during semantic analysis
 *
 * @note Call after code generation because AST nodes point into TS
 */
void semantic_free(void);

#endif /* SEMANTIC_H */