/**
 * Project: IFJ26
 *
 * @file types.h
 * @brief Type system declarations
 *
 * @author Daniel Forman
 */

#ifndef TYPES_H
#define TYPES_H

#include <stdbool.h>
#include <stdio.h>

typedef enum {
    TYPE_UNKNOWN,
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL,
    TYPE_FUNC
} TypeKind;

typedef struct Type {
    TypeKind kind;
    
    struct Type **params;
    int param_count;
    struct Type *ret;
} Type;

Type *type_basic(TypeKind kind);

Type *type_func(Type **params, int count, Type *ret);

bool type_equal(const Type *a, const Type *b);

bool type_assignable(const Type *to, const Type *from);

void type_print(const Type *t, FILE *out);

void types_free_all(void);

#endif // TYPES_H