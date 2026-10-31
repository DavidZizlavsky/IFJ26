/**
 * Project: IFJ26
 *
 * @file codegen.c
 * @brief Generates IFJcode26 instructions
 *
 * @author Michal Hlúch
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#include "codegen.h"
#include "ast.h"
#include "error.h"

typedef struct {
    FILE *out;
    int counter;
} GeneratorData;

// Method for terminating the program
void fail(const AstNode *node, const char *message)
{
    fprintf(stderr, "Code generator error at line: %d: %s\n", node != NULL ? node->line : 0, message);
    exit(ERR_INTERNAL);
}

// Checks whether the AST node type can be translated into IFJcode26
bool is_supported(const AstNode *node)
{
    if (node == NULL) return false;

    switch (node->kind)
    {
    case NODE_INT_LIT:
    case NODE_DOUBLE_LIT:
    case NODE_UNIT_LIT:
    case NODE_BOOL_LIT:
        return true;
    case NODE_STRING_LIT:
        return node->as.s != NULL;
    default:
        return false;
    }
}

// Determines whether the AST node calls the print function
bool is_print(const AstNode *node)
{
    if (node == NULL || node->kind != NODE_CALL) return false;
    if (node->as.call.name != NULL) return strcmp(node->as.call.name, "print") == 0;

    const AstNode *callee = node->as.call.callee;
    return callee != NULL && callee->kind == NODE_VAR && strcmp(callee->as.var.name, "print") == 0;
}

// Validates whether the node can be generated
void check_before_generating(const AstNode *node)
{
    if (node == NULL)
    {
        fail(node, "Missing statement");
        return;
    }
    
    // Node, we need to go through all its items
    if (node->kind == NODE_BLOCK)
    {
        for (size_t i = 0; i < node->as.block.count; i++)
        {
            check_before_generating(node->as.block.items[i]);
        }
        return;
    }

    if (!is_supported(node))
    {
        fail(node, "statement is not implemented yet");
    }
}

// Translated nodes into instructions (IFJcode26)
void generate_instructions(GeneratorData *data, const AstNode *node)
{
    switch (node->kind)
    {
    case NODE_INT_LIT:
        fprintf(data->out, "PUSHS int@%lld\n", node->as.i);
        break;
    case NODE_DOUBLE_LIT:
        fprintf(data->out, "PUSHS float@%a\n", node->as.d);
        break;
    case NODE_STRING_LIT:
        break;
    case NODE_BOOL_LIT:
        fprintf(data->out, "PUSHS bool@%s\n", node->as.b ? "true" : "false");
        break;
    case NODE_UNIT_LIT:
        fputs("PUSHS nil@nil\n", data->out);
        break;
    default:
        fail(node, "This expression is not implemented yet.");
    }
}

void codegen_generate(AstNode *program, FILE *out)
{
    if(program == NULL || out == NULL) return;
    //need to implement that
}