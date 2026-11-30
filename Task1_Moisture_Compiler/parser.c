
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "parser.h"

/* ==============================
   TOKEN DEFINITIONS
   ============================== */

typedef enum {
    TOK_END,
    TOK_IDENTIFIER,
    TOK_NUMBER,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_AND,
    TOK_OR,
    TOK_NOT,
    TOK_LESS,
    TOK_GREATER,
    TOK_EQUAL,
    TOK_INVALID
} TokenType;

typedef struct {
    TokenType type;
    char value[32];
} Token;

typedef struct {
    const char *input;
    size_t position;
    Token current;
    char *error;
    size_t error_size;
    int failed;
} Parser;

/* ==============================
   ERROR HANDLING
   ============================== */

static void set_error(Parser *p, const char *message) {
    if (!p->failed && p->error && p->error_size > 0) {
        snprintf(p->error, p->error_size, "%s", message);
    }

    p->failed = 1;
}

/* ==============================
   TOKENIZER
   ============================== */

static void next_token(Parser *p) {

    while (isspace((unsigned char)p->input[p->position])) {
        p->position++;
    }

    char c = p->input[p->position];

    p->current.value[0] = '\0';

    if (c == '\0') {
        p->current.type = TOK_END;
        return;
    }

    /* Identifiers */
    if (isalpha((unsigned char)c) || c == '_') {

        size_t i = 0;

        while (isalnum((unsigned char)p->input[p->position]) ||
               p->input[p->position] == '_') {

            if (i < sizeof(p->current.value) - 1) {
                p->current.value[i++] = p->input[p->position];
            }

            p->position++;
        }

        p->current.value[i] = '\0';
        p->current.type = TOK_IDENTIFIER;
        return;
    }

    /* Numbers */
    if (isdigit((unsigned char)c)) {

        size_t i = 0;

        while (isdigit((unsigned char)p->input[p->position])) {

            if (i < sizeof(p->current.value) - 1) {
                p->current.value[i++] = p->input[p->position];
            }

            p->position++;
        }

        p->current.value[i] = '\0';
        p->current.type = TOK_NUMBER;
        return;
    }

    p->position++;

    switch (c) {

        case '(':
            p->current.type = TOK_LPAREN;
            strcpy(p->current.value, "(");
            break;

        case ')':
            p->current.type = TOK_RPAREN;
            strcpy(p->current.value, ")");
            break;

        case '!':
            p->current.type = TOK_NOT;
            strcpy(p->current.value, "!");
            break;

        case '<':
            p->current.type = TOK_LESS;
            strcpy(p->current.value, "<");
            break;

        case '>':
            p->current.type = TOK_GREATER;
            strcpy(p->current.value, ">");
            break;

        case '&':
            if (p->input[p->position] == '&') {
                p->position++;
                p->current.type = TOK_AND;
                strcpy(p->current.value, "&&");
            } else {
                p->current.type = TOK_INVALID;
            }
            break;

        case '|':
            if (p->input[p->position] == '|') {
                p->position++;
                p->current.type = TOK_OR;
                strcpy(p->current.value, "||");
            } else {
                p->current.type = TOK_INVALID;
            }
            break;

        case '=':
            if (p->input[p->position] == '=') {
                p->position++;
                p->current.type = TOK_EQUAL;
                strcpy(p->current.value, "==");
            } else {
                p->current.type = TOK_INVALID;
            }
            break;

        default:
            p->current.type = TOK_INVALID;
            break;
    }

    if (p->current.type == TOK_INVALID) {
        set_error(p, "Invalid character or operator.");
    }
}

/* ==============================
   HELPER FUNCTIONS
   ============================== */

static int match(Parser *p, TokenType type) {

    if (p->current.type == type) {
        next_token(p);
        return 1;
    }

    return 0;
}

static ASTNode *create_operator(
    Parser *p,
    const char *op,
    ASTNode *left,
    ASTNode *right
) {
    ASTNode *node = ast_create_node(
        NODE_OPERATOR,
        op,
        left,
        right
    );

    if (node == NULL) {
        ast_destroy(left);
        ast_destroy(right);
        set_error(p, "Memory allocation failed.");
    }

    return node;
}

/* ==============================
   FORWARD DECLARATIONS
   ============================== */

static ASTNode *parse_or(Parser *p);

/* ==============================
   PRIMARY EXPRESSIONS
   ============================== */

static ASTNode *parse_primary(Parser *p) {

    if (p->failed) return NULL;

    /* Parenthesized expression */
    if (match(p, TOK_LPAREN)) {

        ASTNode *node = parse_or(p);

        if (node == NULL) return NULL;

        if (!match(p, TOK_RPAREN)) {
            ast_destroy(node);
            set_error(p, "Missing closing parenthesis.");
            return NULL;
        }

        return node;
    }

    /* Identifier */
    if (p->current.type == TOK_IDENTIFIER) {

        char value[32];
        strcpy(value, p->current.value);

        next_token(p);

        ASTNode *node = ast_create_node(
            NODE_IDENTIFIER, value, NULL, NULL
        );

        if (node == NULL)
            set_error(p, "Memory allocation failed.");

        return node;
    }

    /* Number */
    if (p->current.type == TOK_NUMBER) {

        char value[32];
        strcpy(value, p->current.value);

        next_token(p);

        ASTNode *node = ast_create_node(
            NODE_NUMBER, value, NULL, NULL
        );

        if (node == NULL)
            set_error(p, "Memory allocation failed.");

        return node;
    }

    set_error(p, "Expected a number, identifier or parenthesis.");

    return NULL;
}

/* ==============================
   UNARY NOT
   ============================== */

static ASTNode *parse_unary(Parser *p) {

    if (match(p, TOK_NOT)) {

        ASTNode *right = parse_unary(p);

        if (right == NULL) return NULL;

        return create_operator(
            p, "!", NULL, right
        );
    }

    return parse_primary(p);
}

/* ==============================
   RELATIONAL EXPRESSIONS
   ============================== */

static ASTNode *parse_relational(Parser *p) {

    ASTNode *left = parse_unary(p);

    if (left == NULL) return NULL;

    while (p->current.type == TOK_LESS ||
           p->current.type == TOK_GREATER) {

        char op[4];
        strcpy(op, p->current.value);

        next_token(p);

        ASTNode *right = parse_unary(p);

        if (right == NULL) {
            ast_destroy(left);
            return NULL;
        }

        left = create_operator(p, op, left, right);

        if (left == NULL) return NULL;
    }

    return left;
}

/* ==============================
   EQUALITY EXPRESSIONS
   ============================== */

static ASTNode *parse_equality(Parser *p) {

    ASTNode *left = parse_relational(p);

    if (left == NULL) return NULL;

    while (p->current.type == TOK_EQUAL) {

        next_token(p);

        ASTNode *right = parse_relational(p);

        if (right == NULL) {
            ast_destroy(left);
            return NULL;
        }

        left = create_operator(
            p, "==", left, right
        );

        if (left == NULL) return NULL;
    }

    return left;
}

/* ==============================
   LOGICAL AND
   ============================== */

static ASTNode *parse_and(Parser *p) {

    ASTNode *left = parse_equality(p);

    if (left == NULL) return NULL;

    while (match(p, TOK_AND)) {

        ASTNode *right = parse_equality(p);

        if (right == NULL) {
            ast_destroy(left);
            return NULL;
        }

        left = create_operator(
            p, "&&", left, right
        );

        if (left == NULL) return NULL;
    }

    return left;
}

/* ==============================
   LOGICAL OR
   ============================== */

static ASTNode *parse_or(Parser *p) {

    ASTNode *left = parse_and(p);

    if (left == NULL) return NULL;

    while (match(p, TOK_OR)) {

        ASTNode *right = parse_and(p);

        if (right == NULL) {
            ast_destroy(left);
            return NULL;
        }

        left = create_operator(
            p, "||", left, right
        );

        if (left == NULL) return NULL;
    }

    return left;
}

/* ==============================
   MAIN PARSER FUNCTION
   ============================== */

ASTNode *parse_expression(
    const char *expression,
    char *error_message,
    size_t error_size
) {

    if (error_message && error_size > 0)
        error_message[0] = '\0';

    if (expression == NULL || expression[0] == '\0') {
        if (error_message && error_size > 0)
            snprintf(error_message, error_size, "Empty expression.");

        return NULL;
    }

    Parser p = {0};

    p.input = expression;
    p.position = 0;
    p.error = error_message;
    p.error_size = error_size;
    p.failed = 0;

    next_token(&p);

    ASTNode *root = parse_or(&p);

    if (root == NULL) return NULL;

    /* Reject unexpected remaining tokens */
    if (p.current.type != TOK_END) {

        ast_destroy(root);

        set_error(&p, "Unexpected token at end of expression.");

        return NULL;
    }

    return root;
}
