
#ifndef AST_H
#define AST_H

/* Types of AST nodes */
typedef enum {
    NODE_NUMBER,
    NODE_IDENTIFIER,
    NODE_OPERATOR
} NodeType;

/* A node in the Abstract Syntax Tree */
typedef struct ASTNode {
    NodeType type;
    char value[32];

    struct ASTNode *left;
    struct ASTNode *right;

} ASTNode;

/* Create a node */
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

/* Free allocated AST memory */
void ast_destroy(ASTNode *root);

#endif
