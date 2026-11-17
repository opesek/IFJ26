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

// keeps track of the function in nested blocks with return
static AstNode_t* cur_function = NULL;

static void gen_program(AstNode_t* node);
static void gen_function(AstNode_t* node);
static void gen_call(AstNode_t* node);
static void gen_block(AstNode_t* node);
static void gen_statement(AstNode_t* node);
static void gen_expr(AstNode_t* node);

static void get_decls(AstNodeList_t* list);
static bool is_expr_kind(AstNodeKind_t kind);

// helper function for printing instructions
static void emit(const char* fmt, ...){
    va_list ap; 
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');

}

// iterate through all statements in a block and emits DEFVAR for every AST_DECL
static void get_decls(AstNodeList_t* list){
    AstNodeList_t* cur_node = list;
    while(cur_node){
        if(cur_node->node->kind == AST_DECL){
            emit("DEFVAR LF@%s", cur_node->node->data.decl.cg_name);
        }
        cur_node = cur_node->next;
    }
}

static void pop_params(AstNodeList_t* param){
    if (!param) return;
    emit("DEFVAR LF@%s", param->node->data.param.cg_name);
    pop_params(param->next);
    emit("POPS LF@%s", param->node->data.param.cg_name);
}

static bool is_expr_kind(AstNodeKind_t kind) {
    switch (kind) {
        case AST_BIN_OP: case AST_UN_OP: case AST_INT2FLOAT: case AST_VAR_REF:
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


void generate_code(AstNode_t* root){
    if(!root) return;

    emit(".IFJcode26"); // prints required header
    gen_program(root);

}


static void gen_program(AstNode_t* node){
    if (!node) return;

    // required main entry point
    emit("# --- ENTRY POINT ---");
    emit("CREATEFRAME");
    emit("PUSHFRAME");
    emit("CALL main");
    emit("EXIT int@0");


    // iterate through all funcs in program and generate them
    AstNodeList_t* cur_func = node->data.program.funcs;
    while(cur_func){
        gen_function(cur_func->node);
        cur_func = cur_func->next;
    }
}


static void gen_function(AstNode_t* node){
    if (!node) return;

    // made a special case for main() func, might merge later (depending on code structure)
    if (node->data.function.is_main){
        emit("--- FUNC: main() ---");
        emit("LABEL main");
        gen_block(node->data.function.body_block);
    }
    else{
        emit("--- FUNC: %s() ---", node->data.function.name);
        emit("LABEL %s", node->data.function.name);
        gen_block(node->data.function.body_block);
    }
}


static void gen_block(AstNode_t* node){
    if (!node) return;

    // iterate through all statements in block and generate them
    AstNodeList_t* cur_stmt = node->data.block.statements;
    while(cur_stmt){
        gen_node(cur_stmt->node);
        cur_stmt = cur_stmt->next;
    }
}


static void gen_statement(AstNode_t* node){
    switch (node->kind)
    {
    case AST_DECL:
        emit("DEFVAR LF@%s", node->data.decl.cg_name); // add cg_name to AstNode_t decl
        break;
    
    default:
        break;
    }
}