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
#include "symtable.h"

void cg_fail(const AstNode *node, const char *message)
{
    fprintf(stderr, "Code generator error at line: %d: %s\n", node != NULL ? node->line : 0, message);
    exit(ERR_INTERNAL);
}

bool cg_is_print(const AstNode *node)
{
    if (node == NULL || node->kind != NODE_CALL) return false;
    if (node->as.call.name != NULL) return strcmp(node->as.call.name, "print") == 0;

    const AstNode *callee = node->as.call.callee;
    return callee != NULL && callee->kind == NODE_VAR && strcmp(callee->as.var.name, "print") == 0;
}

/**
 * @brief Generates string letters are in normal form, special characters are converted to ASCII code.
 * 
 * @param out the output file
 * @param value the string value
 */
static void cg_generate_string(FILE *out, const char *value)
{
    fputs("PUSHS string@", out);
    for (size_t i = 0; value[i] != '\0'; i++) // loop until end of the string
    {
        unsigned char c = (unsigned char)value[i];
        if (c <= 32 || c >= 127 || c == '#' || c == '\\') fprintf(out, "\\%03u", (unsigned)c); // For those char we need to use ASCII code
        else fputc(c, out);
    }

    fputc('\n', out);
}

/**
 * @brief Generates instructions for the given operands, converting them to the same type if necessary.
 * 
 * @param data the generator data
 * @param left the left operand
 * @param right the right operand
 */
static void cg_generate_operands(GeneratorData *data, const AstNode *left, const AstNode *right) {
    TypeKind lt = left->type->kind;
    TypeKind rt = right->type->kind;
    
    bool convert_left = lt == TYPE_INT && rt == TYPE_DOUBLE;
    bool convert_right = lt == TYPE_DOUBLE && rt == TYPE_INT;

    cg_generate_instructions(data, left);
    if (convert_left) fputs("INT2FLOATS\n", data->out);
    
    cg_generate_instructions(data, right);
    if (convert_right) fputs("INT2FLOATS\n", data->out);
}

/**
 * @brief Checks whether the given type is a number (int or double).
 * 
 * @param kind the type kind
 * @return true if the type is a number, otherwise false
 */
static bool cg_is_number(TypeKind kind) {
    return kind == TYPE_INT || kind == TYPE_DOUBLE;
}

/**
 * @brief Returns the IFJcode26 instruction for the given operator.
 * Also allows to negate whether the result should be negated (for <=, >=, !=).
 * 
 * @param op the binary operator
 * @param ints whether both operands are integers
 * @param negate a pointer to a boolean indicating whether the result should be negated
 * @return the IFJcode26 instruction string
 */
static const char *cg_get_instruction(TokenType op, bool ints, bool *negate)
{
    switch (op) {
        case TOKEN_PLUS: return "ADDS";
        case TOKEN_MINUS: return "SUBS";
        case TOKEN_MUL: return "MULS";
        case TOKEN_DIV: return ints ? "IDIVS" : "DIVS";
        case TOKEN_LESS_THAN: return "LTS";
        case TOKEN_GREATER_THAN: return "GTS";
        case TOKEN_EQUAL: return "EQS";
        case TOKEN_LESS_OR_EQUAL:
            *negate = true;
            return "GTS";
        case TOKEN_GREATER_OR_EQUAL:
            *negate = true;
            return "LTS";
        case TOKEN_NOT_EQUAL:
            *negate = true;
            return "EQS";
        default: return NULL;
    }
}

/**
 * @brief Validates given operator and operand types and determines wheteher it is valid.
 * 
 * @param op the binary operator
 * @param strings whether both operands are strings
 * @return true if the operator is valid, otherwise false
 */
static bool cg_is_valid_binop(TokenType op, bool strings) {
    bool allowed = op == TOKEN_EQUAL || op == TOKEN_NOT_EQUAL;
    bool string_allowed = op == TOKEN_LESS_THAN ||  op == TOKEN_GREATER_THAN || op == TOKEN_LESS_OR_EQUAL || op == TOKEN_GREATER_OR_EQUAL;
    return allowed || (strings && string_allowed);
}

/**
 * @brief Checks whether the function returns unit
 * 
 * @param node the AST node
 */
static bool cg_is_unit(const AstNode *node)
{
    return node->as.func.ret_explicit &&  node->as.func.ret_type != NULL && node->as.func.ret_type->kind == TYPE_UNIT;
}

/**
 * @brief Generates if statement or expression.
 * 
 * @param data the generator data
 * @param node the AST node
 */
static void cg_generate_if(GeneratorData *data, const AstNode *node) {
    bool is_expr = node->as.if_stmt.is_expr;
    AstNode *cond = node->as.if_stmt.cond;
    AstNode *then_b = node->as.if_stmt.then_b;
    AstNode *else_b = node->as.if_stmt.else_b;

    int id = data->counter++;

    cg_generate_instructions(data, cond);
    fputs("PUSHS bool@true\n", data->out);

    //If codition != true jump to else, otherwise run then
    fprintf(data->out, "JUMPIFNEQS $cg_else_%d\n", id);

    //Generate instruction if its expr, otherwise statement
    if(is_expr) cg_generate_instructions(data, then_b);
    else cg_generate_statement(data, then_b);

    fprintf(data->out, "JUMP $cg_end_if_%d\n", id);

    //ELSE returns a value
    fprintf(data->out, "LABEL $cg_else_%d\n", id);
    if(else_b != NULL) {
        if(is_expr) cg_generate_instructions(data, else_b);
        else cg_generate_statement(data, else_b);
    }

    fprintf(data->out, "LABEL $cg_end_if_%d\n", id);
}

void cg_generate_instructions(GeneratorData *data, const AstNode *node)
{
    if (node == NULL) cg_fail(node, "Invalid node");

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
        
    case NODE_VAR: 
        fprintf(data->out, "PUSHS LF@$cg_%s\n", node->as.var.name);
        break;

    case NODE_UNOP: {
        const AstNode *operand = node->as.unop.operand;
        TokenType op = node->as.unop.op;
        TypeKind type = operand->type->kind;

        switch(op) {
            case TOKEN_PLUS:
                if (!cg_is_number(type)) cg_fail(node, "Invalid operand type for unary PLUS");
                cg_generate_instructions(data, operand);
                break;
            case TOKEN_MINUS:
                if (!cg_is_number(type)) cg_fail(node, "Invalid operand type for unary MINUS");
                if (type == TYPE_INT) fputs("PUSHS int@0\n", data->out);
                else fputs("PUSHS float@0x0p+0\n", data->out);
                
                cg_generate_instructions(data, operand);
                fputs("SUBS\n", data->out);
                break;
            case TOKEN_NOT:
                if (type != TYPE_BOOL) cg_fail(node, "Invalid operand type for NOT");
                cg_generate_instructions(data, operand);
                fputs("NOTS\n", data->out);
                break;
            default: cg_fail(node, "Unsupported unary operator");
        }
        break;
    }

    case NODE_BINOP: {
        const AstNode *left = node->as.binop.left;
        const AstNode *right = node->as.binop.right;
        
        TokenType op = node->as.binop.op;

        TypeKind lt = left->type->kind;
        TypeKind rt = right->type->kind;

        //Logical operators
        if(op == TOKEN_AND || op == TOKEN_OR) {
            int id = data->counter++;

            cg_generate_instructions(data, left);
            fputs("PUSHS bool@true\n", data->out); //Comparing left value, whether the right is even needed

            //If one of these success we know the result
            if (op == TOKEN_AND) fprintf(data->out, "JUMPIFNEQS $cg_short_%d\n", id);
            else fprintf(data->out, "JUMPIFEQS $cg_short_%d\n", id);

            cg_generate_instructions(data, right);
            fprintf(data->out, "JUMP $cg_end_%d\n", id);

            fprintf(data->out, "LABEL $cg_short_%d\n", id);
            
            //Push the result
            if (op == TOKEN_AND) fputs("PUSHS bool@false\n", data->out);
            else fputs("PUSHS bool@true\n", data->out);

            fprintf(data->out, "LABEL $cg_end_%d\n", id);
            break;
        }

        bool strings = lt == TYPE_STRING && rt == TYPE_STRING;

        //String + String
        if(op == TOKEN_PLUS && strings) {
            cg_generate_instructions(data, left);
            cg_generate_instructions(data, right);

            fputs("POPS LF@$cg_s_r\n", data->out);
            fputs("POPS LF@$cg_s_l\n", data->out);
            fputs("CONCAT LF@$cg_s_l LF@$cg_s_l LF@$cg_s_r\n", data->out);
            fputs("PUSHS LF@$cg_s_l\n", data->out);
            break;
        }

        bool numeric = cg_is_number(lt) && cg_is_number(rt);

        //Assure that we are going to compare same types, numbers can be converted to same type
        if(!numeric && lt != rt) cg_fail(node, "Operand types must be the same");

        //Allow comparing strings, and for bool == and !=
        if(!numeric && !cg_is_valid_binop(op, strings)) cg_fail(node, "Unsupported operation");
        
        cg_generate_operands(data, left, right);

        bool negate = false;
        const char *instruction = cg_get_instruction(op, lt == TYPE_INT && rt == TYPE_INT, &negate);
        if(instruction == NULL) cg_fail(node, "Could not find instruction");

        fprintf(data->out, "%s\n", instruction);
        if(negate) fputs("NOTS\n", data->out);
        break;
    }

    case NODE_IF:
        if (!node->as.if_stmt.is_expr) cg_fail(node, "Expected expression if statement");
        cg_generate_if(data, node);
        break;

    case NODE_BLOCK: {
        size_t count = node->as.block.count;

        if (count == 0) {
            fputs("PUSHS nil@nil\n", data->out);
            break;
        }

        
        //Generate statements for all block items but not for the last one
        for (size_t i = 0; i < count - 1; i++) {
            cg_generate_statement(data, node->as.block.items[i]);
        }

        const AstNode *last = node->as.block.items[count - 1];

        switch (last->kind) {
            case NODE_VAR_DEF:
            case NODE_ASSIGN:
            case NODE_WHILE:
                cg_generate_statement(data, last);
                fputs("PUSHS nil@nil\n", data->out);
                break;

            case NODE_RETURN:
                cg_generate_statement(data, last);
                break;

            case NODE_IF:
                if (last->as.if_stmt.is_expr) {
                    cg_generate_instructions(data, last);
                } else {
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
        if (cg_is_print(node)) {
            cg_generate_statement(data, node);
            fputs("PUSHS nil@nil\n", data->out);
            break;
        }

        size_t count = node->as.call.args.count;

        //Generating args
        for (size_t i = 0; i < count; i++) {
            cg_generate_instructions(data, node->as.call.args.items[i]);
        }

        fputs("CREATEFRAME\n", data->out);

        for (size_t i = count; i > 0; i--) {
            size_t index = i - 1;

            fprintf(data->out, "DEFVAR TF@$cg_arg_%zu\n", index);
            fprintf(data->out, "POPS TF@$cg_arg_%zu\n", index);
        }

        fprintf(data->out, "CALL $%s\n", node->as.call.name);
        break;
    }
    
    default: cg_fail(node, "This expression is not implemented yet.");
    }
}

void cg_generate_statement(GeneratorData *data, const AstNode *node)
{
    if (node == NULL) cg_fail(node, "Invalid node");

    switch (node->kind)
    {
    case NODE_BLOCK:
        //We want to process all statement blocks
        for(size_t i = 0; i < node->as.block.count; i++) {
            cg_generate_statement(data, node->as.block.items[i]);
        }
        break;

    case NODE_CALL: {
        if (!cg_is_print(node)) {
            cg_generate_instructions(data, node);
            fputs("POPS GF@$cg_discard\n", data->out);
            break;
        }

        if (node->as.call.args.count != 1) cg_fail(node, "Invalid print args");

        const AstNode *arg = node->as.call.args.items[0];
        if(arg->type == NULL) cg_fail(node, "Invalid print argument");

        if (arg->type->kind == TYPE_UNIT)
        {
            cg_generate_instructions(data, arg);
            fputs("POPS GF@$cg_discard\n", data->out);
            fputs("WRITE string@()\n", data->out);
            break;
        }

        cg_generate_instructions(data, arg);
        fputs("POPS GF@$cg_print\n", data->out);
        fputs("WRITE GF@$cg_print\n", data->out);
        break;
    }

    case NODE_VAR_DEF: {
        const AstNode *init = node->as.var_def.init;

        fprintf(data->out, "DEFVAR LF@$cg_%s\n", node->as.var_def.name);

        cg_generate_instructions(data, init);

        if (node->as.var_def.sym->type->kind == TYPE_DOUBLE && init->type->kind == TYPE_INT) {
            fputs("INT2FLOATS\n", data->out);
        }

        fprintf(data->out, "POPS LF@$cg_%s\n", node->as.var_def.name);
        break;
    }

    case NODE_ASSIGN: {
        const AstNode *value = node->as.assign.value;

        cg_generate_instructions(data, value);

        if (node->as.assign.sym->type->kind == TYPE_DOUBLE &&
            value->type->kind == TYPE_INT) {
            fputs("INT2FLOATS\n", data->out);
        }

        fprintf(data->out, "POPS LF@$cg_%s\n", node->as.assign.name);
        break;
    }

    case NODE_IF:
        if (node->as.if_stmt.is_expr) cg_fail(node, "Expected non-expression if statement");
        cg_generate_if(data, node);
        break;

    case NODE_WHILE: {
        AstNode *cond = node->as.while_stmt.cond;
        AstNode *body = node->as.while_stmt.body;

        int id = data->counter++;

        fprintf(data->out, "LABEL $cg_while_%d\n", id);
        cg_generate_instructions(data, cond);
        fputs("PUSHS bool@true\n", data->out);
        fprintf(data->out, "JUMPIFNEQS $cg_end_while_%d\n", id); //Condition broke end the loop
        //Run body
        cg_generate_statement(data, body);
        fprintf(data->out, "JUMP $cg_while_%d\n", id);

        fprintf(data->out, "LABEL $cg_end_while_%d\n", id);
        break;
    }

    case NODE_RETURN: {
        const AstNode *value = node->as.ret.value;
        const AstNode *func = data->current_func;

        if(value == NULL) {
            fputs("PUSHS nil@nil\n", data->out);
        } else {
            cg_generate_instructions(data, value);

            if (cg_is_unit(func)) {
                fputs("POPS GF@$cg_discard\n", data->out);
                fputs("PUSHS nil@nil\n", data->out);
            } else if(func->as.func.ret_type->kind == TYPE_DOUBLE && value->type->kind == TYPE_INT) {
                fputs("INT2FLOATS\n", data->out);
            }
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
        cg_generate_instructions(data, node);
        fputs("POPS GF@$cg_discard\n", data->out);
        break;

    default:
        cg_fail(node, "Unsupported statement");
        break;
    }
}

static void cg_generate_function(GeneratorData *data, const AstNode *node)
{
    fprintf(data->out, "LABEL $%s\n", node->as.func.name);
    fputs("PUSHFRAME\n", data->out);

    //LF vars
    fputs("DEFVAR LF@$cg_s_l\n", data->out);
    fputs("DEFVAR LF@$cg_s_r\n", data->out);

    for (size_t i = 0; i < node->as.func.params.count; i++) {
        const AstNode *param = node->as.func.params.items[i];

        fprintf(data->out, "DEFVAR LF@$cg_%s\n", param->as.param.name);
        fprintf(data->out, "MOVE LF@$cg_%s LF@$cg_arg_%zu\n", param->as.param.name, i);
    }

    AstNode *body = node->as.func.body;
    data->current_func = node;

    if(cg_is_unit(node)) {
        cg_generate_statement(data, body);
        fputs("PUSHS nil@nil\n", data->out);
    } else {
        cg_generate_instructions(data, body);
        if(node->as.func.ret_type->kind == TYPE_DOUBLE && body->type->kind == TYPE_INT) fputs("INT2FLOATS\n", data->out);
    }

    fputs("POPFRAME\n", data->out);
    fputs("RETURN\n", data->out);
}

void cg_generate(AstNode *node, FILE *out)
{
    if (node == NULL || out == NULL) cg_fail(node, "Invalid code generator node");
    if (node->kind != NODE_PROGRAM) cg_fail(node, "Expected NODE_PROGRAM");

    GeneratorData data = {out, 0, NULL};
    const AstNode *main_func = NULL;

    for (size_t i = 0; i < node->as.program.count; i++)
    {
        const AstNode *func = node->as.program.items[i];
        if (func->kind != NODE_FUNC_DEF) cg_fail(func, "Expected function definition");
        if (!func->as.func.is_main) continue;
        if (main_func != NULL) cg_fail(func, "Found multiple main functions");
        main_func = func;
    }

    //Validate that main function exists
    if (main_func == NULL) cg_fail(node, "Main function not found");
    fputs(".IFJcode26\n", out);

    //Global vars
    fputs("DEFVAR GF@$cg_print\n", out);
    fputs("DEFVAR GF@$cg_discard\n", out);

    fputs("JUMP $cg_main\n", out);

    //Generate all functions
    for (size_t i = 0; i < node->as.program.count; i++)
    {
        cg_generate_function(&data, node->as.program.items[i]);
    }

    fputs("LABEL $cg_main\n", out);
    fputs("CREATEFRAME\n", out);
    fprintf(out, "CALL $%s\n", main_func->as.func.name);

    fputs("EXIT int@0\n", out);
}