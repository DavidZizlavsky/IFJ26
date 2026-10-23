/**
 * Projekt: Překladač jazyka IFJ26
 * Soubor: types.c
 * Autor: Tvoje Jméno (xformad01)
 */

#include "types.h"
#include <stdlib.h>

static Type static_types[] = {
    [TYPE_UNKNOWN] = { .kind = TYPE_UNKNOWN, .params = NULL, .param_count = 0, .ret = NULL },
    [TYPE_INT]     = { .kind = TYPE_INT,     .params = NULL, .param_count = 0, .ret = NULL },
    [TYPE_DOUBLE]  = { .kind = TYPE_DOUBLE,  .params = NULL, .param_count = 0, .ret = NULL },
    [TYPE_STRING]  = { .kind = TYPE_STRING,  .params = NULL, .param_count = 0, .ret = NULL },
    [TYPE_UNIT]    = { .kind = TYPE_UNIT,    .params = NULL, .param_count = 0, .ret = NULL },
    [TYPE_BOOL]    = { .kind = TYPE_BOOL,    .params = NULL, .param_count = 0, .ret = NULL }
};

typedef struct TypeNode {
    Type *type;
    struct TypeNode *next;
} TypeNode;

static TypeNode *allocated_types = NULL;

Type *type_basic(TypeKind kind) {
    if (kind < TYPE_UNKNOWN || kind > TYPE_BOOL) {
        return &static_types[TYPE_UNKNOWN];
    }
    return &static_types[kind];
}

Type *type_func(Type **params, int count, Type *ret) {
    Type *new_t = calloc(1, sizeof(Type));
    if (!new_t) return NULL;
    
    new_t->kind = TYPE_FUNC;
    new_t->param_count = count;
    new_t->ret = ret;
    
    if (count > 0 && params != NULL) {
        new_t->params = malloc(count * sizeof(Type *));
        for (int i = 0; i < count; i++) {
            new_t->params[i] = params[i];
        }
    }

    TypeNode *node = malloc(sizeof(TypeNode));
    if (node) {
        node->type = new_t;
        node->next = allocated_types;
        allocated_types = node;
    }
    
    return new_t;
}

bool type_equal(const Type *a, const Type *b) {
    if (!a || !b) return false;
    if (a->kind != b->kind) return false;
    
    if (a->kind == TYPE_FUNC) {
        if (a->param_count != b->param_count) return false;
        for (int i = 0; i < a->param_count; i++) {
            if (!type_equal(a->params[i], b->params[i])) return false;
        }
        return type_equal(a->ret, b->ret);
    }
    
    return true;
}