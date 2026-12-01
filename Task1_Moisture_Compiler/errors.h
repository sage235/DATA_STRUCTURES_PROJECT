#ifndef ERRORS_H
#define ERRORS_H

#include <stdarg.h>
#include <stdio.h>
#include <stddef.h>

/* Every failure in the compiler is reported through an Error struct.
 * Nothing in the logic modules calls exit() or prints: the caller
 * (CLI or GUI) decides how to show the message. */

typedef enum {
    ERR_NONE = 0,
    ERR_EMPTY_INPUT,
    ERR_UNEXPECTED_CHAR,
    ERR_NAME_TOO_LONG,
    ERR_NUMBER_TOO_LARGE,
    ERR_TOO_MANY_TOKENS,
    ERR_UNEXPECTED_TOKEN,
    ERR_MISSING_RPAREN,
    ERR_UNEXPECTED_END,
    ERR_TRAILING_INPUT,
    ERR_UNBOUND_NAME,
    ERR_MISSING_VALUE,
    ERR_OUT_OF_MEMORY,
    ERR_BAD_VALUES,
    ERR_VM_FAULT
} ErrCode;

#define ERR_MSG_LEN 160

typedef struct {
    ErrCode code;
    int     pos;              /* 0-based character offset, -1 if unknown */
    char    msg[ERR_MSG_LEN]; /* human-readable message */
} Error;

static inline void err_clear(Error *e)
{
    if (e) {
        e->code = ERR_NONE;
        e->pos  = -1;
        e->msg[0] = '\0';
    }
}

static inline void err_set(Error *e, ErrCode code, int pos, const char *fmt, ...)
{
    va_list ap;
    if (!e) return;
    e->code = code;
    e->pos  = pos;
    va_start(ap, fmt);
    vsnprintf(e->msg, ERR_MSG_LEN, fmt, ap);
    va_end(ap);
}

static inline int err_ok(const Error *e)
{
    return e == NULL || e->code == ERR_NONE;
}

/* Name of an error code ("ERR_UNBOUND_NAME"), for logs and the batch tester. */
static inline const char *err_code_name(ErrCode c)
{
    switch (c) {
    case ERR_NONE:             return "ERR_NONE";
    case ERR_EMPTY_INPUT:      return "ERR_EMPTY_INPUT";
    case ERR_UNEXPECTED_CHAR:  return "ERR_UNEXPECTED_CHAR";
    case ERR_NAME_TOO_LONG:    return "ERR_NAME_TOO_LONG";
    case ERR_NUMBER_TOO_LARGE: return "ERR_NUMBER_TOO_LARGE";
    case ERR_TOO_MANY_TOKENS:  return "ERR_TOO_MANY_TOKENS";
    case ERR_UNEXPECTED_TOKEN: return "ERR_UNEXPECTED_TOKEN";
    case ERR_MISSING_RPAREN:   return "ERR_MISSING_RPAREN";
    case ERR_UNEXPECTED_END:   return "ERR_UNEXPECTED_END";
    case ERR_TRAILING_INPUT:   return "ERR_TRAILING_INPUT";
    case ERR_UNBOUND_NAME:     return "ERR_UNBOUND_NAME";
    case ERR_MISSING_VALUE:    return "ERR_MISSING_VALUE";
    case ERR_OUT_OF_MEMORY:    return "ERR_OUT_OF_MEMORY";
    case ERR_BAD_VALUES:       return "ERR_BAD_VALUES";
    case ERR_VM_FAULT:         return "ERR_VM_FAULT";
    }
    return "ERR_UNKNOWN";
}

#endif /* ERRORS_H */