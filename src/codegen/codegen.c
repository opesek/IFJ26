/**
 * 
 * File: codegen.c
 * Author: Julius Kundrat
 * Reviewer: ?
 * Date: 06.10.26
 * 
 * Description: 
 * 
 */

#include <stdarg.h>
#include <stdio.h>

#include "codegen.h"
#include "ast.h"

static void gen_node(AstNode_t* node);
static void gen_program(AstNode_t* node);
static void gen_function(AstNode_t* node);
static void gen_block(AstNode_t* node);
static void gen_statement(AstNode_t* node);
static void gen_expr(AstNode_t* node);


// helper function for printing instructions
static void emit(const char* fmt, ...){
    va_list ap; 
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');

}

void generate_code(AstNode_t* root){
    if(!root) return;

    emit(". IFJcode26\n"); // prints required header
    gen_node(root);

    return true;
}


// divides gen_xxx funcs by AstNodeKind_t
static void gen_node(AstNode_t *node) {
    if (!node) return;

    switch (node->kind) {
        case AST_PROGRAM:
            gen_program(node);
            break;
        case AST_FUNCTION:
            gen_function(node);
            break;
        case AST_BLOCK:
            gen_block(node);
            break;
        case AST_DECL:
        case AST_ASSIGN:
        case AST_IF:
        case AST_WHILE:
        case AST_RETURN:
            gen_statement(node);
            break;
        case AST_BIN_OP:
        case AST_UN_OP:
        case AST_VAR_REF:
        case AST_LIT_INT:
        case AST_LIT_DOUBLE:
        case AST_LIT_STRING:
        case AST_LIT_BOOL:
        case AST_LIT_UNIT:
            gen_expr(node);
            break;
        default:
            break;
    }
}

