/**
 * Project: IFJ26
 *
 * @file types.c
 * @author Daniel Forman
 * @brief Data types, function type constructors, and type comparison helpers.
 */

#include "types.h"
#include <stdlib.h>

/** @brief Shared static instances for built-in primitive types. */
static Type static_types[] = {[TYPE_UNKNOWN] = {.kind = TYPE_UNKNOWN, .params = NULL, .param_count = 0, .ret = NULL},
                              [TYPE_INT] = {.kind = TYPE_INT, .params = NULL, .param_count = 0, .ret = NULL},
                              [TYPE_DOUBLE] = {.kind = TYPE_DOUBLE, .params = NULL, .param_count = 0, .ret = NULL},
                              [TYPE_STRING] = {.kind = TYPE_STRING, .params = NULL, .param_count = 0, .ret = NULL},
                              [TYPE_UNIT] = {.kind = TYPE_UNIT, .params = NULL, .param_count = 0, .ret = NULL},
                              [TYPE_BOOL] = {.kind = TYPE_BOOL, .params = NULL, .param_count = 0, .ret = NULL}};

/** @brief Linked list node tracking dynamically allocated function types. */
typedef struct TypeNode
{
    Type *type;
    struct TypeNode *next;
} TypeNode;

/** @brief Head of the list of dynamically allocated types. */
static TypeNode *allocated_types = NULL;

/**
 * @brief Returns a pointer to a static basic type instance.
 *
 * @param kind Basic type kind to look up.
 * @return Pointer to the matching static Type, or TYPE_UNKNOWN if out of range.
 */
Type *type_basic(TypeKind kind)
{
    if (kind < TYPE_UNKNOWN || kind > TYPE_BOOL)
    {
        return &static_types[TYPE_UNKNOWN];
    }
    return &static_types[kind];
}

/**
 * @brief Creates a new function type by copying parameter types and recording it for cleanup.
 *
 * @param params Array of parameter type pointers (copied, not owned).
 * @param count Number of parameters.
 * @param ret Return type of the function.
 * @return Newly allocated function Type, or NULL on allocation failure.
 */
Type *type_func(Type **params, int count, Type *ret)
{
    Type *new_t = calloc(1, sizeof(Type));
    if (!new_t)
        return NULL;

    new_t->kind = TYPE_FUNC;
    new_t->param_count = count;
    new_t->ret = ret;

    if (count > 0 && params != NULL)
    {
        new_t->params = malloc((size_t)count * sizeof(Type *));
        if (!new_t->params)
        {
            free(new_t);
            return NULL;
        }
        for (int i = 0; i < count; i++)
        {
            new_t->params[i] = params[i];
        }
    }

    TypeNode *node = malloc(sizeof(TypeNode));
    if (node)
    {
        node->type = new_t;
        node->next = allocated_types;
        allocated_types = node;
    }

    return new_t;
}

/**
 * @brief Checks structural equality of two types.
 *
 * @param a First type to compare.
 * @param b Second type to compare.
 * @return true if both types match, false otherwise.
 */
bool type_equal(const Type *a, const Type *b)
{
    if (!a || !b)
        return false;
    if (a->kind != b->kind)
        return false;

    if (a->kind == TYPE_FUNC)
    {
        if (a->param_count != b->param_count)
            return false;
        for (int i = 0; i < a->param_count; i++)
        {
            if (!type_equal(a->params[i], b->params[i]))
                return false;
        }
        return type_equal(a->ret, b->ret);
    }

    return true;
}

/**
 * @brief Checks whether a value of type `from` can be assigned or passed to type `to`.
 *
 * @param to Target type.
 * @param from Source type.
 * @return true if assignable (including implicit Int to Double), false otherwise.
 */
bool type_assignable(const Type *to, const Type *from)
{
    if (!to || !from)
        return false;
    if (to->kind == TYPE_DOUBLE && from->kind == TYPE_INT)
        return true; /* Implicit Int -> Double conversion */
    return type_equal(to, from);
}

/**
 * @brief Prints a human-readable type name or function signature to a stream.
 *
 * @param t Type to print.
 * @param out Output stream (e.g., stdout or stderr).
 */
void type_print(const Type *t, FILE *out)
{
    if (!t)
    {
        fprintf(out, "null");
        return;
    }

    switch (t->kind)
    {
    case TYPE_UNKNOWN:
        fprintf(out, "Unknown");
        break;
    case TYPE_INT:
        fprintf(out, "Int");
        break;
    case TYPE_DOUBLE:
        fprintf(out, "Double");
        break;
    case TYPE_STRING:
        fprintf(out, "String");
        break;
    case TYPE_UNIT:
        fprintf(out, "Unit");
        break;
    case TYPE_BOOL:
        fprintf(out, "Boolean");
        break;
    case TYPE_FUNC: {
        fprintf(out, "(");
        for (int i = 0; i < t->param_count; i++)
        {
            type_print(t->params[i], out);
            if (i < t->param_count - 1)
                fprintf(out, ", ");
        }
        fprintf(out, ") => ");
        type_print(t->ret, out);
        break;
    }
    }
}

/**
 * @brief Frees all dynamically allocated function types and tracking nodes.
 */
void types_free_all(void)
{
    TypeNode *curr = allocated_types;
    while (curr)
    {
        TypeNode *next = curr->next;
        if (curr->type)
        {
            free(curr->type->params);
            free(curr->type);
        }
        free(curr);
        curr = next;
    }
    allocated_types = NULL;
}