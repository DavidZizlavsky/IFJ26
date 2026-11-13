/**
 * Project: IFJ26
 *
 * @file codegen_util.h
 * @brief Helper functions for codegen.c
 *
 * @author Michal Hlúch
 */

#ifndef CODEGEN_UTIL_H
#define CODEGEN_UTIL_H

#include <stdbool.h>
#include <stdio.h>

#include "codegen.h"
#include "symtable.h"
#include "ast.h"

/**
 * @brief Terminates the program.
 * 
 * @param node the AST node
 * @param message the error message
 */
void cg_fail(const AstNode *node, const char *message);

/**
 * @brief Checks whether the node is a print function.
 * 
 * @param node the AST node
 */
bool cg_is_print(const AstNode *node);

/**
 * @brief Checks whether the given node contains indirect calls.
 * 
 * @param node the ast node
 * 
 * @return true if it contains, otherwise false
 */
bool cg_is_indirect_call(const AstNode *node);

/**
 * @brief Checks whether the given type is a number (int or double)..
 * 
 * @param kind the type kind
 * 
 * @return true if the kind is number, otherwise false
 */
bool cg_is_number(TypeKind kind);

/**
 * @brief Checks if the binop operation is valid for given operation.
 * 
 * @param op the operation
 * @param strings true if its string operations, otherwise false
 * 
 * @return true if the bi-op is valid, otherwise false
 */
bool cg_is_valid_binop(TokenType op, bool strings);

/**
 * @brief Checks whether the type of the node is unit.
 * 
 * @param node the AST node
 * 
 * @return true if the node is unit, otherwise false
 */
bool cg_is_unit(const AstNode *node);

/**
 * @brief Generates string letters are in normal form, special characters are converted to ASCII code.
 * 
 * @param out the output file
 * @param value the input
 */
void cg_generate_string(FILE *out, const char *value);

/**
 * @brief Converts numbers to correct type.
 * 
 * @param data the generator data
 * @param expected the expected kind
 * @param current the current kind
 */
void cg_convert_numbers(GeneratorData *data, TypeKind expected, TypeKind current);

/**
 * @brief Returns the IFJcode26 instruction for the given operator.
 * Also allows to negate whether the result should be negated (for <=, >=, !=).
 * 
 * @param op the operation
 * @param ints whether the numbers are both Int, otherwise false
 * @param negate whether the result should be negated, otherwise false
 * 
 * @return the instruction of the given operator
 */
const char *cg_get_instruction(TokenType op, bool ints, bool *negate);


/**
 * @brief Returns the name of the function.
 * 
 * @param node the AST node
 * 
 * @return the name of the function that will be called
 */
const char *cg_get_call_name(const AstNode *node);

/**
 * @brief Returns the signature of the call function
 * 
 * @param node the AST node
 * 
 * @return the Type of call func, if not found then NULL
 */
const Type *cg_call_signature(const AstNode *node);

/**
 * @brief Generates instructions for VALMEM expansion.
 *
 * Supported members:
 * - toString: Any -> String
 * - toInt: Double -> Int
 * - floor: Double -> Double
 * - length: String -> Int
 *
 * @param data the generator data
 * @param node the AST node
 */
void cg_generate_member(GeneratorData *data, const AstNode *node);


/**
 * @brief Collects parameters, local definitions and for iterators.
 *
 * @param function the function definition
 * @return List of borrowed AST nodes. A NODE_FOR entry represents its iterator.
 *         Release the items array with free() after use.
 * 
 * AI: Claude, prompt "Vytvoř mi funkce, které projdou AST nody a vyčtou deklarace proměnných dané funkce, abych mohl vygenerovat všechny DEFVAR na začátku funkce."
 */
NodeList cg_collect_locals(const AstNode *node);

/**
 * @brief Returns the resolved symbol of a local declaration or use.
 * 
 * @param node the AST node
 * 
 * @return symdata for the given node 
 */
SymData *cg_get_local_symbol(const AstNode *node);

/**
 * @brief Generates instruction based on the paramater that is modifying local var.
 * 
 * @param out the output file
 * @param instr the instruction
 * @param sym the sym data of the variable
 */
void cg_format_lf(FILE *out, const char *instr, SymData *sym);

/**
 * @brief Generates built-in functions.
 * 
 * @param data the generator data
 * 
 * AI: ChatGPT, prompt "Generate functions: readLine, readInt, readDouble, readBoolean, toInt, strLength, toStr, chr, ord, subStr, floor based on the IFJcode26 specifications."
 */
void cg_generate_built_in_functions(GeneratorData *data);

#endif