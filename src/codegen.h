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

typedef struct {
    FILE *out;
    int counter;
} GeneratorData;


/**
 * @brief Terminates the program with given error message of the node.
 * 
 * @param node the AST node
 * @param message the error message 
 */
void fail(const AstNode *node, const char *message);

/**
 * @brief Checks whether an AST node type is supported by the code generator.
 * 
 * @param node the AST node
 */
bool is_supported(const AstNode *node);

/**
 * @brief Determines whether the AST node calls the print function.
 * 
 * @param node the AST node
 */
bool is_print(const AstNode *node);

/**
 * @brief Validates whether the node can be generated.
 * 
 * @param node the AST node
 */
void check_before_generating(const AstNode *node);

/**
 * @brief Translates nodes into instructions (IFJcode26).
 * 
 * @param data the generator data
 * @param node the AST node
 */
void generate_instructions(GeneratorData *data, const AstNode *node);

/**
 * @brief Generates IFJcode26
 *
 * @param program node of the AST
 * @param out output file where the generated instructions will be saved
 */
void codegen_generate(AstNode *program, FILE *out);