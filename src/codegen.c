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
 * @brief Generates built-in functions.
 * 
 * @param data the generator data
 * 
 * AI: ChatGPT, prompt "Generate functions: readLine, readInt, readDouble, readBoolean, toInt, strLength, toStr, chr, ord, subStr based on the IFJcode26 specifications."
 */
static void cg_generate_built_in_functions(GeneratorData *data) {
    // readLine(): String
    fputs("LABEL $readLine\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_input\n"
        "READ LF@$cg_input string\n"
        "JUMPIFNEQ $cg_readLine_ok LF@$cg_input nil@nil\n"
        "MOVE LF@$cg_input string@\n"
        "LABEL $cg_readLine_ok\n"
        "PUSHS LF@$cg_input\n"
        "POPFRAME\n"
        "RETURN\n", data->out);

    // readInt(): Int
    fputs("LABEL $readInt\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_input\n"
        "READ LF@$cg_input int\n"
        "JUMPIFNEQ $cg_readInt_ok LF@$cg_input nil@nil\n"
        "MOVE LF@$cg_input int@0\n"
        "LABEL $cg_readInt_ok\n"
        "PUSHS LF@$cg_input\n"
        "POPFRAME\n"
        "RETURN\n", data->out);

    // readDouble(): Double
    fputs("LABEL $readDouble\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_input\n"
        "READ LF@$cg_input float\n"
        "JUMPIFNEQ $cg_readDouble_ok LF@$cg_input nil@nil\n"
        "MOVE LF@$cg_input float@0x0p+0\n"
        "LABEL $cg_readDouble_ok\n"
        "PUSHS LF@$cg_input\n"
        "POPFRAME\n"
        "RETURN\n", data->out);
        
    // readBoolean(): Boolean
    fputs("LABEL $readBoolean\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_input\n"
        "READ LF@$cg_input bool\n"
        "JUMPIFNEQ $cg_readBoolean_ok LF@$cg_input nil@nil\n"
        "MOVE LF@$cg_input bool@false\n"
        "LABEL $cg_readBoolean_ok\n"
        "PUSHS LF@$cg_input\n"
        "POPFRAME\n"
        "RETURN\n", data->out);

    // toInt(value: Double): Int
    fputs("LABEL $toInt\n"
        "PUSHFRAME\n"
        "PUSHS LF@$cg_arg_0\n"
        "FLOAT2INTS\n"
        "POPFRAME\n"
        "RETURN\n", data->out);

    // strLength(value: String): Int
    fputs("LABEL $strLength\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_result\n"
        "STRLEN LF@$cg_result LF@$cg_arg_0\n"
        "PUSHS LF@$cg_result\n"
        "POPFRAME\n"
        "RETURN\n", data->out);


    // toStr(value: Any): String
    fputs("LABEL $toStr\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_result\n"
        "DEFVAR LF@$cg_type\n"

        // Determine argument type
        "TYPE LF@$cg_type LF@$cg_arg_0\n"
        "JUMPIFEQ $cg_toStr_int LF@$cg_type string@int\n"
        "JUMPIFEQ $cg_toStr_float LF@$cg_type string@float\n"
        "JUMPIFEQ $cg_toStr_string LF@$cg_type string@string\n"
        "JUMPIFEQ $cg_toStr_bool LF@$cg_type string@bool\n"
        "JUMPIFEQ $cg_toStr_unit LF@$cg_type string@nil\n"
        "EXIT int@53\n"

        // Int
        "LABEL $cg_toStr_int\n"
        "INT2STR LF@$cg_result LF@$cg_arg_0\n"
        "JUMP $cg_toStr_end\n"

        // Double
        "LABEL $cg_toStr_float\n"
        "FLOAT2STR LF@$cg_result LF@$cg_arg_0\n"
        "JUMP $cg_toStr_end\n"

        // String
        "LABEL $cg_toStr_string\n"
        "MOVE LF@$cg_result LF@$cg_arg_0\n"
        "JUMP $cg_toStr_end\n"

        // Boolean
        "LABEL $cg_toStr_bool\n"
        "MOVE LF@$cg_result string@false\n"
        "JUMPIFNEQ $cg_toStr_end LF@$cg_arg_0 bool@true\n"
        "MOVE LF@$cg_result string@true\n"
        "JUMP $cg_toStr_end\n"

        // Unit
        "LABEL $cg_toStr_unit\n"
        "MOVE LF@$cg_result string@()\n"

        // Return result
        "LABEL $cg_toStr_end\n"
        "PUSHS LF@$cg_result\n"
        "POPFRAME\n"
        "RETURN\n", data->out);

    // chr(code: Int): String
    fputs("LABEL $chr\n"
        "PUSHFRAME\n"
        "PUSHS LF@$cg_arg_0\n"
        "INT2CHARS\n"
        "POPFRAME\n"
        "RETURN\n", data->out);


    // ord(value: String, index: Int): Int
    fputs("LABEL $ord\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_len\n"
        "DEFVAR LF@$cg_cond\n"
        "DEFVAR LF@$cg_result\n"

        "STRLEN LF@$cg_len LF@$cg_arg_0\n"

        // Check negative index
        "LT LF@$cg_cond LF@$cg_arg_1 int@0\n"
        "JUMPIFEQ $cg_ord_invalid LF@$cg_cond bool@true\n"

        // Check index < string length
        "LT LF@$cg_cond LF@$cg_arg_1 LF@$cg_len\n"
        "JUMPIFEQ $cg_ord_invalid LF@$cg_cond bool@false\n"

        "STRI2INT LF@$cg_result LF@$cg_arg_0 LF@$cg_arg_1\n"
        "JUMP $cg_ord_end\n"

        "LABEL $cg_ord_invalid\n"
        "MOVE LF@$cg_result int@-1\n"

        "LABEL $cg_ord_end\n"
        "PUSHS LF@$cg_result\n"
        "POPFRAME\n"
        "RETURN\n", data->out);


    // subStr(value: String, start: Int, end: Int): String
    fputs("LABEL $subStr\n"
        "PUSHFRAME\n"
        "DEFVAR LF@$cg_len\n"
        "DEFVAR LF@$cg_cond\n"
        "DEFVAR LF@$cg_index\n"
        "DEFVAR LF@$cg_char\n"
        "DEFVAR LF@$cg_result\n"

        "STRLEN LF@$cg_len LF@$cg_arg_0\n"

        // start < 0
        "LT LF@$cg_cond LF@$cg_arg_1 int@0\n"
        "JUMPIFEQ $cg_subStr_error LF@$cg_cond bool@true\n"

        // end < 0
        "LT LF@$cg_cond LF@$cg_arg_2 int@0\n"
        "JUMPIFEQ $cg_subStr_error LF@$cg_cond bool@true\n"

        // start > end
        "GT LF@$cg_cond LF@$cg_arg_1 LF@$cg_arg_2\n"
        "JUMPIFEQ $cg_subStr_error LF@$cg_cond bool@true\n"

        // start >= length
        "LT LF@$cg_cond LF@$cg_arg_1 LF@$cg_len\n"
        "JUMPIFEQ $cg_subStr_error LF@$cg_cond bool@false\n"

        // end > length
        "GT LF@$cg_cond LF@$cg_arg_2 LF@$cg_len\n"
        "JUMPIFEQ $cg_subStr_error LF@$cg_cond bool@true\n"

        // Initialize result and index
        "MOVE LF@$cg_result string@\n"
        "MOVE LF@$cg_index LF@$cg_arg_1\n"

        "LABEL $cg_subStr_loop\n"

        // Continue while index < end
        "LT LF@$cg_cond LF@$cg_index LF@$cg_arg_2\n"
        "JUMPIFEQ $cg_subStr_done LF@$cg_cond bool@false\n"

        // Append character
        "GETCHAR LF@$cg_char LF@$cg_arg_0 LF@$cg_index\n"
        "CONCAT LF@$cg_result LF@$cg_result LF@$cg_char\n"

        // Increment index
        "ADD LF@$cg_index LF@$cg_index int@1\n"
        "JUMP $cg_subStr_loop\n"

        "LABEL $cg_subStr_done\n"
        "PUSHS LF@$cg_result\n"
        "POPFRAME\n"
        "RETURN\n"

        // Invalid indices
        "LABEL $cg_subStr_error\n"
        "EXIT int@40\n", data->out);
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

static void cg_convert_numbers(GeneratorData *data, TypeKind expected, TypeKind current) {
    if (expected != TYPE_DOUBLE || current != TYPE_INT) return;
    fputs("INT2FLOATS\n", data->out);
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

    cg_generate_instructions(data, left);
    cg_convert_numbers(data, rt, lt);
    
    cg_generate_instructions(data, right);
    cg_convert_numbers(data, lt, rt);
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
    return node->as.func.ret_type != NULL && node->as.func.ret_type->kind == TYPE_UNIT;
}

/**
 * @brief Generates if statement or expression.
 * 
 * @param data the generator data
 * @param node the AST node
 */
static void cg_generate_if(GeneratorData *data, const AstNode *node) {
    bool is_expr = node->as.if_stmt.is_expr;
    AstNode *else_b = node->as.if_stmt.else_b;

    if(is_expr && else_b == NULL) cg_fail(node, "If expr expects else");

    AstNode *cond = node->as.if_stmt.cond;
    AstNode *then_b = node->as.if_stmt.then_b;
    int id = data->counter++;

    cg_generate_instructions(data, cond);
    fputs("PUSHS bool@true\n", data->out);

    //If codition != true jump to else, otherwise run then
    fprintf(data->out, "JUMPIFNEQS $cg_else_%d\n", id);

    //Generate instruction if its expr, otherwise statement
    if(is_expr) {
        cg_generate_instructions(data, then_b);
        cg_convert_numbers(data, node->type->kind, then_b->type->kind);
    } else cg_generate_statement(data, then_b);

    fprintf(data->out, "JUMP $cg_end_if_%d\n", id);

    //ELSE returns a value
    fprintf(data->out, "LABEL $cg_else_%d\n", id);
    if(else_b != NULL) {
        if(is_expr) {
            cg_generate_instructions(data, else_b);
            cg_convert_numbers(data, node->type->kind, else_b->type->kind);
        } else cg_generate_statement(data, else_b);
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

        const char *func_name = node->as.call.name;

        if (func_name == NULL && node->as.call.callee != NULL && node->as.call.callee->kind == NODE_VAR) func_name = node->as.call.callee->as.var.name;
        if (func_name == NULL) cg_fail(node, "Function name not found");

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

        fprintf(data->out, "CALL $%s\n", func_name);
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
        cg_convert_numbers(data, node->as.var_def.sym->type->kind, init->type->kind);

        fprintf(data->out, "POPS LF@$cg_%s\n", node->as.var_def.name);
        break;
    }

    case NODE_ASSIGN: {
        const AstNode *value = node->as.assign.value;

        cg_generate_instructions(data, value);
        cg_convert_numbers(data, node->as.assign.sym->type->kind, value->type->kind);

        fprintf(data->out, "POPS LF@$cg_%s\n", node->as.assign.name);
        break;
    }

    case NODE_IF: {
        if (node->as.if_stmt.is_expr) {
            cg_generate_instructions(data, node);
            fputs("POPS GF@$cg_discard\n", data->out);
        } else  cg_generate_if(data, node);
        break;
    }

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
            } else cg_convert_numbers(data, func->as.func.ret_type->kind, value->type->kind);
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
        cg_convert_numbers(data, node->as.func.ret_type->kind, body->type->kind);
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

    cg_generate_built_in_functions(&data);

    fputs("LABEL $cg_main\n", out);
    fputs("CREATEFRAME\n", out);
    fprintf(out, "CALL $%s\n", main_func->as.func.name);

    fputs("EXIT int@0\n", out);
}