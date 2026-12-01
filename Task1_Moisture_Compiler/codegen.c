#include "codegen.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================ bounded text output ======================== */

typedef struct {
    char  *buf;
    size_t cap;
    size_t len;
    int    truncated;
} Out;

static void out_init(Out *o, char *buf, size_t cap)
{
    o->buf = buf;
    o->cap = cap;
    o->len = 0;
    o->truncated = 0;
    if (cap > 0) buf[0] = '\0';
}

static void out_printf(Out *o, const char *fmt, ...)
{
    va_list ap;
    int n;

    if (o->cap == 0) { o->truncated = 1; return; }
    va_start(ap, fmt);
    n = vsnprintf(o->buf + o->len, o->cap - o->len, fmt, ap);
    va_end(ap);
    if (n < 0) { o->truncated = 1; return; }
    if ((size_t)n >= o->cap - o->len) {          /* did not fit */
        o->len = o->cap - 1;
        o->truncated = 1;
    } else {
        o->len += (size_t)n;
    }
}

/* ================================== TAC ================================== */

typedef struct {
    Out       *out;
    const Env *env;
    int        next_temp;
} TacCtx;

/* Text of a leaf: "40", "moisture", or "moisture(32)" when its value is known. */
static void leaf_text(const AstNode *n, const Env *env, char *out, size_t size)
{
    if (n->kind == NODE_NUMBER) {
        snprintf(out, size, "%d", n->value);
    } else {
        int i = env ? env_index_of(n->name) : -1;
        if (i >= 0 && env->is_set[i]) snprintf(out, size, "%s(%d)", n->name, env->value[i]);
        else                          snprintf(out, size, "%s", n->name);
    }
}

/* Post-order walk. Writes into `result` the operand that stands for node n:
 * the leaf text itself, or the temporary ("t3") that holds the node's value. */
static void tac_rec(TacCtx *c, const AstNode *n, char *result, size_t rsize)
{
    char l[64], r[64];
    int t;

    switch (n->kind) {
    case NODE_NUMBER:
    case NODE_COND:
        leaf_text(n, c->env, result, rsize);
        return;

    case NODE_NOT:
        tac_rec(c, n->left, l, sizeof l);
        t = ++c->next_temp;
        out_printf(c->out, "t%d = ! %s\n", t, l);
        snprintf(result, rsize, "t%d", t);
        return;

    case NODE_BINOP:
        tac_rec(c, n->left, l, sizeof l);        /* left subtree first  */
        tac_rec(c, n->right, r, sizeof r);       /* then the right one  */
        t = ++c->next_temp;
        out_printf(c->out, "t%d = %s %s %s\n", t, l, ast_binop_text(n->op), r);
        snprintf(result, rsize, "t%d", t);
        return;
    }
}

static void tac_into(Out *o, const AstNode *root, const Env *env)
{
    TacCtx c;
    char res[64];

    if (!root) return;
    c.out = o;
    c.env = env;
    c.next_temp = 0;

    tac_rec(&c, root, res, sizeof res);
    if (root->kind == NODE_NUMBER || root->kind == NODE_COND) {
        /* a rule that is a single leaf still needs a temporary to return */
        out_printf(o, "t%d = %s\n", ++c.next_temp, res);
        snprintf(res, sizeof res, "t%d", c.next_temp);
    }
    out_printf(o, "RESULT %s\n", res);
}

int codegen_tac(const AstNode *root, const Env *env, char *buf, size_t size)
{
    Out o;
    out_init(&o, buf, size);
    tac_into(&o, root, env);
    return !o.truncated;
}

/* ================================ VM program ============================= */

static VmOp cmp_op(BinOp op)
{
    switch (op) {
    case OP_AND: return VM_AND_COND;
    case OP_OR:  return VM_OR_COND;
    case OP_LT:  return VM_CMP_LT;
    case OP_GT:  return VM_CMP_GT;
    case OP_LE:  return VM_CMP_LE;
    case OP_GE:  return VM_CMP_GE;
    case OP_EQ:  return VM_CMP_EQ;
    case OP_NE:  return VM_CMP_NE;
    }
    return VM_HALT; /* unreachable */
}

/* Post-order: operands first, then the operator. Exactly one instruction per node. */
static void gen_rec(const AstNode *n, VmInstr *code, int *count)
{
    VmInstr *ins;

    switch (n->kind) {
    case NODE_NUMBER:
        ins = &code[(*count)++];
        ins->op = VM_PUSH_VAL;
        ins->value = n->value;
        return;
    case NODE_COND:
        ins = &code[(*count)++];
        ins->op = VM_LOAD_COND;
        strncpy(ins->name, n->name, AST_NAME_LEN);
        ins->name[AST_NAME_LEN] = '\0';
        return;
    case NODE_NOT:
        gen_rec(n->left, code, count);
        code[(*count)++].op = VM_NOT_COND;
        return;
    case NODE_BINOP:
        gen_rec(n->left, code, count);
        gen_rec(n->right, code, count);
        code[(*count)++].op = cmp_op(n->op);
        return;
    }
}

int codegen_vm(const AstNode *root, VmProgram *prog, Error *err)
{
    int nodes, count = 0;

    err_clear(err);
    if (!prog) return 0;
    prog->code = NULL;
    prog->count = 0;

    if (!root) {
        err_set(err, ERR_EMPTY_INPUT, -1, "Nothing to generate code for: compile a rule first");
        return 0;
    }
    nodes = ast_count_nodes(root);
    prog->code = (VmInstr *)calloc((size_t)nodes + 1, sizeof(VmInstr)); /* nodes + HALT */
    if (!prog->code) {
        err_set(err, ERR_OUT_OF_MEMORY, -1, "Out of memory while generating code");
        return 0;
    }
    gen_rec(root, prog->code, &count);
    prog->code[count++].op = VM_HALT;
    prog->count = count;
    return 1;
}

void vm_program_free(VmProgram *prog)
{
    if (!prog) return;
    free(prog->code);
    prog->code = NULL;
    prog->count = 0;
}

/* ============================== VM listing =============================== */

static const char *mnemonic(VmOp op)
{
    switch (op) {
    case VM_LOAD_COND: return "LOAD_COND";
    case VM_PUSH_VAL:  return "PUSH_VAL";
    case VM_CMP_LT:    return "CMP_LT";
    case VM_CMP_GT:    return "CMP_GT";
    case VM_CMP_LE:    return "CMP_LE";
    case VM_CMP_GE:    return "CMP_GE";
    case VM_CMP_EQ:    return "CMP_EQ";
    case VM_CMP_NE:    return "CMP_NE";
    case VM_AND_COND:  return "AND_COND";
    case VM_OR_COND:   return "OR_COND";
    case VM_NOT_COND:  return "NOT_COND";
    case VM_HALT:      return "HALT";
    }
    return "?";
}

static void vm_text_into(Out *o, const VmProgram *prog, const Env *env)
{
    int pc;
    if (!prog || !prog->code) return;

    for (pc = 0; pc < prog->count; pc++) {
        const VmInstr *ins = &prog->code[pc];
        if (ins->op == VM_LOAD_COND) {
            int i = env ? env_index_of(ins->name) : -1;
            if (i >= 0 && env->is_set[i])
                out_printf(o, "LOAD_COND %s [%d]\n", ins->name, env->value[i]);
            else
                out_printf(o, "LOAD_COND %s\n", ins->name);
        } else if (ins->op == VM_PUSH_VAL) {
            out_printf(o, "PUSH_VAL %d\n", ins->value);
        } else {
            out_printf(o, "%s\n", mnemonic(ins->op));
        }
    }
}

int codegen_vm_text(const VmProgram *prog, const Env *env, char *buf, size_t size)
{
    Out o;
    out_init(&o, buf, size);
    vm_text_into(&o, prog, env);
    return !o.truncated;
}

int codegen_listing(const AstNode *root, const Env *env,
                    char *buf, size_t size, Error *err)
{
    Out o;
    VmProgram prog;

    out_init(&o, buf, size);
    if (!codegen_vm(root, &prog, err)) return 0;
    tac_into(&o, root, env);
    vm_text_into(&o, &prog, env);
    vm_program_free(&prog);
    return !o.truncated;
}

/* ================================= VM run ================================ */

int vm_run(const VmProgram *prog, const Env *env, int *result, Error *err)
{
    int *stack;
    int sp = 0, pc, ok = 0;

    err_clear(err);
    if (!prog || !prog->code || prog->count < 1 || !env) {
        err_set(err, ERR_VM_FAULT, -1, "VM fault: empty program");
        return 0;
    }
    stack = (int *)malloc((size_t)prog->count * sizeof(int)); /* depth <= #instructions */
    if (!stack) {
        err_set(err, ERR_OUT_OF_MEMORY, -1, "Out of memory in the VM");
        return 0;
    }

    for (pc = 0; pc < prog->count; pc++) {
        const VmInstr *ins = &prog->code[pc];
        int l, r;

        if (ins->op == VM_HALT) { ok = 1; break; }

        if (ins->op == VM_LOAD_COND || ins->op == VM_PUSH_VAL) {
            int v;
            if (sp >= prog->count) {
                err_set(err, ERR_VM_FAULT, pc, "VM fault: stack overflow at instruction %d", pc + 1);
                goto fail;
            }
            if (ins->op == VM_LOAD_COND) {
                if (!env_get(env, ins->name, &v, err)) goto fail; /* unbound / missing */
            } else {
                v = ins->value;
            }
            stack[sp++] = v;
            continue;
        }

        if (ins->op == VM_NOT_COND) {
            if (sp < 1) {
                err_set(err, ERR_VM_FAULT, pc, "VM fault: stack underflow at instruction %d", pc + 1);
                goto fail;
            }
            stack[sp - 1] = !stack[sp - 1];
            continue;
        }

        /* every remaining instruction is binary: pop r, pop l, push result */
        if (sp < 2) {
            err_set(err, ERR_VM_FAULT, pc, "VM fault: stack underflow at instruction %d", pc + 1);
            goto fail;
        }
        r = stack[--sp];
        l = stack[--sp];
        switch (ins->op) {
        case VM_CMP_LT:   stack[sp++] = l <  r; break;
        case VM_CMP_GT:   stack[sp++] = l >  r; break;
        case VM_CMP_LE:   stack[sp++] = l <= r; break;
        case VM_CMP_GE:   stack[sp++] = l >= r; break;
        case VM_CMP_EQ:   stack[sp++] = l == r; break;
        case VM_CMP_NE:   stack[sp++] = l != r; break;
        case VM_AND_COND: stack[sp++] = (l != 0) && (r != 0); break;
        case VM_OR_COND:  stack[sp++] = (l != 0) || (r != 0); break;
        default:
            err_set(err, ERR_VM_FAULT, pc, "VM fault: unknown instruction %d", pc + 1);
            goto fail;
        }
    }

    if (!ok) {
        err_set(err, ERR_VM_FAULT, -1, "VM fault: program ended without HALT");
        goto fail;
    }
    if (sp != 1) {
        err_set(err, ERR_VM_FAULT, -1,
                "VM fault: the stack holds %d values at HALT (expected 1)", sp);
        goto fail;
    }
    if (result) *result = stack[0] != 0;
    free(stack);
    return 1;

fail:
    free(stack);
    return 0;
}