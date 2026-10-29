/**
 * Project: IFJ26
 *
 * @file ast.c
 * @brief Implementation of Abstract Syntax Tree 
 *
 * @author Daniel Forman
 */

#include "ast.h"
#include <stdlib.h>
#include <string.h>

#define INITIAL_CAP 4

AstNode *ast_new(NodeKind kind, int line) {
    AstNode *node = (AstNode *)calloc(1, sizeof(AstNode));
    if (node == NULL) {
        return NULL;
    }

    node->kind = kind;
    node->line = line;
    node->type = NULL;

    return node;
}

void nodelist_init(NodeList *l) {
    if (l == NULL) return;

    l->items = NULL;
    l->count = 0;
    l->cap = 0;
}

bool nodelist_push(NodeList *l, AstNode *n) {
    if (l == NULL || n == NULL) {
        return false;
    }

    if (l->count >= l->cap) {
        size_t new_cap = (l->cap == 0) ? INITIAL_CAP : l->cap * 2;
        AstNode **tmp = (AstNode **)realloc(l->items, new_cap * sizeof(AstNode *));
        if (tmp == NULL) {
            return false;
        }
        l->items = tmp;
        l->cap = new_cap;
    }

    l->items[l->count] = n;
    l->count++;
    return true;
}

void nodelist_free(NodeList *l) {
    if (l == NULL) return;

    for (size_t i = 0; i < l->count; i++) {
        ast_free(l->items[i]);
    }

    free(l->items);
    l->items = NULL;
    l->count = 0;
    l->cap = 0;
}

void ast_free(AstNode *n) {
    if (n == NULL) {
        return;
    }

    switch (n->kind) {
        case NODE_STRING_LIT:
            free(n->as.s);
            break;

        case NODE_VAR:
            free(n->as.var.name);
            break;

        case NODE_BINOP:
            ast_free(n->as.binop.left);
            ast_free(n->as.binop.right);
            break;

        case NODE_UNOP:
            ast_free(n->as.unop.operand);
            break;

        case NODE_CALL:
            free(n->as.call.name);
            ast_free(n->as.call.callee);
            nodelist_free(&n->as.call.args);
            break;

        case NODE_MEMBER:
            ast_free(n->as.member.target);
            free(n->as.member.member_name);
            nodelist_free(&n->as.member.args);
            break;

        case NODE_LAMBDA:
            nodelist_free(&n->as.lambda.params);
            ast_free(n->as.lambda.body);
            free(n->as.lambda.cg_label);
            break;

        case NODE_VAR_DEF:
            free(n->as.var_def.name);
            ast_free(n->as.var_def.init);
            break;

        case NODE_ASSIGN:
            free(n->as.assign.name);
            ast_free(n->as.assign.value);
            break;

        case NODE_IF:
            ast_free(n->as.if_stmt.cond);
            ast_free(n->as.if_stmt.then_b);
            ast_free(n->as.if_stmt.else_b);
            break;

        case NODE_WHILE:
            ast_free(n->as.while_stmt.cond);
            ast_free(n->as.while_stmt.body);
            break;

        case NODE_FOR:
            free(n->as.for_stmt.iter_name);
            ast_free(n->as.for_stmt.iterable);
            ast_free(n->as.for_stmt.from);
            ast_free(n->as.for_stmt.to);
            ast_free(n->as.for_stmt.step);
            nodelist_free(&n->as.for_stmt.guards);
            ast_free(n->as.for_stmt.body);
            break;

        case NODE_RETURN:
            ast_free(n->as.ret.value);
            break;

        case NODE_BLOCK:
            nodelist_free(&n->as.block);
            break;

        case NODE_PARAM:
            free(n->as.param.name);
            break;

        case NODE_FUNC_DEF:
            free(n->as.func.name);
            nodelist_free(&n->as.func.params);
            ast_free(n->as.func.body);
            break;

        case NODE_PROGRAM:
            nodelist_free(&n->as.program);
            break;

        default:
            break;
    }

    free(n);
}

static void print_indent(FILE *out, int depth) {
    for (int i = 0; i < depth; i++) {
        fprintf(out, "  ");
    }
}

static void print_node(const AstNode *n, FILE *out, int depth) {
    if (n == NULL) {
        return;
    }

    print_indent(out, depth);

    switch (n->kind) {
        case NODE_INT_LIT:
            fprintf(out, "int: %lld\n", n->as.i);
            break;

        case NODE_DOUBLE_LIT:
            fprintf(out, "double: %f\n", n->as.d);
            break;

        case NODE_STRING_LIT:
            fprintf(out, "string: \"%s\"\n", n->as.s);
            break;

        case NODE_BOOL_LIT:
            if (n->as.b) {
                fprintf(out, "bool: true\n");
            } else {
                fprintf(out, "bool: false\n");
            }
            break;

        case NODE_UNIT_LIT:
            fprintf(out, "unit ()\n");
            break;

        case NODE_VAR:
            fprintf(out, "var: %s\n", n->as.var.name);
            break;

        case NODE_BINOP:
            fprintf(out, "binop (%d)\n", n->as.binop.op);
            print_node(n->as.binop.left, out, depth + 1);
            print_node(n->as.binop.right, out, depth + 1);
            break;

        case NODE_UNOP:
            fprintf(out, "unop (%d)\n", n->as.unop.op);
            print_node(n->as.unop.operand, out, depth + 1);
            break;

        case NODE_CALL:
            fprintf(out, "call %s\n", n->as.call.name);
            if (n->as.call.callee != NULL) {
                print_node(n->as.call.callee, out, depth + 1);
            }
            for (size_t i = 0; i < n->as.call.args.count; i++) {
                print_node(n->as.call.args.items[i], out, depth + 1);
            }
            break;

        case NODE_MEMBER:
            fprintf(out, "member .%s\n", n->as.member.member_name);
            print_node(n->as.member.target, out, depth + 1);
            for (size_t i = 0; i < n->as.member.args.count; i++) {
                print_node(n->as.member.args.items[i], out, depth + 1);
            }
            break;

        case NODE_LAMBDA:
            fprintf(out, "lambda\n");
            for (size_t i = 0; i < n->as.lambda.params.count; i++) {
                print_node(n->as.lambda.params.items[i], out, depth + 1);
            }
            print_node(n->as.lambda.body, out, depth + 1);
            break;

        case NODE_VAR_DEF:
            if (n->as.var_def.is_var) {
                fprintf(out, "var def: %s\n", n->as.var_def.name);
            } else {
                fprintf(out, "val def: %s\n", n->as.var_def.name);
            }
            print_node(n->as.var_def.init, out, depth + 1);
            break;

        case NODE_ASSIGN:
            fprintf(out, "assign: %s =\n", n->as.assign.name);
            print_node(n->as.assign.value, out, depth + 1);
            break;

        case NODE_IF:
            fprintf(out, "if\n");
            print_node(n->as.if_stmt.cond, out, depth + 1);
            print_indent(out, depth);
            fprintf(out, "then\n");
            print_node(n->as.if_stmt.then_b, out, depth + 1);
            if (n->as.if_stmt.else_b != NULL) {
                print_indent(out, depth);
                fprintf(out, "else\n");
                print_node(n->as.if_stmt.else_b, out, depth + 1);
            }
            break;

        case NODE_WHILE:
            fprintf(out, "while\n");
            print_node(n->as.while_stmt.cond, out, depth + 1);
            print_node(n->as.while_stmt.body, out, depth + 1);
            break;

        case NODE_FOR:
            fprintf(out, "for %s\n", n->as.for_stmt.iter_name);
            if (n->as.for_stmt.iterable != NULL) {
                print_node(n->as.for_stmt.iterable, out, depth + 1);
            }
            if (n->as.for_stmt.from != NULL) {
                print_node(n->as.for_stmt.from, out, depth + 1);
            }
            if (n->as.for_stmt.to != NULL) {
                print_node(n->as.for_stmt.to, out, depth + 1);
            }
            if (n->as.for_stmt.step != NULL) {
                print_node(n->as.for_stmt.step, out, depth + 1);
            }
            for (size_t i = 0; i < n->as.for_stmt.guards.count; i++) {
                print_node(n->as.for_stmt.guards.items[i], out, depth + 1);
            }
            print_node(n->as.for_stmt.body, out, depth + 1);
            break;

        case NODE_RETURN:
            fprintf(out, "return\n");
            print_node(n->as.ret.value, out, depth + 1);
            break;

        case NODE_BLOCK:
            fprintf(out, "block {\n");
            for (size_t i = 0; i < n->as.block.count; i++) {
                print_node(n->as.block.items[i], out, depth + 1);
            }
            print_indent(out, depth);
            fprintf(out, "}\n");
            break;

        case NODE_PARAM:
            fprintf(out, "param: %s\n", n->as.param.name);
            break;

        case NODE_FUNC_DEF:
            fprintf(out, "func %s\n", n->as.func.name);
            for (size_t i = 0; i < n->as.func.params.count; i++) {
                print_node(n->as.func.params.items[i], out, depth + 1);
            }
            print_node(n->as.func.body, out, depth + 1);
            break;

        case NODE_PROGRAM:
            fprintf(out, "program\n");
            for (size_t i = 0; i < n->as.program.count; i++) {
                print_node(n->as.program.items[i], out, depth + 1);
            }
            break;

        default:
            fprintf(out, "unknown node\n");
            break;
    }
}

void ast_print(const AstNode *n, FILE *out) {
    if (out == NULL) {
        out = stdout;
    }
    print_node(n, out, 0);
}
