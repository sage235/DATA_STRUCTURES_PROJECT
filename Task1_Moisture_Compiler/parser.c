#include "parser.h"

#include <stdio.h>

_Static_assert(AST_NAME_LEN == MAX_NAME_LEN,
               "ast.h and lexer.h must agree on the maximum name length");

typedef struct {
    const Token *toks;  /* token array, always ends with TOK_END */
    int          idx;   /* index of the current (not yet consumed) token */
    Error       *err;
} Parser;

/* ------------------------------ token cursor ----------------------------- */

static const Token *peek(const Parser *p)
{
    return &p->toks[p->idx];
}

/* Consumes the current token. TOK_END is never consumed, so idx stays valid. */
static void advance(Parser *p)
{
    if (p->toks[p->idx].type != TOK_END) p->idx++;
}

/* "'&&'" for ordinary tokens, "end of rule" for TOK_END. */
static void describe(const Token *t, char *out, size_t size)
{
    if (t->type == TOK_END) snprintf(out, size, "end of rule");
    else                    snprintf(out, size, "'%s'", t->text);
}

static AstNode *oom(Parser *p)
{
    if (err_ok(p->err))
        err_set(p->err, ERR_OUT_OF_MEMORY, -1, "Out of memory while building the tree");
    return NULL;
}

/* ----------------------------- grammar rules ----------------------------- */

static AstNode *parse_or(Parser *p);

/* primary : NUMBER | IDENT | "(" or_expr ")" */
static AstNode *parse_primary(Parser *p)
{
    const Token *t = peek(p);
    char d[64];
    AstNode *n;

    switch (t->type) {
    case TOK_NUMBER:
        advance(p);
        n = ast_number(t->value);
        return n ? n : oom(p);

    case TOK_IDENT:
        advance(p);
        n = ast_cond(t->text);
        return n ? n : oom(p);

    case TOK_LPAREN: {
        const Token *open = t;
        AstNode *inner;
        advance(p);
        inner = parse_or(p);
        if (!inner) return NULL;
        if (peek(p)->type != TOK_RPAREN) {
            const Token *bad = peek(p);
            ast_destroy(inner);
            if (bad->type == TOK_END) {
                err_set(p->err, ERR_MISSING_RPAREN, open->pos,
                        "Missing ')' to match the '(' at column %d", open->pos + 1);
            } else {
                describe(bad, d, sizeof d);
                err_set(p->err, ERR_UNEXPECTED_TOKEN, bad->pos,
                        "Unexpected %s at column %d, expected ')'", d, bad->pos + 1);
            }
            return NULL;
        }
        advance(p);
        return inner;
    }

    default:
        describe(t, d, sizeof d);
        if (t->type == TOK_END) {
            err_set(p->err, ERR_UNEXPECTED_END, t->pos,
                    "The rule ends too early at column %d: expected a name, number, '!' or '('",
                    t->pos + 1);
        } else {
            err_set(p->err, ERR_UNEXPECTED_TOKEN, t->pos,
                    "Unexpected %s at column %d, expected a name, number, '!' or '('",
                    d, t->pos + 1);
        }
        return NULL;
    }
}

/* unary : "!" unary | primary */
static AstNode *parse_unary(Parser *p)
{
    if (peek(p)->type == TOK_NOT) {
        AstNode *operand, *node;
        advance(p);
        operand = parse_unary(p);
        if (!operand) return NULL;
        node = ast_not(operand);              /* takes ownership of operand */
        return node ? node : oom(p);
    }
    return parse_primary(p);
}

/* rel_expr : unary ( ("<" | ">" | "<=" | ">=") unary )* */
static AstNode *parse_relational(Parser *p)
{
    AstNode *left = parse_unary(p);
    if (!left) return NULL;

    for (;;) {
        TokenType tt = peek(p)->type;
        BinOp op;
        AstNode *right, *node;

        if      (tt == TOK_LT) op = OP_LT;
        else if (tt == TOK_GT) op = OP_GT;
        else if (tt == TOK_LE) op = OP_LE;
        else if (tt == TOK_GE) op = OP_GE;
        else break;

        advance(p);
        right = parse_unary(p);
        if (!right) { ast_destroy(left); return NULL; }
        node = ast_binop(op, left, right);    /* takes ownership of both */
        if (!node) return oom(p);
        left = node;
    }
    return left;
}

/* eq_expr : rel_expr ( ("==" | "!=") rel_expr )* */
static AstNode *parse_equality(Parser *p)
{
    AstNode *left = parse_relational(p);
    if (!left) return NULL;

    for (;;) {
        TokenType tt = peek(p)->type;
        BinOp op;
        AstNode *right, *node;

        if      (tt == TOK_EQ) op = OP_EQ;
        else if (tt == TOK_NE) op = OP_NE;
        else break;

        advance(p);
        right = parse_relational(p);
        if (!right) { ast_destroy(left); return NULL; }
        node = ast_binop(op, left, right);
        if (!node) return oom(p);
        left = node;
    }
    return left;
}

/* and_expr : eq_expr ( "&&" eq_expr )* */
static AstNode *parse_and(Parser *p)
{
    AstNode *left = parse_equality(p);
    if (!left) return NULL;

    while (peek(p)->type == TOK_AND) {
        AstNode *right, *node;
        advance(p);
        right = parse_equality(p);
        if (!right) { ast_destroy(left); return NULL; }
        node = ast_binop(OP_AND, left, right);
        if (!node) return oom(p);
        left = node;
    }
    return left;
}

/* or_expr : and_expr ( "||" and_expr )* */
static AstNode *parse_or(Parser *p)
{
    AstNode *left = parse_and(p);
    if (!left) return NULL;

    while (peek(p)->type == TOK_OR) {
        AstNode *right, *node;
        advance(p);
        right = parse_and(p);
        if (!right) { ast_destroy(left); return NULL; }
        node = ast_binop(OP_OR, left, right);
        if (!node) return oom(p);
        left = node;
    }
    return left;
}

/* ------------------------------ public API ------------------------------- */

AstNode *parse_tokens(const Token *toks, int count, Error *err)
{
    Parser p;
    AstNode *root;

    err_clear(err);
    if (!toks || count < 1 || toks[count - 1].type != TOK_END) {
        err_set(err, ERR_EMPTY_INPUT, -1, "No tokens to parse");
        return NULL;
    }

    p.toks = toks;
    p.idx  = 0;
    p.err  = err;

    root = parse_or(&p);
    if (!root) return NULL;

    if (peek(&p)->type != TOK_END) {          /* something is left over */
        const Token *t = peek(&p);
        char d[64];
        ast_destroy(root);
        describe(t, d, sizeof d);
        if (t->type == TOK_RPAREN) {
            err_set(err, ERR_UNEXPECTED_TOKEN, t->pos,
                    "Unmatched ')' at column %d", t->pos + 1);
        } else {
            err_set(err, ERR_TRAILING_INPUT, t->pos,
                    "Unexpected %s at column %d: expected an operator or the end of the rule",
                    d, t->pos + 1);
        }
        return NULL;
    }
    return root;
}

AstNode *parse_rule(const char *src, Error *err)
{
    Token toks[MAX_TOKENS];
    int count = 0;

    if (!lexer_tokenize(src, toks, MAX_TOKENS, &count, err)) return NULL;
    return parse_tokens(toks, count, err);
}