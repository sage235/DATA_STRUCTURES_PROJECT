
#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include <stddef.h>

/* Generate Three-Address Code */
int codegen_tac(
    ASTNode *root,
    char *output,
    size_t capacity
);

/* Generate Virtual Machine instructions */
int codegen_vm(
    ASTNode *root,
    char *output,
    size_t capacity
);

#endif
