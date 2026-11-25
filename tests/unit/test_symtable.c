/**
 * Project: IFJ26
 *
 * @file test_symtable.c
 * @brief Unit tests for symbol table
 *
 * @author Josef Jindra (xjindrj00)
 *
 * AI: Claude (Anthropic) - unit testy vznikaly postupne, konkretni prompty jsou
 * uvedeny primo nad jednotlivymi testy. Zakladni zadani pro kostru souboru:
 * "Udelej mi kostru pro unit testy tabulky symbolu do test_symtable.c podle
 * nasi hlavicky symtable.h a makra CHECK z test.h. Kazdy test dej do vlastni
 * static void funkce a vsechny zavolej z main s navratem TEST_RESULT().
 * Na konci kazdeho testu uvolni pamet pres symtable_free / scope_free kvuli Valgrindu."
 */

#include "symtable.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

/*
 * AI prompt: "Pridej zakladni test na prazdnou tabulku: symtable_init vrati
 * ne-NULL a hledani neexistujiciho klice "x" vrati NULL."
 */
static void test_empty(void)
{
    SymTable *t = symtable_init();
    CHECK(t != NULL);
    CHECK(symtable_find(t, "x") == NULL);
    symtable_free(t);
}

/*
 * AI prompt: "Napis test na vkladani a vyhledavani: vloz promennou "x" (Int)
 * a funkci "foo" (String, is_function = true). Over pres CHECK ze symtable_find
 * vrati spravna data (jmeno, is_function, typ), ze maji ruzna id a ze chybejici
 * klice "y" a "fo" vrati NULL."
 */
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

/*
 * AI prompt: "Pridej test na duplicitni klic: vloz "x" typu Int, zkus ho
 * vlozit podruhe jako Double a over ze druhy insert vrati false a v tabulce
 * zustane puvodni Int."
 */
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

/*
 * AI prompt: "Napis test ktery overi, ze si tabulka kopiruje retezec klice:
 * vloz "abc" z lokalniho pole char name[8], pak prepis name[0] na 'z' a over
 * ze "abc" jde dal najit a "zbc" v tabulce neni."
 */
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

/*
 * AI prompt: "Pridej zatezovy test pro kolize a zvetsovani tabulky: vloz
 * "first" a uloz si ukazatel, pak v cyklu vloz 2000 polozek var_0..var_1999
 * (stridave defined true/false). Over ze vsechny jdou najit se spravnymi daty,
 * var_2000 neexistuje a ze puvodni ukazatel na "first" plati i po resize."
 */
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

/*
 * AI prompt: "Dodelej test na NULL argumenty u symtable_insert, symtable_find
 * a symtable_free(NULL), at se overi ze funkce nespadnou a vrati false/NULL."
 */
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

/*
 * AI prompt: "Napis test pro zasobnik bloku ScopeStack: vlozeni do prazdneho
 * zasobniku bez push musi selhat, pak push vnejsiho bloku s "x" (Int) a test
 * duplicity, push vnoreneho bloku (scope_find_current vrati NULL, scope_find
 * najde vnejsi "x"), zastineni "x" jako String s jinym ukazatelem a id plus
 * lokalni "y". Po scope_pop musi "x" zase vracet vnejsi, "y" uz neexistuje
 * a ukazatel na uzavrene vnitrni "x" zustava dal platny v pameti."
 */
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