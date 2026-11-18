/*
 * AI-generated test scaffolding (Claude, Anthropic).
 * Prompt: "can you create a short test for the builtin functions with similar structure like this one: expr-test.c"
 */

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include "ast.h"
#include "codegen.h"

/**
 * @main def main(): Unit =
 *   val a = readLine()
 *   val n = readInt()
 *   val d = readDouble()
 *   print(a)                       // readLine keeps the '\n'
 *   val sn = toStr(n)
 *   print(sn)
 *   print("\n")
 *   val sd = toStr(d)
 *   print(sd)
 *   print("\n")
 *   val su = toStr(())
 *   print(su)
 *   print("\n")
 *   val sub = subStr("abcdef", 1, 4)
 *   print(sub)
 *   print("\n")
 *   print(())
 *   print("\n")
 *
 * stdin:            "hello\n42\n3.14159\n"
 * expected stdout:  "hello\n42\n3.14\n()\nbcd\n()\n"
 *
 * EOF variant -- empty stdin (e.g. </dev/null):
 * expected stdout:  "0\n0.00\n()\nbcd\n()\n"
 */

/* ---- tiny AST builders ---- */

// typed terminator for the variadic arg list (plain NULL may be an int in varargs)
#define END ((AstNode_t*)NULL)

static AstNode_t* lit_int(int v){
    AstNode_t* n = ast_new_node(AST_LIT_INT, 0, 0);
    n->type = DT_INT;
    n->data.literal.int_val = v;
    return n;
}

static AstNode_t* lit_str(const char* s){
    AstNode_t* n = ast_new_node(AST_LIT_STRING, 0, 0);
    n->type = DT_STRING;
    n->data.literal.str_val = (char*)s;
    return n;
}

static AstNode_t* lit_unit(void){
    AstNode_t* n = ast_new_node(AST_LIT_UNIT, 0, 0);
    n->type = DT_UNIT;
    return n;
}

static AstNode_t* var(const char* name, DataType_t t){
    AstNode_t* n = ast_new_node(AST_VAR_REF, 0, 0);
    n->type = t;
    n->data.var_reference.name = (char*)name;
    n->data.var_reference.cg_name = (char*)name;
    return n;
}

/* builtin call; variadic args, NULL-terminated */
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

static AstNode_t* decl(const char* name, DataType_t t, AstNode_t* init){
    AstNode_t* n = ast_new_node(AST_DECL, 0, 0);
    n->data.decl.name = (char*)name;
    n->data.decl.cg_name = (char*)name;
    n->data.decl.decl_type = t;
    n->data.decl.init_expr = init;
    return n;
}

static AstNode_t* print(AstNode_t* arg){
    return call(BUILTIN_PRINT, "print", DT_UNIT, arg, END);
}

int main(void){
    AstNode_t* body = ast_new_node(AST_BLOCK, 0, 0);
    AstNodeList_t** st = &body->data.block.statements;

    // reads
    ast_list_append(st, decl("a", DT_STRING, call(BUILTIN_READLINE,   "readLine",   DT_STRING, END)));
    ast_list_append(st, decl("n", DT_INT,    call(BUILTIN_READINT,    "readInt",    DT_INT,    END)));
    ast_list_append(st, decl("d", DT_DOUBLE, call(BUILTIN_READDOUBLE, "readDouble", DT_DOUBLE, END)));
    ast_list_append(st, print(var("a", DT_STRING)));

    // toStr: Int, Double, Unit
    ast_list_append(st, decl("sn", DT_STRING, call(BUILTIN_TOSTR, "toStr", DT_STRING, var("n", DT_INT), END)));
    ast_list_append(st, print(var("sn", DT_STRING)));
    ast_list_append(st, print(lit_str("\n")));

    ast_list_append(st, decl("sd", DT_STRING, call(BUILTIN_TOSTR, "toStr", DT_STRING, var("d", DT_DOUBLE), END)));
    ast_list_append(st, print(var("sd", DT_STRING)));
    ast_list_append(st, print(lit_str("\n")));

    ast_list_append(st, decl("su", DT_STRING, call(BUILTIN_TOSTR, "toStr", DT_STRING, lit_unit(), END)));
    ast_list_append(st, print(var("su", DT_STRING)));
    ast_list_append(st, print(lit_str("\n")));

    // subStr
    ast_list_append(st, decl("sub", DT_STRING,
        call(BUILTIN_SUBSTR, "subStr", DT_STRING, lit_str("abcdef"), lit_int(1), lit_int(4), END)));
    ast_list_append(st, print(var("sub", DT_STRING)));
    ast_list_append(st, print(lit_str("\n")));

    // print of Unit
    ast_list_append(st, print(lit_unit()));
    ast_list_append(st, print(lit_str("\n")));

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