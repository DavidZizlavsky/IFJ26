/**
 * Project: IFJ26
 *
 * @file codegen.h
 * @brief Generates IFJcode26 instructions
 *
 * @author Michal Hlúch
 */

#include <stdio.h>

typedef struct AstNode AstNode;

/**
 * @brief Generates IFJcode26
 *
 * @param program node of the AST
 * @param out output file where the generated instructions will be saved
 */
void codegen_generate(AstNode *program, FILE *out);