/**
 * Project: IFJ26
 *
 * @file main.c
 * @brief Program's entry point.
 *
 * @author David Žižlavský
 */

#include "codegen.h"
#include "parser.h"
#include "scanner.h"
#include "semantic.h"
#include <stdio.h>

int main(void)
{
    scanner_init(stdin);
    AstNode *tree = parse_program();
    semantic_analyze(tree);
    cg_generate(tree, stdout);
    scanner_free();
    return 0;
}