/**
 * 
 * File: codegen.c
 * Author: Julius Kundrat
 * Reviewer: Matyas Vrnak, Adam Frydek, Ondra Pesek
 * Date: 06.10.26
 * 
 * Description: This program traverses the AST after semantic analysis and generates IFJcode26 code to stdout.
 * The code is generated using the data stack (except for instructions that have no stack variant). The program
 * also contains the implementation of built-in functions (read*, toStr, ord, subStr, ...).
 * 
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
 *   caller: +(args L-to-R) to stack
 *   callee: -(args R-to-L) from stacku, +(ret val) to stack
 *
 */


// keeps track of the function in nested blocks with return
static AstNode_t* cur_function = NULL;
static int label_cnt = 0;

static void gen_program(AstNode_t* node);
static void gen_function(AstNode_t* node);
static void gen_call(AstNode_t* node);
static void gen_read(const char* type, const char* fallback);
static void gen_substr(void);
static void gen_ord(void);
static void gen_block(AstNode_t* node);
static void gen_statement(AstNode_t* node);
static void gen_expr(AstNode_t* node);

static void get_decls(AstNodeList_t* list);
static bool is_expr_kind(AstNodeKind_t kind);
static void put_symb(AstNode_t* node);
static void put_str_escaped(const char* s);


/**
 * ==============================
 *      Helper functions
 * ==============================
 */


static void emit(const char* fmt, ...){
    va_list ap; 
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');

}

// emits an instruction based on expression operator
static void emit_op(AstNode_t* expr){
    switch (expr->data.expr.op){
    case T_ADD:
        if(expr->type == DT_STRING){
            emit("POPS GF@%%t2");
            emit("POPS GF@%%t1");
            emit("CONCAT GF@%%t1 GF@%%t1 GF@%%t2");
            emit("PUSHS GF@%%t1");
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
    // AND/OR are handled in gen_expr() due to short-circuit

    default:
        error_exit(-1, -1, "Unknown operator in 'emit_op()'", ERR_INTERNAL);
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
            error_exit(-1, -1, "Unknown type in 'put_symb()'", ERR_INTERNAL);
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

/**
 * ==============================
 *      Generating functions
 * ==============================
 */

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
    emit("");
    emit("# --- ENTRY POINT ---");
    emit("DEFVAR GF@%%t1");
    emit("DEFVAR GF@%%t2");
    emit("DEFVAR GF@%%trash");
    emit("CALL $%s", main_func->node->data.function.name);
    emit("EXIT int@0");

    gen_substr();
    gen_ord();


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

    emit("");
    emit("#--- def %s() ---", node->data.function.name);
    
    // required prologue
    emit("LABEL $%s", node->data.function.name);
    emit("CREATEFRAME");
    emit("PUSHFRAME");
    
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
            emit("POPS GF@%%trash");
            emit("WRITE string@()");
        } 
        else{
            emit("POPS GF@%%t1");
            emit("WRITE GF@%%t1");
        }
        emit("PUSHS nil@nil");
        break;
    case BUILTIN_READLINE:
        gen_read("string", "");
        break;
    case BUILTIN_READINT:
        gen_read("int", "0");
        break;
    case BUILTIN_READDOUBLE:
        gen_read("float", "0x0p+0");
        break;
    case BUILTIN_READBOOLEAN:
        gen_read("bool", "false");
        break;
    case BUILTIN_TOSTR:
        gen_expr(arg->node);
        switch (arg->node->type){
        case DT_BOOL:{
            int id = label_cnt++;
            emit("PUSHS bool@false");
            emit("JUMPIFEQS $tostr$%d$false", id);

            emit("PUSHS string@true");
            emit("JUMP $tostr$%d$end", id);
            
            emit("LABEL $tostr$%d$false", id);
            emit("PUSHS string@false");
            emit("LABEL $tostr$%d$end", id);
            break;}
        case DT_DOUBLE: emit("FLOAT2STRS"); break;
        case DT_INT: emit("INT2STRS"); break;
        case DT_STRING: break;
        case DT_UNIT:
            emit("POPS GF@%%trash");
            emit("PUSHS string@()");
            break;
        default:
            error_exit(-1, -1, "Unknown type in toStr()", ERR_INTERNAL);
            break;
        }
        break;
    case BUILTIN_TOINT:
        gen_expr(arg->node);
        if(arg->node->type == DT_DOUBLE) emit("FLOAT2INTS");
        else error_exit(-1, -1, "Invalid argument type in toInt()", ERR_INTERNAL);
        break;
    case BUILTIN_STRLENGTH:
        gen_expr(arg->node);
        emit("POPS GF@%%t1");
        emit("STRLEN GF@%%t2 GF@%%t1");
        emit("PUSHS GF@%%t2");
        break;
    case BUILTIN_SUBSTR:
        while(arg){
            gen_expr(arg->node);
            arg = arg->next;
        }
        emit("CALL $%%substr");
        break;
    case BUILTIN_ORD:
        while(arg){
            gen_expr(arg->node);
            arg = arg->next;
        }
        emit("CALL $%%ord");
        break;
    case BUILTIN_CHR:
        gen_expr(arg->node);
        emit("INT2CHARS");
        break;
    default:
        error_exit(-1, -1, "Unknown builtin function type in 'gen_call()'", ERR_INTERNAL);
        break;
    }
}

static void gen_substr(void){
    // required prologue
    emit("");
    emit("# --- subStr() ---");
    emit("LABEL $%%substr");
    emit("CREATEFRAME");
    emit("PUSHFRAME");

    // DEFVAR and POPS parameters
    emit("DEFVAR LF@end");
    emit("DEFVAR LF@start");
    emit("DEFVAR LF@s");
    emit("POPS LF@end");
    emit("POPS LF@start");
    emit("POPS LF@s");

    // DEFVAR helper variables
    emit("DEFVAR LF@len");
    emit("DEFVAR LF@res");
    emit("DEFVAR LF@cnt");
    emit("DEFVAR LF@ch");
    emit("DEFVAR LF@cond");

    emit("STRLEN LF@len LF@s");

    // start < 0
    emit("LT LF@cond LF@start int@0");
    emit("JUMPIFEQ $%%substr$err LF@cond bool@true");
    // end < 0
    emit("LT LF@cond LF@end int@0");
    emit("JUMPIFEQ $%%substr$err LF@cond bool@true");
    // start > end
    emit("GT LF@cond LF@start LF@end");
    emit("JUMPIFEQ $%%substr$err LF@cond bool@true");
    // start >= len
    emit("LT LF@cond LF@start LF@len"); 
    emit("JUMPIFEQ $%%substr$err LF@cond bool@false");
    // end > len
    emit("GT LF@cond LF@end LF@len"); 
    emit("JUMPIFEQ $%%substr$err LF@cond bool@true");

    // appends s[cnt] to res 
    emit("MOVE LF@res string@");
    emit("MOVE LF@cnt LF@start");
    emit("LABEL $%%substr$loop");
    emit("JUMPIFEQ $%%substr$done LF@cnt LF@end");
    emit("GETCHAR LF@ch LF@s LF@cnt");
    emit("CONCAT LF@res LF@res LF@ch");
    emit("ADD LF@cnt LF@cnt int@1");
    emit("JUMP $%%substr$loop");
    
    emit("LABEL $%%substr$done");
    
    // required epilogue
    emit("PUSHS LF@res");
    emit("POPFRAME");
    emit("RETURN");

    // error exit 
    emit("LABEL $%%substr$err");
    emit("EXIT int@40");
}

static void gen_ord(void){
    // required prologue
    emit("");
    emit("# --- ord() ---");
    emit("LABEL $%%ord");
    emit("CREATEFRAME");
    emit("PUSHFRAME");

    // DEFVAR and POPS parameters
    emit("DEFVAR LF@idx");
    emit("DEFVAR LF@s");
    emit("POPS LF@idx");
    emit("POPS LF@s");

    // DEFVAR helper variables
    emit("DEFVAR LF@cond");
    emit("DEFVAR LF@len");

    emit("STRLEN LF@len LF@s");

    // idx < 0
    emit("LT LF@cond LF@idx int@0");
    emit("JUMPIFEQ $%%ord$invalid LF@cond bool@true");
    // idx >= len
    emit("LT LF@cond LF@idx LF@len"); 
    emit("JUMPIFEQ $%%ord$invalid LF@cond bool@false");

    // reusing len for result
    emit("STRI2INT LF@len LF@s LF@idx");
    emit("PUSHS LF@len");

    // required epilogue - result already on stack form STR2INT
    emit("POPFRAME");
    emit("RETURN");

    // error exit
    emit("LABEL $%%ord$invalid");
    emit("PUSHS int@-1");
    emit("POPFRAME");
    emit("RETURN");
}


static void gen_read(const char* type, const char* fallback){
    int id = label_cnt++;

    emit("READ GF@%%t1 %s", type);
    // READ returns nil on EOF, wrong-format, out-of-range -> must return fallback ("", 0, 0.0) 
    emit("JUMPIFNEQ $read$%d$ok GF@%%t1 nil@nil", id);
    emit("MOVE GF@%%t1 %s@%s", type, fallback);
    emit("LABEL $read$%d$ok", id);
    emit("PUSHS GF@%%t1");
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
        emit("POPS GF@%%trash");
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

            if(stmt->data.if_stmt.else_block->kind != AST_BLOCK)
                error_exit(-1, -1, "else branch is not a block in 'gen_statement()'", ERR_INTERNAL);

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

        if(cur_function->data.function.ret_type == DT_UNIT && stmt->data.ret_stmt.expr){
            emit("POPS GF@%%trash");
            emit("PUSHS nil@nil");
        }
        // required epilogue
        emit("POPFRAME");
        emit("RETURN");
        break;
    default:
        error_exit(-1, -1, "Unknown statement in 'gen_statement()'", ERR_INTERNAL);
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

        // allows short-circuit evaluation by conditional jumping
        if(expr->data.expr.op == T_AND || expr->data.expr.op == T_OR){
            int id = label_cnt++;
            // skip when "true || xxx" and "false && xxx"
            char* stop = (expr->data.expr.op == T_AND) ? "false" : "true";

            gen_expr(expr->data.expr.left);
            emit("PUSHS bool@%s", stop);
            emit("JUMPIFEQS $sc$%d$short", id);
            gen_expr(expr->data.expr.right);
            emit("JUMP $sc$%d$end", id);

            emit("LABEL $sc$%d$short", id);
            emit("PUSHS bool@%s", stop);
            emit("LABEL $sc$%d$end", id);

            break;
        }

        gen_expr(expr->data.expr.left);
        gen_expr(expr->data.expr.right);
        emit_op(expr);
        break;
    case AST_UN_OP:
        if(expr->data.expr.op == T_SUB){
            gen_expr(expr->data.expr.right);
            if(expr->type == DT_DOUBLE) emit("PUSHS float@-0x1p+0");
            else emit("PUSHS int@-1");
            emit("MULS");
        }
        else if (expr->data.expr.op == T_NOT){
            gen_expr(expr->data.expr.right);
            emit("NOTS");
        }
        else if (expr->data.expr.op == T_ADD){
            gen_expr(expr->data.expr.right);
        }else{
            error_exit(-1, -1, "Unsupported unary operator in 'gen_expr()'", ERR_INTERNAL);
        }
        break;
    default:
        error_exit(-1, -1, "Unknown expression in 'gen_expr()'", ERR_INTERNAL);
        break;
    }
}