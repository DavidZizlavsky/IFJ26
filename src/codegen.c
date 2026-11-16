/**
 * Project: IFJ26
 *
 * @file codegen.c
 * @brief Generates IFJcode26 instructions
 *
 * @author Michal Hlúch
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "codegen.h"
#include "codegen_util.h"
#include "symtable.h"

/**
 * @brief Generates instructions for the given operands, converting them to the same type if necessary.
 *
 * @param data the generator data
 * @param left the left operand
 * @param right the right operand
 */
static void cg_generate_operands(GeneratorData *data, const AstNode *left, const AstNode *right)
{
    TypeKind lt = left->type->kind;
    TypeKind rt = right->type->kind;

    cg_generate_instructions(data, left);
    cg_convert_numbers(data, rt, lt);

    cg_generate_instructions(data, right);
    cg_convert_numbers(data, lt, rt);
}

/**
 * @brief Generates if statement or expression.
 *
 * @param data the generator data
 * @param node the AST node
 */
static void cg_generate_if(GeneratorData *data, const AstNode *node)
{
    bool is_expr = node->as.if_stmt.is_expr;
    AstNode *else_b = node->as.if_stmt.else_b;

    if (is_expr && else_b == NULL)
        cg_fail(node, "If expr expects else");

    AstNode *cond = node->as.if_stmt.cond;
    AstNode *then_b = node->as.if_stmt.then_b;
    int id = data->counter++;

    cg_generate_instructions(data, cond);
    fputs("PUSHS bool@true\n", data->out);

    // If codition != true jump to else, otherwise run then
    fprintf(data->out, "JUMPIFNEQS $cg$else_%d\n", id);

    // Generate instruction if its expr, otherwise statement
    if (is_expr)
    {
        cg_generate_instructions(data, then_b);
        cg_convert_numbers(data, node->type->kind, then_b->type->kind);
    }
    else
        cg_generate_statement(data, then_b);

    fprintf(data->out, "JUMP $cg$end_if_%d\n", id);

    // ELSE returns a value
    fprintf(data->out, "LABEL $cg$else_%d\n", id);
    if (else_b != NULL)
    {
        if (is_expr)
        {
            cg_generate_instructions(data, else_b);
            cg_convert_numbers(data, node->type->kind, else_b->type->kind);
        }
        else
            cg_generate_statement(data, else_b);
    }

    fprintf(data->out, "LABEL $cg$end_if_%d\n", id);
}

/**
 * @brief Generates instructions for NODE_FOR
 *
 * @param data the generator data
 * @param node the ast node
 *
 * AI: Claude, prompt "Vytvoř mi funkci, která vygeneruje instrukce dle IFJcode26 pro NODE_FOR a rozšíření CONTROL,
 * včetně rozsahů to a until, volitelné kroku a kontrolou "guards" neboli podmínek"
 */
static void cg_generate_for(GeneratorData *data, const AstNode *node)
{
    const AstNode *from = node->as.for_stmt.from;
    const AstNode *to = node->as.for_stmt.to;
    const AstNode *step = node->as.for_stmt.step;
    const NodeList *guards = &node->as.for_stmt.guards;
    bool inclusive = node->as.for_stmt.inclusive;

    if (from == NULL || to == NULL)
        cg_fail(node, "Expected an integer range in for");

    SymData *iter = cg_get_local_symbol(node);
    FILE *out = data->out;
    int id = data->counter++;

    // Evaluate the bounds and the step once, before the first iteration.
    cg_generate_instructions(data, from);
    cg_format_lf(out, "POPS", iter);

    cg_generate_instructions(data, to);
    fprintf(out, "POPS LF@$cg$for$end_%d\n", iter->id);

    if (step != NULL)
        cg_generate_instructions(data, step);
    else
        fputs("PUSHS int@1\n", out);

    fprintf(out, "POPS LF@$cg$for$step_%d\n", iter->id);

    fprintf(out, "JUMPIFNEQ $cg$for_test_%d LF@$cg$for$step_%d int@0\n", id, iter->id);
    fputs("EXIT int@40\n", out);

    fprintf(out, "LABEL $cg$for_test_%d\n", id);
    fprintf(out, "PUSHS LF@$cg$for$step_%d\n", iter->id);
    fputs("PUSHS int@0\nLTS\nPUSHS bool@true\n", out);
    fprintf(out, "JUMPIFEQS $cg$for_desc_%d\n", id);

    // Ascending range: stop at i > end for to, i >= end for until.
    cg_format_lf(out, "PUSHS", iter);
    fprintf(out, "PUSHS LF@$cg$for$end_%d\n", iter->id);
    fputs(inclusive ? "GTS\nPUSHS bool@true\n" : "LTS\nPUSHS bool@false\n", out);
    fprintf(out, "JUMPIFEQS $cg$for_done_%d\n", id);
    fprintf(out, "JUMP $cg$for_body_%d\n", id);

    // Descending range: stop at i < end for to, i <= end for until.
    fprintf(out, "LABEL $cg$for_desc_%d\n", id);
    cg_format_lf(out, "PUSHS", iter);
    fprintf(out, "PUSHS LF@$cg$for$end_%d\n", iter->id);
    fputs(inclusive ? "LTS\nPUSHS bool@true\n" : "GTS\nPUSHS bool@false\n", out);
    fprintf(out, "JUMPIFEQS $cg$for_done_%d\n", id);

    fprintf(out, "LABEL $cg$for_body_%d\n", id);
    for (size_t i = 0; i < guards->count; i++)
    {
        cg_generate_instructions(data, guards->items[i]);
        fputs("PUSHS bool@true\n", out);
        fprintf(out, "JUMPIFNEQS $cg$for_next_%d\n", id);
    }
    cg_generate_statement(data, node->as.for_stmt.body);

    fprintf(out, "LABEL $cg$for_next_%d\n", id);
    cg_format_lf(out, "PUSHS", iter);
    fprintf(out, "PUSHS LF@$cg$for$step_%d\n", iter->id);
    fputs("ADDS\n", out);
    cg_format_lf(out, "POPS", iter);
    fprintf(out, "JUMP $cg$for_test_%d\n", id);

    fprintf(out, "LABEL $cg$for_done_%d\n", id);
}

static void cg_generate_func_body(GeneratorData *data, const AstNode *node, const NodeList *params, const AstNode *body,
                                  const Type *ret_type)
{
    fputs("PUSHFRAME\n", data->out);

    // Declaring all func variables
    NodeList locals = cg_collect_locals(node);
    size_t indirect_calls = 0;

    for (size_t i = 0; i < locals.count; i++)
    {
        const AstNode *local = locals.items[i];

        if (local->kind == NODE_CALL)
        {
            fprintf(data->out, "DEFVAR LF@$cg$call$%zu\n", indirect_calls++);
            continue;
        }

        SymData *sym = cg_get_local_symbol(locals.items[i]);

        cg_format_lf(data->out, "DEFVAR", sym);

        if (local->kind == NODE_FOR)
        {
            fprintf(data->out, "DEFVAR LF@$cg$for$end_%d\n", sym->id);
            fprintf(data->out, "DEFVAR LF@$cg$for$step_%d\n", sym->id);
        }
    }

    free(locals.items);

    for (size_t i = params->count; i > 0; i--)
    {
        const AstNode *param = params->items[i - 1];
        cg_format_lf(data->out, "POPS", cg_get_local_symbol(param));
    }

    data->indirect_index = 0;

    if (ret_type == NULL)
        cg_fail(body, "Return type is NULL");

    if (ret_type->kind == TYPE_UNIT)
    {
        cg_generate_statement(data, body);
        fputs("PUSHS nil@nil\n", data->out);
    }
    else
    {
        cg_generate_instructions(data, body);
        cg_convert_numbers(data, ret_type->kind, body->type->kind);
    }

    fputs("POPFRAME\n", data->out);
    fputs("RETURN\n", data->out);
}

static void cg_generate_lambda(GeneratorData *data, const AstNode *node)
{
    const Type *ret_type = node->as.lambda.ret_type;

    if (ret_type == NULL && node->type != NULL && node->type->kind == TYPE_FUNC)
        ret_type = node->type->ret;

    int id = data->counter++;
    size_t current_direct_index = data->indirect_index;

    fprintf(data->out, "JUMP $cg$lambda_end_%d\n", id);
    fprintf(data->out, "LABEL $cg$lambda_%d\n", id);

    cg_generate_func_body(data, node, &node->as.lambda.params, node->as.lambda.body, ret_type);

    data->indirect_index = current_direct_index;

    fprintf(data->out, "LABEL $cg$lambda_end_%d\n", id);
    fprintf(data->out, "PUSHS string@$cg$lambda_%d\n", id);
}

void cg_generate_instructions(GeneratorData *data, const AstNode *node)
{
    if (node == NULL)
        cg_fail(node, "Invalid node");

    switch (node->kind)
    {
    case NODE_INT_LIT:
        fprintf(data->out, "PUSHS int@%lld\n", node->as.i);
        break;

    case NODE_DOUBLE_LIT:
        fprintf(data->out, "PUSHS float@%a\n", node->as.d);
        break;

    case NODE_STRING_LIT:
        cg_generate_string(data->out, node->as.s);
        break;

    case NODE_BOOL_LIT:
        fprintf(data->out, "PUSHS bool@%s\n", node->as.b ? "true" : "false");
        break;

    case NODE_UNIT_LIT:
        fputs("PUSHS nil@nil\n", data->out);
        break;

    case NODE_VAR: {
        SymData *sym = cg_get_local_symbol(node);
        if (sym->is_function)
            fprintf(data->out, "PUSHS string@$%s\n", sym->name);
        else
            cg_format_lf(data->out, "PUSHS", sym);
        break;
    }

    case NODE_UNOP: {
        const AstNode *operand = node->as.unop.operand;
        TokenType op = node->as.unop.op;
        TypeKind type = operand->type->kind;

        switch (op)
        {
        case TOKEN_PLUS:
            if (!cg_is_number(type))
                cg_fail(node, "Invalid operand type for unary PLUS");
            cg_generate_instructions(data, operand);
            break;
        case TOKEN_MINUS:
            if (!cg_is_number(type))
                cg_fail(node, "Invalid operand type for unary MINUS");

            if (type == TYPE_DOUBLE)
            {
                fputs("PUSHS float@-0x1p+0\n", data->out);
                cg_generate_instructions(data, operand);
                fputs("MULS\n", data->out);
            }
            else
            {
                fputs("PUSHS int@0\n", data->out);
                cg_generate_instructions(data, operand);
                fputs("SUBS\n", data->out);
            }
            break;
        case TOKEN_NOT:
            if (type != TYPE_BOOL)
                cg_fail(node, "Invalid operand type for NOT");
            cg_generate_instructions(data, operand);
            fputs("NOTS\n", data->out);
            break;
        default:
            cg_fail(node, "Unsupported unary operator");
        }
        break;
    }

    case NODE_BINOP: {
        const AstNode *left = node->as.binop.left;
        const AstNode *right = node->as.binop.right;

        TokenType op = node->as.binop.op;

        TypeKind lt = left->type->kind;
        TypeKind rt = right->type->kind;

        // Logical operators
        if (op == TOKEN_AND || op == TOKEN_OR)
        {
            int id = data->counter++;

            cg_generate_instructions(data, left);
            fputs("PUSHS bool@true\n", data->out); // Comparing left value, whether the right is even needed

            // If one of these success we know the result
            if (op == TOKEN_AND)
                fprintf(data->out, "JUMPIFNEQS $cg$short_%d\n", id);
            else
                fprintf(data->out, "JUMPIFEQS $cg$short_%d\n", id);

            cg_generate_instructions(data, right);
            fprintf(data->out, "JUMP $cg$end_%d\n", id);

            fprintf(data->out, "LABEL $cg$short_%d\n", id);

            // Push the result
            if (op == TOKEN_AND)
                fputs("PUSHS bool@false\n", data->out);
            else
                fputs("PUSHS bool@true\n", data->out);

            fprintf(data->out, "LABEL $cg$end_%d\n", id);
            break;
        }

        bool strings = lt == TYPE_STRING && rt == TYPE_STRING;

        // String + String
        if (op == TOKEN_PLUS && strings)
        {
            cg_generate_instructions(data, left);
            cg_generate_instructions(data, right);

            fputs("POPS GF@$cg$str_right\n", data->out);
            fputs("POPS GF@$cg$str_left\n", data->out);
            fputs("CONCAT GF@$cg$str_left GF@$cg$str_left GF@$cg$str_right\n", data->out);
            fputs("PUSHS GF@$cg$str_left\n", data->out);
            break;
        }

        bool numeric = cg_is_number(lt) && cg_is_number(rt);

        // Assure that we are going to compare same types, numbers can be converted to same type
        if (!numeric && lt != rt)
            cg_fail(node, "Operand types must be the same");

        // Allow comparing strings, and for bool == and !=
        if (!numeric && !cg_is_valid_binop(op, strings))
            cg_fail(node, "Unsupported operation");

        cg_generate_operands(data, left, right);

        bool negate = false;
        const char *instruction = cg_get_instruction(op, lt == TYPE_INT && rt == TYPE_INT, &negate);
        if (instruction == NULL)
            cg_fail(node, "Could not find instruction");

        fprintf(data->out, "%s\n", instruction);
        if (negate)
            fputs("NOTS\n", data->out);
        break;
    }

    case NODE_IF:
        if (!node->as.if_stmt.is_expr)
            cg_fail(node, "Expected expression if statement");
        cg_generate_if(data, node);
        break;

    case NODE_BLOCK: {
        size_t count = node->as.block.count;

        if (count == 0)
        {
            fputs("PUSHS nil@nil\n", data->out);
            break;
        }

        // Generate statements for all block items but not for the last one
        for (size_t i = 0; i < count - 1; i++)
        {
            cg_generate_statement(data, node->as.block.items[i]);
        }

        const AstNode *last = node->as.block.items[count - 1];

        switch (last->kind)
        {
        case NODE_VAR_DEF:
        case NODE_ASSIGN:
        case NODE_WHILE:
        case NODE_FOR:
            cg_generate_statement(data, last);
            fputs("PUSHS nil@nil\n", data->out);
            break;

        case NODE_RETURN:
            cg_generate_statement(data, last);
            break;

        case NODE_IF:
            if (last->as.if_stmt.is_expr)
            {
                cg_generate_instructions(data, last);
            }
            else
            {
                cg_generate_statement(data, last);
                fputs("PUSHS nil@nil\n", data->out);
            }
            break;

        default:
            cg_generate_instructions(data, last);
            break;
        }

        break;
    }

    case NODE_CALL: {
        if (cg_is_print(node))
        {
            cg_generate_statement(data, node);
            fputs("PUSHS nil@nil\n", data->out);
            break;
        }

        const Type *signature = cg_call_signature(node);
        size_t count = node->as.call.args.count;

        if (signature != NULL && (size_t)signature->param_count != count)
            cg_fail(node, "Invalid function argument count");

        bool indirect = cg_is_indirect_call(node);
        size_t index = 0;

        if (indirect)
        {
            index = data->indirect_index++;
            cg_generate_instructions(data, node->as.call.callee);
            fprintf(data->out, "POPS LF@$cg$call$%zu\n", index);
        }

        // Generating args
        for (size_t i = 0; i < count; i++)
        {
            const AstNode *arg = node->as.call.args.items[i];

            cg_generate_instructions(data, arg);
            if (signature != NULL)
                cg_convert_numbers(data, signature->params[i]->kind, arg->type->kind);
        }

        fputs("CREATEFRAME\n", data->out);
        if (indirect)
            fprintf(data->out, "CALL LF@$cg$call$%zu\n", index);
        else
            fprintf(data->out, "CALL $%s\n", cg_get_call_name(node));
        break;
    }

    case NODE_MEMBER:
        cg_generate_member(data, node);
        break;

    case NODE_LAMBDA:
        cg_generate_lambda(data, node);
        break;

    default:
        cg_fail(node, "This expression is not implemented yet.");
    }
}

void cg_generate_statement(GeneratorData *data, const AstNode *node)
{
    if (node == NULL)
        cg_fail(node, "Invalid node");

    switch (node->kind)
    {
    case NODE_BLOCK:
        // We want to process all statement blocks
        for (size_t i = 0; i < node->as.block.count; i++)
        {
            cg_generate_statement(data, node->as.block.items[i]);
        }
        break;

    case NODE_CALL: {
        if (!cg_is_print(node))
        {
            cg_generate_instructions(data, node);
            fputs("POPS GF@$cg$discard\n", data->out);
            break;
        }

        if (node->as.call.args.count != 1)
            cg_fail(node, "Invalid print args");

        const AstNode *arg = node->as.call.args.items[0];
        if (arg->type == NULL)
            cg_fail(node, "Invalid print argument");

        if (arg->type->kind == TYPE_UNIT)
        {
            cg_generate_instructions(data, arg);
            fputs("POPS GF@$cg$discard\n", data->out);
            fputs("WRITE string@()\n", data->out);
            break;
        }

        cg_generate_instructions(data, arg);
        fputs("POPS GF@$cg$print\n", data->out);
        fputs("WRITE GF@$cg$print\n", data->out);
        break;
    }

    case NODE_VAR_DEF: {
        const AstNode *init = node->as.var_def.init;
        SymData *sym = cg_get_local_symbol(node);

        cg_generate_instructions(data, init);
        cg_convert_numbers(data, sym->type->kind, init->type->kind);
        cg_format_lf(data->out, "POPS", sym);
        break;
    }

    case NODE_ASSIGN: {
        const AstNode *value = node->as.assign.value;
        SymData *sym = cg_get_local_symbol(node);

        cg_generate_instructions(data, value);
        cg_convert_numbers(data, sym->type->kind, value->type->kind);
        cg_format_lf(data->out, "POPS", sym);
        break;
    }

    case NODE_IF: {
        if (node->as.if_stmt.is_expr)
        {
            cg_generate_instructions(data, node);
            fputs("POPS GF@$cg$discard\n", data->out);
        }
        else
            cg_generate_if(data, node);
        break;
    }

    case NODE_WHILE: {
        AstNode *cond = node->as.while_stmt.cond;
        AstNode *body = node->as.while_stmt.body;

        int id = data->counter++;

        fprintf(data->out, "LABEL $cg$while_%d\n", id);
        cg_generate_instructions(data, cond);
        fputs("PUSHS bool@true\n", data->out);
        fprintf(data->out, "JUMPIFNEQS $cg$end_while_%d\n", id); // Condition broke end the loop
        // Run body
        cg_generate_statement(data, body);
        fprintf(data->out, "JUMP $cg$while_%d\n", id);

        fprintf(data->out, "LABEL $cg$end_while_%d\n", id);
        break;
    }

    case NODE_FOR:
        cg_generate_for(data, node);
        break;

    case NODE_RETURN: {
        const AstNode *value = node->as.ret.value;
        const AstNode *func = data->current_func;

        if (value == NULL)
        {
            fputs("PUSHS nil@nil\n", data->out);
        }
        else
        {
            cg_generate_instructions(data, value);

            if (cg_is_unit(func))
            {
                fputs("POPS GF@$cg$discard\n", data->out);
                fputs("PUSHS nil@nil\n", data->out);
            }
            else
                cg_convert_numbers(data, func->as.func.ret_type->kind, value->type->kind);
        }

        fputs("POPFRAME\n", data->out);
        fputs("RETURN\n", data->out);
        break;
    }

    case NODE_INT_LIT:
    case NODE_DOUBLE_LIT:
    case NODE_STRING_LIT:
    case NODE_BOOL_LIT:
    case NODE_UNIT_LIT:
    case NODE_VAR:
    case NODE_UNOP:
    case NODE_BINOP:
    case NODE_MEMBER:
    case NODE_LAMBDA:
        cg_generate_instructions(data, node);
        fputs("POPS GF@$cg$discard\n", data->out);
        break;

    default:
        cg_fail(node, "Unsupported statement");
        break;
    }
}

static void cg_generate_function(GeneratorData *data, const AstNode *node)
{
    fprintf(data->out, "LABEL $%s\n", node->as.func.name);
    data->current_func = node;
    cg_generate_func_body(data, node, &node->as.func.params, node->as.func.body, node->as.func.ret_type);
}

void cg_generate(AstNode *node, FILE *out)
{
    if (node == NULL || out == NULL)
        cg_fail(node, "Invalid code generator node");
    if (node->kind != NODE_PROGRAM)
        cg_fail(node, "Expected NODE_PROGRAM");

    GeneratorData data = {.out = out, .counter = 0, .current_func = NULL, .indirect_index = 0};
    const AstNode *main_func = NULL;

    for (size_t i = 0; i < node->as.program.count; i++)
    {
        const AstNode *func = node->as.program.items[i];
        if (func->kind != NODE_FUNC_DEF)
            cg_fail(func, "Expected function definition");
        if (!func->as.func.is_main)
            continue;
        if (main_func != NULL)
            cg_fail(func, "Found multiple main functions");
        main_func = func;
    }

    // Validate that main function exists
    if (main_func == NULL)
        cg_fail(node, "Main function not found");
    fputs(".IFJcode26\n", out);

    // Global vars
    fputs("DEFVAR GF@$cg$print\n", out);
    fputs("DEFVAR GF@$cg$discard\n", out);
    fputs("DEFVAR GF@$cg$str_left\n", out);
    fputs("DEFVAR GF@$cg$str_right\n", out);

    fputs("JUMP $cg$main\n", out);

    // Generate all functions
    for (size_t i = 0; i < node->as.program.count; i++)
    {
        cg_generate_function(&data, node->as.program.items[i]);
    }

    cg_generate_built_in_functions(&data);

    fputs("LABEL $cg$main\n", out);
    fputs("CREATEFRAME\n", out);
    fprintf(out, "CALL $%s\n", main_func->as.func.name);

    fputs("EXIT int@0\n", out);
}