#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ======================= construction / destruction ====================== */

static AstNode *node_new(NodeKind kind)
{
    AstNode *n = (AstNode *)calloc(1, sizeof *n); /* zeroed: children = NULL */
    if (n) n->kind = kind;
    return n;
}

AstNode *ast_number(int value)
{
    AstNode *n = node_new(NODE_NUMBER);
    if (n) n->value = value;
    return n;
}

AstNode *ast_cond(const char *name)
{
    AstNode *n;
    if (!name) return NULL;
    n = node_new(NODE_COND);
    if (!n) return NULL;
    strncpy(n->name, name, AST_NAME_LEN);
    n->name[AST_NAME_LEN] = '\0';
    return n;
}

AstNode *ast_not(AstNode *operand)
{
    AstNode *n;
    if (!operand) return NULL;
    n = node_new(NODE_NOT);
    if (!n) { ast_destroy(operand); return NULL; }
    n->left = operand;
    return n;
}

AstNode *ast_binop(BinOp op, AstNode *left, AstNode *right)
{
    AstNode *n;
    if (!left || !right) {
        ast_destroy(left);
        ast_destroy(right);
        return NULL;
    }
    n = node_new(NODE_BINOP);
    if (!n) { ast_destroy(left); ast_destroy(right); return NULL; }
    n->op = op;
    n->left = left;
    n->right = right;
    return n;
}

void ast_destroy(AstNode *root)
{
    if (!root) return;
    ast_destroy(root->left);   /* children first (post-order), */
    ast_destroy(root->right);  /* then the node itself         */
    free(root);
}

/* =============================== metrics ================================= */

int ast_count_nodes(const AstNode *root)
{
    if (!root) return 0;
    return 1 + ast_count_nodes(root->left) + ast_count_nodes(root->right);
}

int ast_height(const AstNode *root)
{
    int hl, hr;
    if (!root) return -1;
    hl = ast_height(root->left);
    hr = ast_height(root->right);
    return 1 + (hl > hr ? hl : hr);
}

/* ============================ text helpers =============================== */

const char *ast_binop_text(BinOp op)
{
    switch (op) {
    case OP_AND: return "&&";
    case OP_OR:  return "||";
    case OP_LT:  return "<";
    case OP_GT:  return ">";
    case OP_LE:  return "<=";
    case OP_GE:  return ">=";
    case OP_EQ:  return "==";
    case OP_NE:  return "!=";
    }
    return "?";
}

/* Bounded string builder: never overflows, always keeps a trailing NUL. */
typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
    int    truncated;
} StrBuf;

static void sb_init(StrBuf *sb, char *buf, size_t cap)
{
    sb->buf = buf;
    sb->cap = cap;
    sb->len = 0;
    sb->truncated = 0;
    if (cap > 0) buf[0] = '\0';
}

static void sb_puts(StrBuf *sb, const char *s)
{
    size_t n = strlen(s);
    if (sb->cap == 0) { sb->truncated = 1; return; }
    if (sb->len + n >= sb->cap) {          /* keep room for the NUL */
        n = sb->cap - 1 - sb->len;
        sb->truncated = 1;
    }
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = '\0';
}

/* Appends s, separated from the previous item by one space. */
static void sb_item(StrBuf *sb, const char *s)
{
    if (sb->len > 0) sb_puts(sb, " ");
    sb_puts(sb, s);
}

/* Short text of one node as used by pre-order and post-order. */
static const char *node_text(const AstNode *n, char *tmp, size_t tmp_size)
{
    switch (n->kind) {
    case NODE_NUMBER: snprintf(tmp, tmp_size, "%d", n->value); return tmp;
    case NODE_COND:   return n->name;
    case NODE_NOT:    return "!";
    case NODE_BINOP:  return ast_binop_text(n->op);
    }
    return "?";
}

/* =============================== traversals ============================== */

static void pre_rec(StrBuf *sb, const AstNode *n)
{
    char tmp[16];
    if (!n) return;
    sb_item(sb, node_text(n, tmp, sizeof tmp));   /* root, */
    pre_rec(sb, n->left);                         /* left, */
    pre_rec(sb, n->right);                        /* right */
}

static void post_rec(StrBuf *sb, const AstNode *n)
{
    char tmp[16];
    if (!n) return;
    post_rec(sb, n->left);                        /* left, */
    post_rec(sb, n->right);                       /* right,*/
    sb_item(sb, node_text(n, tmp, sizeof tmp));   /* root  */
}

static void in_rec(StrBuf *sb, const AstNode *n, int is_root)
{
    char tmp[16];
    if (!n) return;
    switch (n->kind) {
    case NODE_NUMBER:
    case NODE_COND:
        sb_puts(sb, node_text(n, tmp, sizeof tmp));
        break;
    case NODE_NOT:                                /* unary: operator, then operand */
        sb_puts(sb, "!");
        in_rec(sb, n->left, 0);
        break;
    case NODE_BINOP:                              /* left, operator, right */
        if (!is_root) sb_puts(sb, "(");
        in_rec(sb, n->left, 0);
        sb_puts(sb, " ");
        sb_puts(sb, ast_binop_text(n->op));
        sb_puts(sb, " ");
        in_rec(sb, n->right, 0);
        if (!is_root) sb_puts(sb, ")");
        break;
    }
}

int ast_preorder(const AstNode *root, char *buf, size_t size)
{
    StrBuf sb;
    sb_init(&sb, buf, size);
    pre_rec(&sb, root);
    return !sb.truncated;
}

int ast_postorder(const AstNode *root, char *buf, size_t size)
{
    StrBuf sb;
    sb_init(&sb, buf, size);
    post_rec(&sb, root);
    return !sb.truncated;
}

int ast_inorder(const AstNode *root, char *buf, size_t size)
{
    StrBuf sb;
    sb_init(&sb, buf, size);
    in_rec(&sb, root, 1);
    return !sb.truncated;
}

/* ============================== tree drawing ============================= */

#define TREE_MAX_DEPTH 256
#define TREE_PREFIX_MAX (4 * TREE_MAX_DEPTH + 8)

static void label_of(const AstNode *n, char *out, size_t size)
{
    switch (n->kind) {
    case NODE_NUMBER: snprintf(out, size, "VAL(%d)", n->value); break;
    case NODE_COND:   snprintf(out, size, "COND(%s)", n->name); break;
    case NODE_NOT:    snprintf(out, size, "OP(!)"); break;
    case NODE_BINOP:  snprintf(out, size, "OP(%s)", ast_binop_text(n->op)); break;
    }
}

/* prefix = the vertical bars / blanks inherited from the ancestors. */
static void draw_rec(StrBuf *sb, const AstNode *n, const char *prefix,
                     int is_last, int depth)
{
    char label[AST_NAME_LEN + 16];
    char child_prefix[TREE_PREFIX_MAX];
    size_t plen = strlen(prefix);

    if (!n) return;
    if (depth >= TREE_MAX_DEPTH || plen + 4 >= sizeof child_prefix) {
        sb_puts(sb, prefix);
        sb_puts(sb, "...\n");
        return;
    }

    label_of(n, label, sizeof label);
    sb_puts(sb, prefix);
    sb_puts(sb, is_last ? "\\-- " : "|-- ");
    sb_puts(sb, label);
    sb_puts(sb, "\n");

    strcpy(child_prefix, prefix);
    strcat(child_prefix, is_last ? "    " : "|   ");

    if (n->right) {
        draw_rec(sb, n->left,  child_prefix, 0, depth + 1);
        draw_rec(sb, n->right, child_prefix, 1, depth + 1);
    } else {
        draw_rec(sb, n->left,  child_prefix, 1, depth + 1); /* unary or leaf */
    }
}

int ast_print_tree(const AstNode *root, char *buf, size_t size)
{
    StrBuf sb;
    char label[AST_NAME_LEN + 16];

    sb_init(&sb, buf, size);
    if (!root) return 1;

    label_of(root, label, sizeof label);      /* the root has no branch marker */
    sb_puts(&sb, label);
    sb_puts(&sb, "\n");

    if (root->right) {
        draw_rec(&sb, root->left,  "", 0, 1);
        draw_rec(&sb, root->right, "", 1, 1);
    } else {
        draw_rec(&sb, root->left,  "", 1, 1);
    }
    return !sb.truncated;
}