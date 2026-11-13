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

#include <stdbool.h>
#include "types.h"

typedef struct SymTable SymTable;

typedef struct SymData
{
    char *name;       /* Name of var/function */
    bool is_function; /* True == function, false == variable */
    Type *type;       /* Data type from types.h */
    bool defined;     /* True if already defined (not just declared) */
    bool is_mutable;  /* True if mutable (can be reassigned) */
    int id;          /* Unique ID for the symbol (used for code generation) */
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

#endif /* SYMTABLE_H */