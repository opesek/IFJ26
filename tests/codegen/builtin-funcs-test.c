/*
 * AI-generated test scaffolding (Claude, Anthropic).
 * Prompt: "Create a test for my codegen.c with hand-built AST to test every
 *          built-in function in section 4 of Specifikace_IFJ26, include every
 *          edge case for each function. Also, create a sub-test for each error case
 *          that will be generated using a specified [err_case] argument"
 *
 * Usage:
 *   ./builtin-test            > ok.code    # happy-path program (all builtins)
 *   ./builtin-test <errcase>  > err.code   # one program per runtime-error case
 *
 * Every value is printed as "[value]\n" so empty strings / kept '\n' are visible.
 *
 * ---------------- happy path ----------------
 * stdin (NOTE: no '\n' after "tail"):
 *   printf 'hello\n\n-42\n 7\n4_2\n99999999999999999999\n1e2\nabc\ntail' | ic26int ok.code
 *
 * expected stdout, exit code 0:
 *   print:      [-5] [0x1.8p+0] [a b#c\d] [] [()] [true]
 *   readLine:   [hello\n] [\n]
 *   readInt:    [-42] [0] [0] [0]          (" 7", "4_2", overflow -> 0)
 *   readDouble: [100.00] [0.00]            ("1e2", "abc" -> 0.0)
 *   EOF:        [tail] [] [0] [0.00]       (last line w/o LF, then EOF for each read)
 *   toStr:      [0] [-17] [3.14] [-0.50] [x] [()] [true] [false]
 *   toInt:      [3] [-3]
 *   strLength:  [0] [4]
 *   subStr:     [bcd] [abcdef] [] [f]
 *   ord:        [97] [99] [-1] [-1] [-1]
 *   chr:        [A] [0] [127]
 * (each [..] above is on its own line; "\n" inside brackets is a real newline)
 *
 * EOF-only variant (</dev/null): every readLine -> [], readInt -> [0],
 * readDouble -> [0.00]; all other lines unchanged.
 *
 * ---------------- runtime errors ----------------
 *   errcase            call                     exit code
 *   substr_neg_start   subStr("abc", -1, 2)     40
 *   substr_neg_end     subStr("abc", 0, -1)     40
 *   substr_start_gt    subStr("abc", 2, 1)      40
 *   substr_start_len   subStr("abc", 3, 3)      40   (start >= length)
 *   substr_end_len     subStr("abc", 0, 4)      40   (end > length)
 *   substr_empty       subStr("", 0, 0)         40
 *   chr_high           chr(128)                 58
 *   chr_neg            chr(-1)                  58
 *   expected stdout: empty
 */

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "ast.h"
#include "codegen.h"

/* ---- tiny AST builders ---- */

// typed terminator for the variadic arg list
#define END ((AstNode_t*)NULL)

static AstNode_t* lit(AstNodeKind_t k, DataType_t t){
    AstNode_t* n = ast_new_node(k, 0, 0);
    n->type = t;
    return n;
}
static AstNode_t* lit_int(int v){ AstNode_t* n = lit(AST_LIT_INT, DT_INT); n->data.literal.int_val = v; return n; }
static AstNode_t* lit_dbl(double v){ AstNode_t* n = lit(AST_LIT_DOUBLE, DT_DOUBLE); n->data.literal.double_val = v; return n; }
static AstNode_t* lit_str(const char* s){ AstNode_t* n = lit(AST_LIT_STRING, DT_STRING); n->data.literal.str_val = (char*)s; return n; }
static AstNode_t* lit_bool(bool b){ AstNode_t* n = lit(AST_LIT_BOOL, DT_BOOL); n->data.literal.int_val = b; return n; }
static AstNode_t* lit_unit(void){ return lit(AST_LIT_UNIT, DT_UNIT); }

/* builtin call; variadic args, END-terminated */
static AstNode_t* call(Builtin_t b, const char* name, DataType_t ret, ...){
    AstNode_t* n = ast_new_node(AST_FUNC_CALL, 0, 0);
    n->type = ret;
    n->data.func_call.func_name = (char*)name;
    n->data.func_call.builtin_type = b;

    va_list ap;
    va_start(ap, ret);
    AstNode_t* arg;
    while((arg = va_arg(ap, AstNode_t*)) != NULL){
        ast_list_append(&n->data.func_call.args, arg);
    }
    va_end(ap);
    return n;
}

/* shorthands for every builtin */
#define PRINT(a)         call(BUILTIN_PRINT,      "print",      DT_UNIT,   a, END)
#define READLINE()       call(BUILTIN_READLINE,   "readLine",   DT_STRING, END)
#define READINT()        call(BUILTIN_READINT,    "readInt",    DT_INT,    END)
#define READDOUBLE()     call(BUILTIN_READDOUBLE, "readDouble", DT_DOUBLE, END)
#define TOSTR(a)         call(BUILTIN_TOSTR,      "toStr",      DT_STRING, a, END)
#define TOINT(a)         call(BUILTIN_TOINT,      "toInt",      DT_INT,    a, END)
#define STRLEN(a)        call(BUILTIN_STRLENGTH,  "strLength",  DT_INT,    a, END)
#define SUBSTR(s, a, b)  call(BUILTIN_SUBSTR,     "subStr",     DT_STRING, s, a, b, END)
#define ORD(s, i)        call(BUILTIN_ORD,        "ord",        DT_INT,    s, i, END)
#define CHR(c)           call(BUILTIN_CHR,        "chr",        DT_STRING, c, END)

static AstNodeList_t** st; // statement list of main being built

/* print("[") ; print(e) ; print("]\n") */
static void show(AstNode_t* e){
    ast_list_append(st, PRINT(lit_str("[")));
    ast_list_append(st, PRINT(e));
    ast_list_append(st, PRINT(lit_str("]\n")));
}

static void build_happy_path(void){
    // print: Int, Double (%a), String with chars needing escapes, empty String, Unit, Bool
    show(lit_int(-5));
    show(lit_dbl(1.5));
    show(lit_str("a b#c\\d"));
    show(lit_str(""));
    show(lit_unit());
    show(lit_bool(true));

    // readLine: keeps LF, empty line
    show(READLINE());
    show(READLINE());
    // readInt: negative, leading space, underscore, out of range
    show(READINT());
    show(READINT());
    show(READINT());
    show(READINT());
    // readDouble: exponent form, bad format
    show(TOSTR(READDOUBLE()));
    show(TOSTR(READDOUBLE()));
    // last line without LF, then EOF for every read function
    show(READLINE());
    show(READLINE());
    show(READINT());
    show(TOSTR(READDOUBLE()));

    // toStr: every type, %.2f rounding and negative doubles
    show(TOSTR(lit_int(0)));
    show(TOSTR(lit_int(-17)));
    show(TOSTR(lit_dbl(3.14159)));
    show(TOSTR(lit_dbl(-0.5)));
    show(TOSTR(lit_str("x")));
    show(TOSTR(lit_unit()));
    show(TOSTR(lit_bool(true)));
    show(TOSTR(lit_bool(false)));

    // toInt: truncation towards zero on both signs
    show(TOINT(lit_dbl(3.99)));
    show(TOINT(lit_dbl(-3.99)));

    // strLength: empty, escaped chars count as one
    show(STRLEN(lit_str("")));
    show(STRLEN(lit_str("a b\n")));

    // subStr: middle, whole string, start == end (empty), last char
    show(SUBSTR(lit_str("abcdef"), lit_int(1), lit_int(4)));
    show(SUBSTR(lit_str("abcdef"), lit_int(0), lit_int(6)));
    show(SUBSTR(lit_str("abcdef"), lit_int(2), lit_int(2)));
    show(SUBSTR(lit_str("abcdef"), lit_int(5), lit_int(6)));

    // ord: first, last, index == length, negative index, empty string
    show(ORD(lit_str("abc"), lit_int(0)));
    show(ORD(lit_str("abc"), lit_int(2)));
    show(ORD(lit_str("abc"), lit_int(3)));
    show(ORD(lit_str("abc"), lit_int(-1)));
    show(ORD(lit_str(""),    lit_int(0)));

    // chr: normal, lower bound 0, upper bound 127 (checked via ord)
    show(CHR(lit_int(65)));
    show(ORD(CHR(lit_int(0)),   lit_int(0)));
    show(ORD(CHR(lit_int(127)), lit_int(0)));
}

/* runtime-error cases, one program each */
static bool build_error_case(const char* name){
    AstNode_t* e = NULL;
    if     (!strcmp(name, "substr_neg_start")) e = SUBSTR(lit_str("abc"), lit_int(-1), lit_int(2));
    else if(!strcmp(name, "substr_neg_end"))   e = SUBSTR(lit_str("abc"), lit_int(0),  lit_int(-1));
    else if(!strcmp(name, "substr_start_gt"))  e = SUBSTR(lit_str("abc"), lit_int(2),  lit_int(1));
    else if(!strcmp(name, "substr_start_len")) e = SUBSTR(lit_str("abc"), lit_int(3),  lit_int(3));
    else if(!strcmp(name, "substr_end_len"))   e = SUBSTR(lit_str("abc"), lit_int(0),  lit_int(4));
    else if(!strcmp(name, "substr_empty"))     e = SUBSTR(lit_str(""),    lit_int(0),  lit_int(0));
    else if(!strcmp(name, "chr_high"))         e = CHR(lit_int(128));
    else if(!strcmp(name, "chr_neg"))          e = CHR(lit_int(-1));
    else return false;

    ast_list_append(st, PRINT(e));
    return true;
}

int main(int argc, char** argv){
    AstNode_t* body = ast_new_node(AST_BLOCK, 0, 0);
    st = &body->data.block.statements;

    if(argc < 2) build_happy_path();
    else if(!build_error_case(argv[1])){
        fprintf(stderr, "unknown error case '%s'\n", argv[1]);
        return 1;
    }

    AstNode_t* fn = ast_new_node(AST_FUNCTION, 0, 0);
    fn->data.function.name = "main";
    fn->data.function.is_main = true;
    fn->data.function.ret_type = DT_UNIT;
    fn->data.function.body_block = body;

    AstNode_t* prog = ast_new_node(AST_PROGRAM, 0, 0);
    ast_list_append(&prog->data.program.funcs, fn);

    generate_code(prog);
    return 0;
}