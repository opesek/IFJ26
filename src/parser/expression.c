/**
 * 
 * File: expression.c
 * Author: Július Kundrát
 * Reviewer: Matyáš Vrňák
 * Date: 06.10.26
 * 
 * Description: This program parses expressions after being called by "parser.c" using Precedence table
 * 
 */

#include <stdlib.h> 
#include "expression.h"
#include "token.h"
#include "lexer.h"
#include "ast.h"
#include "ifj_error.h"
#include "memory.h"


typedef enum { P_ADD, P_SUB, P_MUL, P_DIV, P_LT, P_LE, P_GT, P_GE,
               P_EQ, P_NEQ, P_UMINUS, P_LPAR, P_RPAR, P_ID, P_DOLLAR, P_COUNT } PrecSym_t;

typedef enum { R_ERR, R_LT, R_EQ, R_GT, R_ACC } PrecRel_t;

static const PrecRel_t prec_table[P_COUNT][P_COUNT] = {
    [P_ADD]    = { [P_ADD] = R_GT, [P_MUL] = R_LT, [P_ID] = R_LT, [P_DOLLAR] = R_GT },
    [P_MUL]    = { [P_ADD] = R_GT, [P_MUL] = R_GT, [P_ID] = R_LT, [P_DOLLAR] = R_GT },
    [P_ID]     = { [P_ADD] = R_GT, [P_MUL] = R_GT, /* P_ID: err*/ [P_DOLLAR] = R_GT },
    [P_DOLLAR] = { [P_ADD] = R_LT, [P_MUL] = R_LT, [P_ID] = R_LT, [P_DOLLAR] = R_ACC },
};

typedef enum { ITEM_TERM, ITEM_NONTERM, ITEM_HANDLE } ItemKind_t;

typedef struct StackItem {
    ItemKind_t kind;
    PrecSym_t  sym;
    AstNode_t *node;
    TokenType_t op;
} StackItem_t;

// stack implemnted using dynamic array
typedef struct ExprStack {
    StackItem_t* items;
    size_t top;
    size_t cap;
} ExprStack_t;

static ExprStack_t* stack_init(void){
    ExprStack_t* stack = mem_alloc(2 * sizeof(StackItem_t));
    stack->top = 0;
    stack->cap = 2;
    return stack;
}

static void stack_push(ExprStack_t* stack, StackItem_t item){
    if(!stack) return;

    stack->top++;
    
    if(stack->top == stack->cap){
        stack->cap *= 2;
        stack = mem_realloc(stack, stack->cap * sizeof(StackItem_t));
    }
    
    stack->items[stack->top - 1] = item;
} 

static StackItem_t stack_pop(ExprStack_t* stack){
    if(!stack || stack->top == 0) return;

    if(stack->top*4 < stack->cap){
        stack->cap /= 2;
        stack = mem_realloc(stack, stack->cap * sizeof(StackItem_t));
    }

    stack->top--;
}



