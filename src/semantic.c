/**
 * Project: IFJ26
 *
 * @file semantic.c
 * @brief Semantic analysis functions
 *
 * @author Josef Jindra
*/

#include <stdlib.h>
#include <string.h>
#include "semantic.h"
#include "ast.h"
#include "symtable.h"
#include "error.h"

/**
 * Stack of symbol tables 
 * bottom one is the one which holds the functions
 * top one is the analyzed function scope
 */
static ScopeStack *scopes = NULL;

/*
 * Pass 1: register built-in functions, user functions, check @main
 */
void semantic_pass_register_funcs(AstNode *program)
{
    /* !! dodělat pass 1 !! */
    (void)program;
}

/*
 * Pass 2:deduce return types of functions (if not given explicitly)
 */
void semantic_pass_infer_types(AstNode *program)
{
    /* !! dodělat pass 2 !! */
    (void)program;
}

/*
 * Pass 3: check bodies of functions (var declaration, types, Int->Double conversion)
 */
void semantic_pass_check_bodies(AstNode *program)
{
    /* !! dodělat pass 3 !! */
    (void)program;
}

void semantic_analyze(AstNode *program)
{
    if (!program)
    {
        return;
    }

    scopes = scope_init();
    if (!scopes)
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }

    /* open main block (B0) for global functions */
    if (!scope_push(scopes))
    {
        error_exit(ERR_INTERNAL, 0, "out of memory");
    }

    semantic_pass_register_funcs(program);
    semantic_pass_infer_types(program);
    semantic_pass_check_bodies(program);
}

void semantic_free(void)
{
    if (scopes != NULL)
    {
        scope_free(scopes);
        scopes = NULL;
    }
}