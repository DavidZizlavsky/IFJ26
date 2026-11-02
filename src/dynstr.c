/**
 * Project: IFJ26
 *
 * @file dynstr.c
 * @brief Dynamic string
 *
 * @author David Žižlavský
 */

#include "dynstr.h"
#include <stdlib.h>
#include <string.h>

// Initial dynamic string's cap
#define DSTR_INIT_CAP 32

// Internal method ensures that dynamic string has enough bytes
static bool dstr_ensure(DynStr *s, size_t needed)
{
    if (needed < s->cap)
    {
        return true;
    }

    size_t new_cap = s->cap;
    while (new_cap < needed)
    {
        new_cap *= 2;
    }

    char *tmp = realloc(s->data, new_cap);
    if (tmp == NULL)
    {
        return false;
    }

    s->data = tmp;
    s->cap = new_cap;
    return true;
}

bool dstr_init(DynStr *s)
{
    s->data = malloc(DSTR_INIT_CAP);
    if (s->data == NULL)
    {
        return false;
    }

    s->data[0] = '\0';
    s->len = 0;
    s->cap = DSTR_INIT_CAP;
    return true;
}

void dstr_free(DynStr *s)
{
    free(s->data);
    s->data = NULL;
    s->len = 0;
    s->cap = 0;
}

void dstr_clear(DynStr *s)
{
    s->len = 0;
    s->data[0] = '\0';
}

bool dstr_append_char(DynStr *s, char c)
{
    if (!dstr_ensure(s, s->len + 2))
    {
        return false;
    }

    s->data[s->len] = c;
    s->len++;
    s->data[s->len] = '\0';
    return true;
}

bool dstr_append(DynStr *s, const char *str)
{
    size_t n = strlen(str);

    if (!dstr_ensure(s, s->len + n + 1))
    {
        return false;
    }

    memcpy(s->data + s->len, str, n + 1);
    s->len = s->len + n;
    return true;
}

bool dstr_pop_chars_from_beg(DynStr *s, size_t count)
{
    if (count == 0) 
        return true;
    
    if (count > s->len)
        return false;

    for (size_t i = count; i <= s->len; i++)
    {
        s->data[i - count] = s->data[i];
    }
    s->len = strlen(s->data);
    return true;
}

bool dstr_pop_chars_from_end(DynStr *s, size_t count)
{
    if (count == 0) 
        return true;
    
    if (count > s->len)
        return false;

    s->data[s->len - count] = '\0';
    s->len = strlen(s->data);
    return true;
}

char *dstr_copy(const DynStr *s)
{
    char *copy = malloc(s->len + 1);
    if (copy == NULL)
    {
        return NULL;
    }

    memcpy(copy, s->data, s->len + 1);
    return copy;
}

char *str_dup(const char *str)
{
    size_t n = strlen(str);
    char *copy = malloc(n + 1);
    if (copy == NULL)
    {
        return NULL;
    }

    memcpy(copy, str, n + 1);
    return copy;
}