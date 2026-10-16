/**
 * Project: IFJ26
 *
 * @file main.c
 * @brief Program's entry point.
 *
 * @author David Žižlavský
 */

#include <stdio.h>
#include "error.h"

int main(void)
{
    error_exit(ERR_OK, 0, "Hello World!");
}