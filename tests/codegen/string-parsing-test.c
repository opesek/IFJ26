#include <stdio.h>

#include "ast.h"
#include "codegen.h"

/**
 * 
 * @main def run(): Unit =
 *      x = "abc # \\ \n def"
 *      x = ""
 */

int main(){
    AstNode_t *str = ast_new_node(AST_LIT_STRING, 0, 0);
    str->type = DT_STRING;
    str->data.literal.str_val = "abc # \\ \n def";

    AstNode_t *x = ast_new_node(AST_DECL, 0, 0);
    x->data.decl.decl_type = DT_STRING;
    x->data.decl.cg_name = "x1";
    x->data.decl.init_expr = str;

    AstNode_t *str2 = ast_new_node(AST_LIT_STRING, 0, 0);
    str2->type = DT_STRING;
    str2->data.literal.str_val = "";

    AstNode_t *ass = ast_new_node(AST_ASSIGN, 0, 0);
    ass->data.assign.cg_name = "x1";
    ass->data.assign.value_expr = str2;



    AstNode_t *body = ast_new_node(AST_BLOCK, 0, 0);
    ast_list_append(&body->data.block.statements, x);
    ast_list_append(&body->data.block.statements, ass);
    
    AstNode_t *fn = ast_new_node(AST_FUNCTION, 0, 0);
    fn->data.function.name = "run";
    fn->data.function.is_main = true;
    fn->data.function.ret_type = DT_UNIT;
    fn->data.function.body_block = body;
    
    AstNode_t *prog = ast_new_node(AST_PROGRAM, 0, 0);
    ast_list_append(&prog->data.program.funcs, fn);
    
    int n = 0;
    for (AstNodeList_t *c = body->data.block.statements; c; c = c->next) n++;
    fprintf(stderr, "run body has %d statements\n", n);     // expect 2

    generate_code(prog);

    return 0;
}

