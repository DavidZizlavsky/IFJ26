/**
 * Project: IFJ26
 *
 * @file codegen_util.c
 * @brief Helper functions for codegen.c
 *
 * @author Michal Hlúch
 */

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "codegen_util.h"
#include "error.h"
#include "symtable.h"

void cg_fail(const AstNode *node, const char *message)
{
    fprintf(stderr, "Code generator error at line: %d: %s\n", node != NULL ? node->line : 0, message);
    exit(ERR_INTERNAL);
}

bool cg_is_print(const AstNode *node)
{
    return node != NULL && node->kind == NODE_CALL && !cg_is_indirect_call(node) &&
           strcmp(cg_get_call_name(node), "print") == 0;
}

bool cg_is_indirect_call(const AstNode *node)
{
    const AstNode *callee = node->as.call.callee;

    if (callee == NULL)
        return false;
    if (callee->kind != NODE_VAR)
        return true;

    const SymData *sym = callee->as.var.sym;
    return sym != NULL && !sym->is_function;
}

bool cg_is_number(TypeKind kind)
{
    return kind == TYPE_INT || kind == TYPE_DOUBLE;
}

bool cg_is_valid_binop(TokenType op, bool strings)
{
    bool allowed = op == TOKEN_EQUAL || op == TOKEN_NOT_EQUAL;
    bool string_allowed =
        op == TOKEN_LESS_THAN || op == TOKEN_GREATER_THAN || op == TOKEN_LESS_OR_EQUAL || op == TOKEN_GREATER_OR_EQUAL;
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
        label = "$floor";
    else if (strcmp(name, "length") == 0 && type == TYPE_STRING)
        label = "$strLength";
    else
        cg_fail(node, "Unsupported member or member type");

    cg_generate_instructions(data, target);
    cg_call_function(data, label);
}

/**
 * AI: Claude, prompt "Vytvoř mi funkce, které projdou AST nody a vyčtou deklarace proměnných dané funkce, abych mohl
 * vygenerovat všechny DEFVAR na začátku funkce."
 */
static void cg_collect_local_node(NodeList *locals, AstNode *node);

/**
 * AI: Claude, prompt "Vytvoř mi funkce, které projdou AST nody a vyčtou deklarace proměnných dané funkce, abych mohl
 * vygenerovat všechny DEFVAR na začátku funkce."
 */
static void cg_collect_local_list(NodeList *locals, const NodeList *nodes)
{
    for (size_t i = 0; i < nodes->count; i++)
    {
        cg_collect_local_node(locals, nodes->items[i]);
    }
}

/**
 * AI: Claude, prompt "Vytvoř mi funkce, které projdou AST nody a vyčtou deklarace proměnných dané funkce, abych mohl
 * vygenerovat všechny DEFVAR na začátku funkce."
 */
static void cg_collect_local_node(NodeList *locals, AstNode *node)
{
    if (node == NULL)
        return;

    if (node->kind == NODE_PARAM || node->kind == NODE_VAR_DEF || node->kind == NODE_FOR)
    {
        if (!nodelist_push(locals, node))
        {
            cg_fail(node, "Could not collect local declaration");
        }
    }

    switch (node->kind)
    {
    case NODE_BLOCK:
        cg_collect_local_list(locals, &node->as.block);
        break;

    case NODE_VAR_DEF:
        cg_collect_local_node(locals, node->as.var_def.init);
        break;

    case NODE_ASSIGN:
        cg_collect_local_node(locals, node->as.assign.value);
        break;

    case NODE_IF:
        cg_collect_local_node(locals, node->as.if_stmt.cond);
        cg_collect_local_node(locals, node->as.if_stmt.then_b);
        cg_collect_local_node(locals, node->as.if_stmt.else_b);
        break;

    case NODE_WHILE:
        cg_collect_local_node(locals, node->as.while_stmt.cond);
        cg_collect_local_node(locals, node->as.while_stmt.body);
        break;

    case NODE_FOR:
        cg_collect_local_node(locals, node->as.for_stmt.iterable);
        cg_collect_local_node(locals, node->as.for_stmt.from);
        cg_collect_local_node(locals, node->as.for_stmt.to);
        cg_collect_local_node(locals, node->as.for_stmt.step);
        cg_collect_local_list(locals, &node->as.for_stmt.guards);
        cg_collect_local_node(locals, node->as.for_stmt.body);
        break;

    case NODE_RETURN:
        cg_collect_local_node(locals, node->as.ret.value);
        break;

    case NODE_UNOP:
        cg_collect_local_node(locals, node->as.unop.operand);
        break;

    case NODE_BINOP:
        cg_collect_local_node(locals, node->as.binop.left);
        cg_collect_local_node(locals, node->as.binop.right);
        break;

    case NODE_CALL:
        if (cg_is_indirect_call(node) && !nodelist_push(locals, node))
            cg_fail(node, "Could not collect indirect call");
        cg_collect_local_node(locals, node->as.call.callee);
        cg_collect_local_list(locals, &node->as.call.args);
        break;

    case NODE_MEMBER:
        cg_collect_local_node(locals, node->as.member.target);
        cg_collect_local_list(locals, &node->as.member.args);
        break;

    default:
        break;
    }
}

NodeList cg_collect_locals(const AstNode *node)
{
    NodeList variables;
    nodelist_init(&variables);
    if (node->kind == NODE_LAMBDA)
    {
        cg_collect_local_list(&variables, &node->as.lambda.params);
        cg_collect_local_node(&variables, node->as.lambda.body);
    }
    else
    {
        cg_collect_local_list(&variables, &node->as.func.params);
        cg_collect_local_node(&variables, node->as.func.body);
    }
    return variables;
}

SymData *cg_get_local_symbol(const AstNode *node)
{
    SymData *sym = NULL;

    switch (node->kind)
    {
    case NODE_VAR:
        sym = node->as.var.sym;
        break;
    case NODE_VAR_DEF:
        sym = node->as.var_def.sym;
        break;
    case NODE_ASSIGN:
        sym = node->as.assign.sym;
        break;
    case NODE_PARAM:
        sym = node->as.param.sym;
        break;
    case NODE_FOR:
        sym = node->as.for_stmt.sym;
        break;
    default:
        cg_fail(node, "Expected local variable node");
        break;
    }

    if (sym == NULL || sym->name == NULL)
        cg_fail(node, "Missing variable symbol");

    return sym;
}

void cg_format_lf(FILE *out, const char *instr, SymData *sym)
{
    fprintf(out, "%s LF@$cg$%s_%d\n", instr, sym->name, sym->id);
}

void cg_generate_built_in_functions(GeneratorData *data)
{
    // readLine(): String
    fputs("LABEL $readLine\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$input\n"
          "READ LF@$cg$input string\n"
          "JUMPIFNEQ $cg$readLine_ok LF@$cg$input nil@nil\n"
          "MOVE LF@$cg$input string@\n"
          "LABEL $cg$readLine_ok\n"
          "PUSHS LF@$cg$input\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // readInt(): Int
    fputs("LABEL $readInt\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$input\n"
          "DEFVAR LF@$cg$cond\n"
          "READ LF@$cg$input int\n"

          // Invalid input or EOF.
          "JUMPIFEQ $cg$readInt_invalid LF@$cg$input nil@nil\n"

          // Check Int32 minimum.
          "LT LF@$cg$cond LF@$cg$input int@-2147483648\n"
          "JUMPIFEQ $cg$readInt_invalid LF@$cg$cond bool@true\n"

          // Check Int32 maximum.
          "GT LF@$cg$cond LF@$cg$input int@2147483647\n"
          "JUMPIFEQ $cg$readInt_invalid LF@$cg$cond bool@true\n"

          "JUMP $cg$readInt_end\n"

          // Return 0 for invalid input.
          "LABEL $cg$readInt_invalid\n"
          "MOVE LF@$cg$input int@0\n"

          "LABEL $cg$readInt_end\n"
          "PUSHS LF@$cg$input\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // readDouble(): Double
    fputs("LABEL $readDouble\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$input\n"
          "READ LF@$cg$input float\n"
          "JUMPIFNEQ $cg$readDouble_ok LF@$cg$input nil@nil\n"
          "MOVE LF@$cg$input float@0x0p+0\n"
          "LABEL $cg$readDouble_ok\n"
          "PUSHS LF@$cg$input\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // readBoolean(): Boolean
    fputs("LABEL $readBoolean\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$input\n"
          "READ LF@$cg$input bool\n"
          "JUMPIFNEQ $cg$readBoolean_ok LF@$cg$input nil@nil\n"
          "MOVE LF@$cg$input bool@false\n"
          "LABEL $cg$readBoolean_ok\n"
          "PUSHS LF@$cg$input\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // toInt(value: Double): Int
    fputs("LABEL $toInt\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$value\n"
          "DEFVAR LF@$cg$result\n"
          "DEFVAR LF@$cg$cond\n"
          "POPS LF@$cg$value\n"

          // NaN converts to 0.
          "EQ LF@$cg$cond LF@$cg$value LF@$cg$value\n"
          "JUMPIFEQ $cg$toInt_nan LF@$cg$cond bool@false\n"

          // Values above Int.MAX_VALUE.
          "GT LF@$cg$cond LF@$cg$value float@0x1.fffffffc00000p+30\n"
          "JUMPIFEQ $cg$toInt_max LF@$cg$cond bool@true\n"

          // Values below Int.MIN_VALUE.
          "LT LF@$cg$cond LF@$cg$value float@-0x1p+31\n"
          "JUMPIFEQ $cg$toInt_min LF@$cg$cond bool@true\n"

          // Normal conversion (truncate towards zero).
          "PUSHS LF@$cg$value\n"
          "FLOAT2INTS\n"
          "POPS LF@$cg$result\n"
          "JUMP $cg$toInt_end\n"

          "LABEL $cg$toInt_max\n"
          "MOVE LF@$cg$result int@2147483647\n"
          "JUMP $cg$toInt_end\n"

          "LABEL $cg$toInt_min\n"
          "MOVE LF@$cg$result int@-2147483648\n"
          "JUMP $cg$toInt_end\n"

          "LABEL $cg$toInt_nan\n"
          "MOVE LF@$cg$result int@0\n"

          "LABEL $cg$toInt_end\n"
          "PUSHS LF@$cg$result\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // strLength(value: String): Int
    fputs("LABEL $strLength\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$value\n"
          "DEFVAR LF@$cg$result\n"
          "POPS LF@$cg$value\n"
          "STRLEN LF@$cg$result LF@$cg$value\n"
          "PUSHS LF@$cg$result\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // toStr(value: Any): String
    fputs("LABEL $toStr\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$value\n"
          "DEFVAR LF@$cg$result\n"
          "DEFVAR LF@$cg$type\n"
          "POPS LF@$cg$value\n"

          // Determine the argument type.
          "TYPE LF@$cg$type LF@$cg$value\n"
          "JUMPIFEQ $cg$toStr_int LF@$cg$type string@int\n"
          "JUMPIFEQ $cg$toStr_float LF@$cg$type string@float\n"
          "JUMPIFEQ $cg$toStr_string LF@$cg$type string@string\n"
          "JUMPIFEQ $cg$toStr_bool LF@$cg$type string@bool\n"
          "JUMPIFEQ $cg$toStr_unit LF@$cg$type string@nil\n"
          "EXIT int@40\n"

          "LABEL $cg$toStr_int\n"
          "INT2STR LF@$cg$result LF@$cg$value\n"
          "JUMP $cg$toStr_end\n"

          "LABEL $cg$toStr_float\n"
          "FLOAT2STR LF@$cg$result LF@$cg$value\n"
          "JUMP $cg$toStr_end\n"

          "LABEL $cg$toStr_string\n"
          "MOVE LF@$cg$result LF@$cg$value\n"
          "JUMP $cg$toStr_end\n"

          "LABEL $cg$toStr_bool\n"
          "MOVE LF@$cg$result string@false\n"
          "JUMPIFNEQ $cg$toStr_end LF@$cg$value bool@true\n"
          "MOVE LF@$cg$result string@true\n"
          "JUMP $cg$toStr_end\n"

          "LABEL $cg$toStr_unit\n"
          "MOVE LF@$cg$result string@()\n"

          "LABEL $cg$toStr_end\n"
          "PUSHS LF@$cg$result\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // chr(code: Int): String
    fputs("LABEL $chr\n"
          "PUSHFRAME\n"
          "INT2CHARS\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // ord(value: String, index: Int): Int
    fputs("LABEL $ord\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$value\n"
          "DEFVAR LF@$cg$index\n"
          "DEFVAR LF@$cg$len\n"
          "DEFVAR LF@$cg$cond\n"
          "DEFVAR LF@$cg$result\n"
          "POPS LF@$cg$index\n"
          "POPS LF@$cg$value\n"

          "STRLEN LF@$cg$len LF@$cg$value\n"

          // Check 0 <= index < length.
          "LT LF@$cg$cond LF@$cg$index int@0\n"
          "JUMPIFEQ $cg$ord_invalid LF@$cg$cond bool@true\n"
          "LT LF@$cg$cond LF@$cg$index LF@$cg$len\n"
          "JUMPIFEQ $cg$ord_invalid LF@$cg$cond bool@false\n"

          "STRI2INT LF@$cg$result LF@$cg$value LF@$cg$index\n"
          "JUMP $cg$ord_end\n"

          "LABEL $cg$ord_invalid\n"
          "MOVE LF@$cg$result int@-1\n"

          "LABEL $cg$ord_end\n"
          "PUSHS LF@$cg$result\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);

    // subStr(value: String, start: Int, end: Int): String
    fputs("LABEL $subStr\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$value\n"
          "DEFVAR LF@$cg$start\n"
          "DEFVAR LF@$cg$end\n"
          "DEFVAR LF@$cg$len\n"
          "DEFVAR LF@$cg$cond\n"
          "DEFVAR LF@$cg$index\n"
          "DEFVAR LF@$cg$char\n"
          "DEFVAR LF@$cg$result\n"
          "POPS LF@$cg$end\n"
          "POPS LF@$cg$start\n"
          "POPS LF@$cg$value\n"

          "STRLEN LF@$cg$len LF@$cg$value\n"

          // start < 0
          "LT LF@$cg$cond LF@$cg$start int@0\n"
          "JUMPIFEQ $cg$subStr_error LF@$cg$cond bool@true\n"

          // end < 0
          "LT LF@$cg$cond LF@$cg$end int@0\n"
          "JUMPIFEQ $cg$subStr_error LF@$cg$cond bool@true\n"

          // start > end
          "GT LF@$cg$cond LF@$cg$start LF@$cg$end\n"
          "JUMPIFEQ $cg$subStr_error LF@$cg$cond bool@true\n"

          // start >= length
          "LT LF@$cg$cond LF@$cg$start LF@$cg$len\n"
          "JUMPIFEQ $cg$subStr_error LF@$cg$cond bool@false\n"

          // end > length
          "GT LF@$cg$cond LF@$cg$end LF@$cg$len\n"
          "JUMPIFEQ $cg$subStr_error LF@$cg$cond bool@true\n"

          "MOVE LF@$cg$result string@\n"
          "MOVE LF@$cg$index LF@$cg$start\n"

          "LABEL $cg$subStr_loop\n"
          "LT LF@$cg$cond LF@$cg$index LF@$cg$end\n"
          "JUMPIFEQ $cg$subStr_done LF@$cg$cond bool@false\n"

          "GETCHAR LF@$cg$char LF@$cg$value LF@$cg$index\n"
          "CONCAT LF@$cg$result LF@$cg$result LF@$cg$char\n"
          "ADD LF@$cg$index LF@$cg$index int@1\n"
          "JUMP $cg$subStr_loop\n"

          "LABEL $cg$subStr_done\n"
          "PUSHS LF@$cg$result\n"
          "POPFRAME\n"
          "RETURN\n"

          "LABEL $cg$subStr_error\n"
          "EXIT int@40\n",
          data->out);

    // Internal VALMEM helper: floor(value: Double): Double
    fputs("LABEL $floor\n"
          "PUSHFRAME\n"
          "DEFVAR LF@$cg$value\n"
          "DEFVAR LF@$cg$result\n"
          "DEFVAR LF@$cg$cond\n"
          "POPS LF@$cg$value\n"

          // Preserve NaN and signed zero.
          "EQ LF@$cg$cond LF@$cg$value LF@$cg$value\n"
          "JUMPIFEQ $cg$floor_original LF@$cg$cond bool@false\n"
          "EQ LF@$cg$cond LF@$cg$value float@0x0p+0\n"
          "JUMPIFEQ $cg$floor_original LF@$cg$cond bool@true\n"

          // Values with magnitude above 2^52 have no fractional part.
          "GT LF@$cg$cond LF@$cg$value float@0x1p+52\n"
          "JUMPIFEQ $cg$floor_original LF@$cg$cond bool@true\n"
          "LT LF@$cg$cond LF@$cg$value float@-0x1p+52\n"
          "JUMPIFEQ $cg$floor_original LF@$cg$cond bool@true\n"

          // Truncate and convert back to Double.
          "PUSHS LF@$cg$value\n"
          "FLOAT2INTS\n"
          "INT2FLOATS\n"
          "POPS LF@$cg$result\n"

          // Subtract one when truncation rounded a negative value up.
          "LT LF@$cg$cond LF@$cg$value LF@$cg$result\n"
          "JUMPIFEQ $cg$floor_done LF@$cg$cond bool@false\n"
          "SUB LF@$cg$result LF@$cg$result float@0x1p+0\n"

          "LABEL $cg$floor_done\n"
          "PUSHS LF@$cg$result\n"
          "POPFRAME\n"
          "RETURN\n"

          "LABEL $cg$floor_original\n"
          "PUSHS LF@$cg$value\n"
          "POPFRAME\n"
          "RETURN\n",
          data->out);
}