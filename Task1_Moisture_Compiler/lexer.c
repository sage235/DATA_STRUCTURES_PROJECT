#include "lexer.h"

#include <ctype.h>
#include <string.h>

const char *token_type_name(TokenType t)
{
    switch (t) {
    case TOK_NUMBER: return "NUMBER";
    case TOK_IDENT:  return "IDENT";
    case TOK_AND:    return "&&";
    case TOK_OR:     return "||";
    case TOK_NOT:    return "!";
    case TOK_LT:     return "<";
    case TOK_GT:     return ">";
    case TOK_LE:     return "<=";
    case TOK_GE:     return ">=";
    case TOK_EQ:     return "==";
    case TOK_NE:     return "!=";
    case TOK_LPAREN: return "(";
    case TOK_RPAREN: return ")";
    case TOK_END:    return "END";
    }
    return "?";
}

/* Fills an operator token and advances *i by len characters. */
static void set_op(Token *t, TokenType type, const char *src, int *i, int len)
{
    t->type = type;
    memcpy(t->text, src + *i, (size_t)len);
    t->text[len] = '\0';
    *i += len;
}

int lexer_tokenize(const char *src, Token *out, int max_tokens,
                   int *count, Error *err)
{
    int i = 0, n = 0;

    err_clear(err);
    if (count) *count = 0;

    if (!src || !out || max_tokens < 2) {
        err_set(err, ERR_EMPTY_INPUT, -1, "No input");
        return 0;
    }

    while (src[i] != '\0') {
        unsigned char c = (unsigned char)src[i];
        Token *t;

        if (isspace(c)) { i++; continue; }

        if (n >= max_tokens - 1) { /* keep one slot for TOK_END */
            err_set(err, ERR_TOO_MANY_TOKENS, i,
                    "Expression too long (more than %d tokens)", max_tokens - 1);
            return 0;
        }

        t = &out[n];
        memset(t, 0, sizeof *t);
        t->pos = i;

        if (isdigit(c)) {
            int start = i;
            long v = 0;
            while (isdigit((unsigned char)src[i])) {
                if (i - start >= 9) {
                    err_set(err, ERR_NUMBER_TOO_LARGE, start,
                            "Number too large at column %d (max 9 digits)", start + 1);
                    return 0;
                }
                v = v * 10 + (src[i] - '0');
                i++;
            }
            t->type  = TOK_NUMBER;
            t->value = (int)v;
            memcpy(t->text, src + start, (size_t)(i - start));
            t->text[i - start] = '\0';
        }
        else if (isalpha(c) || c == '_') {
            int start = i;
            while (isalnum((unsigned char)src[i]) || src[i] == '_') {
                if (i - start >= MAX_NAME_LEN) {
                    err_set(err, ERR_NAME_TOO_LONG, start,
                            "Name too long at column %d (max %d characters)",
                            start + 1, MAX_NAME_LEN);
                    return 0;
                }
                i++;
            }
            t->type = TOK_IDENT;
            memcpy(t->text, src + start, (size_t)(i - start));
            t->text[i - start] = '\0';
        }
        else {
            switch (c) {
            case '(': set_op(t, TOK_LPAREN, src, &i, 1); break;
            case ')': set_op(t, TOK_RPAREN, src, &i, 1); break;
            case '&':
                if (src[i + 1] != '&') {
                    err_set(err, ERR_UNEXPECTED_CHAR, i,
                            "Unexpected '&' at column %d (did you mean '&&'?)", i + 1);
                    return 0;
                }
                set_op(t, TOK_AND, src, &i, 2);
                break;
            case '|':
                if (src[i + 1] != '|') {
                    err_set(err, ERR_UNEXPECTED_CHAR, i,
                            "Unexpected '|' at column %d (did you mean '||'?)", i + 1);
                    return 0;
                }
                set_op(t, TOK_OR, src, &i, 2);
                break;
            case '=':
                if (src[i + 1] != '=') {
                    err_set(err, ERR_UNEXPECTED_CHAR, i,
                            "Unexpected '=' at column %d (did you mean '=='?)", i + 1);
                    return 0;
                }
                set_op(t, TOK_EQ, src, &i, 2);
                break;
            case '!':
                if (src[i + 1] == '=') set_op(t, TOK_NE, src, &i, 2);
                else                   set_op(t, TOK_NOT, src, &i, 1);
                break;
            case '<':
                if (src[i + 1] == '=') set_op(t, TOK_LE, src, &i, 2);
                else                   set_op(t, TOK_LT, src, &i, 1);
                break;
            case '>':
                if (src[i + 1] == '=') set_op(t, TOK_GE, src, &i, 2);
                else                   set_op(t, TOK_GT, src, &i, 1);
                break;
            default:
                err_set(err, ERR_UNEXPECTED_CHAR, i,
                        "Unexpected character '%c' at column %d", (char)c, i + 1);
                return 0;
            }
        }
        n++;
    }

    if (n == 0) {
        err_set(err, ERR_EMPTY_INPUT, 0, "The rule is empty");
        return 0;
    }

    memset(&out[n], 0, sizeof out[n]);
    out[n].type = TOK_END;
    out[n].pos  = i;
    strcpy(out[n].text, "END");
    if (count) *count = n + 1;
    return 1;
}