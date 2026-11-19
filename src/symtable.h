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

typedef struct SymData
{
    char *name;       /* Name of var/function */
    bool is_function; /* True == function, false == variable */
    Type *type;       /* Data type from types.h */
    bool defined;     /* True if already defined (not just declared) */
    bool is_mutable;  /* True if mutable (can be reassigned) */
    int id;           /* Unique ID for the symbol (used for code generation) */
    /* !! Ill add more attributes later !! */
} SymData;

/*
 * Init and ret new empty sym table
 */
SymTable *symtable_init(void);

/*
 * Inserts a new symbol into the table.
 * Returns true == success, false ==memory alloc failed / symbol already exists.
 */
bool symtable_insert(SymTable *table, const char *name, SymData *data);

/*
 * Searches for symbol by its name.
 * Pointer => SymData if found, or NULL if doesn't exist.
 */
SymData *symtable_find(SymTable *table, const char *name);

/*
 * Clears the symbol table and frees all associated memory
 */
void symtable_free(SymTable *table);

/* Returns id that will be assigned to the next inserted symbol */
int symtable_peek_next_id(void);

/*
 * Stack structure of symbol tables for nested blocks (B0, B1, B2...).
 * Works as ADT TStack (inspired by IAL 3.), one sym table for each block.
 */
typedef struct ScopeStack ScopeStack;

/*
 * Init and ret empty stack (InitStack). still not opening blocks.
 */
ScopeStack *scope_init(void);

/*
 * when going in a new block (Push) - push a new sym table to top of the stack.
 * Returns true == success, false == memory alloc failed.
 */
bool scope_push(ScopeStack *stack);

/*
 * when leaving a block (Pop) - remove top block from active stack.
 * symbols have to stay in permanent memory for code generation.
 */
void scope_pop(ScopeStack *stack);

/*
 * Inserts a new symbol into the top block (Top).
 * Returns true == success, False == already defined in this block / no memory.
 */
bool scope_insert(ScopeStack *stack, const char *name, SymData *data);

/*
 * Searches for symbol from the top block down to the main block (B0).
 * Pointer => SymData if found, or NULL if doesn't exist.
 */
SymData *scope_find(ScopeStack *stack, const char *name);

/*
 * Searches only in the current top block of the stack.
 * Used to check for redefinition in the same block.
 */
SymData *scope_find_current(ScopeStack *stack, const char *name);

/*
 * Clears the stack and frees all symbol tables (including closed blocks).
 */
void scope_free(ScopeStack *stack);

#endif /* SYMTABLE_H */
