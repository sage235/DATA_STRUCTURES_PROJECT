
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

#include "ast.h"
#include "parser.h"
#include "codegen.h"

/* =========================================
   CONTROL IDENTIFIERS
   ========================================= */

#define ID_EXPRESSION 101
#define ID_MOISTURE   102
#define ID_DRY_SOIL   103
#define ID_SOIL_WET   104
#define ID_EVALUATE   105
#define ID_OUTPUT     106
#define ID_VIEW_AST   107

/* =========================================
   WINDOW HANDLES
   ========================================= */

HWND hExpression;
HWND hMoisture;
HWND hDrySoil;
HWND hSoilWet;
HWND hOutput;
HWND hAstWindow = NULL;

HINSTANCE g_instance = NULL;

/* Keep the latest AST available for graphical drawing */
static ASTNode *g_ast_root = NULL;

/* =========================================
   VARIABLE STRUCTURE
   ========================================= */

typedef struct {
    double moisture;
    double dry_soil;
    double soil_wet;
} Variables;

/* =========================================
   SAFE OUTPUT FUNCTION
   ========================================= */

static int append_text(
    char *buffer,
    size_t capacity,
    const char *format,
    ...
) {
    size_t used = strlen(buffer);

    if (used >= capacity)
        return 0;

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

/* =========================================
   AST TRAVERSALS
   ========================================= */

/* Pre-order: Root -> Left -> Right */

static void display_preorder(
    ASTNode *root,
    char *buffer,
    size_t capacity
) {
    if (!root) return;

    append_text(buffer, capacity, "%s ", root->value);

    display_preorder(root->left, buffer, capacity);
    display_preorder(root->right, buffer, capacity);
}

/* In-order: Left -> Root -> Right */

static void display_inorder(
    ASTNode *root,
    char *buffer,
    size_t capacity
) {
    if (!root) return;

    if (root->type == NODE_OPERATOR)
        append_text(buffer, capacity, "(");

    display_inorder(root->left, buffer, capacity);

    append_text(buffer, capacity, "%s", root->value);

    if (root->type == NODE_OPERATOR)
        append_text(buffer, capacity, " ");

    display_inorder(root->right, buffer, capacity);

    if (root->type == NODE_OPERATOR)
        append_text(buffer, capacity, ")");
}

/* Post-order: Left -> Right -> Root */

static void display_postorder(
    ASTNode *root,
    char *buffer,
    size_t capacity
) {
    if (!root) return;

    display_postorder(root->left, buffer, capacity);
    display_postorder(root->right, buffer, capacity);

    append_text(buffer, capacity, "%s ", root->value);
}

/* =========================================
   TEXT AST TREE
   ========================================= */

static void display_tree_recursive(
    ASTNode *root,
    char *buffer,
    size_t capacity,
    const char *prefix,
    int is_last,
    int is_root
) {
    if (!root) return;

    if (is_root) {
        append_text(
            buffer, capacity,
            "%s [ROOT]\r\n",
            root->value
        );
    } else {
        append_text(
            buffer, capacity,
            "%s%s%s\r\n",
            prefix,
            is_last ? "`-- " : "|-- ",
            root->value
        );
    }

    char next_prefix[256];

    if (is_root) {
        next_prefix[0] = '\0';
    } else {
        snprintf(
            next_prefix,
            sizeof(next_prefix),
            "%s%s",
            prefix,
            is_last ? "    " : "|   "
        );
    }

    int has_left = root->left != NULL;
    int has_right = root->right != NULL;

    if (has_left) {
        display_tree_recursive(
            root->left,
            buffer,
            capacity,
            next_prefix,
            !has_right,
            0
        );
    }

    if (has_right) {
        display_tree_recursive(
            root->right,
            buffer,
            capacity,
            next_prefix,
            1,
            0
        );
    }
}

/* =========================================
   AST EVALUATION
   ========================================= */

static int evaluate_ast(
    ASTNode *root,
    Variables vars,
    double *result,
    char *error,
    size_t error_size
) {
    if (!root) {
        snprintf(error, error_size, "Invalid AST node.");
        return 0;
    }

    /* Number */
    if (root->type == NODE_NUMBER) {
        char *end;
        double value = strtod(root->value, &end);

        if (*end != '\0') {
            snprintf(
                error, error_size,
                "Invalid number: %s",
                root->value
            );
            return 0;
        }

        *result = value;
        return 1;
    }

    /* Identifier */
    if (root->type == NODE_IDENTIFIER) {

        if (strcmp(root->value, "moisture") == 0)
            *result = vars.moisture;

        else if (strcmp(root->value, "dry_soil") == 0)
            *result = vars.dry_soil;

        else if (strcmp(root->value, "soil_wet") == 0)
            *result = vars.soil_wet;

        else {
            snprintf(
                error, error_size,
                "Unknown variable: %s",
                root->value
            );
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
                root->right, vars,
                &right, error, error_size
            ))
            return 0;

        *result = (right == 0) ? 1 : 0;
        return 1;
    }

    /* Binary operators */
    if (root->left == NULL || root->right == NULL) {
        snprintf(error, error_size, "Invalid binary operator.");
        return 0;
    }

    double left;
    double right;

    if (!evaluate_ast(
            root->left, vars,
            &left, error, error_size
        ))
        return 0;

    if (!evaluate_ast(
            root->right, vars,
            &right, error, error_size
        ))
        return 0;

    if (strcmp(root->value, "<") == 0)
        *result = left < right;

    else if (strcmp(root->value, ">") == 0)
        *result = left > right;

    else if (strcmp(root->value, "==") == 0)
        *result = left == right;

    else if (strcmp(root->value, "&&") == 0)
        *result = (left != 0 && right != 0);

    else if (strcmp(root->value, "||") == 0)
        *result = (left != 0 || right != 0);

    else {
        snprintf(
            error, error_size,
            "Unsupported operator: %s",
            root->value
        );
        return 0;
    }

    return 1;
}

/* =========================================
   READ NUMERIC INPUT
   ========================================= */

static int read_number(HWND control, double *value) {

    char text[64];

    GetWindowTextA(control, text, sizeof(text));

    if (text[0] == '\0')
        return 0;

    char *end;
    double number = strtod(text, &end);

    while (isspace((unsigned char)*end))
        end++;

    if (end == text || *end != '\0')
        return 0;

    *value = number;
    return 1;
}

/* =========================================
   GRAPHICAL AST: LEAF COUNT
   ========================================= */

static int count_leaves(ASTNode *root) {

    if (!root)
        return 0;

    if (!root->left && !root->right)
        return 1;

    return count_leaves(root->left) +
           count_leaves(root->right);
}

/* =========================================
   GRAPHICAL AST: DRAW CONNECTIONS
   ========================================= */

#define AST_NODE_WIDTH  100
#define AST_NODE_HEIGHT 44
#define AST_LEVEL_GAP   105
#define AST_LEAF_GAP    145

static void draw_ast_node(
    HDC hdc,
    ASTNode *root,
    int left,
    int right,
    int y,
    HFONT font
) {
    if (!root)
        return;

    int center = (left + right) / 2;

    int child_y = y + AST_LEVEL_GAP;

    int left_leaves = count_leaves(root->left);
    int right_leaves = count_leaves(root->right);
    int total_leaves = left_leaves + right_leaves;

    HPEN line_pen = CreatePen(PS_SOLID, 2, RGB(90, 110, 125));
    HPEN old_pen = (HPEN)SelectObject(hdc, line_pen);

    HBRUSH old_brush = (HBRUSH)SelectObject(
        hdc,
        GetStockObject(NULL_BRUSH)
    );

    /* Draw left child connection */
    if (root->left && total_leaves > 0) {

        int split = left +
            (int)(((double)(right - left) *
                   left_leaves) / total_leaves);

        int child_center = (left + split) / 2;

        MoveToEx(
            hdc,
            center,
            y + AST_NODE_HEIGHT / 2,
            NULL
        );

        LineTo(
            hdc,
            child_center,
            child_y - AST_NODE_HEIGHT / 2
        );

        draw_ast_node(
            hdc,
            root->left,
            left,
            split,
            child_y,
            font
        );
    }

    /* Draw right child connection */
    if (root->right && total_leaves > 0) {

        int split = left +
            (int)(((double)(right - left) *
                   left_leaves) / total_leaves);

        int child_left = root->left ? split : left;
        int child_right = right;

        int child_center = (child_left + child_right) / 2;

        MoveToEx(
            hdc,
            center,
            y + AST_NODE_HEIGHT / 2,
            NULL
        );

        LineTo(
            hdc,
            child_center,
            child_y - AST_NODE_HEIGHT / 2
        );

        draw_ast_node(
            hdc,
            root->right,
            child_left,
            child_right,
            child_y,
            font
        );
    }

    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(line_pen);

    /* Draw current node */
    RECT node_rect = {
        center - AST_NODE_WIDTH / 2,
        y - AST_NODE_HEIGHT / 2,
        center + AST_NODE_WIDTH / 2,
        y + AST_NODE_HEIGHT / 2
    };

    HBRUSH node_brush = CreateSolidBrush(
        root->type == NODE_OPERATOR
            ? RGB(213, 235, 255)
            : RGB(220, 242, 220)
    );

    HPEN node_pen = CreatePen(
        PS_SOLID,
        2,
        root->type == NODE_OPERATOR
            ? RGB(35, 105, 175)
            : RGB(50, 130, 75)
    );

    HBRUSH old_node_brush = (HBRUSH)SelectObject(
        hdc, node_brush
    );

    HPEN old_node_pen = (HPEN)SelectObject(
        hdc, node_pen
    );

    RoundRect(
        hdc,
        node_rect.left,
        node_rect.top,
        node_rect.right,
        node_rect.bottom,
        12,
        12
    );

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(25, 35, 45));

    HFONT old_font = (HFONT)SelectObject(hdc, font);

    DrawTextA(
        hdc,
        root->value,
        -1,
        &node_rect,
        DT_CENTER | DT_VCENTER | DT_SINGLELINE
    );

    SelectObject(hdc, old_font);
    SelectObject(hdc, old_node_brush);
    SelectObject(hdc, old_node_pen);

    DeleteObject(node_brush);
    DeleteObject(node_pen);
}

/* =========================================
   GRAPHICAL AST WINDOW PROCEDURE
   ========================================= */

static LRESULT CALLBACK ASTWindowProcedure(
    HWND hwnd,
    UINT message,
    WPARAM wParam,
    LPARAM lParam
) {
    (void)wParam;
    (void)lParam;

    switch (message) {

        case WM_PAINT: {

            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);

            RECT client;
            GetClientRect(hwnd, &client);

            FillRect(
                hdc,
                &client,
                (HBRUSH)(COLOR_WINDOW + 1)
            );

            if (!g_ast_root) {

                SetTextColor(hdc, RGB(100, 100, 100));

                DrawTextA(
                    hdc,
                    "No AST available. Evaluate an expression first.",
                    -1,
                    &client,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE
                );

            } else {

                int leaves = count_leaves(g_ast_root);

                int required_width =
                    leaves * AST_LEAF_GAP + 80;

                int drawing_width =
                    client.right - client.left;

                if (drawing_width < required_width)
                    drawing_width = required_width;

                int start_x =
                    (drawing_width - required_width) / 2 + 40;

                int end_x =
                    start_x + leaves * AST_LEAF_GAP;

                HFONT font = CreateFontA(
                    18, 0, 0, 0,
                    FW_BOLD,
                    FALSE, FALSE, FALSE,
                    DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS,
                    CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_SWISS,
                    "Segoe UI"
                );

                draw_ast_node(
                    hdc,
                    g_ast_root,
                    start_x,
                    end_x,
                    75,
                    font
                );

                DeleteObject(font);
            }

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            hAstWindow = NULL;
            return 0;

        default:
            return DefWindowProcA(
                hwnd, message, wParam, lParam
            );
    }
}

/* =========================================
   OPEN GRAPHICAL AST WINDOW
   ========================================= */

static void open_ast_window(HWND parent) {

    if (!g_ast_root) {
        MessageBoxA(
            parent,
            "Please evaluate an expression first.",
            "AST Not Available",
            MB_OK | MB_ICONINFORMATION
        );
        return;
    }

    if (hAstWindow && IsWindow(hAstWindow)) {
        InvalidateRect(hAstWindow, NULL, TRUE);
        ShowWindow(hAstWindow, SW_SHOW);
        SetForegroundWindow(hAstWindow);
        return;
    }

    int leaves = count_leaves(g_ast_root);
    int width = leaves * AST_LEAF_GAP + 180;

    if (width < 850)
        width = 850;

    int height = ast_height(g_ast_root) * AST_LEVEL_GAP + 180;

    if (height < 500)
        height = 500;

    hAstWindow = CreateWindowExA(
        WS_EX_APPWINDOW,
        "MoistureASTWindow",
        "Task 1 - Graphical Abstract Syntax Tree",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        width,
        height,
        parent,
        NULL,
        g_instance,
        NULL
    );

    if (!hAstWindow) {
        MessageBoxA(
            parent,
            "Could not open the AST window.",
            "Window Error",
            MB_OK | MB_ICONERROR
        );
        return;
    }

    ShowWindow(hAstWindow, SW_SHOW);
    UpdateWindow(hAstWindow);
}

/* =========================================
   RUN COMPLETE COMPILATION
   ========================================= */

static void run_evaluation(HWND hwnd) {

    char expression[512];
    char error[256] = "";

    double moisture;
    double dry_soil;
    double soil_wet;

    GetWindowTextA(
        hExpression,
        expression,
        sizeof(expression)
    );

    if (expression[0] == '\0') {
        MessageBoxA(
            hwnd,
            "Please enter an expression.",
            "Input Error",
            MB_OK | MB_ICONWARNING
        );
        return;
    }

    if (!read_number(hMoisture, &moisture) ||
        moisture < 0 || moisture > 100) {

        MessageBoxA(
            hwnd,
            "Moisture must be a number between 0 and 100.",
            "Input Error",
            MB_OK | MB_ICONWARNING
        );
        return;
    }

    if (!read_number(hDrySoil, &dry_soil) ||
        (dry_soil != 0 && dry_soil != 1)) {

        MessageBoxA(
            hwnd,
            "Dry Soil must be 0 or 1.",
            "Input Error",
            MB_OK | MB_ICONWARNING
        );
        return;
    }

    if (!read_number(hSoilWet, &soil_wet) ||
        (soil_wet != 0 && soil_wet != 1)) {

        MessageBoxA(
            hwnd,
            "Soil Wet must be 0 or 1.",
            "Input Error",
            MB_OK | MB_ICONWARNING
        );
        return;
    }

    /* Parse expression */
    ASTNode *root = parse_expression(
        expression,
        error,
        sizeof(error)
    );

    if (!root) {

        if (error[0] == '\0')
            strcpy(error, "Invalid expression.");

        SetWindowTextA(hOutput, error);

        MessageBoxA(
            hwnd,
            error,
            "Parser Error",
            MB_OK | MB_ICONERROR
        );

        return;
    }

    Variables vars = {
        moisture,
        dry_soil,
        soil_wet
    };

    double result = 0;

    /* Evaluate expression */
    if (!evaluate_ast(
            root, vars,
            &result, error, sizeof(error)
        )) {

        SetWindowTextA(hOutput, error);

        MessageBoxA(
            hwnd,
            error,
            "Evaluation Error",
            MB_OK | MB_ICONERROR
        );

        ast_destroy(root);
        return;
    }

    /* Traversals */
    char preorder[2048] = "";
    char inorder[2048] = "";
    char postorder[2048] = "";

    display_preorder(root, preorder, sizeof(preorder));
    display_inorder(root, inorder, sizeof(inorder));
    display_postorder(root, postorder, sizeof(postorder));

    /* Text tree */
    char tree[4096] = "";

    display_tree_recursive(
        root,
        tree,
        sizeof(tree),
        "",
        1,
        1
    );

    /* Three-address code */
    char tac[4096] = "";

    if (!codegen_tac(root, tac, sizeof(tac))) {
        SetWindowTextA(
            hOutput,
            "Failed to generate Three-Address Code."
        );

        ast_destroy(root);
        return;
    }

    /* Virtual machine instructions */
    char vm[4096] = "";

    if (!codegen_vm(root, vm, sizeof(vm))) {
        SetWindowTextA(
            hOutput,
            "Failed to generate VM instructions."
        );

        ast_destroy(root);
        return;
    }

    /* Statistics */
    int nodes = ast_count_nodes(root);
    int height = ast_height(root);

    /* Final output */
    char output[20000] = "";

    append_text(
        output, sizeof(output),
        "========== IRRIGATION COMPILER ==========\r\n\r\n"
    );

    append_text(
        output, sizeof(output),
        "EXPRESSION:\r\n%s\r\n\r\n",
        expression
    );

    append_text(
        output, sizeof(output),
        "========== VARIABLE VALUES ==========\r\n\r\n"
        "Moisture = %.2f\r\n"
        "Dry Soil = %.0f\r\n"
        "Soil Wet = %.0f\r\n\r\n",
        moisture, dry_soil, soil_wet
    );

    append_text(
        output, sizeof(output),
        "========== AST TRAVERSALS ==========\r\n\r\n"
    );

    append_text(
        output, sizeof(output),
        "PRE-ORDER:\r\n%s\r\n\r\n",
        preorder
    );

    append_text(
        output, sizeof(output),
        "IN-ORDER:\r\n%s\r\n\r\n",
        inorder
    );

    append_text(
        output, sizeof(output),
        "POST-ORDER:\r\n%s\r\n\r\n",
        postorder
    );

    append_text(
        output, sizeof(output),
        "========== AST TREE VISUALIZATION ==========\r\n\r\n"
        "%s\r\n",
        tree
    );

    append_text(
        output, sizeof(output),
        "========== TREE STATISTICS ==========\r\n\r\n"
        "Total Nodes: %d\r\n"
        "Tree Height: %d\r\n\r\n",
        nodes, height
    );

    append_text(
        output, sizeof(output),
        "========== THREE-ADDRESS CODE ==========\r\n\r\n"
        "%s\r\n\r\n",
        tac
    );

    append_text(
        output, sizeof(output),
        "========== VIRTUAL MACHINE CODE ==========\r\n\r\n"
        "%s\r\n\r\n",
        vm
    );

    append_text(
        output, sizeof(output),
        "========== EVALUATION RESULT ==========\r\n\r\n"
        "Result: %.0f\r\n"
        "Irrigation Needed: %s\r\n",
        result,
        result != 0 ? "TRUE (1)" : "FALSE (0)"
    );

    SetWindowTextA(hOutput, output);

    /*
       Retain the AST for the graphical window.
       Destroy the previous tree only after the new
       expression has been successfully processed.
    */

    if (g_ast_root)
        ast_destroy(g_ast_root);

    g_ast_root = root;

    if (hAstWindow && IsWindow(hAstWindow))
        InvalidateRect(hAstWindow, NULL, TRUE);
}

/* =========================================
   CREATE MAIN GUI CONTROLS
   ========================================= */

static void create_controls(
    HWND hwnd,
    HINSTANCE instance
) {

    CreateWindowA(
        "STATIC",
        "MOISTURE RULE COMPILER",
        WS_VISIBLE | WS_CHILD,
        25, 15, 600, 35,
        hwnd, NULL, instance, NULL
    );

    CreateWindowA(
        "STATIC",
        "Irrigation Expression:",
        WS_VISIBLE | WS_CHILD,
        25, 65, 200, 25,
        hwnd, NULL, instance, NULL
    );

    hExpression = CreateWindowA(
        "EDIT",
        "(moisture < 35 || dry_soil == 1) && !soil_wet",
        WS_VISIBLE | WS_CHILD | WS_BORDER |
        ES_AUTOHSCROLL,
        25, 90, 1000, 32,
        hwnd, (HMENU)ID_EXPRESSION,
        instance, NULL
    );

    CreateWindowA(
        "STATIC",
        "Moisture (0-100):",
        WS_VISIBLE | WS_CHILD,
        25, 145, 160, 25,
        hwnd, NULL, instance, NULL
    );

    hMoisture = CreateWindowA(
        "EDIT",
        "32",
        WS_VISIBLE | WS_CHILD | WS_BORDER |
        ES_AUTOHSCROLL,
        25, 170, 180, 32,
        hwnd, (HMENU)ID_MOISTURE,
        instance, NULL
    );

    CreateWindowA(
        "STATIC",
        "Dry Soil (0 or 1):",
        WS_VISIBLE | WS_CHILD,
        240, 145, 160, 25,
        hwnd, NULL, instance, NULL
    );

    hDrySoil = CreateWindowA(
        "EDIT",
        "0",
        WS_VISIBLE | WS_CHILD | WS_BORDER |
        ES_AUTOHSCROLL,
        240, 170, 180, 32,
        hwnd, (HMENU)ID_DRY_SOIL,
        instance, NULL
    );

    CreateWindowA(
        "STATIC",
        "Soil Wet (0 or 1):",
        WS_VISIBLE | WS_CHILD,
        455, 145, 160, 25,
        hwnd, NULL, instance, NULL
    );

    hSoilWet = CreateWindowA(
        "EDIT",
        "0",
        WS_VISIBLE | WS_CHILD | WS_BORDER |
        ES_AUTOHSCROLL,
        455, 170, 180, 32,
        hwnd, (HMENU)ID_SOIL_WET,
        instance, NULL
    );

    CreateWindowA(
        "BUTTON",
        "EVALUATE IRRIGATION RULE",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        25, 225, 700, 42,
        hwnd, (HMENU)ID_EVALUATE,
        instance, NULL
    );

    CreateWindowA(
        "BUTTON",
        "VIEW GRAPHICAL AST",
        WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
        745, 225, 280, 42,
        hwnd, (HMENU)ID_VIEW_AST,
        instance, NULL
    );

    CreateWindowA(
        "STATIC",
        "COMPILER OUTPUT",
        WS_VISIBLE | WS_CHILD,
        25, 285, 300, 25,
        hwnd, NULL, instance, NULL
    );

    hOutput = CreateWindowA(
        "EDIT",
        "Enter an expression and click EVALUATE.",
        WS_VISIBLE | WS_CHILD | WS_BORDER |
        ES_MULTILINE | ES_AUTOVSCROLL |
        ES_AUTOHSCROLL | ES_READONLY |
        WS_VSCROLL | WS_HSCROLL,
        25, 315, 1000, 550,
        hwnd, (HMENU)ID_OUTPUT,
        instance, NULL
    );

    HFONT output_font = CreateFontA(
        17, 0, 0, 0, FW_NORMAL,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY,
        FIXED_PITCH | FF_MODERN,
        "Consolas"
    );

    SendMessageA(
        hOutput,
        WM_SETFONT,
        (WPARAM)output_font,
        TRUE
    );
}

/* =========================================
   MAIN WINDOW PROCEDURE
   ========================================= */

static LRESULT CALLBACK WindowProcedure(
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

            if (LOWORD(wParam) == ID_EVALUATE &&
                HIWORD(wParam) == BN_CLICKED) {

                run_evaluation(hwnd);
                return 0;
            }

            if (LOWORD(wParam) == ID_VIEW_AST &&
                HIWORD(wParam) == BN_CLICKED) {

                open_ast_window(hwnd);
                return 0;
            }

            return 0;

        case WM_DESTROY:

            if (g_ast_root) {
                ast_destroy(g_ast_root);
                g_ast_root = NULL;
            }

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

    g_instance = hInstance;

    /* Register main window class */
    const char CLASS_NAME[] = "MoistureCompilerWindow";

    WNDCLASSA wc = {0};

    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    if (!RegisterClassA(&wc)) {

        MessageBoxA(
            NULL,
            "Main window registration failed.",
            "Application Error",
            MB_OK | MB_ICONERROR
        );

        return 1;
    }

    /* Register graphical AST window class */
    const char AST_CLASS_NAME[] = "MoistureASTWindow";

    WNDCLASSA ast_wc = {0};

    ast_wc.lpfnWndProc = ASTWindowProcedure;
    ast_wc.hInstance = hInstance;
    ast_wc.lpszClassName = AST_CLASS_NAME;
    ast_wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    ast_wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    if (!RegisterClassA(&ast_wc)) {

        MessageBoxA(
            NULL,
            "AST window registration failed.",
            "Application Error",
            MB_OK | MB_ICONERROR
        );

        return 1;
    }

    /* Create main application window */
    HWND hwnd = CreateWindowExA(
        0,
        CLASS_NAME,
        "Task 1 - Moisture Rule Compiler",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        1100,
        950,
        NULL,
        NULL,
        hInstance,
        NULL
    );

    if (!hwnd) {

        MessageBoxA(
            NULL,
            "Main window creation failed.",
            "Application Error",
            MB_OK | MB_ICONERROR
        );

        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    /* Windows message loop */
    MSG msg = {0};

    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    return (int)msg.wParam;
}
