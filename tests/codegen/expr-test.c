/**
 * File: test_expr.c
 * Description: hand-built AST test for expression codegen (bin/un ops,
 *              INT2FLOAT, var refs, string concat, relational ops).
 *
 * AI-generated (Claude Opus 5.5). Prompt: "can you make a similar test like
 * this to test the expressions?" (+ my existing string-literal AST test)
 *
 * Every case is generated as:
 *     val rN = <expr>
 *     print(rN)
 *     print("\n")
 * so the output can be diffed against test_expr.expected once the print
 * builtin works. NOTE: print() of a Boolean is not legal base IFJ26, but
 * WRITE prints bools as true/false, so it's fine for testing the codegen.
 *
 * Usage:
 *     ./test_expr > t.code && ic26int t.code > got.out
 *     diff got.out test_expr.expected
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "codegen.h"

// ---------- node builders ----------

static AstNode_t *mk(AstNodeKind_t kind, DataType_t type) {
    AstNode_t *n = ast_new_node(kind, 0, 0);
    n->type = type;
    return n;
}

static AstNode_t *lit_int(int v) {
    AstNode_t *n = mk(AST_LIT_INT, DT_INT);
    n->data.literal.int_val = v;
    return n;
}

static AstNode_t *lit_dbl(double v) {
    AstNode_t *n = mk(AST_LIT_DOUBLE, DT_DOUBLE);
    n->data.literal.double_val = v;
    return n;
}

static AstNode_t *lit_str(const char *s) {
    AstNode_t *n = mk(AST_LIT_STRING, DT_STRING);
    n->data.literal.str_val = (char *)s;
    return n;
}

static AstNode_t *var(const char *cg_name, DataType_t type) {
    AstNode_t *n = mk(AST_VAR_REF, type);
    n->data.var_reference.name = (char *)cg_name;
    n->data.var_reference.cg_name = (char *)cg_name;
    return n;
}

static AstNode_t *bin(TokenType_t op, AstNode_t *l, AstNode_t *r, DataType_t type) {
    AstNode_t *n = mk(AST_BIN_OP, type);
    n->data.expr.op = op;
    n->data.expr.left = l;
    n->data.expr.right = r;
    return n;
}

// unary minus; result type = operand type
static AstNode_t *neg(AstNode_t *e) {
    AstNode_t *n = mk(AST_UN_OP, e->type);
    n->data.expr.op = T_SUB;
    n->data.expr.left = e;
    n->data.expr.right = NULL;
    return n;
}

static AstNode_t *i2f(AstNode_t *e) {
    AstNode_t *n = mk(AST_INT2FLOAT, DT_DOUBLE);
    n->data.conv.operand = e;
    return n;
}

static AstNode_t *decl(const char *cg_name, AstNode_t *init) {
    AstNode_t *n = mk(AST_DECL, DT_UNIT);
    n->data.decl.name = (char *)cg_name;
    n->data.decl.cg_name = (char *)cg_name;
    n->data.decl.is_mutable = false;
    n->data.decl.decl_type = init->type;
    n->data.decl.init_expr = init;
    return n;
}

static AstNode_t *call_print(AstNode_t *arg) {
    AstNode_t *n = mk(AST_FUNC_CALL, DT_UNIT);
    n->data.func_call.func_name = "print";
    n->data.func_call.builtin_type = BUILTIN_PRINT;
    ast_list_append(&n->data.func_call.args, arg);
    return n;
}

static void add(AstNode_t *block, AstNode_t *stmt) {
    ast_list_append(&block->data.block.statements, stmt);
}

// val rN = expr; print(rN); print("\n")
static void check(AstNode_t *body, AstNode_t *expr) {
    static int cnt = 0;
    char *name = malloc(16);
    if (!name) exit(99);
    snprintf(name, 16, "r%d", ++cnt);

    add(body, decl(name, expr));
    add(body, call_print(var(name, expr->type)));
    add(body, call_print(lit_str("\n")));
}

// ---------- test program ----------

int main(void) {
    AstNode_t *body = mk(AST_BLOCK, DT_UNIT);

    // val x = 5   (used by var-ref cases)
    add(body, decl("x", lit_int(5)));

    // --- arithmetic, precedence & associativity (encoded in tree shape) ---
    // 1 + 2 * 3                         -> 7
    check(body, bin(T_ADD, lit_int(1), bin(T_MUL, lit_int(2), lit_int(3), DT_INT), DT_INT));
    // (10 - 4) - 3                      -> 3   (left assoc)
    check(body, bin(T_SUB, bin(T_SUB, lit_int(10), lit_int(4), DT_INT), lit_int(3), DT_INT));
    // 7 / 2                             -> 3   (IDIVS)
    check(body, bin(T_DIV, lit_int(7), lit_int(2), DT_INT));
    // -7 / 2                            -> -3  (unary minus + round toward zero)
    check(body, bin(T_DIV, neg(lit_int(7)), lit_int(2), DT_INT));

    // --- doubles & implicit Int->Double ---
    // 1 / 2.0                           -> 0x1p-1     (0.5, DIVS)
    check(body, bin(T_DIV, i2f(lit_int(1)), lit_dbl(2.0), DT_DOUBLE));
    // 2.5 * 4                           -> 0x1.4p+3   (10.0)
    check(body, bin(T_MUL, lit_dbl(2.5), i2f(lit_int(4)), DT_DOUBLE));
    // -(0.0)                            -> -0x0p+0    (negative zero!)
    check(body, neg(lit_dbl(0.0)));

    // --- strings: nested concat + escaping of space, #, backslash ---
    // ("a b" + "#") + "\\"              -> a b#\    .
    check(body, bin(T_ADD, bin(T_ADD, lit_str("a b"), lit_str("#"), DT_STRING),
                    lit_str("\\"), DT_STRING));

    // --- variable references ---
    // x * x - x                         -> 20
    check(body, bin(T_SUB, bin(T_MUL, var("x", DT_INT), var("x", DT_INT), DT_INT),
                    var("x", DT_INT), DT_INT));
    // -x                                -> -5
    check(body, neg(var("x", DT_INT)));

    // --- relational, equal operands (catches < vs <= mixups) ---
    check(body, bin(T_LT,  lit_int(3), lit_int(3), DT_BOOL));   // false
    check(body, bin(T_LE,  lit_int(3), lit_int(3), DT_BOOL));   // true
    check(body, bin(T_GT,  lit_int(3), lit_int(3), DT_BOOL));   // false
    check(body, bin(T_GE,  lit_int(3), lit_int(3), DT_BOOL));   // true
    check(body, bin(T_EQ,  lit_int(3), lit_int(3), DT_BOOL));   // true
    check(body, bin(T_NEQ, lit_int(3), lit_int(3), DT_BOOL));   // false

    // --- relational, mixed types & strings ---
    // 1 == 1.0                          -> true
    check(body, bin(T_EQ, i2f(lit_int(1)), lit_dbl(1.0), DT_BOOL));
    // "abc" < "abd"                     -> true
    check(body, bin(T_LT, lit_str("abc"), lit_str("abd"), DT_BOOL));
    // 1.5 < 2                           -> true
    check(body, bin(T_LT, lit_dbl(1.5), i2f(lit_int(2)), DT_BOOL));

    // @main def run(): Unit
    AstNode_t *fn = mk(AST_FUNCTION, DT_UNIT);
    fn->data.function.name = "run";
    fn->data.function.is_main = true;
    fn->data.function.ret_type = DT_UNIT;
    fn->data.function.body_block = body;

    AstNode_t *prog = mk(AST_PROGRAM, DT_UNIT);
    ast_list_append(&prog->data.program.funcs, fn);

    generate_code(prog);
    return 0;
}