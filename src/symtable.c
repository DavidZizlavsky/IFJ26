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

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "symtable.h"
#include "dynstr.h"

/*
 * Its appropriate dimensioning size of mapping field TRP, so it is even to prime number
 * then any step allows going through all elements of the mapping array (Max+1).
 */
#define SYMTABLE_SIZE 17

/*
 * TRP with open addressing - implicit chaining of synonyms
 * Linear method for defining of the step: h(k, i) = (h(k) + C*i) % (Max+1)
 * for step C = 1 applies: a(i+1) = a(i) + 1
 */
#define SYMTABLE_STEP 1

/*
 * For the right use of TRP with implicit chaining of synonyms, the table array is dimensioned
 * so that its maximum fill ratio (ratio Nakt/Max) is not greater than
 * approximately 0.6 - 0.7.
 */
#define SYMTABLE_MAX_FILL 0.6


/* Unique id for symbol. to prevent collision */
static int symtable_next_id = 0;

/* Table with scattered elements (TRP) implemented as a circular array */
struct SymTable
{
    SymData **table; /* mapping space (<0..Max>) */
    size_t size;     /* Max+1 - size of the mapping array */
    size_t count;    /* Nakt - current number of stored elements */
};

/*
 * Mapping function divided into two stages:
 * 1. stage: conversion of the key (string) to a natural number K (using BKDR hash).
 * 2. stage: conversion of the natural number to the bounds of the array using the modulo operation:
 *    h0(K) = K mod (Max+1) -> performed in the symtable_find_index function.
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

/* Helper function for testing if the array size (Max+1) is prime number */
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

/* Helper function to find the next prime number >= n to maintain prime size of the array */
static size_t next_prime(size_t n)
{
    while (!is_prime(n))
    {
        n++;
    }
    return n;
}

/*
 * Searching cycle - linear step:
 * - Starts at index ind0 = h0(K) = K mod (Max+1).
 * - Ends successfully when an element with the desired key is found, or unsuccessfully when
 *   the end of the synonym list is reached (empty element NULL = search marker).
 * - Index of the next element while respecting the circularity of the array:
 *   ind_(i+1) = (ind_i + step) mod (Max+1), for step 1: a(i+1) = a(i) + 1.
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

/*
 * Enlarging the table - expanding array :
 * - Whenever space is needed (fill ratio Nakt/Max is exceeded), the array size is doubled
 *   and rounded up to the nearest prime number.
 * - New memory space is allocated and elements from the old array are moved
 *   (rehashed) to the new space.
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

SymData *symtable_find(SymTable *table, const char *name)
{
    if (!table || !name)
    {
        return NULL;
    }
    size_t ind = symtable_find_index(table->table, table->size, name);
    return table->table[ind]; /* returns NULL, if we reached an empty element */
}

/*
 * Insert operation:
 * - Inserts a new synonym at the first available position (end of the synonym list).
 * - The maximum capacity TRP for the array range <0..Max> is Max - at least one element must remain as a marker.
 * - The maximum fill ratio Nakt/Max <= 0.6 is monitored.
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
        return false; /* key is already in the table */
    }

    /* Check fill ratio Nakt/Max, where Max = size - 1 */
    if (table->count + 1 > (table->size - 1) * SYMTABLE_MAX_FILL)
    {
        if (!symtable_resize(table))
        {
            return false;
        }
        /* After resizing the array (Max+1), the key must be remapped */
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