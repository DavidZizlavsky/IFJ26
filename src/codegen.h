/**
 * Project: IFJ26
 *
 * @file codegen.h
 * @brief Generates IFJcode26 instructions
 *
 * @author Michal Hlúch
 */

#ifndef CODEGEN_H
#define CODEGEN_H

#include <stdio.h>

#include "ast.h"

typedef struct
{
    FILE *out;                   // Output file for generated IFJcode26
    int counter;                 // To correctly generate unique jump labels
    const AstNode *current_func; // Current function that is being generated
    size_t indirect_index;       // Index of the next indirect call
} GeneratorData;

/**
 * @brief Generates instructions of node and saves the result on stack.
 *
 * @param data the generator data
 * @param node the AST node
 */
void cg_generate_instructions(GeneratorData *data, const AstNode *node);

/**
 * @brief Generates statements of given node.
 *
 * @param data the generator data
 * @param node the AST node
 */
void cg_generate_statement(GeneratorData *data, const AstNode *node);

/**
 * @brief Generates IFJcode26
 *
 * @param program node of the AST
 * @param out output file where the generated instructions will be saved
 */
void cg_generate(AstNode *program, FILE *out);

#endif