
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "ast.h"
#include "parser.h"

/* =========================================
   CONTROL IDENTIFIERS
   ========================================= */

#define ID_EXPRESSION  101
#define ID_MOISTURE    102
#define ID_DRY_SOIL    103
#define ID_SOIL_WET    104
#define ID_EVALUATE    105
#define ID_OUTPUT      106

/* =========================================
   GLOBAL WINDOW HANDLES
   ========================================= */

HWND hExpression;
HWND hMoisture;
HWND hDrySoil;
HWND hSoilWet;
HWND hOutput;

/* =========================================
   OUTPUT BUFFER
   ========================================= */

static void append_text(
    char *buffer,
    size_t capacity,
    const char *format,
    const char *value
) {
    size_t used = strlen(buffer);

    if (used < capacity - 1) {
        snprintf(
            buffer + used,
            capacity - used,
            format,
            value
        );
    }
}

/* =========================================
   AST TRAVERSALS
   ========================================= */

/* Pre-order: Root, Left, Right */

void display_preorder(ASTNode *root, char *buffer,
                      size_t capacity) {

    if (root == NULL) return;

    append_text(buffer, capacity, "%s ", root->value);

    display_preorder(root->left, buffer, capacity);
    display_preorder(root->right, buffer, capacity);
}

/* In-order: Left, Root, Right */

void display_inorder(ASTNode *root, char *buffer,
                     size_t capacity) {

    if (root == NULL) return;

    if (root->type == NODE_OPERATOR) {
        append_text(buffer, capacity, "%s", "(");
    }

    display_inorder(root->left, buffer, capacity);

    append_text(buffer, capacity, "%s ", root->value);

    display_inorder(root->right, buffer, capacity);

    if (root->type == NODE_OPERATOR) {
        append_text(buffer, capacity, "%s", ")");
    }
}

/* Post-order: Left, Right, Root */

void display_postorder(ASTNode *root, char *buffer,
                       size_t capacity) {

    if (root == NULL) return;

    display_postorder(root->left, buffer, capacity);
    display_postorder(root->right, buffer, capacity);

    append_text(buffer, capacity, "%s ", root->value);
}

/* =========================================
   VARIABLE EVALUATION
   ========================================= */

typedef struct {
    double moisture;
    double dry_soil;
    double soil_wet;
} Variables;

/* =========================================
   RECURSIVE AST EVALUATION
   ========================================= */

int evaluate_ast(
    ASTNode *root,
    Variables vars,
    double *result,
    char *error,
    size_t error_size
) {

    if (root == NULL) {
        snprintf(error, error_size, "Invalid AST node.");
        return 0;
    }

    /* Number node */

    if (root->type == NODE_NUMBER) {

        char *end;
        double value = strtod(root->value, &end);

        if (*end != '\0') {
            snprintf(error, error_size,
                     "Invalid number: %s", root->value);
            return 0;
        }

        *result = value;
        return 1;
    }

    /* Identifier node */

    if (root->type == NODE_IDENTIFIER) {

        if (strcmp(root->value, "moisture") == 0) {
            *result = vars.moisture;
        }

        else if (strcmp(root->value, "dry_soil") == 0) {
            *result = vars.dry_soil;
        }

        else if (strcmp(root->value, "soil_wet") == 0) {
            *result = vars.soil_wet;
        }

        else {
            snprintf(error, error_size,
                     "Unknown variable: %s", root->value);
            return 0;
        }

        return 1;
    }

    /* Unary NOT */

    if (strcmp(root->value, "!") == 0) {

        double right;

        if (root->left != NULL || root->right == NULL) {
            snprintf(error, error_size, "Invalid NOT operator.");
            return 0;
        }

        if (!evaluate_ast(
                root->right, vars, &right,
                error, error_size
            )) {
            return 0;
        }

        *result = (right == 0) ? 1 : 0;
        return 1;
    }

    /* Binary operators */

    double left, right;

    if (root->left == NULL || root->right == NULL) {
        snprintf(error, error_size,
                 "Invalid binary operator: %s", root->value);
        return 0;
    }

    if (!evaluate_ast(
            root->left, vars, &left,
            error, error_size
        )) {
        return 0;
    }

    if (!evaluate_ast(
            root->right, vars, &right,
            error, error_size
        )) {
        return 0;
    }

    if (strcmp(root->value, "<") == 0) {
        *result = left < right;
    }

    else if (strcmp(root->value, ">") == 0) {
        *result = left > right;
    }

    else if (strcmp(root->value, "==") == 0) {
        *result = left == right;
    }

    else if (strcmp(root->value, "&&") == 0) {
        *result = (left != 0 && right != 0);
    }

    else if (strcmp(root->value, "||") == 0) {
        *result = (left != 0 || right != 0);
    }

    else {
        snprintf(error, error_size,
                 "Unsupported operator: %s", root->value);
        return 0;
    }

    return 1;
}

/* =========================================
   VALIDATE NUMERIC INPUT
   ========================================= */

int read_number(HWND control, double *value) {

    char text[64];
    GetWindowTextA(control, text, sizeof(text));

    if (text[0] == '\0') return 0;

    char *end;
    double number = strtod(text, &end);

    while (isspace((unsigned char)*end)) {
        end++;
    }

    if (end == text || *end != '\0') {
        return 0;
    }

    *value = number;
    return 1;
}

/* =========================================
   EVALUATE BUTTON FUNCTION
   ========================================= */

void run_evaluation(HWND hwnd) {

    char expression[512];
    char error[256] = "";

    double moisture, dry_soil, soil_wet;

    GetWindowTextA(
        hExpression, expression, sizeof(expression)
    );

    /* Read variable values */

    if (!read_number(hMoisture, &moisture)) {
        MessageBoxA(hwnd,
            "Enter a valid moisture number.",
            "Input Error", MB_OK | MB_ICONWARNING);
        return;
    }

    if (!read_number(hDrySoil, &dry_soil) ||
        (dry_soil != 0 && dry_soil != 1)) {
        MessageBoxA(hwnd,
            "Dry soil must be 0 or 1.",
            "Input Error", MB_OK | MB_ICONWARNING);
        return;
    }

    if (!read_number(hSoilWet, &soil_wet) ||
        (soil_wet != 0 && soil_wet != 1)) {
        MessageBoxA(hwnd,
            "Soil wet must be 0 or 1.",
            "Input Error", MB_OK | MB_ICONWARNING);
        return;
    }

    /* Build AST */

    ASTNode *root = parse_expression(
        expression, error, sizeof(error)
    );

    if (root == NULL) {

        if (error[0] == '\0') {
            strcpy(error, "Invalid expression.");
        }

        SetWindowTextA(hOutput, error);

        MessageBoxA(hwnd, error,
            "Expression Error",
            MB_OK | MB_ICONERROR);

        return;
    }

    /* Prepare variables */

    Variables vars = {
        moisture,
        dry_soil,
        soil_wet
    };

    double result = 0;

    /* Evaluate AST */

    if (!evaluate_ast(
            root, vars, &result,
            error, sizeof(error)
        )) {

        SetWindowTextA(hOutput, error);

        MessageBoxA(hwnd, error,
            "Evaluation Error",
            MB_OK | MB_ICONERROR);

        ast_destroy(root);
        return;
    }

    /* Prepare traversal outputs */

    char preorder[2048] = "";
    char inorder[2048] = "";
    char postorder[2048] = "";

    display_preorder(root, preorder, sizeof(preorder));
    display_inorder(root, inorder, sizeof(inorder));
    display_postorder(root, postorder, sizeof(postorder));

    /* Calculate statistics */

    int nodes = ast_count_nodes(root);
    int height = ast_height(root);

    /* Final output */

    char output[8192];

    snprintf(output, sizeof(output),

        "========== IRRIGATION COMPILER ==========\r\n\r\n"

        "EXPRESSION:\r\n%s\r\n\r\n"

        "VARIABLE VALUES:\r\n"
        "Moisture = %.2f\r\n"
        "Dry Soil = %.0f\r\n"
        "Soil Wet = %.0f\r\n\r\n"

        "========== AST TRAVERSALS ==========\r\n\r\n"

        "PRE-ORDER:\r\n%s\r\n\r\n"

        "IN-ORDER:\r\n%s\r\n\r\n"

        "POST-ORDER:\r\n%s\r\n\r\n"

        "========== TREE STATISTICS ==========\r\n\r\n"

        "Total Nodes: %d\r\n"
        "Tree Height: %d\r\n\r\n"

        "========== EVALUATION RESULT ==========\r\n\r\n"

        "Result: %.0f\r\n"
        "Irrigation Needed: %s\r\n",

        expression,
        moisture, dry_soil, soil_wet,
        preorder, inorder, postorder,
        nodes, height,
        result,
        result != 0 ? "TRUE (1)" : "FALSE (0)"
    );

    SetWindowTextA(hOutput, output);

    /* Release allocated memory */

    ast_destroy(root);
}

/* =========================================
   CREATE GUI CONTROLS
   ========================================= */

void create_controls(HWND hwnd, HINSTANCE instance) {

    CreateWindowA("STATIC",
        "MOISTURE RULE COMPILER",
        WS_VISIBLE | WS_CHILD,
        25, 15, 550, 35,
        hwnd, NULL, instance, NULL);

    CreateWindowA("STATIC",
        "Irrigation Expression:",
        WS_VISIBLE | WS_CHILD,
        25, 65, 180, 25,
        hwnd, NULL, instance, NULL);

    hExpression = CreateWindowA("EDIT",
        "(moisture < 35 || dry_soil == 1) && !soil_wet",
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
        25, 90, 820, 30,
        hwnd, (HMENU)ID_EXPRESSION, instance, NULL);

    CreateWindowA("STATIC",
        "Moisture:",
        WS_VISIBLE | WS_CHILD,
        25, 145, 100, 25,
        hwnd, NULL, instance, NULL);

    hMoisture = CreateWindowA("EDIT",
        "32",
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
        25, 170, 150, 30,
        hwnd, (HMENU)ID_MOISTURE, instance, NULL);

    CreateWindowA("STATIC",
        "Dry Soil (0 or 1):",
        WS_VISIBLE | WS_CHILD,
        220, 145, 150, 25,
        hwnd, NULL, instance, NULL);

    hDrySoil = CreateWindowA("EDIT",
        "0",
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
        220, 170, 150, 30,
        hwnd, (HMENU)ID_DRY_SOIL, instance, NULL);

    CreateWindowA("STATIC",
        "Soil Wet (0 or 1):",
        WS_VISIBLE | WS_CHILD,
        415, 145, 150, 25,
        hwnd, NULL, instance, NULL);

    hSoilWet = CreateWindowA("EDIT",
        "0",
        WS_VISIBLE | WS_CHILD | WS_BORDER | ES_AUTOHSCROLL,
        415, 170, 150, 30,
        hwnd, (HMENU)ID_SOIL_WET, instance, NULL);

    CreateWindowA("BUTTON",
        "EVALUATE IRRIGATION RULE",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        25, 225, 820, 40,
        hwnd, (HMENU)ID_EVALUATE, instance, NULL);

    CreateWindowA("STATIC",
        "COMPILER OUTPUT:",
        WS_VISIBLE | WS_CHILD,
        25, 285, 200, 25,
        hwnd, NULL, instance, NULL);

    hOutput = CreateWindowA("EDIT",
        "Enter your expression and click EVALUATE.",
        WS_VISIBLE | WS_CHILD | WS_BORDER |
        ES_MULTILINE | ES_AUTOVSCROLL |
        ES_READONLY | WS_VSCROLL,
        25, 315, 820, 350,
        hwnd, (HMENU)ID_OUTPUT, instance, NULL);
}

/* =========================================
   WINDOW PROCEDURE
   ========================================= */

LRESULT CALLBACK WindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {

    switch (message) {

        case WM_CREATE:
            create_controls(
                hwnd,
                ((LPCREATESTRUCT)lParam)->hInstance
            );
            return 0;

        case WM_COMMAND:

            if (LOWORD(wParam) == ID_EVALUATE) {
                run_evaluation(hwnd);
            }

            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcA(
                hwnd, message, wParam, lParam
            );
    }
}

/* =========================================
   WINDOWS APPLICATION ENTRY POINT
   ========================================= */

int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPSTR lpCmdLine,
    int nCmdShow
) {

    (void)hPrevInstance;
    (void)lpCmdLine;

    const char CLASS_NAME[] = "MoistureCompilerWindow";

    WNDCLASSA wc = {0};

    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    if (!RegisterClassA(&wc)) {
        MessageBoxA(NULL,
            "Window registration failed.",
            "Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    HWND hwnd = CreateWindowExA(
        0,
        CLASS_NAME,
        "Task 1 - Moisture Rule Compiler",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        900, 740,
        NULL, NULL,
        hInstance, NULL
    );

    if (hwnd == NULL) {
        MessageBoxA(NULL,
            "Window creation failed.",
            "Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {0};

    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return (int)msg.wParam;
}
