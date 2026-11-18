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
#include <stdbool.h>
#include <stdio.h>

#include "codegen.h"
#include "ast.h"
#include "ifj_error.h"

/**
 * 
 * Expression: +1 to stack
 * Statement: no changes to stack
 * Call:
 *   caller: +(args left-to-right) to stack
 *   callee: -(args right-to-left) from stack, +(ret val) to stack
 *
 */


// keeps track of the function in nested blocks with return
static AstNode_t* cur_function = NULL;
static int label_cnt = 0;

static void gen_program(AstNode_t* node);
static void gen_function(AstNode_t* node);
static void gen_call(AstNode_t* node);
static void gen_block(AstNode_t* node);
static void gen_statement(AstNode_t* node);
static void gen_expr(AstNode_t* node);

static void get_decls(AstNodeList_t* list);
static bool is_expr_kind(AstNodeKind_t kind);
static void put_symb(AstNode_t* node);
static void put_str_escaped(const char* s);

// helper function for printing instructions
static void emit(const char* fmt, ...){
    va_list ap; 
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');

}

static void emit_op(AstNode_t* expr){
    switch (expr->data.expr.op){
    case T_ADD:
        if(expr->type == DT_STRING){
            emit("POPS LF@%%t2");
            emit("POPS LF@%%t1");
            emit("CONCAT LF@%%t1 LF@%%t1 LF@%%t2");
            emit("PUSHS LF@%%t1");
            break;
        }
        emit("ADDS");
        break;
        case T_DIV:
        if(expr->type == DT_DOUBLE){
            emit("DIVS");
            break;
        }
        emit("IDIVS");
        break;
    // one liners with instructions that dont vary by type
    case T_SUB: emit("SUBS"); break;
    case T_MUL: emit("MULS"); break;
    case T_LT: emit("LTS"); break;
    case T_GT: emit("GTS"); break;
    case T_EQ: emit("EQS"); break;
    case T_LE: emit("GTS"); emit("NOTS"); break;
    case T_GE: emit("LTS"); emit("NOTS"); break;
    case T_NEQ: emit("EQS"); emit("NOTS"); break;
    default:
        break;
    }
}

// iterate through all statements in a block recursively and emits DEFVAR for every AST_DECL
static void get_decls(AstNodeList_t* stmts){
    if(!stmts) return;

    AstNodeList_t* cur_stmt = stmts;
    while(cur_stmt){
        switch (cur_stmt->node->kind){
        case AST_DECL:
            emit("DEFVAR LF@%s", cur_stmt->node->data.decl.cg_name);
            break;
        case AST_IF:
            get_decls(cur_stmt->node->data.if_stmt.then_block->data.block.statements);
            // NULL check for else block
            if(cur_stmt->node->data.if_stmt.else_block){
                get_decls(cur_stmt->node->data.if_stmt.else_block->data.block.statements);
            }
            break;
        case AST_WHILE:
            get_decls(cur_stmt->node->data.while_stmt.body_block->data.block.statements);
            break;
        case AST_BLOCK:
            get_decls(cur_stmt->node->data.block.statements);
            break;
        default: // non-declaring statements
            break;
        }
        cur_stmt = cur_stmt->next;
    }
}

// pops parameters recursively - reverse order
static void pop_params(AstNodeList_t* param){
    if (!param) return;
    emit("DEFVAR LF@%s", param->node->data.param.cg_name);
    pop_params(param->next);
    emit("POPS LF@%s", param->node->data.param.cg_name);
}

static bool is_expr_kind(AstNodeKind_t kind) {
    switch (kind) {
        case AST_BIN_OP: case AST_UN_OP: case AST_INT2FLOAT: case AST_VAR_REF:
        case AST_FUNC_CALL:
        case AST_LIT_INT: case AST_LIT_DOUBLE: case AST_LIT_STRING:
        case AST_LIT_UNIT: case AST_LIT_BOOL:
            return true;
        default:
            return false;
    }
}

static void put_symb(AstNode_t* node){
    if(!node) return;

    switch (node->kind){
        case AST_LIT_BOOL: 
            printf("bool@%s", node->data.literal.int_val ? "true" : "false");
            break;
        case AST_LIT_DOUBLE:
            // %a to preserve all bits of precision
            printf("float@%a", node->data.literal.double_val);
            break;
        case AST_LIT_INT:
            printf("int@%d", node->data.literal.int_val);
            break;
        case AST_LIT_STRING:
            printf("string@");
            put_str_escaped(node->data.literal.str_val);
            break;
        case AST_LIT_UNIT:
            printf("nil@nil");
            break;
        case AST_VAR_REF:
            printf("LF@%s", node->data.var_reference.cg_name);
            break;
        default:
            break;
    }
}

// prints string with escape sequences for white space, #, backslash
static void put_str_escaped(const char* s){
    if(!s) return;
    for(const unsigned char* ch = (const unsigned char*)s; *ch; ch++){
        if(*ch <= 32 || *ch == 35 || *ch == 92){
            printf("\\%03d", *ch);
        } else {
            putchar(*ch);
        }
    }
}


void generate_code(AstNode_t* root){
    if(!root) return;

    emit(".IFJcode26"); // prints required header
    gen_program(root);
}


static void gen_program(AstNode_t* node){
    if (!node) return;

    AstNodeList_t* main_func = node->data.program.funcs;
    while(!main_func->node->data.function.is_main){
        main_func = main_func->next;
    }

    // required main entry point
    emit("# --- ENTRY POINT ---");
    emit("CALL $%s", main_func->node->data.function.name);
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

    cur_function = node;

    emit("#--- def %s() ---", node->data.function.name);
    
    // required prologue
    emit("LABEL $%s", node->data.function.name);
    emit("CREATEFRAME");
    emit("PUSHFRAME");

    emit("DEFVAR LF@%%t1");
    emit("DEFVAR LF@%%t2");
    emit("DEFVAR LF@%%trash");
    
    get_decls(node->data.function.body_block->data.block.statements);
    pop_params(node->data.function.params);

    AstNodeList_t* cur_stmt = node->data.function.body_block->data.block.statements;
    while (cur_stmt){
        // last expression kind is the return value
        if(!cur_stmt->next && node->data.function.ret_type != DT_UNIT && is_expr_kind(cur_stmt->node->kind)){
            gen_expr(cur_stmt->node);
        }
        else{
            gen_statement(cur_stmt->node);
            if(!cur_stmt->next) emit("PUSHS nil@nil");
        }
        cur_stmt = cur_stmt->next;
    }

    // required epilogue
    emit("POPFRAME");
    emit("RETURN");
}


static void gen_call(AstNode_t* node){
    if (!node) return;
    Builtin_t func_type = node->data.func_call.builtin_type; 
    AstNodeList_t* arg = node->data.func_call.args;

    switch (func_type){
        case BUILTIN_NONE:
            while(arg){
                gen_expr(arg->node);
                arg = arg->next;
            }
            emit("CALL $%s", node->data.func_call.func_name);
            break;
        case BUILTIN_PRINT:
            // special case for Unit type
            gen_expr(arg->node);
            if(arg->node->type == DT_UNIT){
                emit("POPS LF@%%trash");
                emit("WRITE string@()");
            } 
            else{
                emit("POPS LF@%%t1");
                emit("WRITE LF@%%t1");
            }
            emit("PUSHS nil@nil");
            break;
        default:
            break;
    }
}


static void gen_block(AstNode_t* node){
    if (!node) return;

    // iterate through all statements in block and generate them
    AstNodeList_t* cur_stmt = node->data.block.statements;
    while (cur_stmt){
        gen_statement(cur_stmt->node);
        cur_stmt = cur_stmt->next;
    }
}


static void gen_statement(AstNode_t* stmt){
    if (!stmt) return;

    if(is_expr_kind(stmt->kind)){
        gen_expr(stmt);
        emit("POPS LF@%%trash");
        return;
    }

    switch (stmt->kind){
    case AST_DECL:
        gen_expr(stmt->data.decl.init_expr);
        emit("POPS LF@%s", stmt->data.decl.cg_name);
        break;
    case AST_ASSIGN:
        gen_expr(stmt->data.assign.value_expr);
        emit("POPS LF@%s", stmt->data.assign.cg_name);
        break;
    case AST_BLOCK:
        gen_block(stmt);
        break;
    case AST_IF:{
        int id = label_cnt++;
        
        gen_expr(stmt->data.if_stmt.condition); // evaluate condition and push on stack
        emit("PUSHS bool@false");
        emit("JUMPIFEQS $if$%d$else", id); // if condition false -> jump to else
        
        gen_block(stmt->data.if_stmt.then_block);
        
        if(stmt->data.if_stmt.else_block){
            emit("JUMP $if$%d$end", id); // after then block -> jump to end
            emit("LABEL $if$%d$else", id);

            gen_block(stmt->data.if_stmt.else_block);

            emit("LABEL $if$%d$end", id);
        }else{
            // else label acts as end if no else branch is present
            emit("LABEL $if$%d$else", id);
        }
        break;}
    case AST_WHILE:{
        int id = label_cnt++;

        emit("LABEL $while$%d$start", id);
        gen_expr(stmt->data.while_stmt.condition);
        emit("PUSHS bool@false");
        emit("JUMPIFEQS $while$%d$end", id); // while condition false -> jump to end
        
        gen_block(stmt->data.while_stmt.body_block);
        emit("JUMP $while$%d$start", id);

        emit("LABEL $while$%d$end", id);
        break;}
    case AST_RETURN:
        if(stmt->data.ret_stmt.expr) gen_expr(stmt->data.ret_stmt.expr);
        else emit("PUSHS nil@nil");

        if(cur_function->data.function.ret_type == DT_UNIT){
            emit("POPS LF@%%trash");
            emit("PUSHS nil@nil");
        }
        // required epilogue
        emit("POPFRAME");
        emit("RETURN");
        break;
    default:
        break;
    }
}

static void gen_expr(AstNode_t* expr){
    if (!expr) return;

    switch (expr->kind) {
    case AST_LIT_BOOL: case AST_LIT_DOUBLE: case AST_LIT_INT:
    case AST_LIT_STRING: case AST_LIT_UNIT: case AST_VAR_REF:
        printf("PUSHS ");
        put_symb(expr);
        putchar('\n');
        break;
    case AST_INT2FLOAT:
        gen_expr(expr->data.conv.operand);
        emit("INT2FLOATS");
        break;
    case AST_FUNC_CALL:
        gen_call(expr);
        break;
    case AST_BIN_OP:
        gen_expr(expr->data.expr.left);
        gen_expr(expr->data.expr.right);
        emit_op(expr);
        break;
    case AST_UN_OP:
        if(expr->data.expr.op == T_SUB){
            gen_expr(expr->data.expr.left);
            if(expr->type == DT_DOUBLE) emit("PUSHS float@-0x1p+0");
            else emit("PUSHS int@-1");
            emit("MULS");
        }else{ // TODO: add '!' branch
            gen_expr(expr->data.expr.left);
        }
        break;
    default:
        break;
    }

}