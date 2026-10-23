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