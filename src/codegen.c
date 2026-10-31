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

bool is_print(const AstNode *node)
{
    if (node == NULL || node->kind != NODE_CALL)
        return false;
    if (node->as.call.name != NULL)
        return strcmp(node->as.call.name, "print") == 0;

    const AstNode *callee = node->as.call.callee;
    return callee != NULL && callee->kind == NODE_VAR && callee->as.var.name != NULL && strcmp(callee->as.var.name, "print") == 0;
}

static void generate_string(FILE *out, const char *value)
{
    fputs("PUSHS string@", out);

    for (size_t i = 0; value[i] != '\0'; i++) // loop until end of the string
    {
        unsigned char c = (unsigned char)value[i];
        if (c <= 32 || c >= 127 || c == '#' || c == '\\')
            fprintf(out, "\\%03u", (unsigned)c); // For those char we need to use ASCII code
        else
            fputc(c, out);
    }

    fputc('\n', out);
}

void generate_instructions(GeneratorData *data, const AstNode *node)
{
    if (node == NULL) fail(node, "Invalid node");

    switch (node->kind)
    {
    case NODE_INT_LIT:
        fprintf(data->out, "PUSHS int@%lld\n", node->as.i);
        break;
    case NODE_DOUBLE_LIT:
        fprintf(data->out, "PUSHS float@%a\n", node->as.d);
        break;
    case NODE_STRING_LIT: {
        const char *string = node->as.s;
        if (string == NULL)
            fail(node, "Invalid string");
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

void generate_statement(GeneratorData *data, const AstNode *node)
{
    if (node == NULL) fail(node, "Invalid node");

    switch (node->kind)
    {
    case NODE_BLOCK:
        //We want to process all statement blocks
        for(size_t i = 0; i < node->as.block.count; i++) {
            generate_statement(data, node->as.block.items[i]);
        }
        break;
    case NODE_CALL: {
        if (!is_print(node)) fail(node, "Expected print");
        if (node->as.call.args.count != 1 || node->as.call.args.items == NULL) fail(node, "Invalid print args");

        const AstNode *arg = node->as.call.args.items[0];
        if(arg == NULL) fail(node, "Print argument is null");

        if (arg->kind == NODE_UNIT_LIT)
        {
            fputs("WRITE string@()\n", data->out);
            break;
        }

        generate_instructions(data, arg);

        fputs("POPS GF@print\n", data->out);
        fputs("WRITE GF@print\n", data->out);
        break;
    }
    case NODE_VAR_DEF: {
        if(node->as.var_def.name == NULL) fail(node, "Variable name is null");
        if(node->as.var_def.init == NULL) fail(node, "Variable init is null");
        
        fprintf(data->out, "DEFVAR LF@%s\n", node->as.var_def.name);
        generate_instructions(data, node->as.var_def.init);
        fprintf(data->out, "POPS LF@%s\n", node->as.var_def.name);
        break;
    }
    default:
        fail(node, "Unsupported statement");
        break;
    }
}

static void cg_generate_function(GeneratorData *data, const AstNode *node)
{
    if (node == NULL || node->kind != NODE_FUNC_DEF) fail(node, "Expected NODE_FUNC_DEF");
    if (data == NULL || data->out == NULL) fail(node, "Invalid generator data");
    if (node->as.func.name == NULL || node->as.func.body == NULL) fail(node, "Invalid function, either name or body is missing");

    fprintf(data->out, "LABEL %s\n", node->as.func.name); //Create start of the function
    fputs("PUSHFRAME\n", data->out); //Create local frame stack

    generate_statement(data, node->as.func.body); //Generate statement for the function

    fputs("POPFRAME\n", data->out); //Delete frame stack
    fputs("RETURN\n", data->out);
}

void cg_generate(AstNode *node, FILE *out)
{
    if (node == NULL || out == NULL) fail(node, "Invalid code generator node");
    if (node->kind != NODE_PROGRAM) fail(node, "Expected NODE_PROGRAM");
    if (node->as.program.items == NULL) fail(node, "Invalid program functions");

    GeneratorData data = {out, 0};
    const AstNode *main_func = NULL;

    for (size_t i = 0; i < node->as.program.count; i++)
    {
        const AstNode *func = node->as.program.items[i];
        if (func == NULL || func->kind != NODE_FUNC_DEF) fail(func, "Expected function definition");
        if (!func->as.func.is_main) continue;
        if (main_func != NULL) fail(func, "Found multiple main functions");
        main_func = func;
    }

    //Validate that main function exists
    if (main_func == NULL) fail(node, "Main function not found");

    fputs(".IFJcode26\n", out);

    //Global vars
    fputs("DEFVAR GF@print\n", out);


    fputs("JUMP main\n", out);

    //Generate all functions
    for (size_t i = 0; i < node->as.program.count; i++)
    {
        cg_generate_function(&data, node->as.program.items[i]);
    }

    fputs("LABEL main\n", out);
    fputs("CREATEFRAME\n", out);
    fprintf(out, "CALL %s\n", main_func->as.func.name); //for now supporting just one function - TODO: change

    //Exit
    fputs("EXIT int@0\n", out);

}