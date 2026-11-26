/**
 *
 * File: test_expression.c
 * Author: Július Kundrát
 * Date: 25.11.26
 * 
 * Description: Unit tests for the precedence expression parser (expression.c).
 *
 * 
 * AI-generated (Claude Opus 5.5). Prompt: "This is my current expression.c, ast.h and token.h,
 * plus the IFJ26 specification so you understand the syntax of the input language and how to
 * create the tokens. Create multiple tests for the expression parser with hand-made mock tokens
 * and a custom get_token function definition. Each test should include some tokens as input,
 * a comment saying what expression it represents, and a part that checks the final AST built
 * by my expression parser. The output of each test should be passed or failed, with a brief
 * message explaining why it failed."
 *
 * context: [expression.c], [ast.h], [token.h], [Specifikace_IFJ26_a_IFJcode26.pdf]
 * 
 * 
 *   - get_token() is MOCKED here: it hands out hand-made tokens from an array,
 *     so lexer.c must NOT be linked into this test binary.
 *   - Every test runs in its own child process (fork), so a crash or an
 *     error_exit() in one test does not stop the others.
 *   - The built AST is serialized into a prefix (Lisp-like) string and compared
 *     with the expected one, e.g.  a + b * c  ->  "(+ a (* b c))".
 *       binary op  : (op left right)
 *       unary minus: (u- operand),   negation: (! operand)
 *       variable   : name,   int: 42,   double: 2.5,   string: "hi",   unit: (),   bool: true / false
 *
 *   - Function calls inside expressions (FUNEXP) are not tested here: is_function_call() is mocked
 *     to always return false, so every T_ID is a variable reference.
 */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/wait.h>

#include "token.h"
#include "ast.h"
#include "lexer.h"
#include "expression.h"
#include "ifj_error.h"

/* ======================================================================= */
/*                          MOCK TOKEN STREAM                              */
/* ======================================================================= */

#define MAX_TOKENS 128

static Token_t g_tokens[MAX_TOKENS];
static int     g_count = 0;
static int     g_pos   = 0;

/* Mock lexer: returns the next prepared token, T_EOF when the array runs out.
 * NOTE: if your lexer.h declares get_token with a different return type
 *       (e.g. int / bool), change this definition to match it. */
void get_token(Token_t *token)
{
    if (g_pos < g_count) {
        *token = g_tokens[g_pos++];
    } else {
        memset(token, 0, sizeof(*token));
        token->type = T_EOF;
        token->token_string = "";
    }
}

/* Mocks for the FUNEXP hooks that expression.c calls from new_id().
 * NOTE: if these are defined in a file you link into this test (not parser.c),
 *       delete these two definitions to avoid "multiple definition" errors. */
bool is_function_call(Token_t *token)          { (void)token; return false; }
AstNode_t *parse_function_call_wrap(Token_t *token) { (void)token; return NULL; }

static void load_tokens(const Token_t *toks, int n)
{
    if (n > MAX_TOKENS) n = MAX_TOKENS;
    for (int i = 0; i < n; i++) {
        g_tokens[i] = toks[i];
        g_tokens[i].pos_y = 1;      // everything on line 1
        g_tokens[i].pos_x = i + 1;  // column = index of token + 1 (unique, easy to check)
    }
    g_count = n;
    g_pos = 0;
}

/* ---------- token builders ---------- */

static Token_t mk(TokenType_t type, const char *str)
{
    Token_t t;
    memset(&t, 0, sizeof(t));
    t.type = type;
    t.token_string = (char *)str;
    t.token_length = (int)strlen(str);
    return t;
}

static Token_t tok_id(const char *name) { return mk(T_ID, name); }
static Token_t tok_int(int v)           { Token_t t = mk(T_INTLIT, "<int>");  t.val.int_val = v;    return t; }
static Token_t tok_dbl(double v)        { Token_t t = mk(T_DLIT,   "<dbl>");  t.val.double_val = v; return t; }
static Token_t tok_str(const char *s)   { Token_t t = mk(T_STRLIT, s);        t.val.str_val = (char *)s; return t; }

#define ID(n)   tok_id(n)
#define INT(v)  tok_int(v)
#define DBL(v)  tok_dbl(v)
#define STR(s)  tok_str(s)
#define ADD     mk(T_ADD, "+")
#define SUB     mk(T_SUB, "-")
#define MUL     mk(T_MUL, "*")
#define DIV     mk(T_DIV, "/")
#define LT      mk(T_LT,  "<")
#define LE      mk(T_LE,  "<=")
#define GT      mk(T_GT,  ">")
#define GE      mk(T_GE,  ">=")
#define EQ      mk(T_EQ,  "==")
#define NEQ     mk(T_NEQ, "!=")
#define NOT     mk(T_NOT, "!")
#define AND     mk(T_AND, "&&")
#define OR      mk(T_OR,  "||")
#define TRUE_   mk(T_TRUE,  "true")
#define FALSE_  mk(T_FALSE, "false")
#define LPAR    mk(T_LPAR, "(")
#define RPAR    mk(T_RPAR, ")")
#define COMMA   mk(T_COMMA, ",")
#define THEN    mk(T_THEN, "then")
#define DO      mk(T_DO, "do")
#define EOL     mk(T_EOL, "\\n")
#define TEOF    mk(T_EOF, "")

#define N(arr) ((int)(sizeof(arr) / sizeof((arr)[0])))

/* ======================================================================= */
/*                          AST SERIALIZER                                 */
/* ======================================================================= */

static const char *op_str(TokenType_t op)
{
    switch (op) {
    case T_ADD: return "+";  case T_SUB: return "-";
    case T_MUL: return "*";  case T_DIV: return "/";
    case T_LT:  return "<";  case T_LE:  return "<=";
    case T_GT:  return ">";  case T_GE:  return ">=";
    case T_EQ:  return "=="; case T_NEQ: return "!=";
    case T_AND: return "&&"; case T_OR:  return "||";
    case T_NOT: return "!";
    default:    return "?op?";
    }
}

static void app(char *buf, size_t cap, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
#include <stdarg.h>
static void app(char *buf, size_t cap, const char *fmt, ...)
{
    size_t len = strlen(buf);
    if (len >= cap - 1) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + len, cap - len, fmt, ap);
    va_end(ap);
}

/* Serializes the tree; structural problems are written into the string as <!...>
 * markers, so they automatically make the comparison fail and show up in the message. */
static void serialize(const AstNode_t *n, char *buf, size_t cap)
{
    if (!n) { app(buf, cap, "<!NULL>"); return; }

    switch (n->kind) {
    case AST_BIN_OP:
        app(buf, cap, "(%s ", op_str(n->data.expr.op));
        serialize(n->data.expr.left, buf, cap);
        app(buf, cap, " ");
        serialize(n->data.expr.right, buf, cap);
        app(buf, cap, ")");
        break;

    case AST_UN_OP:
        // expression.c stores the operand in .right and sets .left = NULL
        if (n->data.expr.op != T_SUB && n->data.expr.op != T_NOT)
            app(buf, cap, "<!unary op is %s>", op_str(n->data.expr.op));
        if (n->data.expr.left != NULL) app(buf, cap, "<!unary has left child>");
        app(buf, cap, n->data.expr.op == T_NOT ? "(! " : "(u- ");
        serialize(n->data.expr.right, buf, cap);
        app(buf, cap, ")");
        break;

    case AST_VAR_REF:
        app(buf, cap, "%s", n->data.var_reference.name ? n->data.var_reference.name : "<!no name>");
        break;

    case AST_LIT_INT:
        app(buf, cap, "%d", n->data.literal.int_val);
        if (n->type != DT_INT) app(buf, cap, "<!type not DT_INT>");
        break;

    case AST_LIT_DOUBLE:
        if (n->type == DT_UNIT) { app(buf, cap, "()"); break; }   // current unit representation
        app(buf, cap, "%g", n->data.literal.double_val);
        if (n->type != DT_DOUBLE) app(buf, cap, "<!type not DT_DOUBLE>");
        break;

    case AST_LIT_STRING:
        app(buf, cap, "\"%s\"", n->data.literal.str_val ? n->data.literal.str_val : "<!NULL>");
        if (n->type != DT_STRING) app(buf, cap, "<!type not DT_STRING>");
        break;

    case AST_LIT_UNIT:
        app(buf, cap, "()");
        break;

    case AST_LIT_BOOL:
        app(buf, cap, "%s", n->data.literal.int_val ? "true" : "false");
        if (n->type != DT_BOOL) app(buf, cap, "<!type not DT_BOOL>");
        break;

    default:
        app(buf, cap, "<!unexpected node kind %d>", (int)n->kind);
        break;
    }
}

/* ======================================================================= */
/*                          TEST HELPERS                                   */
/* ======================================================================= */

static char g_msg[4096];    // failure message of the current test
static Token_t g_cur;       // "cur_token" passed to parse_expression

#define FAIL(...) do { snprintf(g_msg, sizeof g_msg, __VA_ARGS__); return false; } while (0)
#define CHECK(cond, ...) do { if (!(cond)) FAIL(__VA_ARGS__); } while (0)

/* Loads tokens, reads the first one (like parser.c does before calling the
 * expression parser) and runs parse_expression. */
static AstNode_t *run_parser(const Token_t *toks, int n)
{
    load_tokens(toks, n);
    get_token(&g_cur);
    return parse_expression(&g_cur);
}

static const char *tok_name(TokenType_t t)
{
    switch (t) {
    case T_EOL: return "T_EOL";     case T_EOF: return "T_EOF";
    case T_RPAR: return "T_RPAR";   case T_COMMA: return "T_COMMA";
    case T_THEN: return "T_THEN";   case T_DO: return "T_DO";
    case T_AND: return "T_AND";     case T_OR: return "T_OR";
    default: return "other";
    }
}

/* Valid expression: compare AST string and the token the parser stopped on. */
static bool expect_ast(const Token_t *toks, int n, const char *expected, TokenType_t stop)
{
    AstNode_t *root = run_parser(toks, n);
    char got[1024] = "";
    serialize(root, got, sizeof got);

    CHECK(strcmp(got, expected) == 0, "AST mismatch\n         expected: %s\n         got:      %s", expected, got);
    CHECK(g_cur.type == stop,
          "AST ok, but parser stopped on token %d (%s), expected %d (%s) - it must not consume the terminator",
          g_cur.type, tok_name(g_cur.type), stop, tok_name(stop));
    return true;
}

/* Invalid expression: parse_expression must NOT return (error_exit should end the process). */
static bool expect_error(const Token_t *toks, int n)
{
    AstNode_t *root = run_parser(toks, n);
    char got[1024] = "";
    serialize(root, got, sizeof got);
    FAIL("parser accepted an invalid expression and returned: %s", got);
}

/* ======================================================================= */
/*                          VALID EXPRESSIONS                              */
/* ======================================================================= */

/* --- single terms --- */

// x
static bool t_single_id(void) {
    Token_t t[] = { ID("x"), EOL };
    return expect_ast(t, N(t), "x", T_EOL);
}

// 42
static bool t_single_int(void) {
    Token_t t[] = { INT(42), EOL };
    return expect_ast(t, N(t), "42", T_EOL);
}

// 3.5
static bool t_single_double(void) {
    Token_t t[] = { DBL(3.5), EOL };
    return expect_ast(t, N(t), "3.5", T_EOL);
}

// "hello"
static bool t_single_string(void) {
    Token_t t[] = { STR("hello"), EOL };
    return expect_ast(t, N(t), "\"hello\"", T_EOL);
}

// counter   -> checks node fields directly (kind, copied name, position)
static bool t_var_node_fields(void) {
    Token_t t[] = { ID("counter"), EOL };
    AstNode_t *n = run_parser(t, N(t));
    CHECK(n != NULL, "returned NULL");
    CHECK(n->kind == AST_VAR_REF, "kind is %d, expected AST_VAR_REF", n->kind);
    CHECK(n->data.var_reference.name && strcmp(n->data.var_reference.name, "counter") == 0, "wrong name");
    CHECK(n->data.var_reference.name != g_tokens[0].token_string, "name is not a copy (points into the token)");
    CHECK(n->x == 1 && n->y == 1, "position is %d:%d, expected 1:1", n->y, n->x);
    return true;
}

// ()   -> Unit literal (spec 1.1: "Literál hodnoty typu Unit se zapisuje ()")
static bool t_unit_literal(void) {
    Token_t t[] = { LPAR, RPAR, EOL };
    return expect_ast(t, N(t), "()", T_EOL);
}

/* --- binary operators --- */

// a + b
static bool t_add(void) {
    Token_t t[] = { ID("a"), ADD, ID("b"), EOL };
    return expect_ast(t, N(t), "(+ a b)", T_EOL);
}

// 10 - 3
static bool t_sub(void) {
    Token_t t[] = { INT(10), SUB, INT(3), EOL };
    return expect_ast(t, N(t), "(- 10 3)", T_EOL);
}

// a * 2.5
static bool t_mul(void) {
    Token_t t[] = { ID("a"), MUL, DBL(2.5), EOL };
    return expect_ast(t, N(t), "(* a 2.5)", T_EOL);
}

// a / b
static bool t_div(void) {
    Token_t t[] = { ID("a"), DIV, ID("b"), EOL };
    return expect_ast(t, N(t), "(/ a b)", T_EOL);
}

// "ab" + "cd"
static bool t_string_concat(void) {
    Token_t t[] = { STR("ab"), ADD, STR("cd"), EOL };
    return expect_ast(t, N(t), "(+ \"ab\" \"cd\")", T_EOL);
}

// a + b   -> binary node takes position of its left operand
static bool t_binary_position(void) {
    Token_t t[] = { ID("a"), ADD, ID("b"), EOL };
    AstNode_t *n = run_parser(t, N(t));
    CHECK(n && n->kind == AST_BIN_OP, "root is not AST_BIN_OP");
    CHECK(n->x == 1 && n->y == 1, "position is %d:%d, expected 1:1 (left operand)", n->y, n->x);
    CHECK(n->data.expr.op == T_ADD, "op is %d, expected T_ADD", n->data.expr.op);
    return true;
}

/* --- relational operators --- */

// a < b
static bool t_lt(void) {
    Token_t t[] = { ID("a"), LT, ID("b"), EOL };
    return expect_ast(t, N(t), "(< a b)", T_EOL);
}

// a <= 1
static bool t_le(void) {
    Token_t t[] = { ID("a"), LE, INT(1), EOL };
    return expect_ast(t, N(t), "(<= a 1)", T_EOL);
}

// a > b
static bool t_gt(void) {
    Token_t t[] = { ID("a"), GT, ID("b"), EOL };
    return expect_ast(t, N(t), "(> a b)", T_EOL);
}

// a >= 0
static bool t_ge(void) {
    Token_t t[] = { ID("a"), GE, INT(0), EOL };
    return expect_ast(t, N(t), "(>= a 0)", T_EOL);
}

// a == b
static bool t_eq(void) {
    Token_t t[] = { ID("a"), EQ, ID("b"), EOL };
    return expect_ast(t, N(t), "(== a b)", T_EOL);
}

// s != "x"
static bool t_neq(void) {
    Token_t t[] = { ID("s"), NEQ, STR("x"), EOL };
    return expect_ast(t, N(t), "(!= s \"x\")", T_EOL);
}

/* --- precedence --- */

// a + b * c
static bool t_prec_mul_over_add(void) {
    Token_t t[] = { ID("a"), ADD, ID("b"), MUL, ID("c"), EOL };
    return expect_ast(t, N(t), "(+ a (* b c))", T_EOL);
}

// a * b + c
static bool t_prec_mul_first(void) {
    Token_t t[] = { ID("a"), MUL, ID("b"), ADD, ID("c"), EOL };
    return expect_ast(t, N(t), "(+ (* a b) c)", T_EOL);
}

// a - b / c
static bool t_prec_div_over_sub(void) {
    Token_t t[] = { ID("a"), SUB, ID("b"), DIV, ID("c"), EOL };
    return expect_ast(t, N(t), "(- a (/ b c))", T_EOL);
}

// a + b < c * d
static bool t_prec_arith_over_rel(void) {
    Token_t t[] = { ID("a"), ADD, ID("b"), LT, ID("c"), MUL, ID("d"), EOL };
    return expect_ast(t, N(t), "(< (+ a b) (* c d))", T_EOL);
}

// a < b == c > d
static bool t_prec_rel_over_eq(void) {
    Token_t t[] = { ID("a"), LT, ID("b"), EQ, ID("c"), GT, ID("d"), EOL };
    return expect_ast(t, N(t), "(== (< a b) (> c d))", T_EOL);
}

// x >= 1 != y <= 2
static bool t_prec_ge_le_neq(void) {
    Token_t t[] = { ID("x"), GE, INT(1), NEQ, ID("y"), LE, INT(2), EOL };
    return expect_ast(t, N(t), "(!= (>= x 1) (<= y 2))", T_EOL);
}

/* --- associativity --- */

// a - b - c       (left)
static bool t_assoc_sub(void) {
    Token_t t[] = { ID("a"), SUB, ID("b"), SUB, ID("c"), EOL };
    return expect_ast(t, N(t), "(- (- a b) c)", T_EOL);
}

// a / b * c       (left)
static bool t_assoc_div_mul(void) {
    Token_t t[] = { ID("a"), DIV, ID("b"), MUL, ID("c"), EOL };
    return expect_ast(t, N(t), "(* (/ a b) c)", T_EOL);
}

// 1 + 2 - 3 + 4   (left)
static bool t_assoc_long_chain(void) {
    Token_t t[] = { INT(1), ADD, INT(2), SUB, INT(3), ADD, INT(4), EOL };
    return expect_ast(t, N(t), "(+ (- (+ 1 2) 3) 4)", T_EOL);
}

/* --- parentheses --- */

// (a + b) * c
static bool t_paren_override(void) {
    Token_t t[] = { LPAR, ID("a"), ADD, ID("b"), RPAR, MUL, ID("c"), EOL };
    return expect_ast(t, N(t), "(* (+ a b) c)", T_EOL);
}

// a - (b - c)
static bool t_paren_right(void) {
    Token_t t[] = { ID("a"), SUB, LPAR, ID("b"), SUB, ID("c"), RPAR, EOL };
    return expect_ast(t, N(t), "(- a (- b c))", T_EOL);
}

// ((x))
static bool t_paren_nested(void) {
    Token_t t[] = { LPAR, LPAR, ID("x"), RPAR, RPAR, EOL };
    return expect_ast(t, N(t), "x", T_EOL);
}

// 2 * (3 + 4) - 5
static bool t_paren_middle(void) {
    Token_t t[] = { INT(2), MUL, LPAR, INT(3), ADD, INT(4), RPAR, SUB, INT(5), EOL };
    return expect_ast(t, N(t), "(- (* 2 (+ 3 4)) 5)", T_EOL);
}

// ((a + b) * (c - d)) / e
static bool t_paren_deep(void) {
    Token_t t[] = { LPAR, LPAR, ID("a"), ADD, ID("b"), RPAR, MUL, LPAR, ID("c"), SUB, ID("d"), RPAR, RPAR,
                    DIV, ID("e"), EOL };
    return expect_ast(t, N(t), "(/ (* (+ a b) (- c d)) e)", T_EOL);
}

/* --- unary operators --- */

// -a
static bool t_unary_minus(void) {
    Token_t t[] = { SUB, ID("a"), EOL };
    return expect_ast(t, N(t), "(u- a)", T_EOL);
}

// +a       (unary plus is a no-op -> just the operand)
static bool t_unary_plus(void) {
    Token_t t[] = { ADD, ID("a"), EOL };
    return expect_ast(t, N(t), "a", T_EOL);
}

// - - a    (right associative)
static bool t_unary_double(void) {
    Token_t t[] = { SUB, SUB, ID("a"), EOL };
    return expect_ast(t, N(t), "(u- (u- a))", T_EOL);
}

// -a * b   (unary binds tighter than *)
static bool t_unary_before_mul(void) {
    Token_t t[] = { SUB, ID("a"), MUL, ID("b"), EOL };
    return expect_ast(t, N(t), "(* (u- a) b)", T_EOL);
}

// a * -b
static bool t_unary_after_mul(void) {
    Token_t t[] = { ID("a"), MUL, SUB, ID("b"), EOL };
    return expect_ast(t, N(t), "(* a (u- b))", T_EOL);
}

// a - -b   (binary minus followed by unary minus)
static bool t_unary_after_sub(void) {
    Token_t t[] = { ID("a"), SUB, SUB, ID("b"), EOL };
    return expect_ast(t, N(t), "(- a (u- b))", T_EOL);
}

// a + +1
static bool t_unary_plus_after_add(void) {
    Token_t t[] = { ID("a"), ADD, ADD, INT(1), EOL };
    return expect_ast(t, N(t), "(+ a 1)", T_EOL);
}

// -(a + b)
static bool t_unary_paren(void) {
    Token_t t[] = { SUB, LPAR, ID("a"), ADD, ID("b"), RPAR, EOL };
    return expect_ast(t, N(t), "(u- (+ a b))", T_EOL);
}

// (-a) - b
static bool t_unary_inside_paren(void) {
    Token_t t[] = { LPAR, SUB, ID("a"), RPAR, SUB, ID("b"), EOL };
    return expect_ast(t, N(t), "(- (u- a) b)", T_EOL);
}

// x < -1
static bool t_unary_in_rel(void) {
    Token_t t[] = { ID("x"), LT, SUB, INT(1), EOL };
    return expect_ast(t, N(t), "(< x (u- 1))", T_EOL);
}

/* --- complex --- */

// -a + b * (c - d) / e >= f == g
static bool t_complex_all(void) {
    Token_t t[] = { SUB, ID("a"), ADD, ID("b"), MUL, LPAR, ID("c"), SUB, ID("d"), RPAR, DIV, ID("e"),
                    GE, ID("f"), EQ, ID("g"), EOL };
    return expect_ast(t, N(t), "(== (>= (+ (u- a) (/ (* b (- c d)) e)) f) g)", T_EOL);
}

// 1.5 * x + "s" != -(2 - y)     (types are not checked by the parser)
static bool t_complex_literals(void) {
    Token_t t[] = { DBL(1.5), MUL, ID("x"), ADD, STR("s"), NEQ, SUB, LPAR, INT(2), SUB, ID("y"), RPAR, EOL };
    return expect_ast(t, N(t), "(!= (+ (* 1.5 x) \"s\") (u- (- 2 y)))", T_EOL);
}

/* --- end of expression (terminator must stay in cur_token) --- */

// a + b )      e.g. end of a call argument / parenthesized condition: unmatched ')' ends expr
static bool t_end_rpar(void) {
    Token_t t[] = { ID("a"), ADD, ID("b"), RPAR, EOL };
    return expect_ast(t, N(t), "(+ a b)", T_RPAR);
}

// (a + b) * c )    inner parens are matched, the outer ')' ends the expression
static bool t_end_rpar_after_parens(void) {
    Token_t t[] = { LPAR, ID("a"), ADD, ID("b"), RPAR, MUL, ID("c"), RPAR, EOL };
    return expect_ast(t, N(t), "(* (+ a b) c)", T_RPAR);
}

// x , y        argument list separator
static bool t_end_comma(void) {
    Token_t t[] = { ID("x"), MUL, INT(2), COMMA, ID("y"), EOL };
    return expect_ast(t, N(t), "(* x 2)", T_COMMA);
}

// if  a < b  then
static bool t_end_then(void) {
    Token_t t[] = { ID("a"), LT, ID("b"), THEN, EOL };
    return expect_ast(t, N(t), "(< a b)", T_THEN);
}

// while  i <= 10  do
static bool t_end_do(void) {
    Token_t t[] = { ID("i"), LE, INT(10), DO, EOL };
    return expect_ast(t, N(t), "(<= i 10)", T_DO);
}

// a * b <EOF>
static bool t_end_eof(void) {
    Token_t t[] = { ID("a"), MUL, ID("b"), TEOF };
    return expect_ast(t, N(t), "(* a b)", T_EOF);
}

/* ======================================================================= */
/*                 BOOLTHEN EXTENSION (spec 5.2) - VALID                   */
/*  Priorities: unary -,+,! > *,/ > +,- > <,<=,>,>= > ==,!= > && > ||      */
/* ======================================================================= */

/* --- literals --- */

// true
static bool b_true(void) {
    Token_t t[] = { TRUE_, EOL };
    return expect_ast(t, N(t), "true", T_EOL);
}

// false
static bool b_false(void) {
    Token_t t[] = { FALSE_, EOL };
    return expect_ast(t, N(t), "false", T_EOL);
}

// true   -> checks node fields directly (kind, type, value)
static bool b_true_node_fields(void) {
    Token_t t[] = { TRUE_, EOL };
    AstNode_t *n = run_parser(t, N(t));
    CHECK(n != NULL, "returned NULL");
    CHECK(n->kind == AST_LIT_BOOL, "kind is %d, expected AST_LIT_BOOL", n->kind);
    CHECK(n->type == DT_BOOL, "type is %d, expected DT_BOOL", n->type);
    CHECK(n->data.literal.int_val == 1, "value is %d, expected 1", n->data.literal.int_val);
    return true;
}

/* --- negation --- */

// !a
static bool b_not(void) {
    Token_t t[] = { NOT, ID("a"), EOL };
    return expect_ast(t, N(t), "(! a)", T_EOL);
}

// !!a      (right associative)
static bool b_not_not(void) {
    Token_t t[] = { NOT, NOT, ID("a"), EOL };
    return expect_ast(t, N(t), "(! (! a))", T_EOL);
}

// !a   -> checks node fields directly (op stored, operand in .right, .left NULL)
static bool b_not_node_fields(void) {
    Token_t t[] = { NOT, ID("a"), EOL };
    AstNode_t *n = run_parser(t, N(t));
    CHECK(n && n->kind == AST_UN_OP, "root is not AST_UN_OP");
    CHECK(n->data.expr.op == T_NOT, "op is %d, expected T_NOT", n->data.expr.op);
    CHECK(n->data.expr.left == NULL, "left is not NULL");
    CHECK(n->data.expr.right && n->data.expr.right->kind == AST_VAR_REF, "operand is not in .right");
    return true;
}

// !a * b   (! binds tighter than *, types are checked later by sema)
static bool b_not_over_mul(void) {
    Token_t t[] = { NOT, ID("a"), MUL, ID("b"), EOL };
    return expect_ast(t, N(t), "(* (! a) b)", T_EOL);
}

// !(a || b)
static bool b_not_paren(void) {
    Token_t t[] = { NOT, LPAR, ID("a"), OR, ID("b"), RPAR, EOL };
    return expect_ast(t, N(t), "(! (|| a b))", T_EOL);
}

// !x == y   (! binds tighter than ==)
static bool b_not_over_eq(void) {
    Token_t t[] = { NOT, ID("x"), EQ, ID("y"), EOL };
    return expect_ast(t, N(t), "(== (! x) y)", T_EOL);
}

// !-a       (mixed prefix operators)
static bool b_not_uminus(void) {
    Token_t t[] = { NOT, SUB, ID("a"), EOL };
    return expect_ast(t, N(t), "(! (u- a))", T_EOL);
}

/* --- && and || --- */

// a && b
static bool b_and(void) {
    Token_t t[] = { ID("a"), AND, ID("b"), EOL };
    return expect_ast(t, N(t), "(&& a b)", T_EOL);
}

// a || b
static bool b_or(void) {
    Token_t t[] = { ID("a"), OR, ID("b"), EOL };
    return expect_ast(t, N(t), "(|| a b)", T_EOL);
}

// a && b && c     (left)
static bool b_and_assoc(void) {
    Token_t t[] = { ID("a"), AND, ID("b"), AND, ID("c"), EOL };
    return expect_ast(t, N(t), "(&& (&& a b) c)", T_EOL);
}

// a || b || c     (left)
static bool b_or_assoc(void) {
    Token_t t[] = { ID("a"), OR, ID("b"), OR, ID("c"), EOL };
    return expect_ast(t, N(t), "(|| (|| a b) c)", T_EOL);
}

// a && b || c     (&& binds tighter than ||)
static bool b_and_over_or_left(void) {
    Token_t t[] = { ID("a"), AND, ID("b"), OR, ID("c"), EOL };
    return expect_ast(t, N(t), "(|| (&& a b) c)", T_EOL);
}

// a || b && c
static bool b_and_over_or_right(void) {
    Token_t t[] = { ID("a"), OR, ID("b"), AND, ID("c"), EOL };
    return expect_ast(t, N(t), "(|| a (&& b c))", T_EOL);
}

// (a || b) && c
static bool b_paren_or(void) {
    Token_t t[] = { LPAR, ID("a"), OR, ID("b"), RPAR, AND, ID("c"), EOL };
    return expect_ast(t, N(t), "(&& (|| a b) c)", T_EOL);
}

// !a && b
static bool b_not_and(void) {
    Token_t t[] = { NOT, ID("a"), AND, ID("b"), EOL };
    return expect_ast(t, N(t), "(&& (! a) b)", T_EOL);
}

// a || !b
static bool b_or_not(void) {
    Token_t t[] = { ID("a"), OR, NOT, ID("b"), EOL };
    return expect_ast(t, N(t), "(|| a (! b))", T_EOL);
}

// true && (false || c)
static bool b_literals_mixed(void) {
    Token_t t[] = { TRUE_, AND, LPAR, FALSE_, OR, ID("c"), RPAR, EOL };
    return expect_ast(t, N(t), "(&& true (|| false c))", T_EOL);
}

/* --- logical vs. relational / equality --- */

// a < b && c > d
static bool b_rel_and(void) {
    Token_t t[] = { ID("a"), LT, ID("b"), AND, ID("c"), GT, ID("d"), EOL };
    return expect_ast(t, N(t), "(&& (< a b) (> c d))", T_EOL);
}

// a == b && c != d    (&& is below == / != too)
static bool b_eq_and(void) {
    Token_t t[] = { ID("a"), EQ, ID("b"), AND, ID("c"), NEQ, ID("d"), EOL };
    return expect_ast(t, N(t), "(&& (== a b) (!= c d))", T_EOL);
}

// x == true || y != false
static bool b_eq_bool_literals(void) {
    Token_t t[] = { ID("x"), EQ, TRUE_, OR, ID("y"), NEQ, FALSE_, EOL };
    return expect_ast(t, N(t), "(|| (== x true) (!= y false))", T_EOL);
}

// x != 0 && 10 / x > 1     (classic short-circuit guard)
static bool b_guard(void) {
    Token_t t[] = { ID("x"), NEQ, INT(0), AND, INT(10), DIV, ID("x"), GT, INT(1), EOL };
    return expect_ast(t, N(t), "(&& (!= x 0) (> (/ 10 x) 1))", T_EOL);
}

// a + 1 < b || !c && d >= 0
static bool b_complex(void) {
    Token_t t[] = { ID("a"), ADD, INT(1), LT, ID("b"), OR, NOT, ID("c"), AND, ID("d"), GE, INT(0), EOL };
    return expect_ast(t, N(t), "(|| (< (+ a 1) b) (&& (! c) (>= d 0)))", T_EOL);
}

// -a < 0 && !(b || c) == d
static bool b_complex_parens(void) {
    Token_t t[] = { SUB, ID("a"), LT, INT(0), AND, NOT, LPAR, ID("b"), OR, ID("c"), RPAR, EQ, ID("d"), EOL };
    return expect_ast(t, N(t), "(&& (< (u- a) 0) (== (! (|| b c)) d))", T_EOL);
}

/* --- conditions in statements (terminator stays in cur_token) --- */

// if  x < 0 || done  then
static bool b_if_condition(void) {
    Token_t t[] = { ID("x"), LT, INT(0), OR, ID("done"), THEN, EOL };
    return expect_ast(t, N(t), "(|| (< x 0) done)", T_THEN);
}

// while  !done && i < 10  do
static bool b_while_condition(void) {
    Token_t t[] = { NOT, ID("done"), AND, ID("i"), LT, INT(10), DO, EOL };
    return expect_ast(t, N(t), "(&& (! done) (< i 10))", T_DO);
}

// else if  x == 0  then     (the expression after 'else if' is a normal condition)
static bool b_else_if_condition(void) {
    Token_t t[] = { ID("x"), EQ, INT(0), THEN, EOL };
    return expect_ast(t, N(t), "(== x 0)", T_THEN);
}

// val ok = a && b   (Boolean stored in a variable, ends at end of line)
static bool b_assign_value(void) {
    Token_t t[] = { ID("a"), AND, ID("b"), EOL };
    return expect_ast(t, N(t), "(&& a b)", T_EOL);
}

/* ======================================================================= */
/*                 BOOLTHEN EXTENSION - INVALID (syntax error 2)           */
/* ======================================================================= */

// a &&
static bool be_and_missing_right(void) { Token_t t[] = { ID("a"), AND, EOL };              return expect_error(t, N(t)); }
// || a
static bool be_or_missing_left(void)   { Token_t t[] = { OR, ID("a"), EOL };               return expect_error(t, N(t)); }
// a && || b
static bool be_and_or(void)            { Token_t t[] = { ID("a"), AND, OR, ID("b"), EOL }; return expect_error(t, N(t)); }
// !                 lone negation
static bool be_lone_not(void)          { Token_t t[] = { NOT, EOL };                       return expect_error(t, N(t)); }
// a !               '!' is prefix only
static bool be_postfix_not(void)       { Token_t t[] = { ID("a"), NOT, EOL };              return expect_error(t, N(t)); }
// a ! b             '!' is not a binary operator
static bool be_binary_not(void)        { Token_t t[] = { ID("a"), NOT, ID("b"), EOL };     return expect_error(t, N(t)); }
// true false
static bool be_two_literals(void)      { Token_t t[] = { TRUE_, FALSE_, EOL };             return expect_error(t, N(t)); }
// (a && b
static bool be_unclosed(void)          { Token_t t[] = { LPAR, ID("a"), AND, ID("b"), EOL }; return expect_error(t, N(t)); }
// !)                negation of nothing
static bool be_not_rpar(void)          { Token_t t[] = { NOT, RPAR, EOL };                 return expect_error(t, N(t)); }

/* ======================================================================= */
/*                    INVALID EXPRESSIONS (syntax error 2)                 */
/* ======================================================================= */

// <empty>
static bool e_empty(void)            { Token_t t[] = { EOL };                                   return expect_error(t, N(t)); }
// a +
static bool e_missing_right(void)    { Token_t t[] = { ID("a"), ADD, EOL };                     return expect_error(t, N(t)); }
// * a
static bool e_missing_left(void)     { Token_t t[] = { MUL, ID("a"), EOL };                     return expect_error(t, N(t)); }
// a b
static bool e_two_operands(void)     { Token_t t[] = { ID("a"), ID("b"), EOL };                 return expect_error(t, N(t)); }
// a * / b
static bool e_two_operators(void)    { Token_t t[] = { ID("a"), MUL, DIV, ID("b"), EOL };       return expect_error(t, N(t)); }
// (a + b
static bool e_unclosed_paren(void)   { Token_t t[] = { LPAR, ID("a"), ADD, ID("b"), EOL };      return expect_error(t, N(t)); }
// a + )
static bool e_rpar_after_op(void)    { Token_t t[] = { ID("a"), ADD, RPAR, EOL };               return expect_error(t, N(t)); }
// a (b)
static bool e_operand_paren(void)    { Token_t t[] = { ID("a"), LPAR, ID("b"), RPAR, EOL };     return expect_error(t, N(t)); }
// (a)(b)
static bool e_paren_paren(void)      { Token_t t[] = { LPAR, ID("a"), RPAR, LPAR, ID("b"), RPAR, EOL }; return expect_error(t, N(t)); }
// a < b < c          relational ops are non-associative
static bool e_rel_chain(void)        { Token_t t[] = { ID("a"), LT, ID("b"), LT, ID("c"), EOL }; return expect_error(t, N(t)); }
// a <= b > c
static bool e_rel_chain_mixed(void)  { Token_t t[] = { ID("a"), LE, ID("b"), GT, ID("c"), EOL }; return expect_error(t, N(t)); }
// a == b != c        equality ops are non-associative
static bool e_eq_chain(void)         { Token_t t[] = { ID("a"), EQ, ID("b"), NEQ, ID("c"), EOL }; return expect_error(t, N(t)); }
// a -
static bool e_trailing_minus(void)   { Token_t t[] = { ID("a"), SUB, EOL };                     return expect_error(t, N(t)); }
// -
static bool e_lone_minus(void)       { Token_t t[] = { SUB, EOL };                              return expect_error(t, N(t)); }
// ) a                ')' at start = end of expression -> nothing parsed
static bool e_starts_with_rpar(void) { Token_t t[] = { RPAR, ID("a"), EOL };                    return expect_error(t, N(t)); }

/* ======================================================================= */
/*                          TEST RUNNER                                    */
/* ======================================================================= */

typedef struct {
    const char *expr;        // human-readable expression
    bool (*fn)(void);
    bool expect_syntax_error;
} TestCase_t;

#define OK(e, f)  { e, f, false }
#define ERR(e, f) { e, f, true }

static const TestCase_t tests[] = {
    OK("x",                                   t_single_id),
    OK("42",                                  t_single_int),
    OK("3.5",                                 t_single_double),
    OK("\"hello\"",                           t_single_string),
    OK("counter  (node fields)",              t_var_node_fields),
    OK("()  (Unit literal)",                  t_unit_literal),
    OK("a + b",                               t_add),
    OK("10 - 3",                              t_sub),
    OK("a * 2.5",                             t_mul),
    OK("a / b",                               t_div),
    OK("\"ab\" + \"cd\"",                     t_string_concat),
    OK("a + b  (node fields)",                t_binary_position),
    OK("a < b",                               t_lt),
    OK("a <= 1",                              t_le),
    OK("a > b",                               t_gt),
    OK("a >= 0",                              t_ge),
    OK("a == b",                              t_eq),
    OK("s != \"x\"",                          t_neq),
    OK("a + b * c",                           t_prec_mul_over_add),
    OK("a * b + c",                           t_prec_mul_first),
    OK("a - b / c",                           t_prec_div_over_sub),
    OK("a + b < c * d",                       t_prec_arith_over_rel),
    OK("a < b == c > d",                      t_prec_rel_over_eq),
    OK("x >= 1 != y <= 2",                    t_prec_ge_le_neq),
    OK("a - b - c",                           t_assoc_sub),
    OK("a / b * c",                           t_assoc_div_mul),
    OK("1 + 2 - 3 + 4",                       t_assoc_long_chain),
    OK("(a + b) * c",                         t_paren_override),
    OK("a - (b - c)",                         t_paren_right),
    OK("((x))",                               t_paren_nested),
    OK("2 * (3 + 4) - 5",                     t_paren_middle),
    OK("((a + b) * (c - d)) / e",             t_paren_deep),
    OK("-a",                                  t_unary_minus),
    OK("+a",                                  t_unary_plus),
    OK("- - a",                               t_unary_double),
    OK("-a * b",                              t_unary_before_mul),
    OK("a * -b",                              t_unary_after_mul),
    OK("a - -b",                              t_unary_after_sub),
    OK("a + +1",                              t_unary_plus_after_add),
    OK("-(a + b)",                            t_unary_paren),
    OK("(-a) - b",                            t_unary_inside_paren),
    OK("x < -1",                              t_unary_in_rel),
    OK("-a + b * (c - d) / e >= f == g",      t_complex_all),
    OK("1.5 * x + \"s\" != -(2 - y)",         t_complex_literals),
    OK("a + b )        [stop on ')']",        t_end_rpar),
    OK("(a + b) * c )  [stop on ')']",        t_end_rpar_after_parens),
    OK("x * 2 , y      [stop on ',']",        t_end_comma),
    OK("a < b then     [stop on 'then']",     t_end_then),
    OK("i <= 10 do     [stop on 'do']",       t_end_do),
    OK("a * b <EOF>    [stop on EOF]",        t_end_eof),

    // ---- BOOLTHEN ----
    OK("true",                                b_true),
    OK("false",                               b_false),
    OK("true  (node fields)",                 b_true_node_fields),
    OK("!a",                                  b_not),
    OK("!!a",                                 b_not_not),
    OK("!a  (node fields)",                   b_not_node_fields),
    OK("!a * b",                              b_not_over_mul),
    OK("!(a || b)",                           b_not_paren),
    OK("!x == y",                             b_not_over_eq),
    OK("!-a",                                 b_not_uminus),
    OK("a && b",                              b_and),
    OK("a || b",                              b_or),
    OK("a && b && c",                         b_and_assoc),
    OK("a || b || c",                         b_or_assoc),
    OK("a && b || c",                         b_and_over_or_left),
    OK("a || b && c",                         b_and_over_or_right),
    OK("(a || b) && c",                       b_paren_or),
    OK("!a && b",                             b_not_and),
    OK("a || !b",                             b_or_not),
    OK("true && (false || c)",                b_literals_mixed),
    OK("a < b && c > d",                      b_rel_and),
    OK("a == b && c != d",                    b_eq_and),
    OK("x == true || y != false",             b_eq_bool_literals),
    OK("x != 0 && 10 / x > 1",                b_guard),
    OK("a + 1 < b || !c && d >= 0",           b_complex),
    OK("-a < 0 && !(b || c) == d",            b_complex_parens),
    OK("x < 0 || done then  [if]",            b_if_condition),
    OK("!done && i < 10 do  [while]",         b_while_condition),
    OK("x == 0 then         [else if]",       b_else_if_condition),
    OK("a && b              [val ok = ...]",  b_assign_value),

    ERR("<empty>",                            e_empty),
    ERR("a +",                                e_missing_right),
    ERR("* a",                                e_missing_left),
    ERR("a b",                                e_two_operands),
    ERR("a * / b",                            e_two_operators),
    ERR("(a + b",                             e_unclosed_paren),
    ERR("a + )",                              e_rpar_after_op),
    ERR("a (b)",                              e_operand_paren),
    ERR("(a)(b)",                             e_paren_paren),
    ERR("a < b < c",                          e_rel_chain),
    ERR("a <= b > c",                         e_rel_chain_mixed),
    ERR("a == b != c",                        e_eq_chain),
    ERR("a -",                                e_trailing_minus),
    ERR("-",                                  e_lone_minus),
    ERR(") a",                                e_starts_with_rpar),

    // ---- BOOLTHEN ----
    ERR("a &&",                               be_and_missing_right),
    ERR("|| a",                               be_or_missing_left),
    ERR("a && || b",                          be_and_or),
    ERR("!",                                  be_lone_not),
    ERR("a !",                                be_postfix_not),
    ERR("a ! b",                              be_binary_not),
    ERR("true false",                         be_two_literals),
    ERR("(a && b",                            be_unclosed),
    ERR("! )",                                be_not_rpar),
};

#define EXIT_TEST_PASSED 0
#define EXIT_TEST_FAILED 101   // must differ from all ERR_* codes

/* Runs one test in a child process. The child sends its failure message
 * through a pipe; the exit code tells the parent what happened. */
static bool run_one(const TestCase_t *tc)
{
    int fds[2];
    if (pipe(fds) != 0) { perror("pipe"); exit(1); }

    fflush(stdout);
    fflush(stderr);
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); exit(1); }

    if (pid == 0) {                              // ---- child ----
        close(fds[0]);
        if (tc->expect_syntax_error)             // hide the expected error message
            if (!freopen("/dev/null", "w", stderr)) { /* ignore */ }
        g_msg[0] = '\0';
        bool ok = tc->fn();                      // may never return (error_exit)
        if (!ok) {
            ssize_t w = write(fds[1], g_msg, strlen(g_msg));
            (void)w;
        }
        close(fds[1]);
        _exit(ok ? EXIT_TEST_PASSED : EXIT_TEST_FAILED);
    }

    // ---- parent ----
    close(fds[1]);
    char msg[4096] = "";
    ssize_t total = 0, r;
    while ((r = read(fds[0], msg + total, sizeof msg - 1 - (size_t)total)) > 0) total += r;
    msg[total] = '\0';
    close(fds[0]);

    int status;
    waitpid(pid, &status, 0);

    bool passed = false;
    char why[4200] = "";

    if (WIFSIGNALED(status)) {
        snprintf(why, sizeof why, "crashed with signal %d (%s)", WTERMSIG(status),
                 WTERMSIG(status) == 11 ? "segfault" : "see signal(7)");
    } else {
        int code = WEXITSTATUS(status);
        if (tc->expect_syntax_error) {
            if (code == ERR_SYNTAX)            passed = true;
            else if (code == EXIT_TEST_FAILED) snprintf(why, sizeof why, "%s", msg);
            else snprintf(why, sizeof why, "exited with code %d, expected syntax error %d", code, (int)ERR_SYNTAX);
        } else {
            if (code == EXIT_TEST_PASSED)      passed = true;
            else if (code == EXIT_TEST_FAILED) snprintf(why, sizeof why, "%s", msg);
            else snprintf(why, sizeof why, "valid expression rejected: error_exit with code %d", code);
        }
    }

    printf("[%s] %-40s %s\n", passed ? "PASSED" : "FAILED", tc->expr,
           tc->expect_syntax_error ? "(expect error)" : "");
    if (!passed) printf("         -> %s\n", why);
    return passed;
}

int main(void)
{
    int n = (int)(sizeof tests / sizeof tests[0]);
    int passed = 0;

    printf("=== expression parser tests ===\n");
    for (int i = 0; i < n; i++)
        if (run_one(&tests[i])) passed++;

    printf("===============================\n");
    printf("%d / %d passed, %d failed\n", passed, n, n - passed);
    return passed == n ? 0 : 1;
}