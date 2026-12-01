#ifndef CODEGEN_H
#define CODEGEN_H

#include <stddef.h>
#include "ast.h"
#include "env.h"
#include "errors.h"

/* Code generation from the AST. Two outputs, both made by a post-order walk:
 *
 *  1. TAC (three-address code): one temporary per operator node.
 *         t1 = moisture(32) < 40
 *         t2 = dry_soil(1) == 1
 *         t3 = t1 && t2
 *         RESULT t3
 *     Leaves (names, numbers) are written inline. When an Env with a value for
 *     a name is given, the value is shown in brackets after the name.
 *
 *  2. Stack-VM program: one instruction per tree node, plus HALT.
 *         LOAD_COND moisture [32]    push the value of a condition
 *         PUSH_VAL 40                push a constant
 *         CMP_LT                     pop r, pop l, push (l < r)
 *         ...
 *         AND_COND / OR_COND         pop two, push the logical result
 *         NOT_COND                   pop one, push its logical negation
 *         HALT                       stop; the stack must hold the result
 *
 * Time and space are O(n) in the number of tree nodes for both outputs.
 * Text output uses '\n' line endings (the UI converts to "\r\n").
 */

typedef enum {
    VM_LOAD_COND, VM_PUSH_VAL,
    VM_CMP_LT, VM_CMP_GT, VM_CMP_LE, VM_CMP_GE, VM_CMP_EQ, VM_CMP_NE,
    VM_AND_COND, VM_OR_COND, VM_NOT_COND,
    VM_HALT
} VmOp;

typedef struct {
    VmOp op;
    char name[AST_NAME_LEN + 1];   /* VM_LOAD_COND: condition name */
    int  value;                    /* VM_PUSH_VAL: the constant    */
} VmInstr;

typedef struct {
    VmInstr *code;                 /* heap array, free with vm_program_free() */
    int      count;
} VmProgram;

/* Builds the VM program for a tree. Returns 1 on success, 0 on error
 * (ERR_OUT_OF_MEMORY or ERR_EMPTY_INPUT for a NULL tree). */
int  codegen_vm(const AstNode *root, VmProgram *prog, Error *err);
void vm_program_free(VmProgram *prog);          /* safe on an empty program */

/* Runs a program against env. LOAD_COND uses env_get, so an unknown name or a
 * missing value is reported (ERR_UNBOUND_NAME / ERR_MISSING_VALUE). A
 * malformed program (stack underflow or overflow, no HALT, wrong stack depth
 * at HALT) gives ERR_VM_FAULT; the VM never crashes on bad input.
 * *result is normalised to 0 or 1. Returns 1 on success. */
int  vm_run(const VmProgram *prog, const Env *env, int *result, Error *err);

/* Text outputs. env may be NULL (no values shown). Each returns 1 if all text
 * fitted in buf (always NUL-terminated), 0 if it was truncated. */
int  codegen_tac(const AstNode *root, const Env *env, char *buf, size_t size);
int  codegen_vm_text(const VmProgram *prog, const Env *env, char *buf, size_t size);

/* TAC followed by the VM listing: what the "TAC _ Stack VM Output" pane shows.
 * Returns 1 on success, 0 on error (*err set) or truncation (*err stays clear
 * when only truncated, so check err_ok() to tell them apart). */
int  codegen_listing(const AstNode *root, const Env *env,
                     char *buf, size_t size, Error *err);

#endif /* CODEGEN_H */