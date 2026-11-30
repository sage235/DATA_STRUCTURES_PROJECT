#ifndef PARSER_H
#define PARSER_H

#include "ast.h"
#include "errors.h"
#include "lexer.h"

/* Recursive-descent parser for moisture rules.
 *
 * Grammar (lowest precedence first; every binary level is left-associative):
 *
 *   or_expr    : and_expr  ( "||" and_expr )*
 *   and_expr   : eq_expr   ( "&&" eq_expr )*
 *   eq_expr    : rel_expr  ( ("==" | "!=") rel_expr )*
 *   rel_expr   : unary     ( ("<" | ">" | "<=" | ">=") unary )*
 *   unary      : "!" unary | primary
 *   primary    : NUMBER | IDENT | "(" or_expr ")"
 *
 * Each rule is one C function (parse_or, parse_and, ...); the deeper a rule
 * is, the tighter its operators bind.
 *
 * The parser checks SYNTAX only. Whether a name such as "rain_level" is a
 * known condition is checked afterwards by the environment (env.c).
 */

/* Parses an already tokenized rule (array must end with TOK_END).
 * Returns the root of a new tree (free it with ast_destroy), or NULL on
 * error with the details in *err. On error nothing is leaked. */
AstNode *parse_tokens(const Token *toks, int count, Error *err);

/* Convenience: tokenizes src, then parses it. */
AstNode *parse_rule(const char *src, Error *err);

#endif /* PARSER_H */