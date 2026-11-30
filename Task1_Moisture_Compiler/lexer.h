#ifndef LEXER_H
#define LEXER_H

#include "errors.h"

#define MAX_NAME_LEN 31
#define MAX_TOKENS   256

typedef enum {
    TOK_NUMBER,
    TOK_IDENT,
    TOK_AND,     /* &&  */
    TOK_OR,      /* ||  */
    TOK_NOT,     /* !   */
    TOK_LT,      /* <   */
    TOK_GT,      /* >   */
    TOK_LE,      /* <=  */
    TOK_GE,      /* >=  */
    TOK_EQ,      /* ==  */
    TOK_NE,      /* !=  */
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_END
} TokenType;

typedef struct {
    TokenType type;
    char      text[MAX_NAME_LEN + 1]; /* identifier name or operator text */
    int       value;                  /* numeric value (TOK_NUMBER only)  */
    int       pos;                    /* 0-based offset in the source     */
} Token;

/* Printable name of a token type, used in error messages and tests. */
const char *token_type_name(TokenType t);

/* Splits src into tokens. The array always ends with TOK_END on success.
 * Returns 1 on success, 0 on failure (details in *err). */
int lexer_tokenize(const char *src, Token *out, int max_tokens,
                   int *count, Error *err);

#endif /* LEXER_H */