
#include "ast.h"
#include "codegen.h"

/**
 * 
 * @main def main(): Unit =
 *      ()
 * 
 */

int main(){
    AstNode_t *unit = ast_new_node(AST_LIT_UNIT, 0, 0);
    unit->type = DT_UNIT;
    
    AstNode_t *body = ast_new_node(AST_BLOCK, 0, 0);
    ast_list_append(&body->data.block.statements, unit);
    
    AstNode_t *fn = ast_new_node(AST_FUNCTION, 0, 0);
    fn->data.function.name = "main";
    fn->data.function.is_main = true;
    fn->data.function.ret_type = DT_UNIT;
    fn->data.function.body_block = body;
    
    AstNode_t *prog = ast_new_node(AST_PROGRAM, 0, 0);
    ast_list_append(&prog->data.program.funcs, fn);
    
    generate_code(prog);
    return 0;
}

