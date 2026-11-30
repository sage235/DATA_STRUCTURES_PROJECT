
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"

/* Create a new AST node */
ASTNode *ast_create_node(
    NodeType type,
    const char *value,
    ASTNode *left,
    ASTNode *right
) {
    ASTNode *node = malloc(sizeof(ASTNode));

    if (node == NULL) {
        fprintf(stderr, "Memory allocation failed!\n");
        return NULL;
    }

    node->type = type;

    snprintf(node->value, sizeof(node->value), "%s", value);

    node->left = left;
    node->right = right;

    return node;
}

/* Pre-order: Root, Left, Right */
void ast_preorder(ASTNode *root) {
    if (root == NULL) return;

    printf("%s ", root->value);

    ast_preorder(root->left);
    ast_preorder(root->right);
}

/* In-order: Left, Root, Right */
void ast_inorder(ASTNode *root) {
    if (root == NULL) return;

    if (root->type == NODE_OPERATOR)
        printf("(");

    ast_inorder(root->left);

    printf("%s", root->value);

    ast_inorder(root->right);

    if (root->type == NODE_OPERATOR)
        printf(")");
}

/* Post-order: Left, Right, Root */
void ast_postorder(ASTNode *root) {
    if (root == NULL) return;

    ast_postorder(root->left);
    ast_postorder(root->right);

    printf("%s ", root->value);
}

/* Count total nodes */
int ast_count_nodes(ASTNode *root) {
    if (root == NULL) return 0;

    return 1 +
           ast_count_nodes(root->left) +
           ast_count_nodes(root->right);
}

/* Calculate tree height in nodes */
int ast_height(ASTNode *root) {
    if (root == NULL) return 0;

    int left_height = ast_height(root->left);
    int right_height = ast_height(root->right);

    return 1 + (
        left_height > right_height
        ? left_height
        : right_height
    );
}

/* Free the entire tree */
void ast_destroy(ASTNode *root) {
    if (root == NULL) return;

    ast_destroy(root->left);
    ast_destroy(root->right);

    free(root);
}
