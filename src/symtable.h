/**
 * Project: IFJ26
 *
 * @file symtable.h
 * @brief Symbol table implementation
 * Hash table with open addressing (implicit chaining of synonyms)
 * @author Josef Jindra
 *
 */

#ifndef SYMTABLE_H
#define SYMTABLE_H

#include "types.h"
#include <stdbool.h>

typedef struct SymTable SymTable;

/**
 * @brief Data stored for one symbol in the ST
 */
typedef struct SymData
{
    char *name;       /* Name of variable or function */
    bool is_function; /* True if function, false if variable */
    Type *type;       /* Data type from types.h */
    bool defined;     /* True if already defined */
    bool is_mutable;  /* True if mutable (var), false if val */
    int id;           /* Unique symbol ID */
} SymData;

/**
 * @brief Initializes a new empty ST
 *
 * @return Pointer to the new ST, NULL if allocation fails
 */
SymTable *symtable_init(void);

/**
 * @brief Inserts a new symbol into the ST
 *
 * @param table Pointer to ST
 * @param name Name of the symbol (key)
 * @param data Symbol attributes to store
 * @return True on success, false if symbol already exists or allocation fails
 */
bool symtable_insert(SymTable *table, const char *name, SymData *data);

/**
 * @brief Searches for a symbol in the table by its name
 *
 * @param table Pointer to ST
 * @param name Name of the symbol (key)
 * @return Pointer to SymData if found, NULL if not
 */
SymData *symtable_find(SymTable *table, const char *name);

/**
 * @brief Clears the ST and frees all allocated memory
 *
 * @param table Pointer to ST
 */
void symtable_free(SymTable *table);

/**
 * @brief Gets the ID that will be assigned to the next inserted symbol
 *
 * @return Next symbol ID
 */
int symtable_peek_next_id(void);

/**
 * @brief Stack of ST for nested blocks (B0, B1, B2...)
 *
 * @note Works as ADT TStack from IAL, one ST per block
 */
typedef struct ScopeStack ScopeStack;

/**
 * @brief Initializes an empty TS stack (InitStack)
 *
 * @note No block is opened at the start
 *
 * @return Pointer to the new stack, NULL if allocation fails
 */
ScopeStack *scope_init(void);

/**
 * @brief Opens a new block and pushes its TS onto the stack (Push)
 *
 * @param stack Pointer to TS stack
 *
 * @return True on success, false if allocation fails
 */
bool scope_push(ScopeStack *stack);

/**
 * @brief Leaves current block and removes its TS from active stack (Pop)
 *
 * @note Symbols stay in permanent memory for codegen
 *
 * @param stack Pointer to TS stack
 */
void scope_pop(ScopeStack *stack);

/**
 * @brief Inserts a new symbol into the top block (Top)
 *
 * @param stack Pointer to TS stack
 * @param name Name of the symbol
 * @param data Symbol attributes to store
 *
 * @return True on success, false if already defined in this block or allocation fails
 */
bool scope_insert(ScopeStack *stack, const char *name, SymData *data);

/**
 * @brief Searches for a symbol from top block down to main block B0
 *
 * @param stack Pointer to TS stack
 * @param name Name of the symbol
 *
 * @return Pointer to SymData if found, NULL if not
 */
SymData *scope_find(ScopeStack *stack, const char *name);

/**
 * @brief Searches for a symbol only in the current top block
 *
 * @note Used for redefinition check in the same block
 *
 * @param stack Pointer to TS stack
 * @param name Name of the symbol
 *
 * @return Pointer to SymData if found, NULL if not
 */
SymData *scope_find_current(ScopeStack *stack, const char *name);

/**
 * @brief Clears the stack and frees all TS including closed blocks
 *
 * @param stack Pointer to TS stack
 */
void scope_free(ScopeStack *stack);

#endif /* SYMTABLE_H */
