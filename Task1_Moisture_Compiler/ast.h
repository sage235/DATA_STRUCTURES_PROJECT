#ifndef AST_H
#define AST_H

#include <stddef.h>

/* Must equal MAX_NAME_LEN in lexer.h (the parser checks this at compile time). */
#define AST_NAME_LEN 31

typedef enum {
    NODE_NUMBER,   /* leaf: integer constant                 -> VAL(40)       */
    NODE_COND,     /* leaf: condition name (moisture, ...)   -> COND(moisture)*/
    NODE_NOT,      /* unary: one child, stored in ->left     -> OP(!)         */
    NODE_BINOP     /* binary: &&, ||, <, >, <=, >=, ==, !=   -> OP(&&)        */
} NodeKind;

typedef enum {
    OP_AND, OP_OR,
    OP_LT, OP_GT, OP_LE, OP_GE, OP_EQ, OP_NE
} BinOp;

typedef struct AstNode {
    NodeKind        kind;
    BinOp           op;                    /* NODE_BINOP only */
    int             value;                 /* NODE_NUMBER only */
    char            name[AST_NAME_LEN + 1];/* NODE_COND only */
    struct AstNode *left;                  /* BINOP: left operand, NOT: operand */
    struct AstNode *right;                 /* BINOP: right operand, else NULL   */
} AstNode;

/* ---- Construction -------------------------------------------------------
 * All constructors return NULL if memory runs out. ast_not and ast_binop TAKE
 * OWNERSHIP of their children: on failure they free the children, so the
 * caller never leaks and never frees them twice. */
AstNode *ast_number(int value);
AstNode *ast_cond(const char *name);
AstNode *ast_not(AstNode *operand);
AstNode *ast_binop(BinOp op, AstNode *left, AstNode *right);

/* ---- Destruction --------------------------------------------------------
 * Frees the whole tree (post-order). Safe to call with NULL. */
void ast_destroy(AstNode *root);

/* ---- Metrics ------------------------------------------------------------
 * ast_count_nodes: total nodes (0 for an empty tree).
 * ast_height: number of EDGES on the longest root-to-leaf path
 *             (single node = 0, empty tree = -1). Levels = height + 1. */
int ast_count_nodes(const AstNode *root);
int ast_height(const AstNode *root);

/* ---- Text output --------------------------------------------------------
 * Each function writes into the caller's buffer (always NUL-terminated) and
 * returns 1 if everything fit, 0 if the output was truncated.
 *
 *   pre-order : "&& < moisture 40 == dry_soil 1"
 *   in-order  : "(moisture < 40) && (dry_soil == 1)"   (parentheses keep the
 *               original grouping; the outermost expression has none)
 *   post-order: "moisture 40 < dry_soil 1 == &&"
 *   tree      : ASCII drawing, lines separated by '\n' (not "\r\n")        */
int ast_preorder (const AstNode *root, char *buf, size_t size);
int ast_inorder  (const AstNode *root, char *buf, size_t size);
int ast_postorder(const AstNode *root, char *buf, size_t size);
int ast_print_tree(const AstNode *root, char *buf, size_t size);

/* Text of an operator: "&&", "||", "<", ... */
const char *ast_binop_text(BinOp op);

#endif /* AST_H */