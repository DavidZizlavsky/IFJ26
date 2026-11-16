/**
 * Project: IFJ26
 *
 * @file test_symtable.c
 * @brief Unit tests for symbol table
 *
 * AI: Claude (Anthropic), prompt: "Jak si udělat testovací rozhraní pro symtable"
 */

#include "symtable.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

static void test_empty(void)
{
    SymTable *t = symtable_init();
    CHECK(t != NULL);
    CHECK(symtable_find(t, "x") == NULL);
    symtable_free(t);
}

static void test_insert_find(void)
{
    SymTable *t = symtable_init();
    SymData d = {0};
    d.type = type_basic(TYPE_INT);
    CHECK(symtable_insert(t, "x", &d));

    d.is_function = true;
    d.type = type_basic(TYPE_STRING);
    CHECK(symtable_insert(t, "foo", &d));

    SymData *x = symtable_find(t, "x");
    CHECK(x != NULL);
    CHECK(strcmp(x->name, "x") == 0);
    CHECK(!x->is_function);
    CHECK(x->type->kind == TYPE_INT);

    SymData *foo = symtable_find(t, "foo");
    CHECK(foo != NULL);
    CHECK(foo->is_function);
    CHECK(foo->type->kind == TYPE_STRING);

    CHECK(x->id != foo->id);

    CHECK(symtable_find(t, "y") == NULL);
    CHECK(symtable_find(t, "fo") == NULL);
    symtable_free(t);
}

static void test_duplicate(void)
{
    SymTable *t = symtable_init();
    SymData d = {0};
    d.type = type_basic(TYPE_INT);
    CHECK(symtable_insert(t, "x", &d));
    d.type = type_basic(TYPE_DOUBLE);
    CHECK(!symtable_insert(t, "x", &d));
    CHECK(symtable_find(t, "x")->type->kind == TYPE_INT);
    symtable_free(t);
}

static void test_name_is_copied(void)
{
    SymTable *t = symtable_init();
    SymData d = {0};
    char name[8] = "abc";
    CHECK(symtable_insert(t, name, &d));
    name[0] = 'z';
    CHECK(symtable_find(t, "abc") != NULL);
    CHECK(symtable_find(t, "zbc") == NULL);
    symtable_free(t);
}

/* Many items force collisions and several resizes of the table */
static void test_many_items(void)
{
    SymTable *t = symtable_init();
    SymData d = {0};
    char name[32];

    CHECK(symtable_insert(t, "first", &d));
    SymData *first = symtable_find(t, "first");

    for (int i = 0; i < 2000; i++)
    {
        snprintf(name, sizeof name, "var_%d", i);
        d.defined = (i % 2 == 0);
        CHECK(symtable_insert(t, name, &d));
    }
    for (int i = 0; i < 2000; i++)
    {
        snprintf(name, sizeof name, "var_%d", i);
        SymData *s = symtable_find(t, name);
        CHECK(s != NULL);
        CHECK(s != NULL && strcmp(s->name, name) == 0);
        CHECK(s != NULL && s->defined == (i % 2 == 0));
    }
    CHECK(symtable_find(t, "var_2000") == NULL);

    /* pointer returned before resizing must still be valid */
    CHECK(symtable_find(t, "first") == first);
    symtable_free(t);
}

static void test_null_args(void)
{
    SymData d = {0};
    SymTable *t = symtable_init();
    CHECK(!symtable_insert(NULL, "x", &d));
    CHECK(!symtable_insert(t, NULL, &d));
    CHECK(!symtable_insert(t, "x", NULL));
    CHECK(symtable_find(NULL, "x") == NULL);
    CHECK(symtable_find(t, NULL) == NULL);
    symtable_free(NULL);
    symtable_free(t);
}

/* Shadowing in nested block and visibility after leaving it */
static void test_scopes(void)
{
    ScopeStack *s = scope_init();
    SymData d = {0};

    CHECK(!scope_insert(s, "x", &d));
    CHECK(scope_push(s));

    d.type = type_basic(TYPE_INT);
    CHECK(scope_insert(s, "x", &d));
    CHECK(!scope_insert(s, "x", &d));
    SymData *outer = scope_find(s, "x");
    CHECK(outer != NULL);

    CHECK(scope_push(s));
    CHECK(scope_find_current(s, "x") == NULL);
    CHECK(scope_find(s, "x") == outer);

    d.type = type_basic(TYPE_STRING);
    CHECK(scope_insert(s, "x", &d));
    SymData *inner = scope_find(s, "x");
    CHECK(inner != outer);
    CHECK(inner->id != outer->id);
    CHECK(scope_insert(s, "y", &d));

    scope_pop(s);
    CHECK(scope_find(s, "x") == outer);
    CHECK(scope_find(s, "y") == NULL);
    CHECK(inner->type->kind == TYPE_STRING);

    scope_free(s);
}

int main(void)
{
    test_empty();
    test_insert_find();
    test_duplicate();
    test_name_is_copied();
    test_many_items();
    test_null_args();
    test_scopes();
    return TEST_RESULT();
}