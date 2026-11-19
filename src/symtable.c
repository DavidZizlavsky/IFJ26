/**
 * Project: IFJ26
 *
 * @file symtable.c
 * @brief Symbol table implementation
 *
 * Hash table with open addressing (implicit chaining of synonyms),
 * linear probing with fixed step 1
 *
 * @author Josef Jindra
 *
 */

#include "symtable.h"
#include "dynstr.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* Prime size of TRP mapping array (Max+1) so any step visits all slots */
#define SYMTABLE_SIZE 17

/* Linear probing step C = 1: h(k, i) = (h(k) + C*i) % (Max+1) */
#define SYMTABLE_STEP 1

/* Max TRP fill ratio (Nakt/Max <= 0.6) for implicit chaining */
#define SYMTABLE_MAX_FILL 0.6

/* Counter for unique symbol IDs */
static int symtable_next_id = 0;

/**
 * @brief Hash table (TRP) implemented as a circular array
 */
struct SymTable
{
    SymData **table; /* mapping space (<0..Max>) */
    size_t size;     /* Array size (Max+1) */
    size_t count;    /* Current number of items (Nakt) */
};

/**
 * @brief One program block (B0, B1, B2...) on TS-stack
 */
typedef struct Scope
{
    SymTable *table;      /* TS for this block */
    struct Scope *parent; /* pointer to outer block (B1 -> B0), NULL == main block B0 */
    struct Scope *next;   /* pointer to next block in permanent memory so it can be freed */
} Scope;

/**
 * @brief Stack of TS for nested blocks
 *
 * @note Closed blocks are removed from top but kept in all list for codegen
 */
struct ScopeStack
{
    Scope *top; /* Top of active TS-stack */
    Scope *all; /* All created blocks in permanent memory */
};

/**
 * @brief Computes BKDR hash of a symbol key (stage 1 of mapping function)
 *
 * @note Stage 2 (K mod (Max+1)) is done in symtable_find_index
 *
 * @param name Symbol key string
 *
 * @return Hash value K
 */
static unsigned int symtable_hash(const char *name)
{
    unsigned int seed = 131;
    unsigned int hash = 0;

    while (*name != '\0')
    {
        hash = (hash * seed) + (unsigned char)*name;
        name++;
    }
    return hash;
}

/**
 * @brief Checks if a number is prime
 *
 * @param n Number to test
 *
 * @return True if prime, false if not
 */
static bool is_prime(size_t n)
{
    if (n < 2)
    {
        return false;
    }
    for (size_t i = 2; i * i <= n; i++)
    {
        if (n % i == 0)
        {
            return false;
        }
    }
    return true;
}

/**
 * @brief Finds the smallest prime number greater than or equal to n
 *
 * @note Keeps TRP array size (Max+1) prime after resizing
 *
 * @param n Starting value
 *
 * @return Next prime number
 */
static size_t next_prime(size_t n)
{
    while (!is_prime(n))
    {
        n++;
    }
    return n;
}

/**
 * @brief Finds index of key or first empty slot in TRP using linear probing
 *
 * @note Starts at h0(K) = K mod (Max+1) and steps with (ind + step) % size until match or NULL marker
 *
 * @param table Mapping array
 * @param size Size of mapping array (Max+1)
 * @param name Symbol key to search
 *
 * @return Index of matching symbol or empty slot
 */
static size_t symtable_find_index(SymData **table, size_t size, const char *name)
{
    size_t ind = symtable_hash(name) % size;

    while (table[ind] != NULL && strcmp(table[ind]->name, name) != 0)
    {
        ind = (ind + SYMTABLE_STEP) % size;
    }
    return ind;
}

/**
 * @brief Expands TRP array and rehashes all stored symbols
 *
 * @note Doubles array size and rounds up to next prime when Nakt/Max exceeds limit
 *
 * @param table Pointer to TS
 * @return True on success, false if allocation fails
 */
static bool symtable_resize(SymTable *table)
{
    size_t new_size = next_prime(table->size * 2);
    SymData **new_table = calloc(new_size, sizeof(SymData *));
    if (!new_table)
    {
        return false;
    }

    for (size_t i = 0; i < table->size; i++)
    {
        if (table->table[i] != NULL)
        {
            size_t ind = symtable_find_index(new_table, new_size, table->table[i]->name);
            new_table[ind] = table->table[i];
        }
    }

    free(table->table);
    table->table = new_table;
    table->size = new_size;
    return true;
}

/**
 * @brief Initializes a new empty TS
 *
 * @return Pointer to new TS, NULL if allocation fails
 */
SymTable *symtable_init(void)
{
    SymTable *symtable = malloc(sizeof(SymTable));
    if (!symtable)
    {
        return NULL;
    }
    symtable->size = SYMTABLE_SIZE;
    symtable->count = 0;
    symtable->table = calloc(symtable->size, sizeof(SymData *));
    if (!symtable->table)
    {
        free(symtable);
        return NULL;
    }
    return symtable;
}

/**
 * @brief Searches for a symbol in TS by name
 *
 * @param table Pointer to TS
 * @param name Name of the symbol
 * @return Pointer to SymData if found, NULL if not
 */
SymData *symtable_find(SymTable *table, const char *name)
{
    if (!table || !name)
    {
        return NULL;
    }
    size_t ind = symtable_find_index(table->table, table->size, name);
    return table->table[ind]; /* returns NULL, if reached an empty element */
}

/**
 * @brief Inserts a new symbol into TS at the first free slot
 *
 * @note Keeps at least one NULL marker slot and resizes when Nakt/Max > 0.6
 *
 * @param table Pointer to TS
 * @param name Name of the symbol
 * @param data Symbol attributes to store
 * @return True on success, false if key exists or allocation fails
 */
bool symtable_insert(SymTable *table, const char *name, SymData *data)
{
    if (!table || !name || !data)
    {
        return false;
    }

    size_t ind = symtable_find_index(table->table, table->size, name);
    if (table->table[ind] != NULL)
    {
        return false; /* key is already in ST */
    }

    /* check fill ratio Nakt/Max (Max = size - 1) */
    if (table->count + 1 > (table->size - 1) * SYMTABLE_MAX_FILL)
    {
        if (!symtable_resize(table))
        {
            return false;
        }
        /* remap key after resize */
        ind = symtable_find_index(table->table, table->size, name);
    }

    SymData *item = malloc(sizeof(SymData));
    if (!item)
    {
        return false;
    }
    *item = *data;
    item->id = symtable_next_id++;
    item->name = str_dup(name);
    if (!item->name)
    {
        free(item);
        return false;
    }

    table->table[ind] = item;
    table->count++;
    return true;
}

/**
 * @brief Frees all symbols and memory of TS
 *
 * @param table Pointer to TS
 */
void symtable_free(SymTable *table)
{
    if (!table)
    {
        return;
    }
    for (size_t i = 0; i < table->size; i++)
    {
        if (table->table[i] != NULL)
        {
            free(table->table[i]->name);
            free(table->table[i]);
        }
    }
    free(table->table);
    free(table);
}

/**
 * @brief Gets the ID that will be assigned to the next inserted symbol
 *
 * @return Next symbol ID
 */
int symtable_peek_next_id(void)
{
    return symtable_next_id;
}

/**
 * @brief Initializes an empty TS-stack (InitStack)
 *
 * @return Pointer to new stack, NULL if allocation fails
 */
ScopeStack *scope_init(void)
{
    ScopeStack *stack = malloc(sizeof(ScopeStack));
    if (!stack)
    {
        return NULL;
    }

    stack->top = NULL;
    stack->all = NULL;
    return stack;
}

/**
 * @brief Pushes a new block with its own TS onto TS-stack (Push)
 *
 * @note Links the block to all list so symbols stay in permanent memory after Pop
 *
 * @param stack Pointer to TS-stack
 *
 * @return True = success, false = allocation failed
 */
bool scope_push(ScopeStack *stack)
{
    if (!stack)
    {
        return false;
    }

    Scope *new_scope = malloc(sizeof(Scope));
    if (!new_scope)
    {
        return false;
    }

    new_scope->table = symtable_init();
    if (!new_scope->table)
    {
        free(new_scope);
        return false;
    }

    /* push to active TS-stack */
    new_scope->parent = stack->top;
    stack->top = new_scope;

    /* keep in permanent memory list (bcs of codegen and freeing)*/
    new_scope->next = stack->all;
    stack->all = new_scope;

    return true;
}

/**
 * @brief Removes top block from active TS-stack (Pop)
 *
 * @note Closed block stays in permanent memory until scope_free
 *
 * @param stack Pointer to TS-stack
 */
void scope_pop(ScopeStack *stack)
{
    if (!stack || !stack->top)
    {
        return; /* empty stack = Pop has no effect */
    }
    stack->top = stack->top->parent;
}

/**
 * @brief Inserts a symbol into the current top block of TS-stack
 *
 * @param stack Pointer to TS-stack
 * @param name Name of the symbol
 * @param data Symbol attributes to store
 *
 * @return True on success, false if no block is open or symbol already exists
 */
bool scope_insert(ScopeStack *stack, const char *name, SymData *data)
{
    if (!stack || !stack->top)
    {
        return false;
    }
    return symtable_insert(stack->top->table, name, data);
}

/**
 * @brief Searches for a symbol only in the current top block (Top)
 *
 * @param stack Pointer to TS-stack
 * @param name Name of the symbol
 *
 * @return Pointer to SymData if found, NULL if not
 */
SymData *scope_find_current(ScopeStack *stack, const char *name)
{
    if (!stack || !stack->top)
    {
        return NULL;
    }

    SymTable *current_table = stack->top->table;
    return symtable_find(current_table, name);
}

/**
 * @brief Searches for a symbol from top block down to main block B0
 *
 * @param stack Pointer to TS-stack
 * @param name Name of the symbol
 *
 * @return Pointer to SymData if found, NULL if not
 */
SymData *scope_find(ScopeStack *stack, const char *name)
{
    if (!stack)
    {
        return NULL;
    }

    Scope *curr = stack->top;
    while (curr != NULL)
    {
        SymData *data = symtable_find(curr->table, name);
        if (data != NULL)
        {
            return data; /* found in current or outer block */
        }
        curr = curr->parent;
    }

    return NULL;
}

/**
 * @brief Frees all TS in permanent memory and the stack itself
 *
 * @param stack Pointer to TS-stack
 */
void scope_free(ScopeStack *stack)
{
    if (!stack)
    {
        return;
    }

    Scope *tmp;
    while (stack->all != NULL)
    {
        tmp = stack->all;
        stack->all = stack->all->next;
        symtable_free(tmp->table);
        free(tmp);
    }

    free(stack);
}