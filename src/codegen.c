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

void fail(const AstNode *node, const char *message)
{
    fprintf(stderr, "Code generator error at line: %d: %s\n", node != NULL ? node->line : 0, message);
    exit(ERR_INTERNAL);
}

bool is_supported(const AstNode *node)
{
    if (node == NULL)
        return false;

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

bool is_print(const AstNode *node)
{
    if (node == NULL || node->kind != NODE_CALL)
        return false;
    if (node->as.call.name != NULL)
        return strcmp(node->as.call.name, "print") == 0;

    const AstNode *callee = node->as.call.callee;
    return callee != NULL && callee->kind == NODE_VAR && strcmp(callee->as.var.name, "print") == 0;
}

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

static void generate_string(FILE *out, const char *value)
{
    fputs("PUSHS string@", out);

    for (size_t i = 0; value[i] != '\0'; i++) // loop until end of the string
    {
        unsigned char c = (unsigned char) value[i];
        if (c <= 32 || c >= 127 || c == '#' || c == '\\') fprintf(out, "\\%03u", (unsigned) c); //For those char we need to use ASCII code
        else fputc(c, out);
    }

    fputc('\n', out);
}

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
    {
        const char *string = node->as.s;
        if (string == NULL) fail(node, "Invalid string");
        generate_string(data->out, string);
        break;
    }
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
    if (program == NULL || out == NULL)
        return;
    // need to implement that
}