
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#include "codegen.h"

/* =====================================
   SAFE OUTPUT BUFFER
   ===================================== */

static int append_output(
    char *buffer,
    size_t capacity,
    const char *format,
    ...
) {
    size_t used = strlen(buffer);

    if (used >= capacity) {
        return 0;
    }

    va_list args;
    va_start(args, format);

    int written = vsnprintf(
        buffer + used,
        capacity - used,
        format,
        args
    );

    va_end(args);

    return written >= 0 &&
           (size_t)written < capacity - used;
}

/* =====================================
   THREE-ADDRESS CODE GENERATOR
   ===================================== */

static int tac_generate(
    ASTNode *root,
    char *output,
    size_t capacity,
    int *temp_count,
    char *result,
    size_t result_size
) {
    if (root == NULL) {
        return 0;
    }

    /* Leaf nodes */

    if (root->type == NODE_NUMBER ||
        root->type == NODE_IDENTIFIER) {

        snprintf(result, result_size, "%s", root->value);
        return 1;
    }

    char left[32] = "";
    char right[32] = "";

    /* Unary NOT */

    if (strcmp(root->value, "!") == 0) {

        if (root->left != NULL || root->right == NULL)
            return 0;

        if (!tac_generate(
                root->right, output, capacity,
                temp_count, right, sizeof(right)
            )) {
            return 0;
        }

        (*temp_count)++;

        snprintf(result, result_size,
                 "t%d", *temp_count);

        return append_output(
            output, capacity,
            "%s = !%s\n", result, right
        );
    }

    /* Binary operators */

    if (root->left == NULL || root->right == NULL)
        return 0;

    if (!tac_generate(
            root->left, output, capacity,
            temp_count, left, sizeof(left)
        )) {
        return 0;
    }

    if (!tac_generate(
            root->right, output, capacity,
            temp_count, right, sizeof(right)
        )) {
        return 0;
    }

    const char *supported[] = {
        "<", ">", "==", "&&", "||"
    };

    int valid = 0;

    for (int i = 0; i < 5; i++) {
        if (strcmp(root->value, supported[i]) == 0)
            valid = 1;
    }

    if (!valid)
        return 0;

    (*temp_count)++;

    snprintf(result, result_size,
             "t%d", *temp_count);

    return append_output(
        output, capacity,
        "%s = %s %s %s\n",
        result, left, root->value, right
    );
}

/* Public TAC function */

int codegen_tac(
    ASTNode *root,
    char *output,
    size_t capacity
) {
    if (root == NULL || output == NULL || capacity == 0)
        return 0;

    output[0] = '\0';

    int temp_count = 0;
    char result[32];

    if (!tac_generate(
            root, output, capacity,
            &temp_count, result, sizeof(result)
        )) {
        return 0;
    }

    if (!append_output(
            output, capacity,
            "\nRESULT = %s\n", result
        )) {
        return 0;
    }

    return 1;
}

/* =====================================
   VIRTUAL MACHINE GENERATOR
   ===================================== */

static int vm_generate(
    ASTNode *root,
    char *output,
    size_t capacity
) {
    if (root == NULL)
        return 0;

    /* Number */

    if (root->type == NODE_NUMBER) {

        return append_output(
            output, capacity,
            "PUSH_CONST %s\n", root->value
        );
    }

    /* Identifier */

    if (root->type == NODE_IDENTIFIER) {

        return append_output(
            output, capacity,
            "LOAD_VAR %s\n", root->value
        );
    }

    /* Unary NOT */

    if (strcmp(root->value, "!") == 0) {

        if (root->left != NULL || root->right == NULL)
            return 0;

        if (!vm_generate(
                root->right, output, capacity
            )) {
            return 0;
        }

        return append_output(
            output, capacity,
            "NOT_COND\n"
        );
    }

    /* Binary operators */

    if (root->left == NULL || root->right == NULL)
        return 0;

    if (!vm_generate(
            root->left, output, capacity
        )) {
        return 0;
    }

    if (!vm_generate(
            root->right, output, capacity
        )) {
        return 0;
    }

    if (strcmp(root->value, "<") == 0) {
        return append_output(
            output, capacity, "CMP_LT\n"
        );
    }

    if (strcmp(root->value, ">") == 0) {
        return append_output(
            output, capacity, "CMP_GT\n"
        );
    }

    if (strcmp(root->value, "==") == 0) {
        return append_output(
            output, capacity, "CMP_EQ\n"
        );
    }

    if (strcmp(root->value, "&&") == 0) {
        return append_output(
            output, capacity, "AND_COND\n"
        );
    }

    if (strcmp(root->value, "||") == 0) {
        return append_output(
            output, capacity, "OR_COND\n"
        );
    }

    return 0;
}

/* Public VM function */

int codegen_vm(
    ASTNode *root,
    char *output,
    size_t capacity
) {
    if (root == NULL || output == NULL || capacity == 0)
        return 0;

    output[0] = '\0';

    if (!vm_generate(root, output, capacity))
        return 0;

    return append_output(
        output, capacity, "HALT\n"
    );
}
