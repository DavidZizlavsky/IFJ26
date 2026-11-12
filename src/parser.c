/**
 * Project: IFJ26
 *
 * @file parser.c
 * @author Daniel Forman
 */

#include "parser.h"
#include "scanner.h"
#include "error.h"
#include "expr.h"
#include <stdlib.h>
#include <string.h>

static Token current_token;

static void next_tok(void) {
    current_token = scanner_next();
}

static void skip_eols(void) {
    while (current_token.type == TOKEN_EOL) {
        next_tok();
    }
}

static bool accept(TokenType type) {
    if (current_token.type == type) {
        next_tok();
        return true;
    }
    return false;
}

static void expect(TokenType type, const char *msg) {
    if (current_token.type != type) {
        error_exit(ERR_SYNTAX, current_token.line, "Syntax error - expected: %s", msg);
    }
    next_tok();
}

static void expect_stmt_end(void) {
    if (current_token.type == TOKEN_EOL || current_token.type == TOKEN_SEMICOLON) {
        next_tok();
        skip_eols();
    } else if (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
        error_exit(ERR_SYNTAX, current_token.line, "Missing EOL or semicolon");
    }
}

static AstNode *parse_stmt(void) {
    switch (current_token.type) {
        case TOKEN_KW_VAL:
        case TOKEN_KW_VAR:
            return parse_var_def();

        case TOKEN_KW_IF:
            return parse_if();

        case TOKEN_KW_WHILE:
            return parse_while();

        case TOKEN_KW_RETURN:
            return parse_return();

        default: {
            AstNode *expression = parse_expr();
            expect_stmt_end();
            return expression;
        }
    }
}

static AstNode *parse_block(void);

static Type *parse_type(void) {
    Type *parsed_type = NULL;

    switch (current_token.type) {
        case TOKEN_KW_BOOLEAN:
            parsed_type = type_basic(TYPE_BOOL);
            next_tok();
            break;
        case TOKEN_KW_DOUBLE:
            parsed_type = type_basic(TYPE_DOUBLE);
            next_tok();
            break;
        case TOKEN_KW_INT:
            parsed_type = type_basic(TYPE_INT);
            next_tok();
            break;
        case TOKEN_KW_STRING:
            parsed_type = type_basic(TYPE_STRING);
            next_tok();
            break;
        case TOKEN_KW_UNIT:
            parsed_type = type_basic(TYPE_UNIT);
            next_tok();
            break;
        default:
            error_exit(ERR_SYNTAX, current_token.line, "Invalid type identifier");
    }

    return parsed_type;
}

static AstNode *parse_block_or_stmt(void) {
    if (current_token.type == TOKEN_EOL) {
        skip_eols();
        return parse_block();
    } else {
        return parse_stmt();
    }
}

static AstNode *parse_block(void) {
    int start_line = current_token.line;
    expect(TOKEN_INDENT, "indented block");

    AstNode *block_node = ast_new(NODE_BLOCK, start_line);
    if (!block_node) {
        error_exit(ERR_INTERNAL, start_line, "Malloc failed for block");
    }
    nodelist_init(&block_node->as.block);

    skip_eols();
    while (current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
        AstNode *statement = parse_stmt();
        if (!nodelist_push(&block_node->as.block, statement)) {
            error_exit(ERR_INTERNAL, current_token.line, "List allocation error");
        }
        skip_eols();
    }

    expect(TOKEN_DEDENT, "dedent at block end");
    return block_node;
}

static AstNode *parse_var_def(void) {
    int var_line = current_token.line;
    bool is_mutable = (current_token.type == TOKEN_KW_VAR);
    next_tok();

    if (current_token.type != TOKEN_ID) {
        error_exit(ERR_SYNTAX, current_token.line, "Variable name expected");
    }
    char *v_name = current_token.value.s;
    next_tok();

    Type *decl_type = NULL;
    if (accept(TOKEN_COLON)) {
        decl_type = parse_type();
    }

    expect(TOKEN_ASSIGN, "'=' in variable definition");
    AstNode *init_expr = parse_expr();

    AstNode *var_node = ast_new(NODE_VAR_DEF, var_line);
    if (!var_node) {
        error_exit(ERR_INTERNAL, var_line, "Malloc failed");
    }
    var_node->as.var_def.name = v_name;
    var_node->as.var_def.is_var = is_mutable;
    var_node->as.var_def.declared = decl_type;
    var_node->as.var_def.init = init_expr;

    expect_stmt_end();
    return var_node;
}

static AstNode *parse_if(void) {
    int if_line = current_token.line;
    expect(TOKEN_KW_IF, "'if'");

    AstNode *condition = parse_expr();
    expect(TOKEN_KW_THEN, "'then'");

    AstNode *then_branch = parse_block_or_stmt();
    AstNode *else_branch = NULL;

    skip_eols();
    if (accept(TOKEN_KW_ELSE)) {
        if (current_token.type == TOKEN_KW_IF) {
            else_branch = parse_if();
        } else {
            else_branch = parse_block_or_stmt();
        }
    }

    AstNode *if_node = ast_new(NODE_IF, if_line);
    if (!if_node) {
        error_exit(ERR_INTERNAL, if_line, "Malloc failed");
    }
    if_node->as.if_stmt.cond = condition;
    if_node->as.if_stmt.then_b = then_branch;
    if_node->as.if_stmt.else_b = else_branch;
    if_node->as.if_stmt.is_expr = false;

    return if_node;
}

static AstNode *parse_while(void) {
    int w_line = current_token.line;
    expect(TOKEN_KW_WHILE, "'while'");

    AstNode *w_cond = parse_expr();
    expect(TOKEN_KW_DO, "'do'");

    AstNode *w_body = parse_block_or_stmt();

    AstNode *w_node = ast_new(NODE_WHILE, w_line);
    if (!w_node) {
        error_exit(ERR_INTERNAL, w_line, "Malloc failed");
    }
    w_node->as.while_stmt.cond = w_cond;
    w_node->as.while_stmt.body = w_body;

    return w_node;
}

static AstNode *parse_return(void) {
    int ret_line = current_token.line;
    expect(TOKEN_KW_RETURN, "'return'");

    AstNode *ret_val = NULL;
    if (current_token.type != TOKEN_EOL && current_token.type != TOKEN_SEMICOLON &&
        current_token.type != TOKEN_DEDENT && current_token.type != TOKEN_EOF) {
        ret_val = parse_expr();
    }

    AstNode *r_node = ast_new(NODE_RETURN, ret_line);
    if (!r_node) {
        error_exit(ERR_INTERNAL, ret_line, "Malloc failed");
    }
    r_node->as.ret.value = ret_val;

    expect_stmt_end();
    return r_node;
}

static AstNode *parse_stmt(void) {
    switch (current_token.type) {
        case TOKEN_KW_VAL:
        case TOKEN_KW_VAR:
            return parse_var_def();

        case TOKEN_KW_IF:
            return parse_if();

        case TOKEN_KW_WHILE:
            return parse_while();

        case TOKEN_KW_RETURN:
            return parse_return();

        case TOKEN_ID: {
            Token next_t = scanner_peek();
            if (next_t.type == TOKEN_ASSIGN) {
                int a_line = current_token.line;
                char *a_name = current_token.value.s;
                next_tok();
                next_tok();

                AstNode *a_val = parse_expr();
                AstNode *a_node = ast_new(NODE_ASSIGN, a_line);
                if (!a_node) {
                    error_exit(ERR_INTERNAL, a_line, "Malloc failed");
                }
                a_node->as.assign.name = a_name;
                a_node->as.assign.value = a_val;

                expect_stmt_end();
                return a_node;
            }
            AstNode *expression = parse_expr();
            expect_stmt_end();
            return expression;
        }

        default: {
            AstNode *expression = parse_expr();
            expect_stmt_end();
            return expression;
        }
    }
}

static AstNode *parse_param(void) {
    int param_line = current_token.line;
    if (current_token.type != TOKEN_ID) {
        error_exit(ERR_SYNTAX, param_line, "Parameter name missing");
    }
    
    char *param_name = current_token.value.s;
    next_tok();

    expect(TOKEN_COLON, "':'");
    Type *param_type = parse_type();

    AstNode *p_node = ast_new(NODE_PARAM, param_line);
    if (!p_node) {
        error_exit(ERR_INTERNAL, param_line, "Malloc failed");
    }
    
    p_node->as.param.name = param_name;
    p_node->as.param.type = param_type;

    return p_node;
}

static AstNode *parse_func_def(bool is_main) {
    int def_line = current_token.line;
    expect(TOKEN_KW_DEF, "'def'");

    if (current_token.type != TOKEN_ID) {
        error_exit(ERR_SYNTAX, current_token.line, "Function name missing");
    }
    char *func_name = current_token.value.s;
    next_tok();

    AstNode *func_node = ast_new(NODE_FUNC_DEF, def_line);
    if (!func_node) {
        error_exit(ERR_INTERNAL, def_line, "Malloc failed");
    }
    nodelist_init(&func_node->as.func.params);

    expect(TOKEN_BRACKET_LEFT, "'('");
    if (current_token.type != TOKEN_BRACKET_RIGHT) {
        AstNode *first_param = parse_param();
        if (!nodelist_push(&func_node->as.func.params, first_param)) {
            error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
        }
        
        while (accept(TOKEN_COMMA)) {
            AstNode *next_param = parse_param();
            if (!nodelist_push(&func_node->as.func.params, next_param)) {
                error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
            }
        }
    }
    expect(TOKEN_BRACKET_RIGHT, "')'");

    Type *returned_type = NULL;
    bool has_explicit_ret = false;
    
    if (accept(TOKEN_COLON)) {
        returned_type = parse_type();
        has_explicit_ret = true;
    }

    expect(TOKEN_ASSIGN, "'='");

    AstNode *func_body = parse_block_or_stmt();

    func_node->as.func.name = func_name;
    func_node->as.func.ret_type = returned_type;
    func_node->as.func.ret_explicit = has_explicit_ret;
    func_node->as.func.is_main = is_main;
    func_node->as.func.body = func_body;

    return func_node;
}

AstNode *parse_program(void) {
    next_tok();
    skip_eols();

    AstNode *root_node = ast_new(NODE_PROGRAM, current_token.line);
    if (!root_node) {
        error_exit(ERR_INTERNAL, current_token.line, "Malloc failed");
    }
    nodelist_init(&root_node->as.program);

    while (current_token.type == TOKEN_KW_IMPORT) {
        next_tok();
        while (current_token.type != TOKEN_EOL && current_token.type != TOKEN_EOF) {
            if (current_token.type == TOKEN_ID || current_token.type == TOKEN_STRING_LITERAL) {
                free(current_token.value.s);
            }
            next_tok();
        }
        skip_eols();
    }

    while (current_token.type != TOKEN_EOF) {
        bool main_flag = false;
        if (accept(TOKEN_MAIN)) {
            main_flag = true;
            skip_eols();
        }

        if (current_token.type == TOKEN_KW_DEF) {
            AstNode *new_func = parse_func_def(main_flag);
            if (!nodelist_push(&root_node->as.program, new_func)) {
                error_exit(ERR_INTERNAL, current_token.line, "Alloc error");
            }
        } else {
            error_exit(ERR_SYNTAX, current_token.line, "Expected 'def'");
        }
        skip_eols();
    }

    return root_node;
}