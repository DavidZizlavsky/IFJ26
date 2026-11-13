/**
 * Project: IFJ26
 *
 * @file codegen_util.c
 * @brief Helper functions for codegen.c
 *
 * @author Michal Hlúch
 */

#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

#include "codegen_util.h"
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
    return node != NULL && node->kind == NODE_CALL && strcmp(cg_get_call_name(node), "print") == 0;
}

bool cg_is_number(TypeKind kind)
{
    return kind == TYPE_INT || kind == TYPE_DOUBLE;
}

bool cg_is_valid_binop(TokenType op, bool strings)
{
    bool allowed = op == TOKEN_EQUAL || op == TOKEN_NOT_EQUAL;
    bool string_allowed = op == TOKEN_LESS_THAN || op == TOKEN_GREATER_THAN || op == TOKEN_LESS_OR_EQUAL || op == TOKEN_GREATER_OR_EQUAL;
    return allowed || (strings && string_allowed);
}

bool cg_is_unit(const AstNode *node)
{
    return node->as.func.ret_type != NULL && node->as.func.ret_type->kind == TYPE_UNIT;
}

void cg_generate_string(FILE *out, const char *value)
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

void cg_convert_numbers(GeneratorData *data, TypeKind expected, TypeKind current)
{
    if (expected != TYPE_DOUBLE || current != TYPE_INT)
        return;
    fputs("INT2FLOATS\n", data->out);
}

const char *cg_get_instruction(TokenType op, bool ints, bool *negate)
{
    switch (op)
    {
    case TOKEN_PLUS:
        return "ADDS";
    case TOKEN_MINUS:
        return "SUBS";
    case TOKEN_MUL:
        return "MULS";
    case TOKEN_DIV:
        return ints ? "IDIVS" : "DIVS";
    case TOKEN_LESS_THAN:
        return "LTS";
    case TOKEN_GREATER_THAN:
        return "GTS";
    case TOKEN_EQUAL:
        return "EQS";
    case TOKEN_LESS_OR_EQUAL:
        *negate = true;
        return "GTS";
    case TOKEN_GREATER_OR_EQUAL:
        *negate = true;
        return "LTS";
    case TOKEN_NOT_EQUAL:
        *negate = true;
        return "EQS";
    default:
        return NULL;
    }
}

const char *cg_get_call_name(const AstNode *node)
{
    if (node->as.call.name != NULL)
        return node->as.call.name;

    const AstNode *callee = node->as.call.callee;
    if (callee != NULL && callee->kind == NODE_VAR)
        return callee->as.var.name;

    cg_fail(node, "Function name not found");
    return NULL;
}

const Type *cg_call_signature(const AstNode *node)
{
    const AstNode *callee = node->as.call.callee;

    if (callee == NULL)
        return NULL;
    if (callee->type != NULL && callee->type->kind == TYPE_FUNC)
        return callee->type;

    if (callee->kind == NODE_VAR && callee->as.var.sym != NULL)
    {
        const Type *type = callee->as.var.sym->type;
        if (type != NULL && type->kind == TYPE_FUNC)
            return type;
    }

    return NULL;
}

/**
 * @brief Calls built-in function with given label.
 *
 * @param data the generator data
 * @param label the function name
 */
static void cg_call_function(GeneratorData *data, const char *label)
{
    fputs("CREATEFRAME\n", data->out);
    fputs("DEFVAR TF@$cg_arg_0\n", data->out);
    fputs("POPS TF@$cg_arg_0\n", data->out);

    fprintf(data->out, "CALL %s\n", label);
}

void cg_generate_member(GeneratorData *data, const AstNode *node)
{
    if (node == NULL || node->kind != NODE_MEMBER)
        cg_fail(node, "NODE_MEMBER is required");

    const AstNode *target = node->as.member.target;
    const char *name = node->as.member.member_name;

    if (target == NULL || target->type == NULL || name == NULL)
        cg_fail(node, "Invalid member expression");
    if (node->as.member.is_call || node->as.member.args.count != 0)
        cg_fail(node, "VALMEM does not support member arguments");

    TypeKind type = target->type->kind;
    const char *label = NULL;

    if (strcmp(name, "toString") == 0)
        label = "$toStr";
    else if (strcmp(name, "toInt") == 0 && type == TYPE_DOUBLE)
        label = "$toInt";
    else if (strcmp(name, "floor") == 0 && type == TYPE_DOUBLE)
        label = "$cg$floor";
    else if (strcmp(name, "length") == 0 && type == TYPE_STRING)
        label = "$strLength";
    else
        cg_fail(node, "Unsupported member or member type");

    cg_generate_instructions(data, target);
    cg_call_function(data, label);
}

/**
 * AI: Claude, prompt "Vytvoř mi funkce, které projdou AST nody a vyčtou deklarace proměnných dané funkce, abych mohl vygenerovat všechny DEFVAR na začátku funkce."
 */
static void cg_collect_local_node(NodeList *variables, AstNode *node);

/**
 * AI: Claude, prompt "Vytvoř mi funkce, které projdou AST nody a vyčtou deklarace proměnných dané funkce, abych mohl vygenerovat všechny DEFVAR na začátku funkce."
 */
static void cg_collect_local_list(NodeList *variables, const NodeList *nodes)
{
    for (size_t i = 0; i < nodes->count; i++)
    {
        cg_collect_local_node(variables, nodes->items[i]);
    }
}

static void cg_collect_local_node(NodeList *variables, AstNode *node)
{
    if (node == NULL) return;

    if (node->kind == NODE_PARAM || node->kind == NODE_VAR_DEF || node->kind == NODE_FOR)
    {
        if (!nodelist_push(variables, node))
        {
            cg_fail(node, "Could not collect local declaration");
        }
    }

    switch (node->kind)
    {
    case NODE_BLOCK:
        cg_collect_local_list(variables, &node->as.block);
        break;

    case NODE_VAR_DEF:
        cg_collect_local_node(variables, node->as.var_def.init);
        break;

    case NODE_ASSIGN:
        cg_collect_local_node(variables, node->as.assign.value);
        break;

    case NODE_IF:
        cg_collect_local_node(variables, node->as.if_stmt.cond);
        cg_collect_local_node(variables, node->as.if_stmt.then_b);
        cg_collect_local_node(variables, node->as.if_stmt.else_b);
        break;

    case NODE_WHILE:
        cg_collect_local_node(variables, node->as.while_stmt.cond);
        cg_collect_local_node(variables, node->as.while_stmt.body);
        break;

    case NODE_FOR:
        cg_collect_local_node(variables, node->as.for_stmt.iterable);
        cg_collect_local_node(variables, node->as.for_stmt.body);
        break;

    case NODE_RETURN:
        cg_collect_local_node(variables, node->as.ret.value);
        break;

    case NODE_UNOP:
        cg_collect_local_node(variables, node->as.unop.operand);
        break;

    case NODE_BINOP:
        cg_collect_local_node(variables, node->as.binop.left);
        cg_collect_local_node(variables, node->as.binop.right);
        break;

    case NODE_CALL:
        cg_collect_local_node(variables, node->as.call.callee);
        cg_collect_local_list(variables, &node->as.call.args);
        break;

    case NODE_MEMBER:
        cg_collect_local_node(variables, node->as.member.target);
        cg_collect_local_list(variables, &node->as.member.args);
        break;

    default:
        break;
    }
}

NodeList cg_collect_locals(const AstNode *node)
{
    NodeList variables;
    nodelist_init(&variables);
    cg_collect_local_list(&variables, &node->as.func.params);
    cg_collect_local_node(&variables, node->as.func.body);
    return variables;
}

void cg_generate_built_in_functions(GeneratorData *data)
{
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
          "RETURN\n",
          data->out);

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
          "RETURN\n",
          data->out);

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
          "RETURN\n",
          data->out);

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
          "RETURN\n",
          data->out);

    // toInt(value: Double): Int
    fputs("LABEL $toInt\n"
          "PUSHFRAME\n"
          "PUSHS LF@$cg_arg_0\n"
          "FLOAT2INTS\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // strLength(value: String): Int
    fputs("LABEL $strLength\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg_result\n"
          "STRLEN LF@$cg_result LF@$cg_arg_0\n"
          "PUSHS LF@$cg_result\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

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
          "RETURN\n",
          data->out);

    // chr(code: Int): String
    fputs("LABEL $chr\n"
          "PUSHFRAME\n"
          "PUSHS LF@$cg_arg_0\n"
          "INT2CHARS\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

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
          "RETURN\n",
          data->out);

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
          "EXIT int@40\n",
          data->out);

    // Internal VALMEM helper: floor(value: Double): Double
    fputs("LABEL $cg$floor\n"
          "PUSHFRAME\n"

          "DEFVAR LF@$cg_floor_result\n"
          "DEFVAR LF@$cg_floor_cond\n"

          // Preserve NaN if it occurs
          "EQ LF@$cg_floor_cond LF@$cg_arg_0 LF@$cg_arg_0\n"
          "JUMPIFEQ $cg$floor_original LF@$cg_floor_cond bool@false\n"

          // Preserve positive and negative zero
          "EQ LF@$cg_floor_cond LF@$cg_arg_0 float@0x0p+0\n"
          "JUMPIFEQ $cg$floor_original LF@$cg_floor_cond bool@true\n"

          // A Double with magnitude above 2^52 already has
          // no fractional part. Avoid integer conversion.
          "GT LF@$cg_floor_cond LF@$cg_arg_0 float@0x1p+52\n"
          "JUMPIFEQ $cg$floor_original LF@$cg_floor_cond bool@true\n"

          "LT LF@$cg_floor_cond LF@$cg_arg_0 float@-0x1p+52\n"
          "JUMPIFEQ $cg$floor_original LF@$cg_floor_cond bool@true\n"

          // Truncate the fractional part and convert back to Double
          "PUSHS LF@$cg_arg_0\n"
          "FLOAT2INTS\n"
          "INT2FLOATS\n"
          "POPS LF@$cg_floor_result\n"

          // For negative fractional values, truncation is too high
          "LT LF@$cg_floor_cond LF@$cg_arg_0 LF@$cg_floor_result\n"
          "JUMPIFEQ $cg$floor_done LF@$cg_floor_cond bool@false\n"

          // Correct the result by subtracting 1.0
          "SUB LF@$cg_floor_result LF@$cg_floor_result float@0x1p+0\n"

          "LABEL $cg$floor_done\n"
          "PUSHS LF@$cg_floor_result\n"
          "POPFRAME\n"
          "RETURN\n"

          // Return the original value when already integral
          "LABEL $cg$floor_original\n"
          "PUSHS LF@$cg_arg_0\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);
}