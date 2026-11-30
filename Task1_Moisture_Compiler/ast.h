
#ifndef AST_H
#define AST_H

#include <stdio.h>

/* Types of AST nodes */
typedef enum {
    NODE_NUMBER,
    NODE_IDENTIFIER,
    NODE_OPERATOR
} NodeType;

/* Binary expression tree node */
typedef struct ASTNode {
    NodeType type;
    char value[32];

    struct ASTNode *left;
    struct ASTNode *right;

} ASTNode;

/* Node creation */
ASTNode *ast_create_node(
    NodeType type,
    const char *value,
    ASTNode *left,
    ASTNode *right
);

/* Tree traversals */
void ast_preorder(ASTNode *root);
void ast_inorder(ASTNode *root);
void ast_postorder(ASTNode *root);

/* Tree statistics */
int ast_count_nodes(ASTNode *root);
int ast_height(ASTNode *root);

/* Memory cleanup */
void ast_destroy(ASTNode *root);

#endif
