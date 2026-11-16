/**
 * Project: IFJ26
 *
 * @file dynstr.h
 * @brief Dynamic string
 *
 * @author David Žižlavský
 */

#ifndef DYNSTR_H
#define DYNSTR_H

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Dynamic string data structure
 */
typedef struct
{
    char *data;
    size_t len;
    size_t cap;
} DynStr;

/**
 * Initializes dynamic string (including the dynamic memory)
 *
 * When dynamic string is no longer needed it has to be freed by dstr_free
 *
 * @param s Pointer to dynamic string
 * @return False on failure
 */
bool dstr_init(DynStr *s);

/**
 * Performs cleanup for dynamic string
 *
 * @param s Pointer to dynamic string
 */
void dstr_free(DynStr *s);

/**
 * Resets dynamic string's content to an empty string
 *
 * @param s Pointer to dynamic string
 */
void dstr_clear(DynStr *s);

/**
 * Appends character to dynamic string's content
 *
 * @param s Pointer to dynamic string
 * @param c Character
 * @return False on failure
 */
bool dstr_append_char(DynStr *s, char c);

/**
 * @brief Appends C-string to dynamic string's content
 *
 * @param s Pointer to dynamic string
 * @param str String
 * @return False on failure
 */
bool dstr_append(DynStr *s, const char *str);

/**
 * @brief Pops certain number of characters from the begining
 *
 * @param s Pointer to dynamic string
 * @param count Number of characters
 * @return False on failure (invalid count parameter)
 */
bool dstr_pop_chars_from_beg(DynStr *s, size_t count);

/**
 * @brief Pops certain number of characters from the end
 *
 * @param s Pointer to dynamic string
 * @param count Number of characters
 * @return False on failure (invalid count parameter)
 */
bool dstr_pop_chars_from_end(DynStr *s, size_t count);

/**
 * @brief Creates a C-string copy of dynamic string's content
 *
 * @param s Pointer to dynamic string
 * @return Pointer to C-string or NULL on failure
 */
char *dstr_copy(const DynStr *s);

/**
 * @brief Duplicates standard C-string
 *
 * @param str C-string
 * @return Pointer to C-string or NULL on failure
 */
char *str_dup(const char *str);

#endif