
#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include <stddef.h>

/*
 * Parse an expression and return its AST.
 *
 * Returns NULL if the expression is invalid.
 * error_message receives the error description.
 */
ASTNode *parse_expression(
    const char *expression,
    char *error_message,
    size_t error_size
);

#endif
