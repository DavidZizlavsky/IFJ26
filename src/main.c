/**
 * Project: IFJ26
 *
 * @file main.c
 * @brief Program's entry point.
 *
 * @author David Žižlavský
 */

#include "scanner.h"
#include <stdio.h>

int main(void)
{
    scanner_init(stdin);
    // TODO: add parser, analysis, codegen here
    scanner_free();
    return 0;
}