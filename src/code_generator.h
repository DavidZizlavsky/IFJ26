/**
 * Project: IFJ26
 *
 * @file code_generator.h
 * @brief Code generation functions
 *
 * @author Michal Hlúch
 */


#include <stddef.h>
#include <stdio.h>
#include "error.h"

struct AstNode;


void generate_code(struct AstNode *root, FILE *out);
